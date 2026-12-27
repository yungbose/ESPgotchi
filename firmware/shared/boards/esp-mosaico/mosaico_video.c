// SPDX-License-Identifier: Apache-2.0
#include "mosaico_video.h"
#include "raylib_lite_example_async_video.h"
#include <stdlib.h>
#include <string.h>
#ifdef ESP_PLATFORM
#include "esp_async_color_convert.h"
#include "esp_log.h"
#endif
struct mosaico_video {
    esp_display_presenter_t *presenter;
    raylib_lite_example_async_video_t *queue;
    uint16_t width, height;
#ifdef ESP_PLATFORM
    async_color_convert_handle_t copy_dma;
    bool copy_dma_failed;
    uint32_t dma_copies, cpu_copies;
    uint32_t completed_frames;
#endif
};
static raylib_lite_result_t map_err(esp_err_t err)
{
    switch (err) {
    case ESP_OK: return RAYLIB_LITE_OK;
    case ESP_ERR_INVALID_ARG: return RAYLIB_LITE_INVALID_ARGUMENT;
    case ESP_ERR_INVALID_STATE: return RAYLIB_LITE_INVALID_STATE;
    case ESP_ERR_NO_MEM: return RAYLIB_LITE_NO_MEMORY;
    case ESP_ERR_TIMEOUT: return RAYLIB_LITE_TIMEOUT;
    case ESP_ERR_NOT_SUPPORTED: return RAYLIB_LITE_NOT_SUPPORTED;
    default: return RAYLIB_LITE_PLATFORM_ERROR;
    }
}

#ifdef ESP_PLATFORM
/* ---- ESPgotchi: start each transfer just behind the panel's own refresh, so no frame shows a tear ---- */
#include "driver/gpio.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#define TE_GPIO GPIO_NUM_43
static SemaphoreHandle_t s_te;
static volatile int64_t s_te_us;
static volatile uint32_t s_te_period_us, s_te_count;
static bool s_te_on;
volatile int mosaico_video_stage; /* where the worker is, for lebu.stats */
static void IRAM_ATTR te_isr(void *arg)
{
    (void)arg;
    int64_t now = esp_timer_get_time();
    s_te_period_us = (uint32_t)(now - s_te_us);
    s_te_us = now;
    s_te_count++;
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(s_te, &woken);
    if (woken) portYIELD_FROM_ISR();
}
static void te_start(void)
{
    const gpio_config_t pin = {.pin_bit_mask = BIT64(TE_GPIO), .mode = GPIO_MODE_INPUT, .intr_type = GPIO_INTR_POSEDGE};
    s_te = xSemaphoreCreateBinary();
    if (!s_te || gpio_config(&pin) != ESP_OK) return;
    esp_err_t err = gpio_install_isr_service(0);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return;
    s_te_on = gpio_isr_handler_add(TE_GPIO, te_isr, NULL) == ESP_OK;
}
static void te_wait(void)
{
    if (!s_te_on || !s_te_count) return;
    if (esp_timer_get_time() - s_te_us < 1200) return; /* it has only just passed */
    xSemaphoreTake(s_te, 0);
    (void)xSemaphoreTake(s_te, pdMS_TO_TICKS(25));
}
void mosaico_video_te(int on) { if (on >= 0) s_te_on = on; }
void mosaico_video_te_info(uint32_t *count, uint32_t *period_us) { *count = s_te_count; *period_us = s_te_period_us; }
#endif

