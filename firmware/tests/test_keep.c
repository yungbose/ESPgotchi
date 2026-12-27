#include "keep.h"
#include "../components/lebu_core/src/lebu_private.h"
#include "../components/lebu_device/shelf_ranks.h"
#include "test.h"
#include <limits.h>
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <time.h>

#define PAGE KEEP_PAGE
#define ENTRY 112
#define LAST_BYTES 1088u                        /* the file ends part of the way through its last page */
#define FILE_BYTES (20 * PAGE + LAST_BYTES)

/* The fake pack. Pages: 0 directory; 1-4 clip/a; 5-8 clip/b; 9-10 lean; 11-16 near/come; 17 and half of 18 one; the rest of 18
 * and 19 two; 20 zz, short. */
static struct { char name[24]; uint32_t from, to; } pics[160];
static int npics;
static uint8_t file[FILE_BYTES];
static _Alignas(64) uint8_t dir[32 + 160 * ENTRY];
static pak_t pak;

static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static uint32_t crc32(uint32_t crc, const uint8_t *data, size_t n)
{
    crc = ~crc;
    for (size_t j = 0; j < n; j++) {
        crc ^= data[j];
        for (int b = 0; b < 8; b++) crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0);
    }
    return ~crc;
}
static void add(const char *name, uint32_t from, uint32_t to)
{
    snprintf(pics[npics].name, sizeof pics[0].name, "%s", name);
    pics[npics].from = from; pics[npics].to = to; npics++;
}
static bool read_file(void *ctx, uint32_t off, void *dst, uint32_t n)
{
    (void)ctx;
    if (off > FILE_BYTES || n > FILE_BYTES - off) return false;
    memcpy(dst, file + off, n);
    return true;
}
static void open_pack(uint32_t bytes);
static void make_pack(void)
{
    char name[24];
    for (int i = 0; i < 4; i++) { snprintf(name, sizeof name, "clip/a/%d", i); add(name, (1 + i) * PAGE, (2 + i) * PAGE); }
    for (int i = 0; i < 4; i++) { snprintf(name, sizeof name, "clip/b/%d", i); add(name, (5 + i) * PAGE, (6 + i) * PAGE); }
    add("lean/0/0", 9 * PAGE, 10 * PAGE); add("lean/1/0", 10 * PAGE, 11 * PAGE);
    for (int i = 0; i < 6; i++) { snprintf(name, sizeof name, "near/come/%d", i); add(name, (11 + i) * PAGE, (12 + i) * PAGE); }
    add("one/0", 17 * PAGE, 18 * PAGE + PAGE / 2);
    add("two/0", 18 * PAGE + PAGE / 2, 20 * PAGE);
    add("zz/0", 20 * PAGE, FILE_BYTES);
    open_pack(FILE_BYTES);
}

static void open_pack(uint32_t bytes)
{
    for (uint32_t o = 0; o < FILE_BYTES; o++) file[o] = (uint8_t)(o * 7 + (o >> 8) * 13 + (o / PAGE) * 101);
    const uint32_t head = 32 + (uint32_t)npics * ENTRY;
    memset(file, 0, head);
    memcpy(file, "LEBU", 4);
    put32(file + 4, 1); put32(file + 8, (uint32_t)npics); put32(file + 12, bytes);
    for (int i = 0; i < npics; i++) {           /* a picture: colour, then 64 bytes of transparency, filling its stretch */
        uint8_t *e = file + 32 + i * ENTRY;
        memcpy(e, pics[i].name, strlen(pics[i].name));
        e[28] = 16; e[30] = 16;
        put32(e + 32, pics[i].from); put32(e + 36, pics[i].to - pics[i].from - 64);
        put32(e + 40, pics[i].to - 64); put32(e + 44, 64);
    }
    put32(file + 20, crc32(crc32(0, file, 20), file + 32, head - 32));
    if (!pak_open_file(&pak, read_file, NULL, bytes, dir, sizeof dir)) { puts("the fake pack was refused"); exit(1); }
}

