#include "../include/sprites.h"
#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SLOTS 256
#define PAGE 32768u
enum { EMPTY, QUEUED, LOADING, READY, BAD };
typedef struct {
    char name[24];
    picture_t pic;
    _Atomic uint8_t state;
    _Atomic uint16_t order;   /* get first, then wants in the order the tick asked */
    uint16_t page, pages;
    int frame;
    _Atomic uint32_t used;  /* tick it was last asked for */
} slot_t;
struct sprites {
    const pak_t *pak;
    jpeg_fn fn; void *ctx;
    uint8_t *mem;
    int pages;
    _Atomic bool failed;
    _Atomic uint32_t now;
    uint16_t next;
    slot_t slot[SLOTS];
};

static size_t head_bytes(void) { return (sizeof(sprites_t) + 63) & ~(size_t)63; }
size_t sprites_size(size_t cache) { return head_bytes() + cache / PAGE * PAGE; }
sprites_t *sprites_init(void *memory, size_t cache, const pak_t *pak, jpeg_fn fn, void *ctx)
{
    sprites_t *c = memory;
    memset(c, 0, sizeof *c);
    c->fn = fn; c->ctx = ctx; c->now = 2;
    c->mem = (uint8_t *)memory + head_bytes();
    return sprites_set_pack(c, cache, pak) ? c : NULL;
}
bool sprites_failed(const sprites_t *c) { return c->failed; }
bool sprites_set_pack(sprites_t *c, size_t cache, const pak_t *pak)
{
    int pages = (int)(cache / PAGE) - (int)((pak->scratch_bytes + PAGE - 1) / PAGE);
    /* From a file, there must be room for a few at once: the one on show, the next, her tail and a move. */
    if (pak->read && pages < 4 * (int)((pak->picture_bytes + PAGE - 1) / PAGE)) return false;
    c->pak = pak;
    c->pages = pages;
    for (int i = 0; i < SLOTS; i++) c->slot[i].state = EMPTY;
    c->failed = false;
    return true;
}
void sprites_begin(sprites_t *c) { c->now++; c->next = 0; }

/* The oldest picture nobody is using; its memory can go. A request that has expired holds nothing yet, so it goes first. */
static slot_t *oldest(sprites_t *c)
{
    slot_t *o = NULL;
    for (slot_t *s = c->slot; s < c->slot + SLOTS; s++) {
        int st = atomic_load(&s->state);
        if ((st != READY && st != QUEUED) || s->used + 1 >= c->now) continue;
        if (st == QUEUED) return s;
        if (!o || s->used < o->used) o = s;
    }
    return o;
}
static bool drop(slot_t *s)
{
    uint8_t st = QUEUED;                        /* the loader may be taking it this very moment */
    if (atomic_compare_exchange_strong(&s->state, &st, EMPTY)) return true;
    st = READY;
    return atomic_compare_exchange_strong(&s->state, &st, EMPTY);
}
static int find_pages(sprites_t *c, int n)
{
    uint8_t busy[1024] = {0};
    for (slot_t *s = c->slot; s < c->slot + SLOTS; s++) {
        int st = atomic_load(&s->state);
        if (st != EMPTY && st != BAD) memset(busy + s->page, 1, s->pages);
    }
    for (int i = 0, run = 0; i < c->pages && i < 1024; i++) if ((run = busy[i] ? 0 : run + 1) == n) return i + 1 - n;
    return -1;
}
static slot_t *ask(sprites_t *c, const char *name, uint16_t order)
{
    slot_t *empty = NULL;
    const uint32_t now = c->now;
    for (slot_t *s = c->slot; s < c->slot + SLOTS; s++) {
        int st = atomic_load(&s->state);
        if (st == EMPTY) { if (!empty) empty = s; continue; }
        if (!strncmp(s->name, name, sizeof s->name)) {
            if (s->used != now || order < s->order) s->order = order;
            s->used = now;
            return s;
        }
    }
    pak_item_t it;
    if (!pak_find(c->pak, name, &it) || it.flags & PAK_RAW) return NULL;
    size_t px = (size_t)it.w * it.h, colour = (px * 2 + 63) & ~(size_t)63;
    size_t solid = colour + ((px + 63) & ~(size_t)63);
    int need = (int)((solid + (size_t)it.h * 4 + PAGE - 1) / PAGE), at;
    while ((at = find_pages(c, need)) < 0 || !empty) {
        slot_t *o = oldest(c);
        if (!o) return NULL;                   /* everything is in use: try again next tick */
        if (drop(o)) empty = empty ? empty : o;
    }
    snprintf(empty->name, sizeof empty->name, "%s", name);
    const char *last = strrchr(name, '/');
    empty->frame = last ? atoi(last + 1) : 0;
    empty->page = (uint16_t)at; empty->pages = (uint16_t)need;
    uint8_t *m = c->mem + (size_t)at * PAGE;
    empty->pic = (picture_t){it, (uint16_t *)(void *)m, m + colour, (const int16_t (*)[2])(void *)(m + solid)};
    empty->used = now; empty->order = order;
    atomic_store(&empty->state, QUEUED);
    return empty;
}
const picture_t *sprites_get(sprites_t *c, const char *name)
{
    slot_t *s = ask(c, name, 0);
    return s && atomic_load(&s->state) == READY ? &s->pic : NULL;
}
void sprites_want(sprites_t *c, const char *name) { ask(c, name, ++c->next); }

