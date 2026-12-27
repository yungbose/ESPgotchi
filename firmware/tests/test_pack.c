#include "pack.h"
#include "pose.h"
#include "lebu.h"
#include "host_jpeg.h"
#include "test.h"

static uint8_t *file;
static size_t size;
static pak_t pack;
static const struct { const char *name; int flags; } items[] = {
    {"body/0/0", PAK_LIVE_TAIL}, {"clip/paw/12", PAK_LIVE_TAIL},
    {"clip/tilt/1", PAK_HEAD_ONLY | PAK_LIVE_TAIL}, {"hold/back/6", 0},
    {"lean/-3/1", PAK_LIVE_TAIL}, {"shadow", PAK_RAW},
    {"snd/tap", PAK_RAW}, {"tail/-8/0", 0},
};
#define COUNT (sizeof items / sizeof items[0])

static void finds_every_name(void)
{
    CHECK(size < 40000 && pack.size == size && pack.count == COUNT);
    for (unsigned i = 0; i < COUNT; i++) {
        pak_item_t a;
        if (!pak_find(&pack, items[i].name, &a)) { CHECK(0); continue; }
        CHECK(a.flags == items[i].flags);
        CHECK(a.rgb_n && a.rgb + a.rgb_n <= file + size && (a.rgb - file) % 64 == 0);
        if (a.flags == PAK_RAW) {
            CHECK(!a.alpha && !a.alpha_n);
            if (!strcmp(items[i].name, "shadow")) CHECK(a.rgb_n == 120 * 120);
            else CHECK(a.rgb_n == 4 && !memcmp(a.rgb, "\1\0\xff\xff", 4));
        } else {
            CHECK(a.alpha_n && a.alpha + a.alpha_n <= file + size && (a.alpha - file) % 64 == 0);
        }
    }
}

static void missing_name_is_false(void)
{
    pak_item_t a;
    CHECK(!pak_find(&pack, "", &a));
    CHECK(!pak_find(&pack, "body/0", &a));
    CHECK(!pak_find(&pack, "clip/tilt/10", &a));
    CHECK(!pak_find(&pack, "tail/8/0", &a));
}

static void joints_come_back(void)
{
    for (unsigned i = 0; i < COUNT; i++) {
        pak_item_t a;
        if (!pak_find(&pack, items[i].name, &a)) { CHECK(0); continue; }
        if (strncmp(items[i].name, "clip/", 5) && strncmp(items[i].name, "hold/", 5)) {
            CHECK(!a.joints);
            continue;
        }
        CHECK(a.joints);
        if (!a.joints) continue;
        CHECK(a.joints[0] == -125 && a.joints[1] == 50 && a.joints[2] == 321);
        for (int j = 3; j < POSE_INTS; j++) CHECK(a.joints[j] == (j - 16) * 17);
    }
}

static void corrupt_byte_is_refused(void)
{
    pak_t p;
    uint32_t seed = 12345;
    for (int i = 0; i < 200; i++) {
        seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
        size_t k = seed % size;
        file[k] ^= 0x80;
        CHECK(!pak_open(&p, file, size));
        file[k] ^= 0x80;
    }
}

static void truncated_file_is_refused(void)
{
    pak_t p;
    for (size_t n = 0; n < size; n++) CHECK(!pak_open(&p, file, n));
}

static uint32_t crc32(uint32_t crc, const uint8_t *data, size_t n)
{
    crc = ~crc;
    for (size_t j = 0; j < n; j++) {
        crc ^= data[j];
        for (int b = 0; b < 8; b++) crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0);
    }
    return ~crc;
}

static void checksums(void)
{
    uint32_t crc = crc32(0, file + 32, size - 32);
    memcpy(file + 16, &crc, 4);
    crc = crc32(crc32(0, file, 20), file + 32, COUNT * 112);
    memcpy(file + 20, &crc, 4);
}