/* ---- the books and their memory, each exactly as big as asked ---- */
typedef struct { keep_t *k; void *books; uint8_t *memory; int pages; } store_t;
static store_t open_store(int pages)
{
    store_t s = {.books = malloc(keep_size(FILE_BYTES, pages)), .memory = malloc((size_t)pages * PAGE), .pages = pages};
    memset(s.books, 0xA5, keep_size(FILE_BYTES, pages));
    memset(s.memory, 0x5A, (size_t)pages * PAGE);
    s.k = keep_init(s.books, s.memory, pages, &pak);
    if (!s.k) { puts("keep_init failed"); exit(1); }
    return s;
}
static void close_store(store_t s) { free(s.books); free(s.memory); }

/* One fetch, as the background task makes it. The page asked for, or -1 if there is nothing to do. */
static int fetch(store_t s, bool ok)
{
    uint32_t off = 0, n = 0;
    uint8_t *to = NULL;
    if (!keep_next(s.k, &off, &n, &to)) return -1;
    const int page = (int)(off / PAGE);
    const bool sound = off % PAGE == 0 && off < FILE_BYTES && n == (FILE_BYTES - off < PAGE ? FILE_BYTES - off : PAGE) &&
                       to >= s.memory && to + n <= s.memory + (size_t)s.pages * PAGE;
    CHECK(sound);
    if (!sound) exit(1);
    if (ok) memcpy(to, file + off, n);
    else memset(to, 0xEE, n);
    keep_put(s.k, ok);
    return page;
}
/* Fetches until there is nothing left, noting the order. */
static int got[64];
static int fill(store_t s)
{
    int n = 0, page;
    while (n < 64 && (page = fetch(s, true)) >= 0) got[n++] = page;
    CHECK(n < 64);
    return n;
}
static bool fetched(const int *want, int n, int have) { return have == n && !memcmp(got, want, (size_t)n * sizeof *want); }
/* Reads the span and compares it with the file. A refusal is false; wrong bytes are a failure. */
static bool span(store_t s, uint32_t off, uint32_t n)
{
    uint8_t *dst = malloc(n);
    const bool ok = keep_read(s.k, off, dst, n);
    if (ok) CHECK(!memcmp(dst, file + off, n));
    free(dst);
    return ok;
}
static bool here(store_t s, int page) { return span(s, (uint32_t)page * PAGE, page == 20 ? LAST_BYTES : PAGE); }
static int how_many(store_t s, int first, int last)
{
    int n = 0;
    for (int p = first; p <= last; p++) n += here(s, p);
    return n;
}

static void fills_by_rank_then_file_order(void)
{
    store_t s = open_store(32);
    CHECK(fill(s) == 0);                        /* nothing is wanted yet */
    CHECK(!keep_rank(s.k, "nothing/", 0));
    CHECK(keep_rank(s.k, "zz/", 3) && keep_rank(s.k, "near/", 2) && keep_rank(s.k, "clip/a/", 1) &&
          keep_rank(s.k, "clip/b/", 0) && keep_rank(s.k, "lean/", 0));
    static const int WANT[] = {5, 6, 7, 8, 9, 10, 1, 2, 3, 4, 11, 12, 13, 14, 15, 16, 20};
    const int n = fill(s);
    CHECK(fetched(WANT, 17, n));                /* and never a page of no group */
    CHECK(how_many(s, 1, 16) == 16 && here(s, 20));
    CHECK(!here(s, 17) && !here(s, 19) && !here(s, 0));
    close_store(s);
}

