#include "lebu_nand.h"
#include "sdkconfig.h"
#if CONFIG_MOSAICO_NAND_STORAGE_ENABLE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_iris.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "keep.h"
#include "shelf_ranks.h"
#include "mosaico_nand_storage.h"

static const char *TAG = "lebu_nand";
static _Atomic esp_err_t s_status = ESP_ERR_INVALID_STATE;
static esp_err_t s_registration;
enum { NAND_NORMAL, NAND_REQUESTED, NAND_RECLAIMING };
static atomic_int s_maintenance;

bool nand_request_reclaim(void)
{
    /* Close the upload gate before replying. A retry cannot queue a second sweep. */
    int expected = NAND_NORMAL;
    return s_status == ESP_OK && atomic_compare_exchange_strong(&s_maintenance, &expected, NAND_REQUESTED);
}

bool nand_reclaiming(void) { return s_maintenance != NAND_NORMAL; }

static esp_err_t volume_status(void *ctx)
{
    (void)ctx;
    return nand_reclaiming() ? ESP_ERR_INVALID_STATE : s_status;
}

/* Iris starts in the engine before the game gets control. Only advertise here:
 * mounting needs the scheduler and board, and must never format the volume. */
__attribute__((constructor)) static void register_volume(void)
{
    const esp_iris_file_volume_config_t volume = {
        .id = "nand", .base_path = "/nand",
        .capabilities = ESP_IRIS_FILE_VOLUME_WRITE | ESP_IRIS_FILE_VOLUME_ATOMIC_REPLACE | ESP_IRIS_FILE_VOLUME_HASH |
                        ESP_IRIS_FILE_VOLUME_LIST | ESP_IRIS_FILE_VOLUME_DELETE
    };
    s_registration = esp_iris_file_volume_register_deferred(&volume, volume_status, NULL);
}

typedef struct {
    int fd;
    off_t pos;
    SemaphoreHandle_t lock;
    atomic_bool waiting;    /* the one picture loader has asked for the lock */
    _Alignas(64) uint8_t header[32];
} reader_t;
static reader_t s_reader;
/* s_books guards the interchangeable moves. It is a second lock because
 * the reader's is held while the chip is read. */
static shelf_t s_shelf;
static SemaphoreHandle_t s_books;
/* The stats RPC can run before start-up finishes. Publish the books and their lock together
 * by setting the page count only once the task has started. */
static _Atomic uint32_t s_pages;
enum { KEEP_FREE = 1024 * 1024, CHUNK = 8192, IDLE_US = 400000 };

/* Both users share the file position. Most shelf reads can carry straight on. */
static bool read_chip(reader_t *r, uint32_t off, void *dst, uint32_t n)
{
    const bool ok = (r->pos == (off_t)off || lseek(r->fd, off, SEEK_SET) == (off_t)off) && read(r->fd, dst, n) == (ssize_t)n;
    r->pos = ok ? (off_t)(off + n) : -1;
    return ok;
}

static bool read_at(void *ctx, uint32_t off, void *dst, uint32_t n)
{
    reader_t *r = ctx;
    if (!off && n == sizeof r->header) {
        memcpy(dst, r->header, n);
        return true;
    }
    if (s_shelf.moves && shelf_read(&s_shelf, off, dst, n)) return true;
    atomic_store(&r->waiting, true);
    xSemaphoreTake(r->lock, portMAX_DELAY);
    atomic_store(&r->waiting, false);
    const bool ok = read_chip(r, off, dst, n);
    xSemaphoreGive(r->lock);
    if (!ok && off > sizeof r->header) ESP_LOGW(TAG, "picture read failed at %lu, reverting to flash", (unsigned long)off);
    return ok;
}

