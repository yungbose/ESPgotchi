#include "lebu_device.h"
#include <stdatomic.h>
#include <string.h>
#include "driver/gpio.h"
#include "driver/jpeg_decode.h"
#include "esp_cache.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_memory_utils.h"
#include "esp_partition.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lebu_nand.h"
#include "lebu_rpc.h"
#include "lebu_sound.h"

static const char *TAG = "lebu_device";
#define AI_BUTTON GPIO_NUM_7
#define AI_LONG_S 2.0f
#define JPEG_IN_MAX (96 * 1024)

uint32_t device_now_us(void) { return (uint32_t)esp_timer_get_time(); }
void *device_alloc(size_t n, bool fast)
{
    /* Internal memory is scarce and shared with the display and USB: only structures small enough to matter go there. */
    void *p = fast && n <= 70 * 1024 && heap_caps_get_free_size(MALLOC_CAP_INTERNAL) > 110 * 1024 + n ? heap_caps_aligned_alloc(64, n, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) : NULL;
    if (!p) p = heap_caps_aligned_alloc(64, n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    ESP_LOGI(TAG, "%u bytes in %s", (unsigned)n, p && esp_ptr_internal(p) ? "internal memory" : "PSRAM");
    return p;
}
size_t device_cache_bytes(void)
{
    size_t free_ = heap_caps_get_free_size(MALLOC_CAP_SPIRAM), big = heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM);
    size_t want = free_ > 24u << 20 ? 10u << 20 : 6u << 20;
    return want < big / 2 ? want : big / 2;
}

/* ---- second core ---- */
static TaskHandle_t s_draw;
static SemaphoreHandle_t s_drawn;
static void (*s_fn)(void *, int);
static void *s_ctx;
static void draw_task(void *a)
{
    (void)a;
    for (;;) { ulTaskNotifyTake(pdTRUE, portMAX_DELAY); s_fn(s_ctx, 1); xSemaphoreGive(s_drawn); }
}
void device_both(void (*fn)(void *, int), void *ctx)
{
    s_fn = fn; s_ctx = ctx;
    xTaskNotifyGive(s_draw);
    fn(ctx, 0);
    xSemaphoreTake(s_drawn, portMAX_DELAY);
}

/* ---- pictures ---- */
static jpeg_decoder_handle_t s_jpeg;
static uint8_t *s_in;
static size_t s_in_n;
static struct { uint32_t n, us, worst; } s_decode;
void device_decode_stats(uint32_t out[3], bool reset)
{
    out[0] = s_decode.n; out[1] = s_decode.n ? s_decode.us / s_decode.n : 0; out[2] = s_decode.worst;
    if (reset) memset(&s_decode, 0, sizeof s_decode);
}
bool device_jpeg(void *ctx, const pak_item_t *it, uint16_t *rgb, uint8_t *alpha)
{
    (void)ctx;
    const jpeg_decode_cfg_t colour = {.output_format = JPEG_DECODE_OUT_FORMAT_RGB565, .rgb_order = JPEG_DEC_RGB_ELEMENT_ORDER_BGR, .conv_std = JPEG_YUV_RGB_CONV_STD_BT601};
    const jpeg_decode_cfg_t grey = {.output_format = JPEG_DECODE_OUT_FORMAT_GRAY};
    const uint32_t px = (uint32_t)it->w * it->h;
    uint32_t got = 0;
    const int64_t from = esp_timer_get_time();
    /* File pictures are already in aligned PSRAM. Only mapped flash needs a DMA copy. */
    bool staged = esp_ptr_external_ram(it->rgb);
    if (!staged && (it->rgb_n > s_in_n || it->alpha_n > s_in_n)) return false;
    if (!staged) memcpy(s_in, it->rgb, it->rgb_n);
    esp_err_t e = jpeg_decoder_process(s_jpeg, &colour, staged ? it->rgb : s_in, it->rgb_n, (uint8_t *)rgb, (px * 2 + 63) & ~63u, &got);
    if (e == ESP_OK) {
        if (!staged) memcpy(s_in, it->alpha, it->alpha_n);
        e = jpeg_decoder_process(s_jpeg, &grey, staged ? it->alpha : s_in, it->alpha_n, alpha, (px + 63) & ~63u, &got);
    }
    if (e != ESP_OK) ESP_LOGE(TAG, "picture %dx%d: %s", it->w, it->h, esp_err_to_name(e));
    const uint32_t us = (uint32_t)(esp_timer_get_time() - from);
    s_decode.n++; s_decode.us += us; if (us > s_decode.worst) s_decode.worst = us;
    return e == ESP_OK;
}
static volatile bool s_save, s_save_failed;
static care_t s_care;
static atomic_bool s_switching, s_loading;

