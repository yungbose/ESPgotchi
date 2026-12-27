#include "sprites.h"
#include "test.h"

#define TESTS \
    RUN(nearest_first); \
    RUN(solid_runs_match_the_pixel_scan); \
    RUN(reused_memory_never_aliases_an_old_picture); \
    RUN(this_tick_and_last_tick_are_protected); \
    RUN(full_cache_returns_null); \
    RUN(a_picture_that_never_decodes_is_given_up); \
    RUN(two_bands_equal_one); \
    RUN(scale_one_no_shear); \
    RUN(skip_box_is_exact); \
    RUN(skip_box_scales_with_picture);

static pak_t pak;
static sprites_t *cache;
static void *memory;
static char names[75][24];
static uint16_t whole[480*480], bands[480*480];

static bool pattern(void *ctx, const pak_item_t *it, uint16_t *rgb, uint8_t *a)
{
    (void)ctx;
    unsigned tag = (it->rgb - pak.base)/64;
    for (int i = 0; i < it->w*it->h; i++) {
        rgb[i] = tag + i;
        a[i] = (uint8_t)(tag ^ i);
    }
    return true;
}

static void check_picture(const picture_t *p, int id)
{
    pak_item_t it;
    CHECK(p && pak_find(&pak, names[id], &it));
    if (!p || t_here) return;
    CHECK(p->it.rgb == it.rgb);
    unsigned tag = (it.rgb - pak.base)/64;
    for (int i = 0; i < it.w*it.h; i++) {
        CHECK(p->rgb[i] == (uint16_t)(tag+i));
        CHECK(p->alpha[i] == (uint8_t)(tag ^ i));
    }
}

static void reset(void)
{
    size_t bytes = 128 * 1024;
    free(memory);
    if (posix_memalign(&memory, 64, sprites_size(bytes))) abort();
    cache = sprites_init(memory, bytes, &pak, pattern, NULL);
    if (!cache) abort();
    sprites_begin(cache);
}

static const picture_t *load(int id)
{
    const picture_t *p = sprites_get(cache, names[id]);
    if (p) return p;
    for (int k = 0; k < 10 && sprites_work(cache); k++) {}
    return sprites_get(cache, names[id]);
}

static void nearest_first(void)
{
    reset();
    /* Yesterday's urgent picture is gone. The next two are in reverse slot order. */
    CHECK(!sprites_get(cache, names[0]));
    sprites_want(cache, names[2]);
    sprites_want(cache, names[1]);
    sprites_begin(cache);
    sprites_want(cache, names[1]);
    sprites_want(cache, names[2]);
    sprites_want(cache, names[1]);
    CHECK(sprites_work(cache));
    check_picture(sprites_get(cache, names[1]), 1);
    CHECK(sprites_work(cache));
    check_picture(sprites_get(cache, names[2]), 2);
    CHECK(!sprites_work(cache));
}

static bool varied_alpha(void *ctx, const pak_item_t *it, uint16_t *rgb, uint8_t *a)
{
    (void)rgb;
    unsigned seed = *(unsigned *)ctx;
    for (int y = 0; y < it->h; y++) {
        for (int x = 0; x < it->w; x++) {
            seed = seed * 1664525u + 1013904223u;
            a[x] = y == 0 ? 255 : y == 1 ? 0 : y == 2 ? (x % 8 < 5 ? 250 : 249)
                 : (seed >> 28) < (unsigned)(y % 16) ? 255 : (uint8_t)(seed >> 16);
        }
        a += it->w;
    }
    return true;
}

static void solid_runs_match_the_pixel_scan(void)
{
    reset();
    unsigned seed = 0;
    cache = sprites_init(memory, 128 * 1024, &pak, varied_alpha, &seed);
    for (; seed < 75; seed++) {
        sprites_begin(cache);
        const picture_t *p = load((int)seed);
        CHECK(p);
        if (!p) return;
        for (int y = 0; y < p->it.h; y++) {
            const uint8_t *a = p->alpha + y * p->it.w;
            int from = 0, best = 0, run = 0;
            for (int x = 0; x < p->it.w; x++) {
                run = a[x] > 249 ? run + 1 : 0;
                if (run > best) { best = run; from = x + 1 - run; }
            }
            CHECK(p->solid[y][0] == from && p->solid[y][1] == from + best);
        }
    }
}

static void reused_memory_never_aliases_an_old_picture(void)
{
    reset();
    for (int j = 0; j < 150; j++) {
        sprites_begin(cache);
        int id = j%75;
        check_picture(load(id), id);
        /* Probe an old key only after newer decodes have overwritten its slot. */
        if (j >= 5) {
            int old = (j-5)%75;
            const picture_t *p = sprites_get(cache, names[old]);
            if (p) check_picture(p, old);
        }
    }
}