/* Give malformed entries a valid checksum to exercise the bounds and ordering checks. */
static void bad_directory_is_refused(void)
{
    pak_t p;
    const struct { int offset; uint32_t value; } edits[] = {
        {0, 0}, {4, 2}, {8, UINT32_MAX}, {32, 0x7a7a7a7a},
        {32 + 32, 64}, {32 + 36, UINT32_MAX},
        {32 + 40, 0xffffffc0}, {32 + 44, UINT32_MAX},
    };
    for (unsigned i = 0; i < sizeof edits / sizeof edits[0]; i++) {
        uint8_t *field = file + edits[i].offset;
        uint8_t saved[4];
        memcpy(saved, field, 4);
        memcpy(field, &edits[i].value, 4);
        checksums();
        CHECK(!pak_open(&p, file, size));
        memcpy(field, saved, 4);
        checksums();
    }
}

static void every_picture_is_16_aligned_and_on_screen(void)
{
    for (unsigned i = 0; i < COUNT; i++) {
        pak_item_t a;
        if (!pak_find(&pack, items[i].name, &a)) { CHECK(0); continue; }
        if (a.flags & PAK_RAW) continue;
        CHECK(((a.x | a.y | a.w | a.h) & 15) == 0);
        CHECK(a.x >= 0 && a.y >= 0 && a.w > 0 && a.h > 0);
        CHECK(a.x + a.w <= 480 && a.y + a.h <= 480);
        if (a.flags & PAK_HEAD_ONLY) { /* Includes the ear that disappeared. */
            CHECK(a.x == 64 && a.y == 80 && a.w == 64 && a.h == 64);
        }
        if (!strcmp(items[i].name, "tail/-8/0"))
            CHECK(a.x == 416 && a.y == 416 && a.w == 64 && a.h == 64);
    }
}

static bool baseline(const uint8_t *data, size_t n, int w, int h, int channels)
{
    if (n < 4 || data[0] != 0xff || data[1] != 0xd8) return false;
    for (size_t i = 2; i + 4 <= n; ) {
        int marker = data[i + 1], len = data[i + 2] * 256 + data[i + 3];
        if (data[i] != 0xff || len < 2 || i + 2 + len > n) return false;
        if (marker == 0xc0) {
            const uint8_t *s = data + i + 4;
            return len == 8 + 3 * channels && s[0] == 8 && s[1] * 256 + s[2] == h &&
                   s[3] * 256 + s[4] == w && s[5] == channels &&
                   (channels == 1 || (s[7] == 0x22 && s[10] == 0x11 && s[13] == 0x11));
        }
        if (marker == 0xc2 || marker == 0xda) return false;
        i += 2 + len;
    }
    return false;
}

static void jpegs_are_baseline(void)
{
    for (unsigned i = 0; i < COUNT; i++) {
        pak_item_t a;
        if (!pak_find(&pack, items[i].name, &a)) { CHECK(0); continue; }
        if (a.flags & PAK_RAW) continue;
        CHECK(baseline(a.rgb, a.rgb_n, a.w, a.h, 3));
        CHECK(baseline(a.alpha, a.alpha_n, a.w, a.h, 1));
    }
}

typedef struct {
    const uint8_t *data;
    size_t size, read, fail_at;
    uint32_t watch;
    bool seen;
} reader_t;

static bool read_at(void *ctx, uint32_t off, void *dst, uint32_t n)
{
    reader_t *r = ctx;
    if (off > r->size || n > r->size - off) return false;
    if (r->fail_at && off + n > r->fail_at) {
        if (off < r->fail_at) memcpy(dst, r->data + off, r->fail_at - off);
        return false;
    }
    memcpy(dst, r->data + off, n);
    if (off == r->watch) r->seen = true;
    r->read += n;
    return true;
}

static _Alignas(64) uint8_t dir[32 + COUNT * 112];

