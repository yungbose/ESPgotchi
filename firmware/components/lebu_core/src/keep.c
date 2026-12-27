#include "keep.h"
#include <limits.h>
#include <stdatomic.h>
#include <string.h>

enum { NAME = 24, UNWANTED = INT_MAX };

typedef struct { char prefix[NAME + 1]; int first, end, missing, rank; } group_t;
typedef struct { _Atomic int32_t slot; int rank; bool failed; } page_t;    /* a page of the file; slot -1: not here */
/* One atomic word per slot. Bit 0 means filling, bits 1..15 count readers, and the top half
 * counts completed fills. A version check alone would still let two ordinary memcpy calls race. */
enum { READER = 2, GENERATION = 1 << 16, READERS = GENERATION - READER };
typedef struct { _Atomic uint32_t state; int page; } slot_t;
struct keep {
    const pak_t *file;
    uint8_t *memory;
    int slots, pages, groups, filling;
    bool failures;
    group_t group[KEEP_GROUPS];
    page_t *page;
    slot_t *slot;
};

static int file_pages(uint32_t file_size) { return (int)((file_size + KEEP_PAGE - 1) / KEEP_PAGE); }

size_t keep_size(uint32_t file_size, int pages)
{
    return sizeof(keep_t) + (size_t)file_pages(file_size) * sizeof(page_t) + (size_t)pages * sizeof(slot_t);
}

keep_t *keep_init(void *books, uint8_t *memory, int pages, const pak_t *file)
{
    keep_t *k = books;
    *k = (keep_t){.file = file, .memory = memory, .slots = pages, .pages = file_pages((uint32_t)file->size)};
    k->page = (page_t *)(k + 1);
    k->slot = (slot_t *)(k->page + k->pages);
    for (int i = 0; i < k->pages; i++) {
        atomic_init(&k->page[i].slot, -1);
        k->page[i].rank = UNWANTED;
        k->page[i].failed = false;
    }
    for (int s = 0; s < pages; s++) {
        atomic_init(&k->slot[s].state, 0);
        k->slot[s].page = -1;
    }
    return k;
}

static int find_group(const keep_t *k, const char *prefix)
{
    int g = 0;
    while (g < k->groups && strcmp(k->group[g].prefix, prefix)) g++;
    return g;
}

bool keep_rank(keep_t *k, const char *prefix, int rank)
{
    const int g = find_group(k, prefix);
    if (g == k->groups) {
        uint32_t from, to;
        if (g == KEEP_GROUPS || !pak_span(k->file, prefix, &from, &to)) return false;
        group_t *a = &k->group[g];
        *a = (group_t){.first = from / KEEP_PAGE, .end = file_pages(to), .rank = UNWANTED};
        memcpy(a->prefix, prefix, strlen(prefix) + 1);     /* it matched a name, so it fits */
        for (int i = a->first; i < a->end; i++) a->missing += atomic_load_explicit(&k->page[i].slot, memory_order_relaxed) < 0;
        k->groups++;
    } else if (k->group[g].rank == rank) return true;
    if (k->failures) {
        for (int i = 0; i < k->pages; i++) k->page[i].failed = false;
        k->failures = false;
    }
    /* Only pages in this span can change. On demotion, restore any better overlapping ranks. */
    group_t *a = &k->group[g];
    const bool demote = rank > a->rank;
    a->rank = rank;
    for (int i = a->first; i < a->end; i++)
        if (demote || rank < k->page[i].rank) k->page[i].rank = rank;
    if (demote) for (const group_t *b = k->group; b < k->group + k->groups; b++) {
        if (b->rank >= rank) continue;
        const int first = a->first > b->first ? a->first : b->first, end = a->end < b->end ? a->end : b->end;
        for (int i = first; i < end; i++) if (b->rank < k->page[i].rank) k->page[i].rank = b->rank;
    }
    return true;
}