static void reads_across_pages(void)
{
    store_t s = open_store(8);
    keep_rank(s.k, "clip/b/", 0); fill(s);      /* the later half of the file goes into memory first */
    keep_rank(s.k, "clip/a/", 0); fill(s);
    CHECK(span(s, 2 * PAGE - 100, 200));
    CHECK(span(s, 5 * PAGE - 1, 2));
    CHECK(span(s, PAGE, 8 * PAGE));
    CHECK(span(s, 3 * PAGE + 123, 4 * PAGE + 7));
    CHECK(!span(s, PAGE - 1, 2));               /* starts before what is here */
    CHECK(!span(s, 9 * PAGE - 1, 2));           /* runs past it */
    close_store(s);
}

static void a_page_not_here_is_refused(void)
{
    store_t s = open_store(8);
    CHECK(!here(s, 1));
    keep_rank(s.k, "clip/a/", 0);
    CHECK(!here(s, 1) && !keep_ready(s.k, "clip/a/"));
    uint32_t off = 0, n = 0;
    uint8_t *to = NULL;
    CHECK(keep_next(s.k, &off, &n, &to) && off == PAGE && n == PAGE);
    CHECK(!here(s, 1));                         /* asked for, not yet in place */
    memcpy(to, file + off, n);
    CHECK(!here(s, 1));
    keep_put(s.k, true);
    CHECK(here(s, 1) && !here(s, 2));
    CHECK(!span(s, 2 * PAGE - 1, 2));
    CHECK(!here(s, 11));
    close_store(s);
}

static void better_rank_pushes_out_worse(void)
{
    store_t s = open_store(4);
    keep_rank(s.k, "clip/a/", 2);
    CHECK(fill(s) == 4 && how_many(s, 1, 4) == 4);
    keep_rank(s.k, "clip/b/", 1);
    uint32_t off = 0, n = 0;
    uint8_t *to = NULL;
    CHECK(keep_next(s.k, &off, &n, &to) && off == 5 * PAGE);
    CHECK(how_many(s, 1, 4) == 3);              /* the page taken is out of use at once */
    CHECK(!keep_ready(s.k, "clip/a/"));
    memcpy(to, file + off, n);
    keep_put(s.k, true);
    static const int REST[] = {6, 7, 8};
    const int k = fill(s);
    CHECK(fetched(REST, 3, k));
    CHECK(how_many(s, 5, 8) == 4 && how_many(s, 1, 4) == 0);
    CHECK(keep_ready(s.k, "clip/b/"));
    close_store(s);
}

static void equal_ranks_leave_each_other_alone(void)
{
    store_t s = open_store(4);
    keep_rank(s.k, "clip/a/", 1);
    CHECK(fill(s) == 4);
    keep_rank(s.k, "clip/b/", 1);
    CHECK(fill(s) == 0);
    keep_rank(s.k, "clip/b/", 2);
    CHECK(fill(s) == 0);
    CHECK(how_many(s, 1, 4) == 4 && how_many(s, 5, 8) == 0 && keep_ready(s.k, "clip/a/"));
    close_store(s);
}

static void ranks_can_go_back_and_forth(void)
{
    store_t s = open_store(8);
    keep_rank(s.k, "lean/", 0); keep_rank(s.k, "clip/a/", 1); keep_rank(s.k, "near/", 2);
    fill(s);
    CHECK(keep_ready(s.k, "lean/") && keep_ready(s.k, "clip/a/") && how_many(s, 11, 16) == 2);
    for (int i = 0; i < 5; i++) {
        keep_rank(s.k, "near/", 0);
        CHECK(fill(s) == 4);
        CHECK(keep_ready(s.k, "near/") && keep_ready(s.k, "lean/") && !keep_ready(s.k, "clip/a/"));
        CHECK(how_many(s, 11, 16) == 6 && how_many(s, 9, 10) == 2 && how_many(s, 1, 4) == 0);
        keep_rank(s.k, "near/", 2);
        CHECK(fill(s) == 4);
        CHECK(keep_ready(s.k, "clip/a/") && keep_ready(s.k, "lean/") && !keep_ready(s.k, "near/"));
        CHECK(how_many(s, 1, 4) == 4 && how_many(s, 9, 10) == 2 && how_many(s, 11, 16) == 2);
    }
    /* A rank changed while a page is on its way. */
    keep_rank(s.k, "near/", 0);
    uint32_t off = 0, n = 0;
    uint8_t *to = NULL;
    CHECK(keep_next(s.k, &off, &n, &to));
    keep_rank(s.k, "near/", 2);
    if (to) memcpy(to, file + off, n);
    keep_put(s.k, true);
    fill(s);
    CHECK(keep_ready(s.k, "clip/a/") && keep_ready(s.k, "lean/") && how_many(s, 11, 16) == 2);
    close_store(s);
}

