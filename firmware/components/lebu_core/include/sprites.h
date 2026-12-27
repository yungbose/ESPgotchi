/* Rendered pictures: a cache that decodes in the background, and drawing with a small live transform. */
#pragma once
#include "pack.h"
#include "swing.h"

/* Decodes one picture. rgb and alpha are w*h, tightly packed. Host: libjpeg stand-in; device: the JPEG hardware. */
typedef bool (*jpeg_fn)(void *ctx, const pak_item_t *it, uint16_t *rgb, uint8_t *alpha);

typedef struct sprites sprites_t;
size_t sprites_size(size_t cache_bytes);
/* memory must be 64-byte aligned: the decoder writes straight into it. */
sprites_t *sprites_init(void *memory, size_t cache_bytes, const pak_t *pak, jpeg_fn fn, void *ctx);
/* Switch before starting the loader, or once a failed file read has stopped it. */
bool sprites_failed(const sprites_t *c);
bool sprites_set_pack(sprites_t *c, size_t cache_bytes, const pak_t *pak);
struct lebu;
bool lebu_use_file(struct lebu *l, const pak_t *file);

/* Ask for a picture. Returns it if it is ready, otherwise queues it and returns NULL. Pictures asked for since the last
 * sprites_begin() are never thrown out. Call from the tick only. */
/* solid: for each row, the longest run [from, to) of fully solid pixels. What lies behind it need not be drawn. */
typedef struct { pak_item_t it; const uint16_t *rgb; const uint8_t *alpha; const int16_t (*solid)[2]; } picture_t;
void sprites_begin(sprites_t *c);
const picture_t *sprites_get(sprites_t *c, const char *name);
/* A timed clip: replace name with the latest ready frame from first through name, or return NULL.
 * step is 1, 2 (even pictures only) or -1. Never queue a picture that is already late. */
const picture_t *sprites_frame(sprites_t *c, char name[24], int first, int step);
/* Ask nearest first. Unstarted requests expire at sprites_begin unless asked for again. */
void sprites_want(sprites_t *c, const char *name);
/* Decode one queued picture; false if there is nothing to do. Runs on a second task on the device. */
bool sprites_work(sprites_t *c);

/* Screen transform: a point (x, y) of the 480x480 picture goes to
 * (ox + (x-ox)*sx - shear*(y-oy) + dx, oy + (y-oy)*sy + dy). */
/* ears: swing the ears as well, or NULL. */
typedef struct { float ox, oy, sx, sy, shear, dx, dy; const swing_t *ears; } xform_t;
#define XFORM_NONE (xform_t){240, 446, 1, 1, 0, 0, 0, NULL}
/* alpha 0..1. skip: leave out this box of the picture (x0,y0,x1,y1 in screen pixels), or NULL. */
/* hide: per screen row, a run [from, to) that something solid will cover later, or NULL. */
void sprite_draw(const surf_t *s, const picture_t *p, const xform_t *t, float alpha, const int16_t skip[4], const int16_t (*hide)[2]);
/* Fills hide (480 rows) with where the picture will be solid on screen. */
void sprite_solid(const picture_t *p, const xform_t *t, int16_t (*hide)[2]);