static void same_names_bytes_and_joints(void)
{
    reader_t r = {.data = file, .size = size};
    pak_t p;
    CHECK(pak_dir_bytes(file) == sizeof dir);
    CHECK(!pak_open_file(&p, read_at, &r, size, dir, sizeof dir - 1));
    r.read = 0;
    CHECK(pak_open_file(&p, read_at, &r, size, dir, sizeof dir));
    CHECK(r.read == sizeof dir && p.count == COUNT);
    uint8_t a[14400], b[14400];
    for (unsigned i = 0; i < COUNT; i++) {
        pak_item_t m, f;
        if (!pak_find(&pack, items[i].name, &m) || !pak_find(&p, items[i].name, &f)) { CHECK(0); continue; }
        CHECK(!f.rgb && !f.alpha && m.flags == f.flags);
        CHECK(f.rgb_off == m.rgb - file && f.rgb_n == m.rgb_n);
        CHECK(f.alpha_off == m.alpha_off && f.alpha_n == m.alpha_n);
        CHECK(!!f.joints == !!m.joints);
        if (m.joints) {
            CHECK((const uint8_t *)f.joints == dir + ((const uint8_t *)m.joints - file));
            CHECK(!memcmp(f.joints, m.joints, 2 * POSE_INTS));
        }
        for (int alpha = 0; alpha <= !!m.alpha; alpha++) {
            size_t n = alpha ? m.alpha_n : m.rgb_n;
            CHECK(pak_load(&pack, &m, alpha, a) && pak_load(&p, &f, alpha, b));
            CHECK(!memcmp(a, b, n) && !memcmp(b, alpha ? m.alpha : m.rgb, n));
        }
    }
}

static void bad_file_falls_back(void)
{
    reader_t r = {.data = file, .size = size};
    pak_t p, f;
    pak_open_best(&p, &pack, NULL);
    CHECK(p.base == file && !p.read);
    for (int i = 0; i < 7; i++) {
        uint8_t saved[sizeof dir];
        memcpy(saved, file, sizeof dir);
        size_t n = size;
        r.fail_at = 0;
        switch (i) {
        case 0: n--; break;
        case 1: file[32+48] ^= 1; break;
        case 2: file[4] = 0; checksums(); break;
        case 3: file[16] ^= 1; break;
        case 4: r.fail_at = sizeof dir - 1; break;
        case 5: file[20] ^= 1; CHECK(!pak_open(&p, file, size)); break;
        case 6: file[32+7] = '1'; checksums(); break;  /* valid, but missing body/0/0 */
        }
        bool ok = pak_open_file(&f, read_at, &r, n, dir, sizeof dir);
        CHECK(ok == (i == 6));
        memcpy(file, saved, sizeof dir);
        pak_open_best(&p, &pack, &f);
        CHECK(p.base == file && !p.read);
        pak_item_t it;
        CHECK(pak_find(&p, "body/0/0", &it) && it.rgb);
    }
}

static void partial_picture_never_ready(void)
{
    reader_t r = {.data = file, .size = size};
    pak_t p;
    pak_item_t it;
    CHECK(pak_open_file(&p, read_at, &r, size, dir, sizeof dir));
    CHECK(pak_find(&p, "body/0/0", &it));
    r.fail_at = it.alpha_off + it.alpha_n / 2;
    uint8_t buf[4096];
    CHECK(!pak_load(&p, &it, true, buf));
    int decoded = 0;
    void *mem = aligned_alloc(64, sprites_size(1 << 20));
    CHECK(!sprites_init(mem, 32768, &p, fake_jpeg, &decoded)); /* no room left for output */
    sprites_t *c = sprites_init(mem, 1 << 20, &p, fake_jpeg, &decoded);
    CHECK(!sprites_get(c, "body/0/0"));
    CHECK(sprites_work(c));
    CHECK(!sprites_get(c, "body/0/0") && !decoded);
    r.fail_at = 0;
    CHECK(sprites_work(c) && sprites_get(c, "body/0/0") && decoded == 1);
    free(mem);
}