/* Below the loader, so whatever she needs now still comes first. */
static void shelf_task(void *arg)
{
    (void)arg;
    const int64_t from = esp_timer_get_time();
    int64_t idle_at = from + IDLE_US;
    uint32_t done = 0;
    bool told = false;
    while (!nand_reclaiming()) {
        uint32_t off, n;
        uint8_t *to;
        xSemaphoreTake(s_books, portMAX_DELAY);
        const bool more = shelf_next(&s_shelf, &off, &n, &to);
        xSemaphoreGive(s_books);
        if (!more) {
            if (!told) ESP_LOGI(TAG, "%lu kB in memory after %lu ms", (unsigned long)done / 1000, (unsigned long)((esp_timer_get_time() - from) / 1000));
            told = true;
            vTaskDelay(pdMS_TO_TICKS(50));
            idle_at = esp_timer_get_time() + IDLE_US;
            continue;
        }
        bool ok = true;
        for (uint32_t at = 0; ok && at < n; at += CHUNK) {
            const uint32_t part = n - at < CHUNK ? n - at : CHUNK;
            /* 8 KiB takes about 5.2 ms, leaving room for seeks and pre-emption within 12 ms.
             * Don't retake the mutex ahead of a woken loader on the other core. */
            for (;;) {
                xSemaphoreTake(s_reader.lock, portMAX_DELAY);
                if (!atomic_load(&s_reader.waiting)) break;
                xSemaphoreGive(s_reader.lock);
                vTaskDelay(1);
            }
            ok = !nand_reclaiming() && read_chip(&s_reader, off + at, to + at, part);
            xSemaphoreGive(s_reader.lock);
            if (esp_timer_get_time() >= idle_at) {
                vTaskDelay(2);   /* at least one whole tick for idle, even just before a tick */
                idle_at = esp_timer_get_time() + IDLE_US;
            }
        }
        if (ok) done += n;
        else if (!nand_reclaiming()) ESP_LOGW(TAG, "page at %lu not read, left to be read as needed", (unsigned long)off);
        xSemaphoreTake(s_books, portMAX_DELAY);
        shelf_put(&s_shelf, ok);
        xSemaphoreGive(s_books);
    }
    vTaskDelete(NULL);
}

/* One pool, allocated once. Without it every picture is read as it is needed. */
static void start_keeping(lebu_t *l, const pak_t *file)
{
    uint32_t pages = (file->size + KEEP_PAGE - 1) / KEEP_PAGE;      /* more could never be used */
    void *books = heap_caps_aligned_alloc(64, keep_size(file->size, pages), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    s_books = xSemaphoreCreateMutex();
    uint8_t *pool = NULL;
    if (books && s_books) {
        const size_t free_now = heap_caps_get_free_size(MALLOC_CAP_SPIRAM), block = heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM);
        size_t room = free_now > KEEP_FREE ? free_now - KEEP_FREE : 0;
        if (room > block) room = block;
        if (pages > room / KEEP_PAGE) pages = room / KEEP_PAGE;
        /* The largest block has the heap's own bytes to pay for too. */
        while (pages && !(pool = heap_caps_aligned_alloc(64, pages * KEEP_PAGE, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT))) pages--;
    }
    if (pool) {
        shelf_init(&s_shelf, l, file, books, pool, (int)pages);
        pages += s_shelf.extra_bytes / KEEP_PAGE;
        if (xTaskCreatePinnedToCore(shelf_task, "lebu_shelf", 4096, NULL, 1, NULL, 0) == pdPASS) {
            atomic_store_explicit(&s_pages, pages, memory_order_release);
            ESP_LOGI(TAG, "%lu pages of %u kB for pictures, the file has %lu", (unsigned long)pages, KEEP_PAGE / 1024,
                     (unsigned long)((file->size + KEEP_PAGE - 1) / KEEP_PAGE));
            return;
        }
        s_shelf.moves = NULL;
        heap_caps_free(pool);
    }
    ESP_LOGW(TAG, "cannot start picture cache, reading on demand");
    heap_caps_free(books);
    if (s_books) vSemaphoreDelete(s_books);
}

void nand_rank(const char *group, int rank)
{
    if (!nand_pages()) return;
    xSemaphoreTake(s_books, portMAX_DELAY);
    keep_rank(s_shelf.moves, group, rank);
    xSemaphoreGive(s_books);
}

bool nand_ready(const char *group)
{
    if (!nand_pages()) return false;
    xSemaphoreTake(s_books, portMAX_DELAY);
    const bool ready = shelf_ready(&s_shelf, group);
    xSemaphoreGive(s_books);
    return ready;
}