void device_use_flash(lebu_t *l)
{
    /* Publish before checking, on both cores. A decode already past the check
     * must finish both reads and the JPEG work before we reset the cache. */
    s_switching = true;
    while (s_loading) vTaskDelay(1);
    lebu_shelf(l, NULL);
    lebu_use_file(l, NULL);
    s_switching = false;
}

/* Flash writes stall both cores for a moment, so they wait until no picture is needed, and never happen while she plays. */
static void loader_task(void *a)
{
    for (;;) {
        s_loading = true;
        const bool more = !s_switching && lebu_work(a);
        s_loading = false;
        if (more) continue;
        if (s_save) { s_save_failed = !store_save(&s_care); s_save = false; }
        vTaskDelay(pdMS_TO_TICKS(3));
    }
}
/* After an install the USB link sometimes stays dead although the app runs: 4 of about 22 times, until the cable was pulled
 * out and put back. This does the same to the data lines, a few seconds after nobody has answered, then ever more rarely. */
bool tud_mounted(void);
bool tud_disconnect(void);
bool tud_connect(void);
static uint32_t s_replugs;
uint32_t device_usb_replugs(void) { return s_replugs; }
void device_usb(float dt)
{
    static float quiet, patience = 8;
    static bool out;
    if (!out && tud_mounted()) { quiet = 0; patience = 8; return; }
    quiet += dt;
    if (out ? quiet < .4f : quiet < patience) return;
    quiet = 0;
    if (out) { tud_connect(); out = false; patience = fminf(patience * 1.6f, 60); }
    else { tud_disconnect(); out = true; s_replugs++; }
}
void device_save(lebu_t *l, float dt)
{
    static float since;
    care_t *c = lebu_care(l);
    if (s_save_failed && !s_save) { s_save_failed = false; c->dirty = true; since = -60; }    /* try again in a minute */
    if (!c->dirty) { since = 0; return; }
    if ((since += dt) < 3 || lebu_state(l) != LEBU_PIXEL || s_save) return;
    s_care = *c; c->dirty = false; s_save = true;
}
/* Decoding comes after everything else, on whichever core has a moment: core 0 is busiest at rest, core 1 under a hand. The
 * game starts at priority 1, so lift it above the loader. */
void device_loader(lebu_t *l)
{
#if CONFIG_MOSAICO_NAND_STORAGE_ENABLE
    lebu_nand_start(l);
#endif
    vTaskPrioritySet(NULL, 3);
    xTaskCreatePinnedToCore(loader_task, "lebu_load", 6144, l, 2, NULL, tskNO_AFFINITY);
}

const uint8_t *device_art(size_t *n)
{
    const esp_partition_t *p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "lebu_art");
    const void *at = NULL;
    esp_partition_mmap_handle_t h;
    if (!p) { ESP_LOGE(TAG, "no artwork partition"); return NULL; }
    esp_err_t e = esp_partition_mmap(p, 0, p->size, ESP_PARTITION_MMAP_DATA, &at, &h);
    if (e != ESP_OK) { ESP_LOGE(TAG, "artwork: %s", esp_err_to_name(e)); return NULL; }
    uint32_t size;
    memcpy(&size, (const uint8_t *)at + 12, 4);
    *n = size < p->size ? size : p->size;
    return at;
}