/* keep.h keeps pages of the file in memory by the stretch each group takes up. */
static void a_span_holds_one_group(void)
{
    reader_t r = {.data = file, .size = size};
    pak_t p;
    CHECK(pak_open_file(&p, read_at, &r, size, dir, sizeof dir));
    uint32_t from, to;
    CHECK(!pak_span(&p, "nothing/", &from, &to));
    CHECK(!pak_span(&p, "shadow", &from, &to));                         /* raw: not a picture */
    CHECK(!pak_span(&p, "clip/paw/12/and/much/longer", &from, &to));
    CHECK(pak_span(&p, "clip/", &from, &to) && from < to && to <= size);
    pak_item_t in, also, out;
    CHECK(pak_find(&p, "clip/paw/12", &in) && pak_find(&p, "clip/tilt/1", &also) && pak_find(&p, "body/0/0", &out));
    CHECK(from == in.rgb_off && to == also.alpha_off + also.alpha_n);   /* from the first byte of the first to the last of the last */
    CHECK(out.rgb_off + out.rgb_n <= from || out.rgb_off >= to);
}

static void grids(const pak_t *p, bool full)
{
    pak_grid_t g;
    CHECK(pak_grid(p, "body", &g) && g.yaw_step == (full ? 1 : 2) && g.pitch_step == (full ? 4 : 8));
    CHECK(pak_grid(p, "lean", &g) && g.sides == (full ? 15 : 9) && g.heights == (full ? 5 : 3));
    CHECK(pak_grid(p, "hold", &g) && g.yaw_step == (full ? 2 : 6));
    CHECK(pak_grid(p, "tail", &g) && g.yaw_step == (full ? 2 : 6));
    const struct { const char *name; int frames; } clips[] = {
        {"tilt",18}, {"earl",6}, {"earr",6}, {"sneeze",18}, {"treat",16}, {"glance",12},
        {"paw",24}, {"spin",32}, {"lie",18}, {"flop",26}, {"rub",12}, {"curl",32}
    };
    for (size_t i = 0; i < sizeof clips / sizeof clips[0]; i++) {
        char name[24];
        snprintf(name, sizeof name, "clip/%s", clips[i].name);
        CHECK(pak_grid(p, name, &g) && g.frames == clips[i].frames * (full ? 3 : 2) / 2 && g.fps == (full ? 30 : 20));
    }
    CHECK(!pak_grid(p, "clip/ear", &g));
}

static _Alignas(64) uint8_t arena[4 << 20];
static size_t used;
static void *alloc_test(size_t n, bool fast)
{
    (void)fast;
    size_t at = used;
    used += (n + 63) & ~(size_t)63;
    if (used > sizeof arena) abort();
    return arena + at;
}

static bool decode(void *ctx, const pak_item_t *it, uint16_t *rgb, uint8_t *alpha)
{
    CHECK(it->rgb && it->alpha);
    CHECK(!((uintptr_t)it->rgb % 64) && !((uintptr_t)it->alpha % 64));
    CHECK(baseline(it->rgb, it->rgb_n, it->w, it->h, 3));
    CHECK(baseline(it->alpha, it->alpha_n, it->w, it->h, 1));
    return fake_jpeg(ctx, it, rgb, alpha);
}

