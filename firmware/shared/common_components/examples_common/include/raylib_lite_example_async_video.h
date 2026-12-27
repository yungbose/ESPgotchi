// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <stdbool.h>
#include "raylib_lite_video.h"

#define RAYLIB_LITE_EXAMPLE_VIDEO_FRAMES 3U
#define RAYLIB_LITE_EXAMPLE_STRIP_LINES 34U
#define RAYLIB_LITE_EXAMPLE_TRANSFER_DEPTH 2U
#define RAYLIB_LITE_EXAMPLE_TRANSFER_TIMEOUT_MS 1500U

/* ESPgotchi: the part of the frame that differs from the one before it. x1 and y1 are exclusive. */
typedef struct { int16_t x0, y0, x1, y1; } raylib_lite_example_area_t;

typedef struct raylib_lite_example_async_video raylib_lite_example_async_video_t;
typedef struct {
    uint16_t width, height;
    /* Power of two: only rows y % step == 0 are consumed by submit (0/1 = all). */
    uint16_t sample_row_step;
    void *context;
    /* Must finish consuming pixels before returning, including DMA fencing. */
    raylib_lite_result_t (*submit)(void *context, const uint16_t *pixels, raylib_lite_example_area_t area);
    raylib_lite_result_t (*drain)(void *context, uint32_t timeout_ms);
} raylib_lite_example_async_video_config_t;

/* Three PSRAM frames, opposite-core worker, newest pending frame wins.
 * present submits; flush waits for completion; close remains retryable. */
raylib_lite_result_t raylib_lite_example_async_video_open(
    const raylib_lite_example_async_video_config_t *config,
    raylib_lite_example_async_video_t **out);
raylib_lite_video_backend_t raylib_lite_example_async_video_backend(
    raylib_lite_example_async_video_t *video);
raylib_lite_result_t raylib_lite_example_async_video_close(
    raylib_lite_example_async_video_t *video, uint32_t timeout_ms);

/* ESPgotchi: call before presenting a frame. Areas of frames that were replaced before reaching the panel are merged.
 * Without a call the whole frame is sent. */
void raylib_lite_example_async_video_damage(raylib_lite_example_area_t area);

typedef struct {
    uint32_t frames;          /* frames that finished on the panel since the last reset */
    uint32_t replaced;        /* rendered but never shown */
    float mean_ms, p95_ms, max_ms;   /* time between shown frames */
    float transfer_ms;        /* mean time to send one frame */
} raylib_lite_example_video_stats_t;
void raylib_lite_example_async_video_stats(raylib_lite_example_video_stats_t *out, bool reset);
/* Waits until no finished frame is queued behind the one being sent, so nothing is drawn only to be thrown away. */
bool raylib_lite_example_async_video_wait(uint32_t timeout_ms);
/* Frames that have reached the panel since start-up. */
uint32_t raylib_lite_example_async_video_total(void);
/* Microseconds between shown frame n and the one before; the last 64 are kept. */
uint32_t raylib_lite_example_async_video_gap(uint32_t n);
