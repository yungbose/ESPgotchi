/* The artwork pack: mapped from flash or read on demand from NAND. Format: docs/contracts.md. */
#pragma once
#include <stddef.h>
#include "raster.h"
enum { PAK_LIVE_TAIL = 1,  /* the tail layer is drawn live behind this picture */
       PAK_HEAD_ONLY = 2,  /* covers only her head: draw over body/0/0 */
       PAK_RAW = 4 };      /* not a picture: rgb points at plain bytes */
typedef struct {
    int16_t x, y, w, h;              /* where the picture goes on screen; w and h are multiples of 16 */
    const uint8_t *rgb, *alpha;      /* JPEG, 4:2:0 colour and greyscale transparency */
    uint32_t rgb_n, alpha_n;
    uint32_t rgb_off, alpha_off;   /* file pictures have offsets and NULL pointers */
    const int16_t *joints;           /* POSE_INTS values, or NULL */
    uint8_t flags;
} pak_item_t;
typedef bool (*pak_read_fn)(void *ctx, uint32_t off, void *dst, uint32_t n);
typedef struct pak {
    const uint8_t *base;            /* header and directory, followed by data only when mapped */
    size_t size;
    uint32_t count, scratch_bytes, picture_bytes;
    pak_read_fn read;
    void *ctx;
    const struct pak *core;         /* mapped raw items when using a file */
} pak_t;

bool pak_open(pak_t *p, const uint8_t *base, size_t size);
/* Includes the header. Keep dir_mem (aligned for joints) and ctx alive while the pack is in use. */
size_t pak_dir_bytes(const uint8_t header[32]);
bool pak_open_file(pak_t *p, pak_read_fn read, void *ctx, uint32_t file_size, void *dir_mem, size_t dir_bytes);
/* core is an open mapped pack. file may be NULL or a failed pak_open_file result. */
void pak_open_best(pak_t *p, const pak_t *core, const pak_t *file);
bool pak_find(const pak_t *p, const char *name, pak_item_t *out);
bool pak_load(const pak_t *p, const pak_item_t *it, bool alpha, uint8_t *dst);

/* Where in the file every picture whose name starts with prefix lies, from the first byte to one past the last. */
bool pak_span(const pak_t *p, const char *prefix, uint32_t *from, uint32_t *to);

/* Groups: body, hold and tail (degrees), lean and watch (counts), clip/, near/ and hang/<name> (frames and fps). */
typedef struct { int yaw_step, pitch_step, sides, heights, frames, fps; } pak_grid_t;
bool pak_grid(const pak_t *p, const char *group, pak_grid_t *out);