static void this_tick_and_last_tick_are_protected(void)
{
    reset();
    const picture_t *first = load(0);
    check_picture(first, 0);
    sprites_begin(cache);
    const picture_t *now = load(1);
    for (int j = 2; j < 12; j++) {
        sprites_want(cache, names[j]);
        sprites_work(cache);
    }
    check_picture(first, 0);
    check_picture(now, 1);
    CHECK(sprites_get(cache, names[0]) == first);
    CHECK(sprites_get(cache, names[1]) == now);
}

static void full_cache_returns_null(void)
{
    reset();
    const picture_t *held[75];
    int n = 0;
    while (n < 75 && (held[n] = load(n))) n++;
    CHECK(n > 1 && n < 75);
    if (n == 75) return;
    CHECK(load(n) == NULL);
    for (int j = 0; j < n; j++) check_picture(held[j], j);
    sprites_begin(cache);
    CHECK(load(n) == NULL);
    sprites_begin(cache);
    check_picture(load(n), n);
}

static uint16_t rgb[48*64];
static uint8_t alpha[48*64];
static const picture_t tile = {.it = {.x = 208, .y = 192, .w = 48, .h = 64}, .rgb = rgb, .alpha = alpha};
static const int16_t skip[] = {211, 199, 234, 232};

/* The chip's decoder takes a tenth of a second to give up on a picture it cannot read. Asking again for ever starves the rest. */
static int tries;
static bool first_never_works(void *ctx, const pak_item_t *it, uint16_t *rgb, uint8_t *a)
{
    pak_item_t bad;
    if (pak_find(&pak, names[0], &bad) && bad.rgb == it->rgb) { tries++; return false; }
    return pattern(ctx, it, rgb, a);
}
static void a_picture_that_never_decodes_is_given_up(void)
{
    reset();
    cache = sprites_init(memory, 128 * 1024, &pak, first_never_works, NULL);
    tries = 0;
    for (int f = 0; f < 50; f++) { sprites_begin(cache); CHECK(!load(0)); check_picture(load(1), 1); }
    CHECK(tries == 2);
}

static void two_bands_equal_one(void)
{
    for (int i = 0; i < 48*64; i++) alpha[i] = (uint8_t)i;
    xform_t tr = {240, 220, .94f, 1.16f, -.21f, 4.5f, -3.8f, NULL};
    surf_t s = {whole, 480, 480, 0, 480};
    sprite_draw(&s, &tile, &tr, .83f, skip, NULL);
    s.px = bands;
    s.y1 = 217;
    sprite_draw(&s, &tile, &tr, .83f, skip, NULL);
    for (int p = 217*480; p < 480*480; p++) CHECK(!bands[p]);
    s.y0 = 217;
    s.y1 = 480;
    sprite_draw(&s, &tile, &tr, .83f, skip, NULL);
    CHECK(!memcmp(whole, bands, sizeof whole));
    CHECK(whole[241*480+240] != 0);
}

static void exact_pixels(const int16_t *omit)
{
    memset(whole, 0xaa, sizeof whole);
    memset(alpha, 255, sizeof alpha);
    surf_t s = {whole, 480, 480, 0, 480};
    sprite_draw(&s, &tile, &XFORM_NONE, 1, omit, NULL);
    for (int y = 0; y < 480; y++) for (int x = 0; x < 480; x++) {
        bool inside = x >= 208 && x < 256 && y >= 192 && y < 256;
        bool excluded = omit && x >= omit[0] && y >= omit[1] && x < omit[2] && y < omit[3];
        uint16_t expected = inside && !excluded ? rgb[(y-192)*48+x-208] : 0xaaaa;
        CHECK(whole[y*480+x] == expected);
    }
}

static void scale_one_no_shear(void) { exact_pixels(NULL); }
static void skip_box_is_exact(void) { exact_pixels(skip); }

static void skip_box_scales_with_picture(void)
{
    memset(whole, 0xaa, sizeof whole);
    memset(alpha, 255, sizeof alpha);
    surf_t s = {whole, 480, 480, 0, 480};
    xform_t twice = {208,192,2,2,0,0,0, NULL};
    sprite_draw(&s, &tile, &twice, 1, skip, NULL);
    for (int y = 192; y < 320; y++) for (int x = 208; x < 304; x++) {
        int u = (x-208)/2, v = (y-192)/2;
        bool excluded = u >= 3 && u < 26 && v >= 7 && v < 40;
        CHECK(whole[y*480+x] == (excluded ? 0xaaaa : rgb[v*48+u]));
    }
}