static void ready_means_every_byte(void)
{
    store_t s = open_store(8);
    CHECK(!keep_ready(s.k, "nothing/"));
    keep_rank(s.k, "near/", 0);
    for (int i = 0; i < 6; i++) {
        CHECK(!keep_ready(s.k, "near/"));
        CHECK(fetch(s, true) == 11 + i);
    }
    CHECK(keep_ready(s.k, "near/"));
    close_store(s);

    s = open_store(5);                          /* it does not all fit */
    keep_rank(s.k, "near/", 0);
    CHECK(fill(s) == 5 && !keep_ready(s.k, "near/"));
    close_store(s);

    s = open_store(2);                          /* a group that ends part of the way through a page */
    keep_rank(s.k, "one/", 0);
    CHECK(fetch(s, true) == 17 && !keep_ready(s.k, "one/"));
    CHECK(fetch(s, true) == 18 && keep_ready(s.k, "one/"));
    close_store(s);
}

static void shared_pages_take_the_better_rank(void)
{
    store_t s = open_store(16);
    keep_rank(s.k, "one/", 2); keep_rank(s.k, "clip/a/", 1); keep_rank(s.k, "two/", 0);
    static const int A[] = {18, 19, 1, 2, 3, 4, 17};
    int n = fill(s);
    CHECK(fetched(A, 7, n));
    close_store(s);

    s = open_store(16);
    keep_rank(s.k, "one/", 0); keep_rank(s.k, "clip/a/", 1); keep_rank(s.k, "two/", 2);
    static const int B[] = {17, 18, 1, 2, 3, 4, 19};
    n = fill(s);
    CHECK(fetched(B, 7, n));
    close_store(s);

    s = open_store(16);                         /* a longer prefix is a group inside a group */
    keep_rank(s.k, "clip/", 2); keep_rank(s.k, "lean/", 1); keep_rank(s.k, "clip/b", 0);
    static const int C[] = {5, 6, 7, 8, 9, 10, 1, 2, 3, 4};
    n = fill(s);
    CHECK(fetched(C, 10, n));
    close_store(s);

    s = open_store(2);                          /* and the better rank holds the shared page in memory */
    keep_rank(s.k, "one/", 0); keep_rank(s.k, "two/", 2);
    CHECK(fill(s) == 2);
    keep_rank(s.k, "lean/", 1);
    CHECK(fill(s) == 0 && here(s, 17) && here(s, 18));
    close_store(s);
}

static void unread_pages_are_skipped_after_failure(void)
{
    store_t s = open_store(4);
    keep_rank(s.k, "clip/a/", 0);
    CHECK(fetch(s, false) == 1);
    CHECK(!here(s, 1));
    static const int REST[] = {2, 3, 4};
    const int n = fill(s);
    CHECK(fetched(REST, 3, n));
    CHECK(fill(s) == 0 && !here(s, 1) && !keep_ready(s.k, "clip/a/"));
    keep_rank(s.k, "clip/a/", 1);               /* some rank changes: worth another try */
    CHECK(fetch(s, true) == 1);                 /* and the failed read lost no memory */
    CHECK(keep_ready(s.k, "clip/a/") && how_many(s, 1, 4) == 4);
    close_store(s);
}

