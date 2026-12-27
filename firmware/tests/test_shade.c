#include "lebu.h"
#include "lcd.h"
#include "shade.h"
#include "host_jpeg.h"
#include "test.h"

static shade_t s;
static uint8_t alpha[96 * 128];
static uint16_t rgb[96 * 128];

static void centre(float *x, float *y)
{
    float sum = 0; *x = *y = 0;
    for (int i = 0; i < SHADE_N * SHADE_N; i++) { sum += s.a[i]; *x += s.a[i] * (i % SHADE_N + .5f) * 4; *y += s.a[i] * (i / SHADE_N + .5f) * 4; }
    if (sum > 0) { *x /= sum; *y /= sum; }
}
static void it_sits_exactly_behind_the_picture(void)
{
    memset(alpha, 255, sizeof alpha);
    const picture_t p = {{.x = 200, .y = 120, .w = 96, .h = 128}, rgb, alpha, NULL};
    const xform_t t[] = {XFORM_NONE, {240, 446, 1, 1, 0, 24, -40, NULL}, {240, 250, .87f, .87f, 0, 0, 0, NULL}};
    const float want[][2] = {{248, 184}, {272, 144}, {240 + 8 * .87f, 250 - 66 * .87f}};
    for (int k = 0; k < 3; k++) {
        float x, y;
        shade_begin(&s); shade_picture(&s, &p, &t[k], 1, NULL); shade_soften(&s); centre(&x, &y);
        NEAR(x, want[k][0], 2.5); NEAR(y, want[k][1], 2.5);
    }
    shade_begin(&s); shade_picture(&s, &p, &t[0], 1, NULL); shade_soften(&s);
    CHECK(s.a[46 * SHADE_N + 62] >= 254);                 /* solid in the middle */
    const int edge = s.a[46 * SHADE_N + 50];
    CHECK(edge > 90 && edge < 165);                       /* soft at the edge */
    CHECK(s.a[46 * SHADE_N + 40] == 0);                   /* and gone soon after */
}
static void a_melting_pair_covers_both(void)
{
    memset(alpha, 255, sizeof alpha);
    const picture_t old = {{.x = 120, .y = 120, .w = 96, .h = 128}, rgb, alpha, NULL}, new = {{.x = 280, .y = 120, .w = 96, .h = 128}, rgb, alpha, NULL};
    const xform_t t = XFORM_NONE;
    shade_begin(&s); shade_picture(&s, &old, &t, 1, NULL); shade_picture(&s, &new, &t, .5f, NULL); shade_soften(&s);
    CHECK(s.a[46 * SHADE_N + 42] >= 254);
    NEAR(s.a[46 * SHADE_N + 82], 128, 3);
}
static void flying_cubes_cast_their_own(void)
{
    static _Alignas(16) uint8_t mem[200000];
    cubelist_t *l = cubelist_init(mem, 600);
    const mat3 m = mat3_euler(v3(0, 0, 0));
    cube_rot_t r;
    cube_rot(&r, &m, 4);
    cubelist_begin(l);
    cubelist_add(l, &r, v3(-100, 60, 0), 1, 0, (rgb_t){255, 255, 255}, 1, 0);
    float x, y;
    shade_begin(&s); shade_cubes(&s, l); shade_soften(&s); centre(&x, &y);
    NEAR(x, 140, 4); NEAR(y, 180, 4);
}

/* The whole app, with nothing being decoded: her picture cannot change, so neither may her shadow. */
static uint8_t *pack;
static size_t bytes, used;
static _Alignas(64) uint8_t arena[4 << 20];
static void *from_arena(size_t n, bool fast)
{
    (void)fast;
    const size_t at = used;
    used += (n + 63) & ~(size_t)63;
    if (used > sizeof arena) abort();
    return arena + at;
}
static void it_waits_for_her(void)
{
    static uint16_t before[480 * 480], after[480 * 480];
    const lebu_input_t still = {.motion.gravity.y = -1};
    const lebu_cfg_t cfg = {.cache_bytes = 256 * 1024, .seed = 5, .alloc = from_arena, .jpeg = fake_jpeg, .threaded = true};
    used = 0;
    lebu_t *l = lebu_create(&cfg, pack, bytes);
    lebu_jump(l, LEBU_FREE);
    for (int f = 0; f < 90; f++) { lebu_tick(l, &still, 1.f / 60); while (lebu_work(l)) { } }
    lebu_play(l, M_LIE);
    int f = 0;
    for (; f < 60 && lebu_info(l).move != M_LIE; f++) lebu_tick(l, &still, 1.f / 60);
    CHECK(lebu_info(l).move == M_LIE);
    memset(before, 0, sizeof before); memset(after, 0, sizeof after);
    lebu_draw(l, before);
    for (f = 0; f < 24; f++) lebu_tick(l, &still, 1.f / 60);
    lebu_draw(l, after);
    int moved = 0;
    for (int y = 84; y < 396; y++) for (int x = 84; x < 396; x++) moved += before[y * 480 + x] != after[y * 480 + x];
    if (moved) printf("%d pixels of shadow moved\n", moved);
    CHECK(moved == 0);
}
static void nothing_is_left_on_the_lcd_when_she_is_out(void)
{
    static uint16_t px[480 * 480], bare[480 * 480];
    const lebu_input_t still = {.motion.gravity.y = -1};
    const lebu_cfg_t cfg = {.cache_bytes = 256 * 1024, .seed = 5, .alloc = from_arena, .jpeg = fake_jpeg};
    used = 0;
    lebu_t *l = lebu_create(&cfg, pack, bytes);
    lebu_jump(l, LEBU_FREE);
    for (int f = 0; f < 30; f++) lebu_tick(l, &still, 1.f / 60);
    lebu_draw(l, px);
    lcd_draw(&(surf_t){bare, 480, 480, 0, 480}, &(lcd_view_t){0});
    int marks = 0;
    for (int y = 140; y < 176; y++) for (int x = 100; x < 150; x++) marks += px[y * 480 + x] != bare[y * 480 + x];
    CHECK(marks == 0);
}
int main(void)
{
    pack = slurp(TEST_DATA "/states.pak", &bytes);
    RUN(it_sits_exactly_behind_the_picture);
    RUN(a_melting_pair_covers_both);
    RUN(flying_cubes_cast_their_own);
    RUN(it_waits_for_her);
    RUN(nothing_is_left_on_the_lcd_when_she_is_out);
    free(pack);
    DONE();
}