uint32_t nand_pages(void) { return atomic_load_explicit(&s_pages, memory_order_acquire); }

static void shelf_rank(void *ctx, const char *group, int rank) { (void)ctx; nand_rank(group, rank); }
static bool group_ready(void *ctx, const char *group) { (void)ctx; return nand_ready(group); }

/* A restart can leave Iris uploads behind. Close the directory before changing it. */
static void tidy_uploads(void)
{
    enum { BATCH = 16 };
    struct { char *path; unsigned long size; } pending[BATCH];
    size_t kept = 0;
    for (;;) {
        DIR *dir = opendir("/nand");
        if (!dir) {
            ESP_LOGW(TAG, "cannot list /nand");
            return;
        }
        /* LittleFS lists in name order and Iris is still blocked. On another
         * pass skip the entries we kept, including any failed removals. */
        size_t skip = kept;
        int count = 0;
        while (count < BATCH) {
            errno = 0;
            const struct dirent *entry = readdir(dir);
            if (!entry) {
                if (errno) ESP_LOGW(TAG, "cannot finish listing /nand");
                break;
            }
            if (skip) {
                skip--;
                continue;
            }
            kept++;
            const char *name = entry->d_name;
            if (!strcmp(name, ".") || !strcmp(name, "..")) continue;
            char path[sizeof "/nand/" - 1 + sizeof entry->d_name];
            snprintf(path, sizeof path, "/nand/%s", name);
            struct stat st;
            if (stat(path, &st) != 0) {
                ESP_LOGW(TAG, "kept %s, size unknown", path);
                continue;
            }
            if (!S_ISREG(st.st_mode)) continue;
            const size_t len = strlen(name);
            if (len < 10 || strncmp(name, ".iris-", 6) || strcmp(name + len - 4, ".tmp")) {
                ESP_LOGI(TAG, "kept %s (%lu bytes)", path, (unsigned long)st.st_size);
                continue;
            }
            pending[count].path = strdup(path);
            if (!pending[count].path) {
                ESP_LOGW(TAG, "no memory, kept %s (%lu bytes)", path, (unsigned long)st.st_size);
                continue;
            }
            pending[count].size = (unsigned long)st.st_size;
            count++;
        }
        const bool closed = closedir(dir) == 0;
        for (int i = 0; i < count; i++) {
            if (closed && unlink(pending[i].path) == 0) {
                ESP_LOGI(TAG, "removed %s", pending[i].path);
                kept--;
            } else ESP_LOGW(TAG, "cannot remove %s (%lu bytes)", pending[i].path, pending[i].size);
            free(pending[i].path);
        }
        if (!closed || count < BATCH) return;
    }
}

typedef enum { PACK_OK, PACK_MISSING, PACK_BAD, PACK_LATER } pack_state_t;     /* LATER: not the file's fault */
static uint8_t *s_dir;

static void close_pack(void)
{
    reader_t *r = &s_reader;
    if (r->fd >= 0) close(r->fd);
    r->fd = -1;
    if (r->lock) vSemaphoreDelete(r->lock);
    r->lock = NULL;
    heap_caps_free(s_dir);
    s_dir = NULL;
}