static void ready_tracks_shared_pages_during_a_fill(void)
{
    store_t s = open_store(2);
    keep_rank(s.k, "one/", 1);
    CHECK(fill(s) == 2);
    CHECK(keep_ready(s.k, "one/0") && !keep_ready(s.k, "two/0"));
    keep_rank(s.k, "two/", 0);                  /* page 18 is already here */
    uint32_t off, n;
    uint8_t *to;
    CHECK(keep_next(s.k, &off, &n, &to) && off == 19 * PAGE);
    CHECK(!keep_ready(s.k, "one/") && !keep_ready(s.k, "two/"));
    CHECK(!span(s, 19 * PAGE - 1, 2));
    keep_rank(s.k, "two/0", -1);               /* register a group while one page is in flight */
    keep_put(s.k, false);
    for (int i = 0; i < 5; i++) {
        CHECK(keep_rank(s.k, "two/0", -1));
        CHECK(!keep_ready(s.k, "two/0") && fetch(s, true) != 19);
    }
    keep_rank(s.k, "one/", 2);
    CHECK(fetch(s, true) == 19);
    CHECK(keep_ready(s.k, "two/0") && keep_ready(s.k, "two/") && !keep_ready(s.k, "one/0"));
    CHECK(span(s, 19 * PAGE - 1, 2));
    close_store(s);
}

static void demotion_restores_overlapping_ranks(void)
{
    store_t s = open_store(4);
    keep_rank(s.k, "clip/", 2);
    keep_rank(s.k, "clip/b", -1);
    keep_rank(s.k, "clip/b/0", INT_MAX);         /* count this frame without changing its rank */
    keep_rank(s.k, "clip/b/1", 0);
    CHECK(fill(s) == 4 && keep_ready(s.k, "clip/b/0"));
    keep_rank(s.k, "clip/b", 4);
    keep_rank(s.k, "lean/", 3);                /* clip/ still covers all four pages at 2 */
    CHECK(fill(s) == 0 && keep_ready(s.k, "clip/b/0"));
    keep_rank(s.k, "lean/", 1);
    keep_rank(s.k, "clip/a/0", 1);
    CHECK(fill(s) == 3 && keep_ready(s.k, "lean/"));
    CHECK(!keep_ready(s.k, "clip/b/0") && keep_ready(s.k, "clip/b/1"));
    close_store(s);
}

/* Count full, disjoint pages. Real neighbours often share a boundary page. */
static const struct { const char *name; int pages; } groups[] = {
    {"clip/alert", 5}, {"clip/curl", 26}, {"clip/droop", 6}, {"clip/earl", 5}, {"clip/earr", 5},
    {"clip/flop", 28}, {"clip/glance", 9}, {"clip/lie", 19}, {"clip/paw", 25}, {"clip/rub", 13},
    {"clip/shake", 25}, {"clip/sneeze", 12}, {"clip/spin", 32}, {"clip/tilt", 14}, {"clip/treat", 12},
    {"clip/unsure", 5}, {"clip/worried", 6}, {"hang/skid", 40}, {"lean/0", 57}, {"near/back", 32},
    {"near/come", 40}, {"near/lick", 73}, {"near/look", 25}, {"near/sniff", 22}, {"watch/0", 12}
};

static shelf_t shelf;
static void cue(void *ctx, const char *group, int rank)
{
    (void)ctx;
    CHECK(!strcmp(group, "clip/curl"));
    CHECK(keep_rank(shelf.moves, group, rank));
}
static bool ready(void *ctx, const char *group)
{
    (void)ctx;
    return shelf_ready(&shelf, group);
}

