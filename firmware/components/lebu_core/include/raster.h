/* Software drawing into an RGB565 buffer. Plain C: no ESP, engine or OS headers. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct { float x, y; } vec2;
typedef struct { float x, y, z; } vec3;

/* y0..y1 (exclusive) is the band this surface may write, so two cores can draw the same list into one buffer. */
typedef struct { uint16_t *px; int w, h; int y0, y1; } surf_t;

static inline uint16_t rgb565(int r, int g, int b)
{
    r = r < 0 ? 0 : r > 255 ? 255 : r;
    g = g < 0 ? 0 : g > 255 ? 255 : g;
    b = b < 0 ? 0 : b > 255 ? 255 : b;
    return (uint16_t)((r & 0xF8) << 8 | (g & 0xFC) << 3 | b >> 3);
}

/* a: 0..32. Mixes c over d, all three channels at once. Rounds to nearest: always rounding down turns layers of soft
 * strokes dark and green. */
static inline uint16_t mix565(uint16_t d, uint16_t c, uint32_t a)
{
    uint32_t D = (d | (uint32_t)d << 16) & 0x07E0F81F, C = (c | (uint32_t)c << 16) & 0x07E0F81F;
    D = (((D << 5) + (C - D) * a + 0x02008010) >> 5) & 0x07E0F81F;
    return (uint16_t)(D | D >> 16);
}

/* Convex four-sided shape, corners in order, either winding. */
void ras_quad(const surf_t *s, const vec2 p[4], uint16_t c);
/* The same with corners as x0,y0,x1,y1,... in sixteenths of a pixel. */
void ras_quad16(const surf_t *s, const int16_t p[8], uint16_t c);
/* Soft-edged line. rgba is 0xRRGGBBAA. */
void ras_blend_line(const surf_t *s, vec2 a, vec2 b, float width, uint32_t rgba);
/* Picture with separate 8-bit transparency; alpha 0..256 scales the whole picture. */
void ras_blit_alpha(const surf_t *s, int x, int y, const uint16_t *rgb, const uint8_t *a, int w, int h, int stride, int alpha);