const picture_t *sprites_frame(sprites_t *c, char name[24], int first, int step)
{
    const size_t prefix = (size_t)(strrchr(name, '/') + 1 - name);
    const int due = atoi(name + prefix);
    slot_t *best = NULL;
    int gap = 0;
    for (slot_t *s = c->slot; s < c->slot + SLOTS; s++) {
        if (s->state != READY || memcmp(s->name, name, prefix)) continue;
        const int f = s->frame;
        const int behind = step < 0 ? f - due : due - f;
        if (behind < 0 || (step < 0 ? f > first : f < first) || (step == 2 && (f & 1))) continue;
        if (!best || behind < gap) { best = s; gap = behind; }
        if (!gap) break;
    }
    if (!best) return NULL;
    best->used = c->now;
    memcpy(name, best->name, sizeof best->name);
    return &best->pic;
}

static void find_solid(picture_t *p)
{
    int16_t (*out)[2] = (int16_t (*)[2])(uintptr_t)p->solid;
    const uint8_t *a = p->alpha;
    for (int y = 0; y < p->it.h; y++, a += p->it.w) {
        int best = 0, from = 0, run = 0;
        /* The pack aligns every row to 16 pixels. Most of a close-up is completely opaque. */
        for (int x = 0; x < p->it.w; x += 4) {
            uint32_t word;
            memcpy(&word, __builtin_assume_aligned(a + x, 4), 4);
            if (word == UINT32_MAX) {
                run += 4;
                if (run > best) { best = run; from = x + 4 - run; }
            } else if (!word) run = 0;
            else for (int i = x; i < x + 4; i++) {
                run = a[i] > 249 ? run + 1 : 0;
                if (run > best) { best = run; from = i + 1 - run; }
            }
        }
        out[y][0] = (int16_t)from; out[y][1] = (int16_t)(from + best);
    }
}
static bool natural_width(const xform_t *t) { return fabsf(t->sx - 1) < .006f; }