static void full_pack_plays_with_core_raw_items(void)
{
    size_t n, m;
    uint8_t *core = slurp(TEST_DATA "/states.pak", &n);
    uint8_t *full = slurp(TEST_DATA "/full.pak", &m);
    size_t bytes = pak_dir_bytes(full);
    void *directory = malloc(bytes);
    pak_t f, p;
    reader_t r = {.data = full, .size = m};
    CHECK(pak_open(&p, core, n));
    grids(&p, false);
    CHECK(pak_open_file(&f, read_at, &r, m, directory, bytes));
    grids(&f, true);
    int decoded = 0;
    lebu_cfg_t cfg = {.cache_bytes = 512 << 10, .jpeg = decode, .jpeg_ctx = &decoded, .alloc = alloc_test};
    lebu_t *l = lebu_create(&cfg, core, n);
    CHECK(l && lebu_use_file(l, &f));
    const pak_t *chosen = lebu_pak(l);
    CHECK(chosen->read == read_at);
    const char *raw[] = {"blocks", "hair", "shadow", "snd/bark"};
    for (int i = 0; i < 4; i++) {
        pak_item_t a, b;
        CHECK(pak_find(&p, raw[i], &a) && pak_find(chosen, raw[i], &b) && b.rgb == a.rgb);
    }
    pak_item_t it;
    CHECK(pak_find(chosen, "body/23/2", &it) && !it.rgb);
    r.watch = it.rgb_off;
    r.seen = false;
    lebu_jump(l, LEBU_FREE);
    const lebu_input_t tilted = {.motion.gravity.y = -1, .motion.tilt = {-.96f, 1}};
    for (int i = 0; i < 40; i++) lebu_tick(l, &tilted, 1.f/60);
    CHECK(r.seen);
    /* Stroked hard towards the top right, she reaches the full lean of the finer grid. */
    CHECK(pak_find(chosen, "lean/7/2", &it));
    r.watch = it.rgb_off;
    r.seen = false;
    lebu_input_t hand = {.motion.gravity.y = -1, .touch = {true, 240, 200}};
    for (int i = 0; i < 90; i++) {
        lebu_tick(l, &hand, 1.f/60);
        if (hand.touch.x < 345) { hand.touch.x += 3; hand.touch.y -= 2.4f; }
    }
    CHECK(r.seen);
    hand.touch.down = false;
    for (int i = 0; i < 90; i++) lebu_tick(l, &hand, 1.f/60);
    lebu_play(l, M_SPIN);
    const lebu_input_t idle = {.motion.gravity.y = -1};
    for (int i = 0; i < 30 && !lebu_info(l).move; i++) lebu_tick(l, &idle, 1.f/60);
    for (int i = 0; i < 20; i++) lebu_tick(l, &idle, 1.f/60);
    CHECK(decoded && lebu_info(l).move == M_SPIN && lebu_info(l).frame == 10);
    r.fail_at = bytes;
    for (int i = 0; i < 10; i++) lebu_tick(l, &idle, 1.f/60);
    CHECK(!lebu_pak(l)->read && lebu_info(l).frame == 10);
    free(directory);
    free(full);
    free(core);
}

/* A file whose every name is in order, and whose checksums hold, can still lack a picture she would wait for. */
static void a_hole_in_a_grid_is_refused(void)
{
    static const char *const gone[] = {"body/23/2", "lean/7/2", "hold/back/8", "tail/8/8", "clip/spin/47"};
    size_t n, m;
    uint8_t *core = slurp(TEST_DATA "/states.pak", &n), *full = slurp(TEST_DATA "/full.pak", &m);
    const size_t bytes = pak_dir_bytes(full);
    void *directory = malloc(bytes);
    pak_t p, f, best;
    reader_t r = {.data = full, .size = m};
    CHECK(pak_open(&p, core, n));
    for (int i = -1; i < 5; i++) {
        uint8_t *e = NULL;
        if (i >= 0) {
            for (e = full + 32; e < full + bytes && strcmp((char *)e, gone[i]); e += 112) { }
            CHECK(e < full + bytes);
            e[strlen(gone[i]) - 1]++;
        }
        const uint32_t check = crc32(crc32(0, full, 20), full + 32, bytes - 32);
        memcpy(full + 20, &check, 4);
        const bool whole = i < 0;
        CHECK(pak_open_file(&f, read_at, &r, m, directory, bytes));
        pak_open_best(&best, &p, &f);
        CHECK(!!best.read == whole);
        if (e) e[strlen(gone[i]) - 1]--;
    }
    free(directory); free(full); free(core);
}

