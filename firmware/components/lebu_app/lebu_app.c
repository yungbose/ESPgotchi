/* Joins the engine to lebu_core. The same file runs in the simulator, with pictures replaced by stand-ins there. */
#include <stdio.h>
#include <string.h>
#include "include/lebu_app.h"
#include "../lebu_core/include/lebu.h"
#include "raylib_lite_raylib.h"
#include "raylib_lite_raylib_impl.h"
#ifdef ESP_PLATFORM
#include "bench.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "lebu_device.h"
#include "lebu_rpc.h"
#include "lebu_sound.h"
#include "raylib_lite_example_async_video.h"
#include "raylib_lite_example_board.h"
#endif

enum { SIZE = 480, TICK_HZ = 60 };
typedef struct { lebu_t *lebu; lebu_input_t in; touch_t touch; uint32_t tick, frame; int64_t last; } app_t;

#ifdef ESP_PLATFORM
/* Ten milliseconds between motion samples: shakes need it. */
void raylib_lite_example_game_board_config(raylib_lite_example_board_config_t *c)
{
    *c = (raylib_lite_example_board_config_t){.touch_points = 1, .enable_imu = true, .imu_sample_ms = 10, .drawbuf_lines = 34, .drawbuf_count = 2};
}
#endif

static int initialize(void *v, const char *asset_root)
{
    (void)asset_root;
    InitWindow(SIZE, SIZE, "ESPgotchi");
    SetTargetFPS(TICK_HZ);
#ifdef ESP_PLATFORM
    app_t *a = v;
    lebu_rpc_start();
    device_start();
    size_t n = 0;
    const uint8_t *art = device_art(&n);
    const lebu_cfg_t cfg = {.cache_bytes = device_cache_bytes(), .seed = (uint32_t)esp_timer_get_time() | 1, .jpeg = device_jpeg, .alloc = device_alloc,
                            .both = device_both, .now_us = device_now_us, .threaded = true};
    a->lebu = art ? lebu_create(&cfg, art, n) : NULL;
    if (a->lebu) {
        care_t *care = lebu_care(a->lebu);
        store_load(care);
        if (care->hearts == CARE_HEARTS_MAX) care->hearts--;        /* always room for a bone: it can be filmed again after a restart */
        device_loader(a->lebu); sound_start(lebu_pak(a->lebu));
    }
    else ESP_LOGE("lebu", "no usable artwork: the screen stays black, remote commands still work");
#else
    (void)v;
#endif
    return 0;
}
static void shutdown(void *v) { (void)v; }
static void input(void *v, const raylib_lite_game_input_v1_t *e)
{
    app_t *a = v;
    if (e && e->type == RAYLIB_LITE_GAME_INPUT_POINTER) a->touch = (touch_t){e->pressed, (float)e->x, (float)e->y};
}
static void update(void *v) { ((app_t *)v)->tick++; }

static int render(void *v)
{
    app_t *a = v;
#ifdef ESP_PLATFORM
    lebu_rpc_poll(a->lebu, &a->in);
    if (!raylib_lite_example_async_video_wait(40)) return 0;
    int64_t now = esp_timer_get_time();
    float dt = a->last ? (now - a->last) * 1e-6f : 1.f / 60;
    a->last = now;
    device_usb(dt);
    /* Her time follows the real clock, one step per drawn frame, so movement stays even whatever the frame rate. */
    dt = dt > .05f ? .05f : dt;
    bool bench = bench_active();
    if (a->lebu && !bench && !lebu_rpc_held()) {
        lebu_input_t in = {.touch = a->touch};
        device_input(&in, dt);
        a->in = in;
        for (float left = dt; left > .0005f;) { float d = left > .036f ? left / 2 : left; lebu_tick(a->lebu, &in, d); left -= d; in.ai_short = in.ai_long = in.voice = in.presence = in.pad_left = in.pad_right = false; in.motion.shake = 0; in.motion.swing = (vec3){0, 0, 0}; device_events(a->lebu); }
        device_save(a->lebu, dt);
    }
#endif
    int w, h;
    size_t stride;
    BeginDrawing();
    uint16_t *px = raylib_lite_raylib_get_framebuffer(&w, &h, &stride);
    if (!px) { EndDrawing(); return 0; }
#ifdef ESP_PLATFORM
    if (bench) { surf_t s = {px, SIZE, SIZE, 0, SIZE}; bench_draw(&s, a->frame); }
    else if (a->lebu) {
        box_t b = lebu_draw(a->lebu, px);
        raylib_lite_example_async_video_damage((raylib_lite_example_area_t){b.x0, b.y0, b.x1, b.y1});
    } else
#endif
        memset(px, 0, SIZE * SIZE * 2);
    EndDrawing();
#ifdef ESP_PLATFORM
    if (bench) bench_presented(esp_timer_get_time());
#endif
    a->frame++;
    return 0;
}

static uint32_t state_hash(const void *v) { return ((const app_t *)v)->tick; }
static int state_json(const void *v, char *out, size_t n)
{
    int k = snprintf(out, n, "{\"tick\":%lu}", (unsigned long)((const app_t *)v)->tick);
    return k < 0 || (size_t)k >= n ? -1 : k;
}

static const raylib_lite_game_module_v1_t s_module = {
    .descriptor = {RAYLIB_LITE_GAME_MODULE_ABI_V1, "espgotchi", "ESPgotchi", SIZE, SIZE, TICK_HZ, 1},
    .state_size = sizeof(app_t),
    .initialize = initialize, .shutdown = shutdown, .input = input, .update = update, .render = render,
    .state_hash = state_hash, .state_json = state_json,
};
const raylib_lite_game_module_v1_t *lebu_app_module(void) { return &s_module; }
