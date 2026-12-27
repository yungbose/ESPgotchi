#include "lebu_rpc.h"
#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bench.h"
#include "hang.h"
#include "lebu_device.h"
#include "lebu_nand.h"
#include "lebu_sound.h"
#include "phase.h"
#include "visit.h"
#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_iris.h"
#include "esp_log.h"
#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mosaico_video.h"
#include "raylib_lite_example_async_video.h"

extern volatile int mosaico_video_stage;
void device_raw_motion(float out[6]);
uint32_t device_usb_replugs(void);
void device_decode_stats(uint32_t out[3], bool reset);   /* pictures, mean us, worst us */
static const char *TAG = "lebu_rpc";
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
static char s_bench[16];
static _Atomic bool s_want;

static esp_err_t reply(size_t *size, size_t cap, int n) { if (n < 0 || (size_t)n >= cap) return ESP_ERR_INVALID_SIZE; *size = n; return ESP_OK; }

static esp_err_t stats(const esp_iris_rpc_request_t *q, uint8_t *out, size_t cap, size_t *size, void *ctx)
{
    (void)ctx;
    raylib_lite_example_video_stats_t v;
    raylib_lite_example_async_video_stats(&v, q->payload_size && q->payload[0] == 'r');
    uint32_t te, period;
    mosaico_video_te_info(&te, &period);
    uint32_t dec[3];
    device_decode_stats(dec, q->payload_size && q->payload[0] == 'r');
    uint32_t pages = 0;
    bool near_ready = false, reclaiming = false;
#if CONFIG_MOSAICO_NAND_STORAGE_ENABLE
    pages = nand_pages();
    near_ready = nand_ready("near/");
    reclaiming = nand_reclaiming();
#endif
    return reply(size, cap, snprintf((char *)out, cap,
        "{\"fps\":%.1f,\"mean_ms\":%.2f,\"p95_ms\":%.2f,\"max_ms\":%.2f,\"transfer_ms\":%.2f,\"frames\":%lu,\"replaced\":%lu,"
        "\"free_internal\":%u,\"free_psram\":%u,\"largest_internal\":%u,\"te\":%lu,\"te_us\":%lu,\"stage\":%d,\"sound_gaps\":%lu,\"usb_replugs\":%lu,\"decoded\":%lu,\"decode_us\":%lu,\"decode_worst_us\":%lu,\"pages\":%lu,\"near_ready\":%d,\"reclaiming\":%d}",
        v.mean_ms > 0 ? 1000 / v.mean_ms : 0, v.mean_ms, v.p95_ms, v.max_ms, v.transfer_ms, (unsigned long)v.frames, (unsigned long)v.replaced,
        (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
        (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA), (unsigned long)te, (unsigned long)period, mosaico_video_stage, (unsigned long)sound_gaps(), (unsigned long)device_usb_replugs(),
        (unsigned long)dec[0], (unsigned long)dec[1], (unsigned long)dec[2], (unsigned long)pages, near_ready, reclaiming));
}
static esp_err_t bench(const esp_iris_rpc_request_t *q, uint8_t *out, size_t cap, size_t *size, void *ctx)
{
    (void)ctx;
    size_t n = q->payload_size < sizeof s_bench - 1 ? q->payload_size : sizeof s_bench - 1;
    taskENTER_CRITICAL(&s_lock);
    memcpy(s_bench, q->payload, n); s_bench[n] = 0; s_want = true;
    taskEXIT_CRITICAL(&s_lock);
    return reply(size, cap, snprintf((char *)out, cap, "ok"));
}
static esp_err_t result(const esp_iris_rpc_request_t *q, uint8_t *out, size_t cap, size_t *size, void *ctx)
{
    (void)q; (void)ctx;
    return reply(size, cap, bench_json((char *)out, cap));
}
/* ---- playing recordings ---- */
#define MOTION_MAX 6000   /* one minute */
#define TOUCH_MAX 3000
static int16_t (*s_mo)[6], (*s_to)[3];
static int s_mn, s_tn;
static volatile int s_mi = -1, s_ti = -1;
static float s_tt;
static esp_err_t record(const esp_iris_rpc_request_t *q, void *to, int width, int max, int *n, volatile int *at)
{
    if (!q->payload_size || !to) return ESP_ERR_INVALID_ARG;
    uint8_t first = q->payload[0];
    int k = (int)((q->payload_size - 1) / (width * 2));
    if (first == 1) { *at = -1; *n = 0; }
    if (*n + k > max) return ESP_ERR_NO_MEM;
    memcpy((uint8_t *)to + *n * width * 2, q->payload + 1, k * width * 2);
    *n += k;
    if (first == 2) { s_tt = 0; *at = 0; }
    return ESP_OK;
}
static esp_err_t motion(const esp_iris_rpc_request_t *q, uint8_t *out, size_t cap, size_t *size, void *ctx)
{
    (void)ctx;
    esp_err_t e = record(q, s_mo, 6, MOTION_MAX, &s_mn, &s_mi);
    return e == ESP_OK ? reply(size, cap, snprintf((char *)out, cap, "%d", s_mn)) : e;
}
static esp_err_t touch(const esp_iris_rpc_request_t *q, uint8_t *out, size_t cap, size_t *size, void *ctx)
{
    (void)ctx;
    esp_err_t e = record(q, s_to, 3, TOUCH_MAX, &s_tn, &s_ti);
    return e == ESP_OK ? reply(size, cap, snprintf((char *)out, cap, "%d", s_tn)) : e;
}
bool lebu_rpc_motion(float o[6])
{
    int i = s_mi;
    if (i < 0) return false;
    if (i >= s_mn) { s_mi = -1; return false; }
    for (int k = 0; k < 6; k++) o[k] = s_mo[i][k] * (k < 3 ? .001f : .1f);
    s_mi = i + 1;
    return true;
}

/* ---- recording the hand ---- */
#define HAND_MAX 18000    /* the last three minutes */
static int16_t (*s_hand)[6];
static _Atomic uint32_t s_hands;
static _Atomic bool s_hand_on = true;
void lebu_rpc_hand(const float a[3], const float g[3])
{
    if (!s_hand || !s_hand_on) return;
    const uint32_t n = s_hands;
    for (int k = 0; k < 3; k++) {
        s_hand[n % HAND_MAX][k] = (int16_t)clampf(a[k] * 1000, -32000, 32000);
        s_hand[n % HAND_MAX][k + 3] = (int16_t)clampf(g[k] * 10, -32000, 32000);
    }
    s_hands = n + 1;
}
static esp_err_t hand(const esp_iris_rpc_request_t *q, uint8_t *out, size_t cap, size_t *size, void *ctx)
{
    (void)ctx;
    char text[12] = {0};
    memcpy(text, q->payload, q->payload_size < sizeof text ? q->payload_size : sizeof text - 1);
    if (!s_hand) return ESP_ERR_NO_MEM;
    if (!strcmp(text, "start")) { s_hands = 0; s_hand_on = true; return reply(size, cap, snprintf((char *)out, cap, "ok")); }
    if (!strcmp(text, "stop")) { s_hand_on = false; return reply(size, cap, snprintf((char *)out, cap, "%lu", (unsigned long)s_hands)); }
    if (s_hand_on || !*text) return ESP_ERR_INVALID_STATE;
    const uint32_t end = s_hands, first = end > HAND_MAX ? end - HAND_MAX : 0;
    uint32_t i = first + (uint32_t)strtoul(text, NULL, 10);
    if (cap > 1920) cap = 1920;
    for (*size = 0; i < end && *size + 12 <= cap; i++, *size += 12) memcpy(out + *size, s_hand[i % HAND_MAX], 12);
    return ESP_OK;
}

/* ---- frame times by what she was doing ---- */
enum { PH_PIXEL, PH_SPILL, PH_ASSEMBLE, PH_BLOCKS, PH_REVEAL, PH_REST, PH_TILT, PH_STROKE, PH_PUSH, PH_CLOSE, PH_MOVE,
    PH_NEAR = PH_MOVE + M_COUNT, PH_HANG = PH_NEAR + NEAR_CLIPS, PH_WET = PH_HANG + HANG_CLIPS, PH_MOOD, PHASES };     /* by move_t, near_clip_t, HANG_CLIP_... */
static const char *const PH[] = {"pixel", "spill", "assemble", "blocks", "reveal", "fur", "fur_tilt", "stroke", "push", "to_blocks",
    "", "tilt", "earl", "earr", "sneeze", "treat", "glance", "paw", "spin", "lie", "flop", "rub", "curl", "shake",
    "come", "sniff", "lick", "look", "back", "skid", "peek", "dangle", "climb", "wet", "mood"};
_Static_assert(sizeof PH / sizeof *PH == PHASES, "a name for every move and every phase");
static phase_t s_ph[PHASES];
/* The last few frames over 55 ms, with the parts of this one and the one before it: us is tick, prepare, top, bottom, split. */
typedef struct { uint8_t phase; uint16_t t, hairs; uint32_t gap; uint16_t us[2][5]; } slow_t;
static slow_t s_slow[12];
static uint32_t s_slows;
static void account(const lebu_info_t *i, const lebu_input_t *in)
{
    static uint32_t seen;
    static float still, tilt;
    static int late;
    uint32_t total = raylib_lite_example_async_video_total();
    float moved = fabsf(in->motion.tilt.x - tilt);
    tilt = in->motion.tilt.x;
    still = moved > .004f ? 0 : still + 1;
    int p = i->state == LEBU_PIXEL ? PH_PIXEL : i->state == LEBU_SPILL ? PH_SPILL : i->state == LEBU_BLOCKS ? (i->t < 1.4f ? PH_ASSEMBLE : PH_BLOCKS)
          : i->scene == 1 ? PH_NEAR + i->clip : i->scene == 2 ? PH_HANG + i->clip : i->push > 0 ? PH_PUSH : i->closing ? PH_CLOSE : i->reveal < 1 ? PH_REVEAL : i->move ? PH_MOVE + (int)i->move : i->hair_lines > 200 ? PH_STROKE : i->mood ? PH_MOOD : still < 6 ? PH_TILT : i->wet ? PH_WET : PH_REST;
    phase_t add = {0};
    if (i->missing > late) add.late = (uint32_t)(i->missing - late);
    late = i->missing;
    if (total - seen > 60) seen = total - 60;
    for (; seen != total; seen++) {
        uint32_t g = raylib_lite_example_async_video_gap(seen);
        if (!g) continue;
        add.n++; add.us += g; add.slow += g > 60000;
        if (g > add.worst) add.worst = g;
    }
    add.draw = add.n * ((uint64_t)i->us[1] + (i->us[2] > i->us[3] ? i->us[2] : i->us[3]));
    add.tick = (uint64_t)add.n * i->us[0];
    static uint16_t before[5];
    slow_t slow = {(uint8_t)p, (uint16_t)(i->t * 10), (uint16_t)i->hair_lines, add.worst, {{0}, {0}}};
    for (int k = 0; k < 5; k++) { slow.us[0][k] = before[k]; slow.us[1][k] = before[k] = (uint16_t)(i->us[k] < 65535 ? i->us[k] : 65535); }
    taskENTER_CRITICAL(&s_lock);
    if (add.worst > 55000) s_slow[s_slows++ % 12] = slow;
    phase_add(&s_ph[p], &add);
    taskEXIT_CRITICAL(&s_lock);
}
static esp_err_t phases(const esp_iris_rpc_request_t *q, uint8_t *out, size_t cap, size_t *size, void *ctx)
{
    (void)ctx;
    if (q->payload_size == 1 && q->payload[0] == 'r') {
        taskENTER_CRITICAL(&s_lock);
        memset(s_ph, 0, sizeof s_ph);
        s_slows = 0;
        taskEXIT_CRITICAL(&s_lock);
        return reply(size, cap, snprintf((char *)out, cap, "ok"));
    }
    if (q->payload_size == 1 && q->payload[0] == 's') {
        int n = 0;
        for (uint32_t k = s_slows > 12 ? s_slows - 12 : 0; k < s_slows && n < (int)cap - 110; k++) {
            const slow_t w = s_slow[k % 12];
            n += snprintf((char *)out + n, cap - n, "%s %u %lu %u | %u %u %u %u | %u %u %u %u\n", PH[w.phase], w.t, (unsigned long)w.gap, w.hairs,
                          w.us[0][0], w.us[0][1], w.us[0][2], w.us[0][3], w.us[1][0], w.us[1][1], w.us[1][2], w.us[1][3]);
        }
        return reply(size, cap, n);
    }
    /* The cursor is an index in PH, even when some phases have no frames yet. */
    if (cap > 1024) cap = 1024;
    int first = 0, n = 0;
    for (size_t k = 0; k < q->payload_size; k++) {
        int digit = q->payload[k] - '0';
        if (digit < 0 || digit > 9) return ESP_ERR_INVALID_ARG;
        if (first < PHASES) first = first * 10 + digit;
    }
    for (int p = first; p < PHASES; p++) {
        taskENTER_CRITICAL(&s_lock);
        const phase_t a = s_ph[p];
        taskEXIT_CRITICAL(&s_lock);
        if (!a.n) continue;
        int len = snprintf((char *)out + n, cap - n, "%s %lu %lu %lu %lu %lu %lu %lu\n",
                           PH[p], (unsigned long)a.n, (unsigned long)(a.us / a.n), (unsigned long)a.worst,
                           (unsigned long)a.slow, (unsigned long)(a.draw / a.n), (unsigned long)(a.tick / a.n), (unsigned long)a.late);
        if (len < 0 || (size_t)len >= cap - n) {
            if (!n || len < 0) return ESP_ERR_INVALID_SIZE;
            out[n] = 0;
            break;
        }
        n += len;
    }
    return reply(size, cap, n);
}

static char s_do[24];
static _Atomic bool s_want_do;   /* publishes s_do from the Iris task until the game has finished with it */
static bool s_hold;
static bool s_short, s_long, s_voice, s_near, s_left, s_right, s_dark;
static lebu_info_t s_info;
static int s_hearts;
static esp_err_t do_(const esp_iris_rpc_request_t *q, uint8_t *out, size_t cap, size_t *size, void *ctx)
{
    (void)ctx;
    if (q->payload_size == 7 && !memcmp(q->payload, "reclaim", 7)) {
#if CONFIG_MOSAICO_NAND_STORAGE_ENABLE
        if (!nand_request_reclaim()) return ESP_ERR_INVALID_STATE;
        return reply(size, cap, snprintf((char *)out, cap, "ok"));
#else
        return ESP_ERR_NOT_SUPPORTED;
#endif
    }
    /* Volume is atomic. Apply it before answering, even with a game command pending. */
    if (q->payload_size == 11 && !memcmp(q->payload, "set sound ", 10)) {
        const int on = q->payload[10] - '0';
        if (on != 0 && on != 1) return ESP_ERR_INVALID_ARG;
        sound_volume((float)on);
        return reply(size, cap, snprintf((char *)out, cap, "ok"));
    }
    size_t n = q->payload_size < sizeof s_do - 1 ? q->payload_size : sizeof s_do - 1;
    if (s_want_do) return ESP_ERR_INVALID_STATE;
    memcpy(s_do, q->payload, n); s_do[n] = 0; s_want_do = true;
    return reply(size, cap, snprintf((char *)out, cap, "ok"));
}
static esp_err_t info(const esp_iris_rpc_request_t *q, uint8_t *out, size_t cap, size_t *size, void *ctx)
{
    (void)q; (void)ctx;
    float m[6];
    device_raw_motion(m);
    taskENTER_CRITICAL(&s_lock);
    const lebu_info_t i = s_info;
    const int hearts = s_hearts;
    taskEXIT_CRITICAL(&s_lock);
    return reply(size, cap, snprintf((char *)out, cap,
        "{\"state\":%d,\"t\":%.2f,\"reveal\":%.2f,\"push\":%.2f,\"move\":%d,\"frame\":%d,\"place\":%d,\"demo\":%d,\"hairs\":%d,\"faces\":%d,\"missing\":%d,\"hearts\":%d,\"us\":[%lu,%lu,%lu,%lu,%lu],\"layer\":[%u,%u,%u,%u,%u,%u,%u,%u],"
        "\"accel\":[%.3f,%.3f,%.3f],\"gyro\":[%.1f,%.1f,%.1f],"
        "\"scene\":%d,\"clip\":%d,\"wet\":%d,\"mood\":%d,\"hang_x\":%.1f,\"hang_angle\":%.2f,\"slope\":%.1f}", i.state, i.t, i.reveal, i.push, i.move, i.frame, i.place, i.demo, i.hair_lines, i.faces, i.missing, hearts,
        (unsigned long)i.us[0], (unsigned long)i.us[1], (unsigned long)i.us[2], (unsigned long)i.us[3], (unsigned long)i.us[4],
        i.layer[0], i.layer[1], i.layer[2], i.layer[3], i.layer[4], i.layer[5], i.layer[6], i.layer[7],
        m[0], m[1], m[2], m[3], m[4], m[5], i.scene, i.clip, i.wet, i.mood, i.hang_x, i.hang_angle, i.slope));
}
bool lebu_rpc_held(void) { return s_hold; }

void lebu_rpc_start(void)
{
    s_mo = heap_caps_malloc(MOTION_MAX * sizeof *s_mo, MALLOC_CAP_SPIRAM);
    s_to = heap_caps_malloc(TOUCH_MAX * sizeof *s_to, MALLOC_CAP_SPIRAM);
    s_hand = heap_caps_malloc(HAND_MAX * sizeof *s_hand, MALLOC_CAP_SPIRAM);
    const esp_iris_rpc_handler_t m[] = {stats, bench, result, motion, touch, do_, info, phases, hand};
    for (int i = 0; i < (int)(sizeof m / sizeof *m); i++) {
        esp_err_t e = esp_iris_rpc_register(LEBU_RPC_SERVICE, i + 1, m[i], NULL);
        if (e != ESP_OK) ESP_LOGE(TAG, "method %d: %s", i + 1, esp_err_to_name(e));
    }
}
void lebu_rpc_input(lebu_input_t *in, float dt)
{
    in->ai_short |= s_short; in->ai_long |= s_long; in->voice |= s_voice; in->presence |= s_near; in->pad_left |= s_left; in->pad_right |= s_right;
    if (s_dark) in->dark = 3;
    s_short = s_long = s_voice = s_near = s_left = s_right = false;
    int i = s_ti;
    if (i < 0) return;
    s_tt += dt * 1000;
    while (i + 1 < s_tn && s_to[i + 1][0] <= s_tt) i++;
    in->touch = (touch_t){s_to[i][1] >= 0, s_to[i][1], s_to[i][2]};
    s_ti = i + 1 >= s_tn && s_tt > s_to[s_tn - 1][0] + 30 ? -1 : i;
}
void lebu_rpc_poll(lebu_t *l, const lebu_input_t *in)
{
#if CONFIG_MOSAICO_NAND_STORAGE_ENABLE
    nand_poll(l);
#endif
    if (l) {
        const lebu_info_t current = lebu_info(l);
        const int hearts = lebu_care(l)->hearts;
        taskENTER_CRITICAL(&s_lock);
        s_info = current;
        s_hearts = hearts;
        taskEXIT_CRITICAL(&s_lock);
        if (in) account(&current, in);
    }
    if (s_want_do) {
        const char *c = s_do, *sp = strchr(c, ' ');
        int n = sp ? atoi(sp + 1) : 0;
        if (!strcmp(c, "short")) s_short = true;
        else if (!strcmp(c, "long")) s_long = true;
        else if (!strcmp(c, "voice")) s_voice = true;
        else if (!strcmp(c, "near")) s_near = true;
        else if (!strcmp(c, "left")) s_left = true;
        else if (!strcmp(c, "right")) s_right = true;
        else if (!strcmp(c, "dark")) s_dark = true;
        else if (!strcmp(c, "light")) s_dark = false;
        else if (!strncmp(c, "hold ", 5)) s_hold = n;
        else if (!strncmp(c, "te ", 3)) mosaico_video_te(n);
        else if (l && !strncmp(c, "move ", 5)) lebu_play(l, (move_t)n);
        else if (l && !strncmp(c, "state ", 6) && n >= 0 && n <= LEBU_FREE) lebu_jump(l, (lebu_state_t)n);
        else if (l && !strcmp(c, "visit")) lebu_visit(l);
        else if (l && !strncmp(c, "cache ", 6)) { if (n <= 0 || !lebu_cache(l, (size_t)n << 20)) ESP_LOGW(TAG, "cannot use %d MB for pictures", n); }
        else if (l && !strncmp(c, "hearts ", 7)) lebu_care(l)->hearts = n < 0 ? 0 : n > CARE_HEARTS_MAX ? CARE_HEARTS_MAX : n;
        else ESP_LOGW(TAG, "unknown: %s", c);
        s_want_do = false;
    }
    if (!s_want) return;
    char name[16];
    taskENTER_CRITICAL(&s_lock);
    memcpy(name, s_bench, sizeof name); s_want = false;
    taskEXIT_CRITICAL(&s_lock);
    raylib_lite_example_video_stats_t v;
    raylib_lite_example_async_video_stats(&v, true);
    bench_start(name);
}