bool keep_ready(const keep_t *k, const char *prefix)
{
    const int g = find_group(k, prefix);
    if (g < k->groups) return !k->group[g].missing;
    /* Also allow a query about an unranked part of a larger group. */
    uint32_t from, to;
    if (!pak_span(k->file, prefix, &from, &to)) return false;
    for (uint32_t i = from / KEEP_PAGE; i <= (to - 1) / KEEP_PAGE; i++) if (atomic_load(&k->page[i].slot) < 0) return false;
    return true;
}

static void set_slot(keep_t *k, int page, int slot)
{
    atomic_store_explicit(&k->page[page].slot, slot, memory_order_release);
    for (group_t *a = k->group; a < k->group + k->groups; a++)
        if (page >= a->first && page < a->end) a->missing += slot < 0 ? 1 : -1;
}

bool keep_next(keep_t *k, uint32_t *file_off, uint32_t *n, uint8_t **to)
{
    int want = -1, rank = UNWANTED;
    for (int i = 0; i < k->pages; i++)
        if (k->page[i].rank < rank && !k->page[i].failed && atomic_load_explicit(&k->page[i].slot, memory_order_relaxed) < 0) {
            want = i; rank = k->page[i].rank;
        }
    if (want < 0) return false;
    /* A free page, or else the worst ranked that is strictly worse: the last of those in the file, so beginnings stay. */
    int take = -1, worst = rank, last = -1;
    for (int s = 0; s < k->slots; s++) {
        const int held = k->slot[s].page;
        if (held < 0) { take = s; break; }
        const int r = k->page[held].rank;
        if (r > worst || (take >= 0 && r == worst && held > last)) { take = s; worst = r; last = held; }
    }
    if (take < 0) return false;

    slot_t *s = &k->slot[take];
    /* Acquire the last reader's release, or leave the slot alone. Never wait with the books locked. */
    uint32_t version = atomic_load_explicit(&s->state, memory_order_relaxed) & ~READERS;
    if (!atomic_compare_exchange_strong_explicit(&s->state, &version, version + 1, memory_order_acquire, memory_order_relaxed)) return false;
    if (s->page >= 0) set_slot(k, s->page, -1);
    s->page = want;
    k->filling = take;

    *file_off = (uint32_t)want * KEEP_PAGE;
    *n = (uint32_t)k->file->size - *file_off;
    if (*n > KEEP_PAGE) *n = KEEP_PAGE;
    *to = k->memory + (size_t)take * KEEP_PAGE;
    return true;
}

void keep_put(keep_t *k, bool ok)
{
    slot_t *s = &k->slot[k->filling];
    if (!ok) {
        k->page[s->page].failed = k->failures = true;
        s->page = -1;
    }
    /* Clear the odd bit and advance the generation without losing a concurrent reader count. */
    atomic_fetch_add_explicit(&s->state, GENERATION - 1, memory_order_release);
    if (ok) set_slot(k, s->page, k->filling);
}

bool keep_read(keep_t *k, uint32_t off, void *dst, uint32_t n)
{
    if (off > k->file->size || n > k->file->size - off) return false;
    /* The file never changes, so each page need only be whole in itself. */
    for (uint8_t *out = dst; n; ) {
        const uint32_t i = off / KEEP_PAGE, at = off % KEEP_PAGE, part = n < KEEP_PAGE - at ? n : KEEP_PAGE - at;
        const int m = atomic_load_explicit(&k->page[i].slot, memory_order_acquire);
        if (m < 0) return false;
        slot_t *s = &k->slot[m];
        /* Pin before checking the identity: the slot could have changed hands since the lookup. */
        const uint32_t version = atomic_fetch_add_explicit(&s->state, READER, memory_order_acquire) & ~READERS;
        const bool here = !(version & 1) && s->page == (int)i;
        if (here) memcpy(out, k->memory + (size_t)m * KEEP_PAGE + at, part);
        const uint32_t after = atomic_fetch_sub_explicit(&s->state, READER, memory_order_release) & ~READERS;
        if (!here || after != version) return false;
        out += part; off += part; n -= part;
    }
    return true;
}
