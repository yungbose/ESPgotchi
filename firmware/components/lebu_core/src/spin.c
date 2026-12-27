/* Turned pictures. Each screen pixel is looked up in the picture in 16.16 fixed point, in tiles, so that the cache keeps
 * what it reads even when a screen row runs down a picture column. Everything is worked out from the pixel's own
 * position, so bands join exactly. */
#include "spin.h"
#include <string.h>

/* Start and step across one screen row in picture coordinates. */
typedef struct { int32_t u, v, du, dv; } walk_t;

static walk_t walk(const picture_t *p, const spin_t *t, spin_axes_t a)
{
    const float dx = .5f - t->x, dy = .5f - t->y;
    return (walk_t){(int32_t)lrintf((t->px - p->it.x + dx * a.vy - dy * a.vx) * 65536),
                    (int32_t)lrintf((t->py - p->it.y + dx * a.s + dy * a.c) * 65536),
                    (int32_t)lrintf(a.vy * 65536), (int32_t)lrintf(a.s * 65536)};
}

bool spin_bounds(const picture_t *p, const spin_t *t, int box[4])
{
    const spin_axes_t a = spin_axes(t);
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (int k = 0; k < 4; k++) {
        const float du = p->it.x + (k & 1 ? p->it.w : 0) - t->px, dv = p->it.y + (k & 2 ? p->it.h : 0) - t->py;
        const float x = t->x + du * a.c + dv * a.vx, y = t->y + dv * a.vy - du * a.s;
        x0 = x < x0 ? x : x0; x1 = x > x1 ? x : x1;
        y0 = y < y0 ? y : y0; y1 = y > y1 ? y : y1;
    }
    box[0] = (int)clampf(floorf(x0 - .25f), 0, 480); box[1] = (int)clampf(floorf(y0 - .25f), 0, 480);
    box[2] = (int)clampf(ceilf(x1 + .25f), 0, 480); box[3] = (int)clampf(ceilf(y1 + .25f), 0, 480);
    return box[0] < box[2] && box[1] < box[3];
}

/* Keeps the x in [*a, *b) for which 0 <= at + x * step < limit. */
static void clip(int32_t at, int32_t step, int32_t limit, int *a, int *b)
{
    if (!step) {
        if (at < 0 || at >= limit) *b = *a;
        return;
    }
    if (step < 0) { at = limit - 1 - at; step = -step; }
    if (at + *a * step < 0) *a = (step - 1 - at) / step;
    if (at + (*b - 1) * step >= limit) *b = (limit - at + step - 1) / step;
}

/* As in sprites.c. */
static inline void put(uint16_t *d, const uint16_t *c, uint32_t a, int alpha)
{
    if (a < 6) return;
    if (alpha >= 256) { if (a > 249) { *d = *c; return; } a = (a + 4) >> 3; }
    else a = (a * (uint32_t)alpha + 1024) >> 11;
    *d = mix565(*d, *c, a);
}

/* As in mix565, the green channel sits above the other two, leaving five
 * bits between channels for the weights. */
static inline uint32_t packed(uint32_t c) { return (c | (c << 16)) & 0x07e0f81f; }

/* Include both sides of a hair, even when the nearest sample is clear or solid.
 * Weight the colours by coverage so that clear neighbours cannot dim the hair. */
static void fringe(uint16_t *d, const picture_t *p, walk_t k, int n, int al)
{
    const int w = p->it.w, h = p->it.h;
    const uint8_t *a = p->alpha;
    const uint16_t *c = p->rgb;
    for (; n > 0; n--, d++, k.u += k.du, k.v += k.dv) {
        const int u = k.u - 32768, v = k.v - 32768;
        const int x = u >> 16, y = v >> 16;
        const int l = x < 0 ? 0 : x, r = x + 1 < w ? x + 1 : w - 1;
        const int t = (y < 0 ? 0 : y) * w, b = (y + 1 < h ? y + 1 : h - 1) * w;
        const int tl = a[t + l], tr = a[t + r], bl = a[b + l], br = a[b + r];
        if (!(tl | tr | bl | br)) continue;
        const int fx = (u >> 10) & 63, fy = (v >> 10) & 63;
        const int aa = tl * (64 - fx) * (64 - fy), ab = tr * fx * (64 - fy);
        const int ac = bl * (64 - fx) * fy, ad = br * fx * fy;
        const int sum = aa + ab + ac + ad;
        if (sum < 6 * 4096) continue;
        if (sum > 249 * 4096 && al == 256) {
            *d = c[(k.v >> 16) * w + (k.u >> 16)];
            continue;
        }
        /* Round cumulative weights to 32nds so a four-way join has the
         * same total coverage as a single sample. */
        const uint32_t w0 = (aa * al + (1 << 22)) >> 23;
        const uint32_t w1 = ((aa + ab) * al + (1 << 22)) >> 23;
        const uint32_t w2 = ((aa + ab + ac) * al + (1 << 22)) >> 23;
        const uint32_t w3 = (sum * al + (1 << 22)) >> 23;
        const uint32_t colour = packed(c[t + l]) * w0 + packed(c[t + r]) * (w1 - w0)
                              + packed(c[b + l]) * (w2 - w1) + packed(c[b + r]) * (w3 - w2)
                              + packed(*d) * (32 - w3);
        const uint32_t result = ((colour + 0x02008010) >> 5) & 0x07e0f81f;
        *d = (uint16_t)(result | result >> 16);
    }
}