static void check_fixed(void)
{
    for (int i = 0; i < npics; i++) {
        if (i == 1 || i == 5 || i == 9) continue;  /* curl, flop, rub */
        CHECK(shelf_ready(&shelf, groups[i].name));
        uint8_t value;
        CHECK(shelf_read(&shelf, pics[i].from, &value, 1) && value == (uint8_t)(pics[i].from / PAGE));
        CHECK(shelf_read(&shelf, pics[i].to - 1, &value, 1) && value == (uint8_t)(pics[i].to / PAGE - 1));
    }
}

static int load_pages(int limit)
{
    int pages = 0;
    uint8_t *to;
    uint32_t off, n;
    while (pages < limit && shelf_next(&shelf, &off, &n, &to)) {
        CHECK(n == PAGE && !(off % PAGE));
        memset(to, (int)(off / PAGE), n);
        shelf_put(&shelf, true);
        pages++;
    }
    return pages;
}

static bool decode(void *ctx, const pak_item_t *it, uint16_t *rgb, uint8_t *alpha)
{
    (void)ctx; (void)rgb;
    memset(alpha, 255, it->w * it->h);
    return true;
}

static void *arena_alloc(size_t n, bool fast)
{
    (void)fast;
    static _Alignas(64) uint8_t arena[16 << 20];
    static size_t used;
    const size_t at = used;
    used += (n + 63) & ~(size_t)63;
    if (used > sizeof arena) abort();
    return arena + at;
}

/* A bad read is tried again; one that never works leaves the rest to be read when needed, and she still visits. */
static void a_failed_read_does_not_stop_her_visits(void)
{
    static shelf_t one;
    static uint8_t pool[4 * PAGE];
    one = (shelf_t){.pool = pool, .count = 2};
    one.home[0] = (home_t){.from = 0, .to = 2 * PAGE, .at = 0, .group = "near/come"};
    one.home[1] = (home_t){.from = 2 * PAGE, .to = 3 * PAGE, .at = 2 * PAGE, .group = "near/sniff"};
    uint32_t off, n;
    uint8_t *to, value;
    CHECK(shelf_next(&one, &off, &n, &to) && off == 0); shelf_put(&one, false);
    CHECK(shelf_next(&one, &off, &n, &to) && off == 0 && to == pool); memset(to, 7, n); shelf_put(&one, true);
    CHECK(!shelf_ready(&one, "near/come"));
    for (int i = 0; i < 3; i++) { CHECK(shelf_next(&one, &off, &n, &to) && off == PAGE); shelf_put(&one, false); }
    CHECK(shelf_ready(&one, "near/come"));
    CHECK(shelf_read(&one, 0, &value, 1) && value == 7);
    CHECK(!shelf_read(&one, PAGE, &value, 1));
    CHECK(shelf_next(&one, &off, &n, &to) && off == 2 * PAGE);
}

