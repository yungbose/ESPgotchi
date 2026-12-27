#include "../include/raster.h"
#include <math.h>
#include <string.h>

void ras_quad(const surf_t *s, const vec2 p[4], uint16_t c)
{
    float ymin = p[0].y, ymax = p[0].y;
    for (int i = 1; i < 4; i++) {
        if (p[i].y < ymin) ymin = p[i].y;
        if (p[i].y > ymax) ymax = p[i].y;
    }
    int ya = (int)ceilf(ymin - .5f), yb = (int)ceilf(ymax - .5f); /* rows whose centre is inside */
    if (ya < s->y0) ya = s->y0;
    if (yb > s->y1) yb = s->y1;
    int rows = yb - ya;
    if (rows <= 0 || rows > 512) return;
    int32_t lo[512], hi[512];
    for (int i = 0; i < rows; i++) { lo[i] = INT32_MAX; hi[i] = INT32_MIN; }
    for (int i = 0; i < 4; i++) {
        vec2 a = p[i], b = p[(i + 1) & 3];
        if (a.y > b.y) { vec2 t = a; a = b; b = t; }
        int y = (int)ceilf(a.y - .5f), e = (int)ceilf(b.y - .5f);
        if (y < ya) y = ya;
        if (e > yb) e = yb;
        if (y >= e) continue;
        float k = (b.x - a.x) / (b.y - a.y);
        int32_t x = (int32_t)((a.x + (y + .5f - a.y) * k) * 65536.f), d = (int32_t)(k * 65536.f);
        for (; y < e; y++, x += d) {
            int r = y - ya;
            if (x < lo[r]) lo[r] = x;
            if (x > hi[r]) hi[r] = x;
        }
    }
    uint16_t *row = s->px + ya * s->w;
    for (int i = 0; i < rows; i++, row += s->w) {
        if (lo[i] > hi[i]) continue;
        int x0 = (lo[i] + 32767) >> 16, x1 = (hi[i] + 32767) >> 16;
        if (x0 < 0) x0 = 0;
        if (x1 > s->w) x1 = s->w;
        for (uint16_t *q = row + x0, *e = row + x1; q < e; q++) *q = c;
    }
}

void ras_quad16(const surf_t *s, const int16_t p[8], uint16_t c)
{
    int lo_y = p[1], hi_y = p[1], n = 0;
    for (int i = 3; i < 8; i += 2) { if (p[i] < lo_y) lo_y = p[i]; if (p[i] > hi_y) hi_y = p[i]; }
    /* A row is covered when its centre is: y + 1/2 >= edge, so round up from the half pixel. */
    int ya = (lo_y + 7) >> 4, yb = (hi_y + 7) >> 4;
    if (ya < s->y0) ya = s->y0;
    if (yb > s->y1) yb = s->y1;
    n = yb - ya;
    if (n <= 0 || n > 64) return;    /* cubes only: no face is this tall */
    int32_t lo[64], hi[64];
    for (int i = 0; i < n; i++) { lo[i] = INT32_MAX; hi[i] = INT32_MIN; }
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) & 3, ax = p[i * 2], ay = p[i * 2 + 1], bx = p[j * 2], by = p[j * 2 + 1];
        if (ay > by) { int t = ax; ax = bx; bx = t; t = ay; ay = by; by = t; }
        int y = (ay + 7) >> 4, e = (by + 7) >> 4;
        if (y < ya) y = ya;
        if (e > yb) e = yb;
        if (y >= e) continue;
        int32_t d = (int32_t)(((bx - ax) * 65536) / (by - ay));               /* 16.16 pixels per row */
        int32_t x = ax * 4096 + (int32_t)(((int64_t)d * (y * 16 + 8 - ay)) >> 4);
        for (int r = y - ya; r < e - ya; r++, x += d) {
            if (x < lo[r]) lo[r] = x;
            if (x > hi[r]) hi[r] = x;
        }
    }
    uint16_t *row = s->px + ya * s->w;
    for (int i = 0; i < n; i++, row += s->w) {
        if (lo[i] > hi[i]) continue;
        int x0 = (lo[i] + 32767) >> 16, x1 = (hi[i] + 32767) >> 16;
        if (x0 < 0) x0 = 0;
        if (x1 > s->w) x1 = s->w;
        for (uint16_t *q = row + x0, *e = row + x1; q < e; q++) *q = c;
    }
}

void ras_blend_line(const surf_t *s, vec2 a, vec2 b, float width, uint32_t rgba)
{
    uint16_t c = rgb565(rgba >> 24, rgba >> 16 & 255, rgba >> 8 & 255);
    float op = (rgba & 255) * (32.f / 255.f), dx = b.x - a.x, dy = b.y - a.y, half = width * .5f;
    bool steep = fabsf(dy) > fabsf(dx);
    if (steep ? a.y > b.y : a.x > b.x) { vec2 t = a; a = b; b = t; dx = -dx; dy = -dy; }
    float len = steep ? dy : dx;
    if (len < .001f) return;
    float k = (steep ? dx : dy) / len, r = half * sqrtf(1 + k * k);
    int i0 = (int)floorf((steep ? a.y : a.x) + .5f), i1 = (int)floorf((steep ? b.y : b.x) + .5f);
    int lim0 = steep ? s->y0 : 0, lim1 = steep ? s->y1 : s->w;
    if (i1 <= i0) i1 = i0 + 1;
    if (i0 < lim0) i0 = lim0;
    if (i1 > lim1) i1 = lim1;
    float m = (steep ? a.x : a.y) + (i0 + .5f - (steep ? a.y : a.x)) * k;
    for (int i = i0; i < i1; i++, m += k) {
        float e0 = m - r, e1 = m + r;
        int j0 = (int)floorf(e0), j1 = (int)floorf(e1);
        for (int j = j0; j <= j1; j++) {
            float cov = (e1 < j + 1 ? e1 : j + 1) - (e0 > j ? e0 : j);
            int x = steep ? j : i, y = steep ? i : j;
            if (x < 0 || x >= s->w || y < s->y0 || y >= s->y1) continue;
            uint16_t *q = s->px + y * s->w + x;
            *q = mix565(*q, c, (uint32_t)(op * cov + .5f));
        }
    }
}

void ras_blit_alpha(const surf_t *s, int x, int y, const uint16_t *rgb, const uint8_t *al, int w, int h, int stride, int alpha)
{
    int r0 = y < s->y0 ? s->y0 - y : 0, r1 = y + h > s->y1 ? s->y1 - y : h;
    int c0 = x < 0 ? -x : 0, c1 = x + w > s->w ? s->w - x : w;
    for (int r = r0; r < r1; r++) {
        const uint16_t *c = rgb + r * stride;
        const uint8_t *a = al + r * stride;
        uint16_t *d = s->px + (y + r) * s->w + x;
        for (int i = c0; i < c1; i++) {
            if (!((intptr_t)(a + i) & 3) && i + 4 <= c1) { /* skip clear pixels four at a time */
                uint32_t v;
                memcpy(&v, a + i, 4);
                if (!v) { i += 3; continue; }
            }
            uint32_t k = a[i];
            if (k < 6) continue;
            if (alpha >= 256) {
                if (k > 249) { d[i] = c[i]; continue; }
                k = (k + 4) >> 3;
            } else k = (k * alpha + 1024) >> 11;
            d[i] = mix565(d[i], c[i], k);
        }
    }
}