/* ---- motion ---- */
static motion_t s_motion;
static portMUX_TYPE s_mlock = portMUX_INITIALIZER_UNLOCKED;
static float s_raw[6];
static volatile bool s_replaying;
/* The sensor's axes are the screen's: x right, y up, z towards the viewer. */
static void feed(const float a[3], const float g[3], float dt)
{
    static motion_t m;      /* worked on outside the lock: only this task writes it, apart from the shake being taken */
    taskENTER_CRITICAL(&s_mlock); m = s_motion; s_motion.pending = 0; taskEXIT_CRITICAL(&s_mlock);
    motion_feed(&m, v3(a[0], a[1], a[2]), v3(g[0], g[1], g[2]), dt);
    taskENTER_CRITICAL(&s_mlock); s_motion = m; memcpy(s_raw, a, 12); memcpy(s_raw + 3, g, 12); taskEXIT_CRITICAL(&s_mlock);
}
void lebu_device_imu(const float a[3], const float g[3], float dt)
{
    /* A recording starts and ends in its own pose, so the filter starts afresh each time. */
    float r[6];
    const bool playing = lebu_rpc_motion(r);
    if (playing != s_replaying) { s_replaying = playing; taskENTER_CRITICAL(&s_mlock); motion_init(&s_motion); taskEXIT_CRITICAL(&s_mlock); }
    if (playing) { feed(r, r + 3, dt); return; }
    const float sa[3] = {a[0] * MOTION_AXIS_X, a[1] * MOTION_AXIS_Y, a[2] * MOTION_AXIS_Z}, sg[3] = {g[0] * MOTION_AXIS_X, g[1] * MOTION_AXIS_Y, g[2] * MOTION_AXIS_Z};
    lebu_rpc_hand(sa, sg);
    feed(sa, sg, dt);
}
void device_raw_motion(float out[6]) { taskENTER_CRITICAL(&s_mlock); memcpy(out, s_raw, sizeof s_raw); taskEXIT_CRITICAL(&s_mlock); }

void device_input(lebu_input_t *in, float dt)
{
    static float held;
    static bool long_done, ignore = true;    /* a button still held from start-up does not count */
    taskENTER_CRITICAL(&s_mlock);
    motion_t m = s_motion;
    s_motion.pending = 0;
    taskEXIT_CRITICAL(&s_mlock);
    in->motion = motion_read(&m);
    bool down = gpio_get_level(AI_BUTTON) == 0;
    if (!down) {
        if (held > .02f && !long_done && !ignore) in->ai_short = true;
        held = 0; long_done = ignore = false;
    } else if ((held += dt) >= AI_LONG_S && !long_done && !ignore) { in->ai_long = true; long_done = true; }
    in->voice = sound_voice();
    lebu_rpc_input(in, dt);
}

void device_start(void)
{
    const gpio_config_t pin = {.pin_bit_mask = BIT64(AI_BUTTON), .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE};
    ESP_ERROR_CHECK_WITHOUT_ABORT(gpio_config(&pin));
    motion_init(&s_motion);
    s_drawn = xSemaphoreCreateBinary();
    /* Core 0, by priority: sending to the panel (4) comes before drawing (3), and drawing before decoding (2). */
    xTaskCreatePinnedToCore(draw_task, "lebu_draw", 8192, NULL, 3, &s_draw, 0);
    const jpeg_decode_engine_cfg_t engine = {.timeout_ms = 100};
    ESP_ERROR_CHECK_WITHOUT_ABORT(jpeg_new_decoder_engine(&engine, &s_jpeg));
    const jpeg_decode_memory_alloc_cfg_t in = {.buffer_direction = JPEG_DEC_ALLOC_INPUT_BUFFER};
    s_in = jpeg_alloc_decoder_mem(JPEG_IN_MAX, &in, &s_in_n);
    if (!s_in) { s_in_n = 0; ESP_LOGE(TAG, "no memory for pictures"); }
}