static void fixed_homes_and_early_cues(void)
{
    npics = 0;
    int page = 1;
    for (size_t i = 0; i < sizeof groups / sizeof *groups; i++) {
        char name[24];
        snprintf(name, sizeof name, "%s/0", groups[i].name);
        add(name, page * PAGE, (page + groups[i].pages) * PAGE);
        page += groups[i].pages;
    }
    /* Only the directory is read. Each requested page is generated above. */
    open_pack(page * PAGE);
    enum { POOL = 462, FIXED = 481, BELLY = 41 };
    void *books = malloc(keep_size(pak.size, POOL));
    uint8_t *pool = malloc(POOL * PAGE);
    size_t n;
    uint8_t *art = slurp(TEST_DATA "/full.pak", &n);
    lebu_t *l = lebu_create(&(lebu_cfg_t){.cache_bytes = 10 << 20, .seed = 37, .alloc = arena_alloc, .jpeg = decode}, art, n);
    CHECK(l);
    shelf_init(&shelf, l, &pak, books, pool, POOL);
    CHECK(l->cache_bytes == (10 << 20) - (FIXED + BELLY - POOL) * PAGE);
    CHECK(!lebu_cache(l, 10 << 20));   /* the decoder cannot reclaim the shelf */
    CHECK(load_pages(57) == 57 && ready(NULL, "lean/"));
    CHECK(load_pages(36) == 36 && ready(NULL, "clip/tilt") && ready(NULL, "clip/droop"));
    CHECK(load_pages(40) == 40 && ready(NULL, "hang/"));
    CHECK(load_pages(40) == 40 && ready(NULL, "near/come") && !ready(NULL, "near/sniff"));
    CHECK(load_pages(22) == 22 && ready(NULL, "near/sniff"));
    CHECK(load_pages(73) == 73 && ready(NULL, "near/lick") && !ready(NULL, "near/back"));
    CHECK(load_pages(25) == 25 && ready(NULL, "near/look") && !ready(NULL, "near/"));
    CHECK(load_pages(32) == 32 && ready(NULL, "near/"));
    CHECK(load_pages(POOL) == FIXED + BELLY - 325);
    CHECK(ready(NULL, "clip/flop") && ready(NULL, "clip/rub") && !ready(NULL, "clip/curl"));
    check_fixed();

    lebu_shelf(l, &(lebu_shelf_t){cue, ready, NULL});
    lebu_jump(l, LEBU_FREE);
    const lebu_input_t still = {.motion.gravity.y = -1};
    for (int i = 0; i < 20 * 60 && l->mood.now != MOOD_DROOP; i++) lebu_tick(l, &still, 1.f / 60);
    CHECK(l->mood.now == MOOD_DROOP);
    CHECK(load_pages(6 * 1200000 / PAGE) == 26 && ready(NULL, "clip/curl"));
    check_fixed();
    for (int i = 0; i < 25 * 60 && l->place != GP_CURL; i++) lebu_tick(l, &still, 1.f / 60);
    CHECK(l->place == GP_CURL && ready(NULL, "clip/curl"));
    check_fixed();
    lebu_jump(l, LEBU_FREE);
    lebu_visit(l);
    for (int i = 0; i < 60 && !l->visit.on; i++) lebu_tick(l, &still, 1.f / 60);
    CHECK(l->visit.on && ready(NULL, "clip/curl"));
    check_fixed();
    for (int i = 0; i < 900 && l->visit.on; i++) lebu_tick(l, &still, 1.f / 60);
    CHECK(!l->visit.on && !load_pages(POOL));
    check_fixed();
    lebu_jump(l, LEBU_FREE);
    wet_clear(l->wet);
    lebu_input_t hand = still;
    hand.touch = (touch_t){true, 240, 330};
    lebu_tick(l, &hand, 1.f / 60);
    CHECK(load_pages(POOL) == 26 && ready(NULL, "clip/flop") && ready(NULL, "clip/rub"));
    check_fixed();
    lebu_input_t dark = still;
    dark.dark = .1f;
    for (int i = 0; i < 10; i++) lebu_tick(l, &dark, 1.f / 60);
    CHECK(load_pages(POOL) == 26 && ready(NULL, "clip/curl"));
    lebu_play(l, M_FLOP);
    lebu_tick(l, &still, 1.f / 60);
    CHECK(load_pages(POOL) == 26 && ready(NULL, "clip/flop") && ready(NULL, "clip/rub"));
    check_fixed();
    /* The boundary between borrowed and ordinary pages falls inside alert. */
    uint8_t pair[2];
    uint32_t split = pics[0].from + (FIXED + BELLY - POOL - 57) * PAGE;
    CHECK(shelf_read(&shelf, split - 1, pair, 2));
    CHECK(pair[0] == split / PAGE - 1 && pair[1] == split / PAGE);
    free(pool); free(books); free(art);
}

static int compare_names(const void *a, const void *b) { return strcmp(a, b); }

