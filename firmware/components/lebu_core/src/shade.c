#include "../include/shade.h"
#include <string.h>

enum { N = SHADE_HALF, STEP = 480 / SHADE_HALF, R = 1 };

void shade_begin(shade_t *s)
{
    memset(s->a, 0, sizeof s->a); memset(s->h, 0, sizeof s->h);
    s->x0 = s->y0 = N; s->x1 = s->y1 = 0;
}
static void used(shade_t *s, int x0, int y0, int x1, int y1)
{
    if (x0 < s->x0) s->x0 = x0;
    if (y0 < s->y0) s->y0 = y0;
    if (x1 > s->x1) s->x1 = x1;
    if (y1 > s->y1) s->y1 = y1;
}
static int within(int v) { return v < 0 ? 0 : v > N ? N : v; }

void shade_picture(shade_t *s, const picture_t *p, const xform_t *t, float alpha, const int16_t skip[4])
{
    const pak_item_t *it = &p->it;
    const int al = (int)(alpha * 256 + .5f);
    if (al <= 0) return;
    const float top = t->oy + (it->y - t->oy) * t->sy + t->dy, across = 1 / t->sx, down = 1 / t->sy;
    const int y0 = within((int)(top / STEP)), y1 = within((int)((top + it->h * t->sy) / STEP) + 1);
    const int step = (int)(STEP * across * 65536);
    for (int y = y0; y < y1; y++) {
        const float sy = t->oy + ((y + .5f) * STEP - t->dy - t->oy) * down;      /* picture row, in screen terms */
        const int r = (int)floorf(sy) - it->y;
        if (r < 0 || r >= it->h) continue;
        const float left = t->ox + (it->x - t->ox) * t->sx - t->shear * (sy - t->oy) + t->dx;
        const int x0 = within((int)(left / STEP)), x1 = within((int)((left + it->w * t->sx) / STEP) + 1);
        const bool cut = skip && sy >= skip[1] && sy < skip[3];
        const uint8_t *a = p->alpha + r * it->w;
        uint8_t *d = s->h + y * N;
        int u = (int)(((x0 + .5f) * STEP - left) * across * 65536);
        used(s, x0, y, x1, y + 1);
        for (int x = x0; x < x1; x++, u += step) {
            const int i = u >> 16;
            if (i < 0 || i >= it->w || (cut && i + it->x >= skip[0] && i + it->x < skip[2])) continue;
            const int v = (a[i] * al) >> 8;
            if (v > d[x]) d[x] = (uint8_t)v;
        }
    }
}

/* Two running averages each way: near enough a soft lens blur, at the same cost whatever its width. */
static void smear(const uint8_t *from, uint8_t *to, int n, int stride, int lines, int across)
{
    for (int l = 0; l < lines; l++, from += across, to += across) {
        int sum = 0;
        for (int i = 0; i < R && i < n; i++) sum += from[i * stride];
        for (int i = 0; i < n; i++) {
            if (i + R < n) sum += from[(i + R) * stride];
            if (i - R - 1 >= 0) sum -= from[(i - R - 1) * stride];
            to[i * stride] = (uint8_t)((sum * 21846) >> 16);     /* a third */
        }
    }
}
void shade_soften(shade_t *s)
{
    if (s->x1 <= s->x0 || s->y1 <= s->y0) return;
    s->x0 = within(s->x0 - 2 * R - 1); s->y0 = within(s->y0 - 2 * R - 1); s->x1 = within(s->x1 + 2 * R + 1); s->y1 = within(s->y1 + 2 * R + 1);
    const int at = s->y0 * N + s->x0, w = s->x1 - s->x0, h = s->y1 - s->y0;
    for (int i = 0; i < 2; i++) {
        smear(s->h + at, s->t + at, w, 1, h, N);
        smear(s->t + at, s->h + at, h, N, w, 1);
    }
    /* Twice the size, each point three parts its own square and one part the nearest other, both ways. */
    for (int y = s->y0 * 2; y < s->y1 * 2; y++) {
        const int own = y >> 1, by = within(own + (y & 1 ? 1 : -1)) == N ? own : within(own + (y & 1 ? 1 : -1));
        const uint8_t *p = s->h + own * N, *q = s->h + by * N;
        uint8_t *d = s->a + y * SHADE_N;
        for (int x = s->x0; x < s->x1; x++) {
            const int l = x ? x - 1 : x, r = x + 1 < N ? x + 1 : x, c = 3 * p[x] + q[x];
            d[2 * x] = (uint8_t)((3 * c + 3 * p[l] + q[l] + 8) >> 4);
            d[2 * x + 1] = (uint8_t)((3 * c + 3 * p[r] + q[r] + 8) >> 4);
        }
    }
}