/* With pixel centres aligned, even the outline needs only a single sample. */
static void straight(uint16_t *d, const picture_t *p, walk_t k, int n, int al)
{
    const int j = k.v >> 16, i = k.u >> 16, step = k.du < 0 ? -1 : 1;
    const uint16_t *c = p->rgb + j * p->it.w + i;
    const uint8_t *a = p->alpha + j * p->it.w + i;
    int x = 0;
    if (p->solid && al == 256) {
        const int lo = step > 0 ? p->solid[j][0] - i : i + 1 - p->solid[j][1];
        const int hi = step > 0 ? p->solid[j][1] - i : i + 1 - p->solid[j][0];
        const int end = hi > n ? n : hi;
        if (lo < end && end > 0) {
            for (; x < lo; x++) put(d + x, c + x * step, a[x * step], al);
            if (step > 0) memcpy(d + x, c + x, (size_t)(end - x) * 2);
            else for (int m = x; m < end; m++) d[m] = c[-m];
            x = end;
        }
    }
    for (; x < n; x++) put(d + x, c + x * step, a[x * step], al);
}

/* Each strip is a tile in picture space. Trim clear margins in whole words,
 * and intersect the rows' solid runs. Allow a pixel all round for filtering. */
static void spans(const picture_t *p, int top, int end, int *left, int *right, int *lo, int *hi)
{
    const int w = p->it.w;
    const int first = *left ? (*left - 1) & ~3 : 0;
    const int last = *right < w ? (*right + 4) & ~3 : w;
    int l = last, r = first, a = 0, b = p->solid ? w : 0;
    if (top) top--;
    if (end < p->it.h) end++;
    for (int j = top; j < end; j++) {
        if (p->solid) {
            if (a < p->solid[j][0]) a = p->solid[j][0];
            if (b > p->solid[j][1]) b = p->solid[j][1];
        }
        const uint8_t *row = p->alpha + j * w;
        uint32_t four;
        for (int x = first; x < l; x += 4) {
            memcpy(&four, row + x, 4);
            if (four) { l = x; break; }
        }
        for (int x = last; x > r; x -= 4) {
            memcpy(&four, row + x - 4, 4);
            if (four) { r = x; break; }
        }
    }
    *left = l > 0 ? l - 1 : 0;
    *right = r < w ? r + 1 : w;
    *lo = a + 1;
    *hi = b - 1;
}

/* Close to a half turn the solid span crosses only a few picture rows.
 * Copy the whole stretch unless the fixed-point walk repeats a pixel. */
static void along(uint16_t *d, const uint16_t *rgb, int w, walk_t k, int n)
{
    const int step = k.du < 0 ? -1 : 1;
    for (int len; n > 0; n -= len, d += len, k.u += len * k.du, k.v += len * k.dv) {
        const int row = k.v >> 16, i = k.u >> 16;
        len = n;
        if (((k.v + (n - 1) * k.dv) >> 16) != row)
            len = 1 + ((k.dv < 0 ? k.v : ~k.v) & 65535) / (k.dv < 0 ? -k.dv : k.dv);
        const uint16_t *src = rgb + row * w;
        if (((k.u + (len - 1) * k.du) >> 16) != i + step * (len - 1)) {
            for (int x = 0; x < len; x++) d[x] = src[(k.u + x * k.du) >> 16];
        } else if (step > 0) memcpy(d, src + i, len * sizeof *src);
        else for (int x = 0; x < len; x++) d[x] = src[i - x];
    }
}