void sprite_solid(const picture_t *p, const xform_t *t, int16_t (*hide)[2])
{
    const float inv = 1 / t->sy;
    const bool natural = natural_width(t);
    memset(hide, 0, 480 * sizeof *hide);
    if (!p->solid) return;
    for (int y = 0; y < 480; y++) {
        float sy = t->oy + (y + .5f - t->dy - t->oy) * inv;
        int r = (int)sy - p->it.y;
        if (sy < p->it.y || r >= p->it.h || p->solid[r][1] - p->solid[r][0] < 8) continue;
        float left = t->ox + (p->it.x - t->ox) * t->sx - t->shear * (sy - t->oy) + t->dx;
        /* The natural-width path rounds the origin once and copies whole pixels. */
        const float origin = natural ? floorf(left + .5f) : left, width = natural ? 1 : t->sx;
        int a = (int)(origin + p->solid[r][0] * width) + 2, b = (int)(origin + p->solid[r][1] * width) - 2;
        if (t->ears && t->ears->on && sy >= t->ears->y0 && sy < t->ears->y1) {
            const float shift = t->dx - t->shear * (sy - t->oy);
            const int l = (int)(t->ox + (t->ears->x0 - t->ox) * t->sx + shift) + 2, e = (int)(t->ox + (t->ears->x1 - t->ox) * t->sx + shift) - 2;
            a = a < l ? l : a; b = b > e ? e : b;
        }
        a = a < 0 ? 0 : a; b = b > 480 ? 480 : b;
        if (b > a) { hide[y][0] = (int16_t)a; hide[y][1] = (int16_t)b; }
    }
}

bool sprites_work(sprites_t *c)
{
    if (c->failed) return false;
    slot_t *best = NULL;
    const uint32_t now = c->now;
    for (slot_t *s = c->slot; s < c->slot + SLOTS; s++)
        if (s->state == QUEUED && s->used == now && (!best || s->order < best->order)) best = s;
    if (!best) return false;
    uint8_t st = QUEUED;
    if (!atomic_compare_exchange_strong(&best->state, &st, LOADING)) return true;
    if (now != c->now) { best->state = QUEUED; return true; }
    pak_item_t it = best->pic.it;
    bool ok = true;
    if (!it.rgb) {
        /* One loader shares a pair of aligned input buffers at the end of the cache. */
        uint8_t *rgb = c->mem + (size_t)c->pages * PAGE;
        uint8_t *alpha = rgb + ((it.rgb_n + 63) & ~63u);
        ok = pak_load(c->pak, &it, false, rgb) && pak_load(c->pak, &it, true, alpha);
        it.rgb = rgb;
        it.alpha = alpha;
    }
    /* Each failed try can hold up every other picture for 100 ms, so there are only two. */
    const bool was_read = ok;
    if (ok) { ok = false; for (int i = 0; i < 2 && !ok; i++) ok = c->fn(c->ctx, &it, (uint16_t *)(uintptr_t)best->pic.rgb, (uint8_t *)(uintptr_t)best->pic.alpha); }
    if (ok) find_solid(&best->pic);
    atomic_store(&best->state, ok ? READY : was_read ? BAD : EMPTY);     /* a failed read may work next time */
    if (!ok && c->pak->core) c->failed = true; /* park the loader until the tick switches back to flash */
    return true;
}