static esp_err_t submit_strips(mosaico_video_t *video, const uint16_t *pixels, raylib_lite_example_area_t box)
{
    /* The panel wants even edges. */
    box.x0 &= ~1; box.y0 &= ~1; box.x1 = (box.x1 + 1) & ~1; box.y1 = (box.y1 + 1) & ~1;
    if (box.x1 <= box.x0 || box.y1 <= box.y0) return ESP_OK;
    const uint16_t wide = box.x1 - box.x0;
#ifdef ESP_PLATFORM
    mosaico_video_stage = 1;
    te_wait();
    mosaico_video_stage = 2;
#endif
    size_t area_count = 0;
    bool full_coverage = false;
    esp_err_t err = esp_display_presenter_begin_next_frame(
        video->presenter, NULL, NULL, 0, &area_count, &full_coverage);
    if (err != ESP_OK) {
        return err;
    }

    for (uint16_t y = box.y0; y < box.y1;) {
        esp_display_presenter_buffer_t lease = {0};
        mosaico_video_stage = 1000 + y;
        err = esp_display_presenter_acquire_buffer(video->presenter, &lease);
        if (err != ESP_OK) {
            esp_display_presenter_cancel_frame(video->presenter);
            return err;
        }
        size_t row_bytes = (size_t)wide * sizeof(uint16_t);
        size_t rows = 0;
        size_t remain = (size_t)box.y1 - y;
        if (lease.lease_id == 0 || !lease.surface.pixels ||
                lease.capacity_bytes < row_bytes || !lease.resolve_rows ||
                lease.resolve_rows(lease.resolve_rows_ctx, lease.lease_id,
                                   row_bytes, remain, &rows) != ESP_OK || rows == 0) {
            esp_display_presenter_cancel_frame(video->presenter);
            return ESP_FAIL;
        }
        if (rows > 2) rows &= ~(size_t)1;
        if (rows > remain || rows > lease.capacity_bytes / row_bytes) {
            esp_display_presenter_cancel_frame(video->presenter);
            return ESP_FAIL;
        }
        uint8_t *dst = lease.surface.pixels;
        const uint8_t *src = (const uint8_t *)(pixels + (size_t)y * video->width + box.x0);
        size_t dst_stride = row_bytes;
        bool copied = false;
#ifdef ESP_PLATFORM
        if (video->copy_dma && !video->copy_dma_failed) {
            mosaico_video_stage = 2000 + y;
            const async_color_convert_request_t request = {
                .src_buffer = pixels,
                .src_stride = video->width,
                .src_height = video->height,
                .src_x = box.x0,
                .src_y = y,
                .dst_buffer = dst,
                .dst_stride = wide,
                .dst_height = rows,
                .dst_x = 0,
                .dst_y = 0,
                .copy_width = wide,
                .copy_height = rows,
                .src_color_format = ESP_COLOR_FOURCC_RGB16,
                .dst_color_format = ESP_COLOR_FOURCC_RGB16,
            };
            esp_err_t copy_err = esp_color_convert_blocking(
                video->copy_dma, &request, -1);
            copied = copy_err == ESP_OK;
            if (copied) video->dma_copies++;
            if (!copied) {
                video->copy_dma_failed = true;
                ESP_LOGW("video_present", "DMA2D copy failed (%s); CPU fallback",
                         esp_err_to_name(copy_err));
            }
        }
        if (!copied) video->cpu_copies++;
#endif
        if (!copied) {
            for (size_t row = 0; row < rows; row++)
                memcpy(dst + row * dst_stride, src + row * video->width * sizeof(uint16_t), row_bytes);
        }
        esp_display_present_area_t area = {
            .x1 = box.x0,
            .y1 = y,
            .x2 = (int32_t)box.x1 - 1,
            .y2 = (int32_t)(y + rows) - 1,
        };
        mosaico_video_stage = 3000 + y;
        err = esp_display_presenter_submit_buffer(
            video->presenter, &lease, &area, dst_stride);
        if (err != ESP_OK) {
            esp_display_presenter_cancel_frame(video->presenter);
            return err;
        }
        y = (uint16_t)(y + rows);
    }

    esp_display_presenter_submit_t done = {
        .coverage = ESP_DISPLAY_PRESENT_COVERAGE_FULL,
    };
    mosaico_video_stage = 3;
    err = esp_display_presenter_commit_frame(video->presenter, &done);
    return err;
}


static raylib_lite_result_t submit(void *ctx, const uint16_t *pixels, raylib_lite_example_area_t area)
{
    mosaico_video_t *video = ctx;
    esp_err_t err = submit_strips(video, pixels, area);
#ifdef ESP_PLATFORM
    if (err == ESP_OK && ++video->completed_frames % 300 == 0)
        ESP_LOGI("video_present", "frames=%lu dma_copies=%lu cpu_copies=%lu",
                 (unsigned long)video->completed_frames,
                 (unsigned long)video->dma_copies, (unsigned long)video->cpu_copies);
#endif
    return map_err(err);
}
static raylib_lite_result_t drain(void *ctx, uint32_t timeout_ms)
{
    mosaico_video_t *video = ctx;
    return map_err(esp_display_presenter_quiesce(video->presenter, timeout_ms));
}
raylib_lite_result_t mosaico_video_open(esp_display_presenter_t *presenter,
    uint16_t width, uint16_t height, mosaico_video_t **out)
{
    if (!presenter || !width || !height || !out) return RAYLIB_LITE_INVALID_ARGUMENT;
    *out = NULL;
    mosaico_video_t *video = calloc(1, sizeof(*video));
    if (!video) return RAYLIB_LITE_NO_MEMORY;
    video->presenter = presenter; video->width = width; video->height = height;
#ifdef ESP_PLATFORM
    const async_color_convert_config_t copy_config = {.backlog = 1, .dma_burst_size = 16};
    esp_err_t err = esp_async_color_convert_install_dma2d(&copy_config, &video->copy_dma);
    if (err != ESP_OK) ESP_LOGW("video_present", "DMA2D unavailable (%s); CPU fallback", esp_err_to_name(err));
    else ESP_LOGI("video_present", "DMA2D strip copy enabled");
    te_start();
#endif
    const raylib_lite_example_async_video_config_t config = {
        .width = width, .height = height, .context = video,
        .submit = submit, .drain = drain,
    };
    raylib_lite_result_t result = raylib_lite_example_async_video_open(&config, &video->queue);
    if (result != RAYLIB_LITE_OK) {
#ifdef ESP_PLATFORM
        if (video->copy_dma) esp_async_color_convert_uninstall(video->copy_dma);
#endif
        free(video); return result;
    }
    *out = video; return RAYLIB_LITE_OK;
}
raylib_lite_video_backend_t mosaico_video_backend(mosaico_video_t *video)
{
    return raylib_lite_example_async_video_backend(video ? video->queue : NULL);
}
raylib_lite_result_t mosaico_video_close(mosaico_video_t *video, uint32_t timeout_ms)
{
    if (!video) return RAYLIB_LITE_INVALID_ARGUMENT;
    raylib_lite_result_t result = raylib_lite_example_async_video_close(video->queue, timeout_ms);
    if (result != RAYLIB_LITE_OK) return result;
#ifdef ESP_PLATFORM
    if (video->copy_dma) esp_async_color_convert_uninstall(video->copy_dma);
#endif
    free(video); return RAYLIB_LITE_OK;
}