void spin_draw(const surf_t *s, const picture_t *p, const spin_t *t, float alpha)
{
    const int al = (int)(alpha * 256 + .5f);
    int box[4];
    if (al <= 0 || !spin_bounds(p, t, box)) return;
    const spin_axes_t axes = spin_axes(t);
    const walk_t k = walk(p, t, axes);
    const int c = (int)lrintf(axes.c * 65536), vx = (int)lrintf(axes.vx * 65536);
    const int w = p->it.w, h = p->it.h;
    const int y0 = box[1] > s->y0 ? box[1] : s->y0, y1 = box[3] < s->y1 ? box[3] : s->y1;
    const int right = box[2] < s->w ? box[2] : s->w;
    if (y0 >= y1) return;
    if (!k.dv && !vx && (k.u & 65535) == 32768 && (k.v & 65535) == 32768) {
        int a = box[0], b = right;
        clip(k.u, k.du, w << 16, &a, &b);
        if (a >= b) return;
        for (int y = y0; y < y1; y++) {
            const int v = k.v + y * c;
            if (v >= 0 && v < (h << 16))
                straight(s->px + y * s->w + a, p, (walk_t){k.u + a * k.du, v, k.du, 0}, b - a, al);
        }
        return;
    }

    /* Tiles follow picture rows, keeping nearby colour and alpha together.
     * Near a half turn a narrow strip gives longer runs of solid pixels. */
    const bool shallow = k.dv > -4096 && k.dv < 4096;
    const int tile = shallow ? 4 : 16;    /* pack dimensions are multiples of 16 */
    const int dx = tile * (vx < 0 ? -vx : vx), dy = tile * (k.du < 0 ? -k.du : k.du);
    /* Top left of the crop in screen space, then the furthest x and y
     * reached by its left edge in each strip. Round out by one pixel.
     * The inverse walk below decides exactly which pixels belong to it. */
    const float u0 = p->it.x - t->px, v0 = p->it.y - t->py;
    int sx = (int)(t->x * 65536 + u0 * c + v0 * vx) + (vx > 0 ? dx : 0);
    int sy = (int)(t->y * 65536 - u0 * k.dv + v0 * k.du) + (k.du > 0 ? dy : 0);
    for (int j = 0; j < h; j += tile, sx += tile * vx, sy += tile * k.du) {
        int l = 0, r = w, lo, hi;
        clip(sx + 65536, c, ((right + 2) << 16) + dx, &l, &r);
        if (l >= r) continue;
        clip(sy - (y0 - 1) * 65536, -k.dv, ((y1 - y0 + 2) << 16) + dy, &l, &r);
        if (l >= r) continue;
        spans(p, j, j + tile, &l, &r, &lo, &hi);
        if (l >= r) continue;
        int top = ((sy - dy - (k.dv > 0 ? r : l) * k.dv) >> 16) - 1;
        int bottom = ((sy - (k.dv > 0 ? l : r) * k.dv) >> 16) + 2;
        if (top < y0) top = y0;
        if (bottom > y1) bottom = y1;
        /* Reverse on alternate strips to reuse the last screen lines touched. */
        for (int row = top; row < bottom; row++) {
            const int y = j & tile ? bottom - 1 - row + top : row;
            const int u = k.u - y * vx, v = k.v + y * c;
            int a = box[0], b = right;
            clip(v - (j << 16), k.dv, tile << 16, &a, &b);
            if (a >= b) continue;
            clip(u - (l << 16), k.du, (r - l) << 16, &a, &b);
            if (a >= b) continue;
            int m = a, n = b;
            if (lo < hi && al == 256) clip(u - (lo << 16), k.du, (hi - lo) << 16, &m, &n);
            else n = m;
            uint16_t *d = s->px + y * s->w;
            walk_t at = {u + a * k.du, v + a * k.dv, k.du, k.dv};
            if (m >= n) { fringe(d + a, p, at, b - a, al); continue; }
            if (a < m) fringe(d + a, p, at, m - a, al);
            int32_t du = u + m * k.du, dv = v + m * k.dv;
            const uint16_t *rgb = p->rgb;
            if (shallow) {
                along(d + m, rgb, w, (walk_t){du, dv, k.du, k.dv}, n - m);
            } else for (int x = m; x < n; x++, du += k.du, dv += k.dv)
                d[x] = rgb[(dv >> 16) * w + (du >> 16)];
            if (n < b) fringe(d + n, p, (walk_t){u + n * k.du, v + n * k.dv, k.du, k.dv}, b - n, al);
        }
    }
}

void spin_shade(shade_t *s, const picture_t *p, const spin_t *t, float alpha)
{
    enum { STEP = 480 / SHADE_HALF };
    const int al = (int)(alpha * 256 + .5f);
    int box[4];
    if (al <= 0 || !spin_bounds(p, t, box)) return;
    const spin_axes_t axes = spin_axes(t);
    const walk_t k = walk(p, t, axes);
    const int c = (int)lrintf(axes.c * 65536), vx = (int)lrintf(axes.vx * 65536);
    const int x0 = box[0] / STEP, y0 = box[1] / STEP, x1 = (box[2] + STEP - 1) / STEP, y1 = (box[3] + STEP - 1) / STEP;
    for (int y = y0; y < y1; y++) {
        const int sy = y * STEP + STEP / 2;
        uint8_t *d = s->h + y * SHADE_HALF;
        int32_t u = k.u - sy * vx + (x0 * STEP + STEP / 2) * k.du, v = k.v + sy * c + (x0 * STEP + STEP / 2) * k.dv;
        for (int x = x0; x < x1; x++, u += STEP * k.du, v += STEP * k.dv) {
            const int i = u >> 16, j = v >> 16;
            if (i < 0 || i >= p->it.w || j < 0 || j >= p->it.h) continue;
            const int a = (p->alpha[j * p->it.w + i] * al) >> 8;
            if (a > d[x]) d[x] = (uint8_t)a;
        }
    }
    if (x0 < s->x0) s->x0 = x0;
    if (y0 < s->y0) s->y0 = y0;
    if (x1 > s->x1) s->x1 = x1;
    if (y1 > s->y1) s->y1 = y1;
}