/* Everything the game asks of a file: its length, its directory's checksum, and every picture the flash pack has. */
static pack_state_t open_pack(lebu_t *l, const char *path, pak_t *file)
{
    reader_t *r = &s_reader;
    pack_state_t state = PACK_BAD;
    r->fd = open(path, O_RDONLY);
    if (r->fd < 0) return errno == ENOENT ? PACK_MISSING : PACK_LATER;
    const off_t size = lseek(r->fd, 0, SEEK_END);
    if (size < 0 || lseek(r->fd, 0, SEEK_SET) != 0) { state = PACK_LATER; goto fail; }
    if (size < 32 || size > (40 << 20)) goto fail;
    if (read(r->fd, r->header, 32) != 32) { state = PACK_LATER; goto fail; }
    r->pos = sizeof r->header;
    const size_t bytes = pak_dir_bytes(r->header);
    if (!bytes || bytes > (size_t)size) goto fail;
    /* Offset the cached header so that the directory read starts on a cache line. */
    s_dir = heap_caps_aligned_alloc(64, bytes + 32, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    r->lock = xSemaphoreCreateMutex();
    if (!s_dir || !r->lock) { state = PACK_LATER; goto fail; }
    if (pak_open_file(file, read_at, r, size, s_dir + 32, bytes) && lebu_use_file(l, file)) return PACK_OK;
fail:
    close_pack();
    return state;
}

void lebu_nand_start(lebu_t *l)
{
    s_reader.fd = -1;
    if (s_registration != ESP_OK) {
        ESP_LOGW(TAG, "Iris volume: %s, using flash", esp_err_to_name(s_registration));
        return;
    }
    const esp_err_t err = mosaico_nand_storage_mount(NULL);
    if (err != ESP_OK) {
        s_status = ESP_FAIL;
        ESP_LOGW(TAG, "mount: %s, using flash", esp_err_to_name(err));
        return;
    }
    tidy_uploads();
    /* Do not ask how full the chip is here: that walks every page of every file, and the watchdog restarts us. */
    /* Finish the swap before Iris accepts uploads. New artwork has to open before it replaces what works. */
    static pak_t file;      /* keep.h goes on looking at it */
    const char *next = "/nand/next.pak", *live = "/nand/lebu.pak";
    switch (open_pack(l, next, &file)) {
    case PACK_OK:
        lebu_use_file(l, NULL);
        close_pack();
        if (rename(next, live) == 0) ESP_LOGI(TAG, "renamed next.pak to lebu.pak");
        else ESP_LOGW(TAG, "cannot rename next.pak, left for next start");
        break;
    case PACK_BAD:
        if (unlink(next) == 0) ESP_LOGW(TAG, "removed invalid next.pak");
        else ESP_LOGW(TAG, "cannot remove invalid next.pak");
        break;
    case PACK_LATER: ESP_LOGW(TAG, "cannot read next.pak, left for next start"); break;
    case PACK_MISSING: break;
    }
    s_status = ESP_OK;
    const pack_state_t state = open_pack(l, live, &file);
    if (state != PACK_OK) {
        ESP_LOGW(TAG, "lebu.pak %s, using flash", state == PACK_MISSING ? "is not there" : state == PACK_BAD ? "is damaged or incomplete" : "cannot be read");
        return;
    }
    start_keeping(l, &file);
    if (s_shelf.moves) lebu_shelf(l, &(lebu_shelf_t){.rank = shelf_rank, .ready = group_ready});     /* without it pictures are read as needed: always ready */
    ESP_LOGI(TAG, "using /nand/lebu.pak (%lu bytes)", (unsigned long)file.size);
}

static void reclaim_task(void *arg)
{
    (void)arg;
    const int64_t from = esp_timer_get_time();
    const esp_err_t err = mosaico_nand_storage_reclaim();
    const unsigned long seconds = (unsigned long)((esp_timer_get_time() - from) / 1000000);
    ESP_LOGI(TAG, "reclaim %s after %lu s, restarting", esp_err_to_name(err), seconds);
    esp_restart();
}

void nand_poll(lebu_t *l)
{
    if (s_maintenance != NAND_REQUESTED) return;
    s_maintenance = NAND_RECLAIMING;
    reader_t *r = &s_reader;
    if (r->fd >= 0) {
        device_use_flash(l);
        s_pages = 0;
        /* Drain the last shelf chunk. Even a shelf task already waiting for
         * this lock checks the maintenance flag inside it before reading. */
        xSemaphoreTake(r->lock, portMAX_DELAY);
        if (close(r->fd) != 0) ESP_LOGW(TAG, "cannot close lebu.pak");
        r->fd = -1;
        xSemaphoreGive(r->lock);
    }
    if (xTaskCreatePinnedToCore(reclaim_task, "lebu_reclaim", 8192, NULL, tskIDLE_PRIORITY, NULL, tskNO_AFFINITY) != pdPASS) {
        ESP_LOGE(TAG, "cannot start reclaim task, restarting");
        esp_restart();
    }
}
#endif
