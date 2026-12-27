/* Stand-in for the chip's JPEG decoder: whatever the picture, a solid ellipse of its own size. Enough for behaviour tests. */
#pragma once
#include "sprites.h"
static inline bool fake_jpeg(void *ctx, const pak_item_t *it, uint16_t *rgb, uint8_t *a)
{
    if (ctx) ++*(int *)ctx;
    for (int y = 0; y < it->h; y++) for (int x = 0; x < it->w; x++) {
        float u = (x + .5f) / it->w * 2 - 1, v = (y + .5f) / it->h * 2 - 1;
        rgb[y * it->w + x] = 0x8410; a[y * it->w + x] = u * u + v * v < 1 ? 255 : 0;
    }
    return true;
}