/* With room for one picture, the one on show could never be replaced. */
static void a_small_cache_keeps_the_core_pictures(void)
{
    size_t n, m;
    uint8_t *core = slurp(TEST_DATA "/states.pak", &n), *full = slurp(TEST_DATA "/full.pak", &m);
    const size_t bytes = pak_dir_bytes(full);
    void *directory = malloc(bytes);
    pak_t f;
    reader_t r = {.data = full, .size = m};
    CHECK(pak_open_file(&f, read_at, &r, m, directory, bytes));
    for (int k = 0; k < 2; k++) {
        used = 0;
        int decoded = 0;
        lebu_cfg_t cfg = {.cache_bytes = k ? 512 << 10 : 64 << 10, .jpeg = decode, .jpeg_ctx = &decoded, .alloc = alloc_test};
        lebu_t *l = lebu_create(&cfg, core, n);
        CHECK(l && lebu_use_file(l, &f) == !!k && !!lebu_pak(l)->read == !!k);
    }
    free(directory); free(full); free(core);
}

/* The larger pack, opened as the device opens it. */
typedef struct { uint8_t *data; size_t n, bytes; void *directory; reader_t r; pak_t p; } full_t;
static void open_full(full_t *f)
{
    f->data = slurp(TEST_DATA "/full.pak", &f->n);
    f->bytes = pak_dir_bytes(f->data);
    f->directory = malloc(f->bytes);
    f->r = (reader_t){.data = f->data, .size = f->n};
    CHECK(pak_open_file(&f->p, read_at, &f->r, f->n, f->directory, f->bytes));
}
static void close_full(full_t *f) { free(f->directory); free(f->data); }

/* Renames one picture, without spoiling the order, and reads the directory again. */
static void rename_in(full_t *f, const char *from, const char *to)
{
    uint8_t *e = f->data + 32;
    while (e < f->data + f->bytes && strcmp((char *)e, from)) e += 112;
    CHECK(e < f->data + f->bytes);
    if (e == f->data + f->bytes) return;
    memcpy(e, to, strlen(to) + 1);
    const uint32_t check = crc32(crc32(0, f->data, 20), f->data + 32, f->bytes - 32);
    memcpy(f->data + 20, &check, 4);
    CHECK(pak_open_file(&f->p, read_at, &f->r, f->n, f->directory, f->bytes));
}

static void near_and_hang_are_clips(void)
{
    static const struct { const char *name; int frames; } clips[] = {
        {"near/come",6}, {"near/sniff",4}, {"near/lick",5}, {"near/look",3}, {"near/back",6},
        {"hang/skid",4}, {"hang/climb",4}, {"hang/peek",4}, {"hang/dangle",4},
        {"clip/alert",3}, {"clip/unsure",3}, {"clip/worried",3}, {"clip/droop",3}, {"clip/shake",6},
    };
    full_t f;
    open_full(&f);
    pak_grid_t g;
    for (size_t i = 0; i < sizeof clips / sizeof clips[0]; i++)
        CHECK(pak_grid(&f.p, clips[i].name, &g) && g.frames == clips[i].frames && g.fps == 30);
    CHECK(!pak_grid(&f.p, "near", &g) && !pak_grid(&f.p, "near/li", &g) && !pak_grid(&f.p, "hang/fall", &g));
    pak_item_t it;
    CHECK(pak_find(&f.p, "near/lick/4", &it) && it.flags == 0 && it.alpha_n && it.joints);
    CHECK(pak_find(&f.p, "hang/peek/3", &it) && it.flags == 0 && it.joints && it.joints[1] == 30);
    CHECK(pak_find(&f.p, "clip/shake/5", &it) && it.flags == 0);
    CHECK(pak_find(&f.p, "clip/worried/2", &it) && it.flags == (PAK_HEAD_ONLY | PAK_LIVE_TAIL));
    rename_in(&f, "near/lick/4", "near/lick/5");
    CHECK(!pak_grid(&f.p, "near/lick", &g));
    close_full(&f);
}