static void spare_room_takes_only_level_views(void)
{
    npics = 0;
    int page = 1;
    for (int yaw = -24; yaw <= 24; yaw++) for (int pitch = -1; pitch <= 1; pitch++) {
        char name[24];
        snprintf(name, sizeof name, "body/%d/%d", yaw, pitch);
        add(name, page * PAGE, (page + 1) * PAGE);
        page++;
    }
    qsort(pics, npics, sizeof *pics, compare_names);
    open_pack(page * PAGE);
    uint8_t *pool = malloc(49 * PAGE);
    void *books = malloc(keep_size(pak.size, 49));
    shelf_init(&shelf, NULL, &pak, books, pool, 49);
    CHECK(load_pages(50) == 49);
    for (int i = 0; i < npics; i++) {
        bool level = !strcmp(strrchr(pics[i].name, '/'), "/0");
        uint8_t value;
        CHECK(shelf_read(&shelf, pics[i].from, &value, 1) == level);
        if (level) CHECK(value == pics[i].from / PAGE);
    }
    free(pool); free(books);
}

static atomic_bool stop;
static store_t shared;
static long reads, torn;
static void *reader(void *arg)
{
    (void)arg;
    static uint8_t dst[3 * PAGE];
    uint32_t seed = 2463534242u;
    while (!atomic_load(&stop)) {
        seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
        const uint32_t n = seed % 4 ? 64 + seed % 4000 : PAGE + seed % (2 * PAGE - 64);
        seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
        const uint32_t off = PAGE + seed % (8 * PAGE - n);
        if (!keep_read(shared.k, off, dst, n)) continue;
        reads++;
        torn += memcmp(dst, file + off, n) != 0;
    }
    return NULL;
}
static double seconds(void)
{
    struct timespec t;
    timespec_get(&t, TIME_UTC);
    return t.tv_sec + t.tv_nsec * 1e-9;
}
static void reader_never_sees_torn_pages(void)
{
    shared = open_store(4);
    atomic_store(&stop, false);
    reads = torn = 0;
    keep_rank(shared.k, "clip/a/", 0); keep_rank(shared.k, "clip/b/", 1);
    fill(shared);
    pthread_t t;
    if (pthread_create(&t, NULL, reader, NULL)) { CHECK(0); close_store(shared); return; }
    long turns = 0;
    for (const double end = seconds() + 2; seconds() < end; turns++) {
        keep_rank(shared.k, "clip/a/", turns & 1 ? 0 : 1);
        keep_rank(shared.k, "clip/b/", turns & 1 ? 1 : 0);
        uint32_t off, n;
        uint8_t *to;
        for (int i = 0; i < 16 && keep_next(shared.k, &off, &n, &to); i++) {
            for (uint32_t at = 0; at < n; at += 4096) {         /* slowly, so that the reader gets in between */
                memcpy(to + at, file + off + at, n - at < 4096 ? n - at : 4096);
                sched_yield();
            }
            keep_put(shared.k, true);
        }
        nanosleep(&(struct timespec){0, 200000}, NULL);
    }
    atomic_store(&stop, true);
    pthread_join(t, NULL);
    CHECK(turns > 20 && reads > 100);
    CHECK(torn == 0);
    close_store(shared);
}

int main(void)
{
    make_pack();
    RUN(fills_by_rank_then_file_order); RUN(reads_across_pages); RUN(a_page_not_here_is_refused);
    RUN(better_rank_pushes_out_worse); RUN(equal_ranks_leave_each_other_alone); RUN(ranks_can_go_back_and_forth);
    RUN(ready_means_every_byte); RUN(shared_pages_take_the_better_rank); RUN(unread_pages_are_skipped_after_failure);
    RUN(ready_tracks_shared_pages_during_a_fill); RUN(demotion_restores_overlapping_ranks);
    RUN(reader_never_sees_torn_pages);
    RUN(a_failed_read_does_not_stop_her_visits);
    RUN(fixed_homes_and_early_cues); RUN(spare_room_takes_only_level_views);
    DONE();
}
