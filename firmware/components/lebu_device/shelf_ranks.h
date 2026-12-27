#pragma once
#include "keep.h"
#include "lebu.h"
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

/* Pack immutable spans back to back, without rounding every group out to
 * page boundaries. Only the three interchangeable moves need keep's slots. */
static const char *const FIXED[] = {
    "lean/", "clip/alert", "clip/unsure", "clip/worried", "clip/droop", "clip/tilt", "hang/",
    "near/come", "near/sniff", "near/lick", "near/look", "near/back",
    "watch/", "clip/shake", "clip/treat", "clip/paw", "clip/sneeze", "clip/earl", "clip/earr",
    "clip/glance", "clip/lie", "clip/spin"
};
enum { HOMES = sizeof FIXED / sizeof *FIXED, YAWS = 49 };
typedef struct {
    uint32_t from, to, at;
    const char *group;
    _Atomic uint32_t through;   /* exclusive file offset published to the loader */
    _Atomic bool lost;          /* the chip would not give the rest: that is read when it is needed */
} home_t;
typedef struct {
    const pak_t *file;
    home_t home[HOMES + YAWS];
    int count, filling, tries;
    uint32_t used, extra_bytes, written;
    uint8_t *extra, *pool;
    keep_t *moves;
} shelf_t;

/* Once at start-up, before either task runs. */
uint8_t *lebu_reserve_art(lebu_t *l, size_t bytes);

static inline void add_home(shelf_t *s, const char *group, uint32_t limit, bool body)
{
    uint32_t from, to;
    if (!pak_span(s->file, group, &from, &to) || to - from > limit - s->used) return;
    home_t *h = &s->home[s->count++];
    h->from = from; h->to = to; h->at = s->used;
    h->group = body ? NULL : group;
    atomic_init(&h->through, from);
    s->used += (to - from + 63) & ~63u;
}
static inline int move_pages(const pak_t *file, const char *group)
{
    uint32_t from, to;
    return pak_span(file, group, &from, &to) ? (int)((to - 1) / KEEP_PAGE - from / KEEP_PAGE + 1) : 0;
}
static inline void shelf_init(shelf_t *s, lebu_t *l, const pak_t *file, void *books, uint8_t *pool, int pages)
{
    *s = (shelf_t){.file = file, .pool = pool};
    for (int i = 0; i < HOMES; i++) add_home(s, FIXED[i], UINT32_MAX, false);
    const int curl = move_pages(file, "clip/curl"), belly = move_pages(file, "clip/flop") + move_pages(file, "clip/rub");
    const int moves = curl > belly ? curl : belly;
    const int need = (int)((s->used + KEEP_PAGE - 1) / KEEP_PAGE) + moves;
    /* The fixed set alone can exceed the pool. Take only the shortfall
     * from the end of the decoder allocation, never from the free reserve. */
    if (need > pages) {
        const uint32_t extra = (need - pages) * KEEP_PAGE;
        s->extra = lebu_reserve_art(l, extra);
        if (s->extra) s->extra_bytes = extra;
    }
    const uint32_t capacity = pages * KEEP_PAGE + s->extra_bytes;
    while (s->used > capacity) s->used = s->home[--s->count].at;
    const uint32_t for_moves = moves * KEEP_PAGE;
    /* A prefix cannot skip the yaw. Use each complete name, centre out.
     * The full grid has 49 views, more than KEEP_GROUPS on its own. */
    pak_grid_t grid;
    if (capacity - s->used > for_moves && pak_grid(file, "body", &grid)) {
        for (int i = 0; i <= 48 / grid.yaw_step; i++) {
            const int yaw = (i & 1 ? -(i + 1) : i) / 2 * grid.yaw_step;
            char name[24];
            snprintf(name, sizeof name, "body/%d/0", yaw);
            add_home(s, name, capacity - for_moves, true);
        }
    }
    int slots = (int)((capacity - s->used) / KEEP_PAGE);
    if (slots > pages) slots = pages;
    s->moves = keep_init(books, pool + (pages - slots) * KEEP_PAGE, slots, file);
    keep_rank(s->moves, "clip/flop", 1);
    keep_rank(s->moves, "clip/rub", 2);
    keep_rank(s->moves, "clip/curl", 3);
}

/* Each piece of a fixed span is published once. The reader never
 * locks or pins those bytes. Only one span can straddle the two blocks. */
static inline bool shelf_read(shelf_t *s, uint32_t off, void *dst, uint32_t n)
{
    for (int i = 0; i < s->count; i++) {
        const home_t *h = &s->home[i];
        if (off < h->from || off >= h->to || n > h->to - off) continue;
        if (atomic_load(&h->through) < off + n) return false;
        uint32_t at = h->at + off - h->from;
        if (at < s->extra_bytes) {
            uint32_t first = s->extra_bytes - at;
            if (first > n) first = n;
            memcpy(dst, s->extra + at, first);
            if (first == n) return true;
            dst = (uint8_t *)dst + first; n -= first; at += first;
        }
        memcpy(dst, s->pool + (at - s->extra_bytes), n);
        return true;
    }
    return keep_read(s->moves, off, dst, n);
}
static inline bool shelf_ready(const shelf_t *s, const char *group)
{
    /* The game can ask about come and sniff every tick during start-up. */
    const bool visit = !strcmp(group, "near/");
    int parts = 0;
    for (int i = 0; i < s->count && s->home[i].group; i++) {
        const home_t *h = &s->home[i];
        const bool whole = atomic_load(&h->through) == h->to || h->lost;
        if (!strcmp(h->group, group)) return whole;
        if (visit && !strncmp(h->group, "near/", 5) && whole) parts++;
    }
    if (visit) return parts == 5;
    uint32_t from, to;
    if (!pak_span(s->file, group, &from, &to)) return false;
    for (int i = 0; i < s->count; i++) {
        const home_t *h = &s->home[i];
        if (from >= h->from && to <= h->to) return atomic_load(&h->through) >= to;
    }
    return keep_ready(s->moves, group);
}
static inline bool shelf_next(shelf_t *s, uint32_t *off, uint32_t *n, uint8_t **to)
{
    if (s->filling == s->count) return keep_next(s->moves, off, n, to);
    const home_t *h = &s->home[s->filling];
    const uint32_t at = h->at + s->written;
    *off = h->from + s->written;
    *n = h->to - *off;
    if (*n > KEEP_PAGE) *n = KEEP_PAGE;
    if (at < s->extra_bytes) {
        *to = s->extra + at;
        if (*n > s->extra_bytes - at) *n = s->extra_bytes - at;
    } else *to = s->pool + (at - s->extra_bytes);
    s->written += *n;
    return true;
}
static inline void shelf_put(shelf_t *s, bool ok)
{
    if (s->filling == s->count) { keep_put(s->moves, ok); return; }
    home_t *h = &s->home[s->filling];
    if (ok) { atomic_store(&h->through, h->from + s->written); s->tries = 0; }
    else if (++s->tries < 3) { s->written = h->through - h->from; return; }
    else h->lost = true;
    if (!ok || s->written == h->to - h->from) {
        s->filling++;
        s->written = 0;
        s->tries = 0;
    }
}