static inline void put(uint16_t *d, uint16_t c, uint32_t a, int alpha)
{
    if (a < 6) return;
    if (alpha >= 256) { if (a > 249) { *d = c; return; } a = (a + 4) >> 3; }
    else a = (a * (uint32_t)alpha + 1024) >> 11;
    *d = mix565(*d, c, a);
}
/* One row at natural width. n pixels from c, a to d. */
static void row(uint16_t *d, const uint16_t *c, const uint8_t *a, int n, int alpha)
{
    int i = 0;
    for (; i < n && ((uintptr_t)(a + i) & 3); i++) put(d + i, c[i], a[i], alpha);
    for (; i + 4 <= n; i += 4) {
        uint32_t v;
        memcpy(&v, __builtin_assume_aligned(a + i, 4), 4);
        if (!v) continue;
        if (v == 0xFFFFFFFFu && alpha >= 256) { d[i] = c[i]; d[i + 1] = c[i + 1]; d[i + 2] = c[i + 2]; d[i + 3] = c[i + 3]; continue; }
        for (int k = i; k < i + 4; k++) put(d + k, c[k], a[k], alpha);
    }
    for (; i < n; i++) put(d + i, c[i], a[i], alpha);
}
/* A solid run melting in: one weight for all of it. */
static void mix_run(uint16_t *d, const uint16_t *c, int n, int alpha)
{
    const uint32_t a = (255 * (uint32_t)alpha + 1024) >> 11;
    if (!a) return;
    for (int i = 0; i < n; i++) d[i] = mix565(d[i], c[i], a);
}
/* The same with a run in the middle known to be solid. */
static void row_solid(uint16_t *d, const uint16_t *c, const uint8_t *a, int n, int alpha, int s0, int s1)
{
    s0 = s0 < 0 ? 0 : s0 > n ? n : s0; s1 = s1 < s0 ? s0 : s1 > n ? n : s1;
    if (s1 - s0 < 8) { row(d, c, a, n, alpha); return; }
    row(d, c, a, s0, alpha);
    if (alpha >= 256) memcpy(d + s0, c + s0, (size_t)(s1 - s0) * 2);
    else mix_run(d + s0, c + s0, s1 - s0, alpha);
    row(d + s1, c + s1, a + s1, n - s1, alpha);
}
/* One ear's part of a row, four pixels at a time. x0..x1 on screen; py: the picture row there; left: where the picture's edge lands. */
static void ear_row(const surf_t *s, const picture_t *p, const swing_t *w, int e, int x0, int x1, int y, float py, float left, float inv, int al)
{
    const pak_item_t *it = &p->it;
    uint16_t *d = s->px + y * s->w;
    if (x0 < 0) x0 = 0;
    if (x1 > s->w) x1 = s->w;
    for (int x = x0; x < x1; x += 4) {
        const int n = x1 - x < 4 ? x1 - x : 4;
        const float px = it->x + (x + n * .5f - left) * inv;
        float dx, dy;
        swing_from(w, e, px, py, &dx, &dy);
        const int r = (int)floorf(py + dy) - it->y;
        if (r < 0 || r >= it->h) continue;
        int i = (int)floorf(px + dx - n * .5f + .5f) - it->x, k0 = i < 0 ? -i : 0, k1 = i + n > it->w ? it->w - i : n;
        const uint16_t *c = p->rgb + r * it->w + i;
        const uint8_t *a = p->alpha + r * it->w + i;
        for (int k = k0; k < k1; k++) put(d + x + k, c[k], a[k], al);
    }
}
void sprite_draw(const surf_t *s, const picture_t *p, const xform_t *t, float alpha, const int16_t skip[4], const int16_t (*hide)[2])
{
    const pak_item_t *it = &p->it;
    const int al = (int)(alpha * 256 + .5f);
    if (al <= 0) return;
    float top = t->oy + (it->y - t->oy) * t->sy + t->dy, bottom = top + it->h * t->sy;
    int y0 = (int)ceilf(top - .5f), y1 = (int)ceilf(bottom - .5f);
    const swing_t *ears = t->ears && t->ears->on ? t->ears : NULL;
    if (ears) y0 -= SWING_ROOM;
    if (y0 < s->y0) y0 = s->y0;
    if (y1 > s->y1) y1 = s->y1;
    const float inv = 1 / t->sy, across = 1 / t->sx;
    const bool natural = natural_width(t);
    const int32_t step = (int32_t)(65536 / t->sx);
    for (int y = y0; y < y1; y++) {
        float sy = t->oy + (y + .5f - t->dy - t->oy) * inv;      /* picture row, in screen terms */
        int r = (int)floorf(sy) - it->y;
        float left = t->ox + (it->x - t->ox) * t->sx - t->shear * (sy - t->oy) + t->dx;
        int c0 = 0, c1 = s->w;                                   /* what is left for the still part of her */
        if (ears && sy >= ears->y0 && sy < ears->y1) {
            c0 = (int)ceilf(left + (ears->x0 - it->x) * t->sx); c1 = (int)ceilf(left + (ears->x1 - it->x) * t->sx);
            c0 = c0 < 0 ? 0 : c0 > s->w ? s->w : c0; c1 = c1 < c0 ? c0 : c1 > s->w ? s->w : c1;
            ear_row(s, p, ears, 0, (int)left - SWING_ROOM, c0, y, sy, left, across, al);
            ear_row(s, p, ears, 1, c1, (int)(left + it->w * t->sx) + SWING_ROOM, y, sy, left, across, al);
        }
        if (r < 0 || r >= it->h) continue;
        const uint16_t *c = p->rgb + r * it->w;
        const uint8_t *a = p->alpha + r * it->w;
        uint16_t *d = s->px + y * s->w;
        if (natural) {
            int x = (int)floorf(left + .5f), i0 = x < c0 ? c0 - x : 0, i1 = x + it->w > c1 ? c1 - x : it->w;
            if (i1 <= i0) continue;
            if (skip && (int)sy >= skip[1] && (int)sy < skip[3]) {
                int k0 = skip[0] - it->x, k1 = skip[2] - it->x;
                k0 = k0 < i0 ? i0 : k0 > i1 ? i1 : k0; k1 = k1 < k0 ? k0 : k1 > i1 ? i1 : k1;
                row(d + x + i0, c + i0, a + i0, k0 - i0, al);
                row(d + x + k1, c + k1, a + k1, i1 - k1, al);
            } else if (hide && hide[y][1] > hide[y][0]) {
                int k0 = hide[y][0] - x, k1 = hide[y][1] - x;
                k0 = k0 < i0 ? i0 : k0 > i1 ? i1 : k0; k1 = k1 < k0 ? k0 : k1 > i1 ? i1 : k1;
                if (k0 > i0) row(d + x + i0, c + i0, a + i0, k0 - i0, al);
                if (i1 > k1) row(d + x + k1, c + k1, a + k1, i1 - k1, al);
            } else if (i1 > i0) row_solid(d + x + i0, c + i0, a + i0, i1 - i0, al, p->solid ? p->solid[r][0] - i0 : 0, p->solid ? p->solid[r][1] - i0 : 0);
        } else {
            int x = (int)ceilf(left - .5f), e = (int)ceilf(left + it->w * t->sx - .5f);
            if (x < c0) x = c0;
            if (e > c1) e = c1;
            if (x >= e) continue;
            int32_t u = (int32_t)((x + .5f - left) * (float)step);
            /* Inside her solid middle there is nothing to blend. */
            int m0 = x, m1 = x;
            if (!skip && !hide && p->solid && p->solid[r][1] - p->solid[r][0] > 16) {
                m0 = (int)(left + p->solid[r][0] * t->sx) + 2; m1 = (int)(left + p->solid[r][1] * t->sx) - 2;
                m0 = m0 < x ? x : m0 > e ? e : m0; m1 = m1 < m0 ? m0 : m1 > e ? e : m1;
            }
            int k0 = 0, k1 = 0;
            if (skip && (int)sy >= skip[1] && (int)sy < skip[3]) { k0 = skip[0] - it->x; k1 = skip[2] - it->x; }
            for (; x < m0; x++, u += step) { int i = u >> 16; if (i >= 0 && i < it->w) put(d + x, c[i], a[i], al); }
            if (al >= 256) for (; x < m1; x++, u += step) d[x] = c[u >> 16];
            else for (const uint32_t w = (255 * (uint32_t)al + 1024) >> 11; x < m1; x++, u += step) d[x] = mix565(d[x], c[u >> 16], w);
            for (; x < e; x++, u += step) { int i = u >> 16; if (i >= 0 && i < it->w && (i < k0 || i >= k1)) put(d + x, c[i], a[i], al); }
        }
    }
}