#include "lcd.h"
/* Leaving out what a solid body will cover must not change a single pixel. */
static void hiding_changes_nothing(void)
{
    enum { W = 192, H = 256 };
    static uint16_t rgb[W * H], one[480 * 480], two[480 * 480];
    static uint8_t a[W * H];
    static int16_t solid[H][2], hide[480][2];
    for (int y = 0; y < H; y++) {
        int l = 20 + (y * 7) % 31, r = W - 15 - (y * 11) % 43;
        solid[y][0] = (int16_t)l; solid[y][1] = (int16_t)r;
        for (int x = 0; x < W; x++) { rgb[y * W + x] = (uint16_t)(x * 331 + y * 77); a[y * W + x] = x >= l && x < r ? 255 : (x * y) % 250; }
    }
    picture_t p = {{.x = 144, .y = 160, .w = W, .h = H}, rgb, a, (const int16_t (*)[2])solid};
    const xform_t t[] = {XFORM_NONE, {240, 446, 1.0012f, .991f, .09f, 0, 0, NULL}, {240, 446, .93f, 1.05f, -.12f, 3, -6, NULL}, {240, 446, .87f, .87f, 0, 2, -25, NULL}};
    for (int k = 0; k < 4; k++) {
        lcd_view_t v = {.tilt = {.3f, -.4f}, .ghost = .2f, .shadow = 1, .t = 1};
        surf_t s = {one, 480, 480, 0, 480};
        memset(one, 0, sizeof one); memset(two, 0, sizeof two);
        lcd_draw(&s, &v); sprite_draw(&s, &p, &t[k], 1, NULL, NULL);
        sprite_solid(&p, &t[k], hide);
        int hidden = 0;
        for (int y = 0; y < 480; y++) hidden += hide[y][1] - hide[y][0];
        CHECK(hidden > 15000);
        v.hide = (const int16_t (*)[2])hide; s.px = two;
        lcd_draw(&s, &v); sprite_draw(&s, &p, &t[k], 1, NULL, NULL);
        CHECK(!memcmp(one, two, sizeof one));
    }
}
static void natural_width_hides_only_drawn_pixels(void)
{
    uint16_t colour[480], drawn[480];
    uint8_t opacity[480] = {0};
    const int16_t solid[][2] = {{400, 460}};
    int16_t hide[480][2];
    memset(colour, 255, sizeof colour);
    memset(opacity + 400, 255, 60);
    picture_t p = {{.w = 480, .h = 1}, colour, opacity, solid};
    surf_t s = {drawn, 480, 1, 0, 1};
    for (int sign = -1; sign <= 1; sign += 2) {
        xform_t t = XFORM_NONE;
        t.ox = 0;
        t.dx = .4f;
        t.sx += sign * .0059f;
        memset(drawn, 0, sizeof drawn);
        sprite_draw(&s, &p, &t, 1, NULL, NULL);
        sprite_solid(&p, &t, hide);
        CHECK(hide[0][1] - hide[0][0] >= 56);
        for (int x = hide[0][0]; x < hide[0][1]; x++) CHECK(drawn[x] == 0xffff);
    }
}
static void a_melting_body_looks_the_same_with_its_solid_part_known(void)
{
    enum { W = 192, H = 256 };
    static uint16_t rgb[W * H], one[480 * 480], two[480 * 480];
    static uint8_t a[W * H];
    static int16_t solid[H][2];
    for (int y = 0; y < H; y++) {
        int l = 20 + (y * 7) % 31, r = W - 15 - (y * 11) % 43;
        solid[y][0] = (int16_t)l; solid[y][1] = (int16_t)r;
        for (int x = 0; x < W; x++) { rgb[y * W + x] = (uint16_t)(x * 331 + y * 77); a[y * W + x] = x >= l && x < r ? 250 + (x + y) % 6 : (x * y) % 250; }
    }
    const xform_t t[] = {XFORM_NONE, {240, 446, .93f, 1.05f, -.12f, 3, -6, NULL}};
    for (int k = 0; k < 2; k++) for (float f = .1f; f < 1; f += .2f) {
        picture_t p = {{.x = 144, .y = 160, .w = W, .h = H}, rgb, a, NULL};
        for (int i = 0; i < 480 * 480; i++) one[i] = two[i] = (uint16_t)(i * 73);
        surf_t s = {one, 480, 480, 0, 480};
        sprite_draw(&s, &p, &t[k], f, NULL, NULL);
        p.solid = (const int16_t (*)[2])solid; s.px = two;
        sprite_draw(&s, &p, &t[k], f, NULL, NULL);
        for (int i = 0; i < 480 * 480; i++) {
            int u = one[i], v = two[i];
            CHECK(abs((u >> 11) - (v >> 11)) <= 1 && abs((u >> 5 & 63) - (v >> 5 & 63)) <= 2 && abs((u & 31) - (v & 31)) <= 1);
        }
    }
}

int main(void)
{
    size_t n;
    uint8_t *data = slurp(TEST_DATA "/states.pak", &n);
    if (!pak_open(&pak, data, n)) return 1;
    for (int i = 0; i < 75; i++) snprintf(names[i], sizeof names[i], "body/%d/%d", i/3*2-24, i%3-1);
    for (int i = 0; i < 48*64; i++) rgb[i] = (uint16_t)(1 + i*37);
    TESTS
    free(memory);
    free(data);
    RUN(hiding_changes_nothing);
    RUN(natural_width_hides_only_drawn_pixels);
    RUN(a_melting_body_looks_the_same_with_its_solid_part_known);
    DONE();
}