static void a_clip_needs_its_contact_or_pose_numbers(void)
{
    full_t f;
    open_full(&f);
    const char *groups[] = {"near/lick", "hang/peek"};
    for (int i = 0; i < 2; i++) {
        char name[24];
        snprintf(name, sizeof name, "%s/1", groups[i]);
        uint8_t *e = f.data + 32;
        while (e < f.data + f.bytes && strcmp((char *)e, name)) e += 112;
        CHECK(e < f.data + f.bytes);
        if (e == f.data + f.bytes) break;
        e[109] = 0;
        const uint32_t check = crc32(crc32(0, f.data, 20), f.data + 32, f.bytes - 32);
        memcpy(f.data + 20, &check, 4);
        CHECK(pak_open_file(&f.p, read_at, &f.r, f.n, f.directory, f.bytes));
        pak_grid_t g;
        CHECK(!pak_grid(&f.p, groups[i], &g));
        CHECK(pak_grid(&f.p, "clip/tilt", &g));
    }
    close_full(&f);
}

static void watch_is_a_grid(void)
{
    full_t f;
    open_full(&f);
    pak_grid_t g;
    CHECK(pak_grid(&f.p, "watch", &g) && g.sides == 3 && g.heights == 3 && !g.frames);
    pak_item_t it;
    CHECK(pak_find(&f.p, "watch/-1/1", &it) && it.flags == (PAK_HEAD_ONLY | PAK_LIVE_TAIL));
    rename_in(&f, "watch/1/1", "watch/1/2");
    CHECK(!pak_grid(&f.p, "watch", &g));
    close_full(&f);
}

static void a_file_may_hold_more_than_the_core(void)
{
    size_t n;
    uint8_t *core = slurp(TEST_DATA "/states.pak", &n);
    full_t f;
    open_full(&f);
    pak_t p, best;
    CHECK(pak_open(&p, core, n));
    pak_item_t it;
    const char *extra[] = {"near/come/0", "hang/peek/0", "watch/0/0", "clip/shake/0", "clip/alert/0"};
    pak_open_best(&best, &p, &f.p);
    CHECK(best.read == read_at);
    for (int i = 0; i < 5; i++) CHECK(!pak_find(&p, extra[i], &it) && pak_find(&best, extra[i], &it));
    free(core);
    close_full(&f);
}

static void near_numbers_survive_packing(void)
{
    full_t f;
    open_full(&f);
    pak_item_t it;
    if (pak_find(&f.p, "near/lick/2", &it) && it.joints) {
        static const int16_t want[POSE_INTS] = {240, 236, 34, 26, -1571, 1000, 150, 400, 42, 1000, 330, 400, 42, 1000,
                                                240, 230, 60, 0, 240, 212};
        CHECK(!memcmp(it.joints, want, sizeof want));
    } else CHECK(0);
    if (pak_find(&f.p, "near/come/0", &it) && it.joints)          /* held within int16, not wrapped */
        CHECK(it.joints[0] == 32767 && it.joints[1] == -32768 && it.joints[9] == 0);
    else CHECK(0);
    close_full(&f);
}

int main(void)
{
    file = slurp(TEST_DATA "/mini.pak", &size);
    if (!pak_open(&pack, file, size)) { puts("mini.pak refused"); free(file); return 1; }
    RUN(finds_every_name); RUN(missing_name_is_false); RUN(joints_come_back);
    RUN(corrupt_byte_is_refused); RUN(truncated_file_is_refused); RUN(bad_directory_is_refused);
    RUN(every_picture_is_16_aligned_and_on_screen); RUN(jpegs_are_baseline);
    RUN(same_names_bytes_and_joints); RUN(bad_file_falls_back);
    RUN(partial_picture_never_ready); RUN(full_pack_plays_with_core_raw_items);
    RUN(a_span_holds_one_group);
    RUN(a_hole_in_a_grid_is_refused); RUN(a_small_cache_keeps_the_core_pictures);
    RUN(near_and_hang_are_clips); RUN(watch_is_a_grid); RUN(a_file_may_hold_more_than_the_core); RUN(near_numbers_survive_packing);
    RUN(a_clip_needs_its_contact_or_pose_numbers);
    free(file);
    DONE();
}
