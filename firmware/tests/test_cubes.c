#include "cubes.h"
#include "lcd.h"
#include "test.h"

static spill_t s;
static const vec3 down = {0, -1, 0};
static char sprite[SPRITE_H][SPRITE_W + 2];

__attribute__((weak)) bool sprite_cell(int x, int y)
{
    return sprite[y][x] == '#';
}

static void one_cube_per_sprite_pixel(void)
{
    spill_start(&s, 123);
    CHECK(sizeof s < 80 * 1024);
    int count[SPRITE_H][SPRITE_W] = {0};
    for (int i = 0; i < s.n; i++) count[s.c[i].cy][s.c[i].cx]++;
    for (int y = 0; y < SPRITE_H; y++) for (int x = 0; x < SPRITE_W; x++)
        CHECK(count[y][x] == (sprite[y][x] == '#'));
}

static void cubes_start_on_the_lcd(void)
{
    spill_start(&s, 42);
    static uint16_t pixels[480 * 480];
    surf_t screen = {pixels, 480, 480, 0, 480};
    void *mem = malloc(cubelist_size(3 * s.n));
    cubelist_t *l = cubelist_init(mem, 3 * s.n);
    spill_add(l, &s);
    cubelist_draw(&screen, l);
    for (int y = 0; y < SPRITE_H; y++) for (int x = 0; x < SPRITE_W; x++)
        CHECK((pixels[(142 + 8 * y) * 480 + 100 + 8 * x] != 0) == (sprite[y][x] == '#'));
    free(mem);

    for (int frame = 0; frame < 2; frame++) {
        int waiting = 0;
        for (int i = 0; i < s.n; i++) {
            cube_t *c = &s.c[i];
            CHECK(c->wait >= c->cy * .006f && c->wait <= .3f + c->cy * .006f);
            if (s.t >= c->wait) continue;
            waiting++;
            CHECK(c->p.x == 96 + c->cx * 8 + 4 - 240);
            CHECK(c->p.y == 240 - 138 - c->cy * 8 - 4);
            CHECK(c->p.z == 0 && c->size == 8 && v3_len(c->r) == 0);
        }
        CHECK(frame ? waiting > 0 && waiting < s.n : waiting == s.n);
        for (int j = 0; j < 12; j++) spill_step(&s, down, 1.f / 60);
    }
}

static float random_signed(void)
{
    static uint32_t seed = 789;
    seed = seed * 1664525u + 1013904223u;
    return (float)(seed >> 8) / 8388608.f - 1;
}

static void cubes_stay_inside_rounded_screen(void)
{
    for (int run = 0; run < 1000; run++) {
        spill_start(&s, run);
        vec3 g = {random_signed(), random_signed(), random_signed()};
        g = v3_scale(g, 1 / v3_len(g));
        for (int frame = 0; frame < 20; frame++) {
            spill_step(&s, g, .05f);
            if (random_signed() > .7f) spill_shake(&s, fabsf(random_signed()));
            for (int i = 0; i < s.n; i++) {
                cube_t *c = &s.c[i];
                float x = fabsf(c->p.x), y = fabsf(c->p.y), half = c->size * .5f;
                CHECK(fabsf(c->p.z) <= SPILL_DEPTH - half);
                /* Nearer is bigger: what counts is where the grain lands on the glass. */
                const float lim = 1 - fmaxf(c->p.z, 0) / LEBU_FOCAL;
                CHECK(x <= 232 * lim - half + .01f && y <= 232 * lim - half + .01f);
                x -= 180 * lim; y -= 180 * lim;
                CHECK(x <= 0 || y <= 0 || x * x + y * y <= 53 * 53 * lim * lim + .1f);
            }
        }
    }
}

static void every_cube_follows_the_swing(void)
{
    const vec3 swing[] = {{-1,0,0},{0,-2,0},{3,-4,1}};
    for (int j = 0; j < 3; j++) {
        spill_start(&s,234);
        vec3 before[SPILL_MAX];
        for (int i = 0; i < s.n; i++) before[i] = s.c[i].v;
        spill_swing(&s,swing[j]);
        float g = v3_len(swing[j]), speed = fminf(700,260*g), sum = 0;
        for (int i = 0; i < s.n; i++) {
            vec3 kick = v3_sub(s.c[i].v,before[i]);
            float along = v3_dot(swing[j],kick)/g;
            CHECK(along >= .6f*speed && along <= 1.4f*speed && along > .96f*v3_len(kick));
            sum += along;
        }
        NEAR(sum/s.n,speed,.05f*speed);
    }
}

static void cubes_fall_towards_gravity(void)
{
    const vec3 axes[] = {{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
    for (int a = 0; a < 6; a++) {
        vec3 g = axes[a];
        spill_start(&s, 123);
        for (int j = 0; j < 120; j++) spill_step(&s, g, 1.f / 60);
        CHECK(s.hits > 0 && s.hits <= s.n && s.hit_strength > 0 && s.hit_strength <= 1);
        float along = 0;
        for (int i = 0; i < s.n; i++) along += v3_dot(s.c[i].p, g);
        CHECK(along / s.n > (g.z ? 30 : 180));
        vec3 before = s.c[0].v;
        spill_shake(&s, .5f);
        float kick = -v3_dot(v3_sub(s.c[0].v, before), g);
        CHECK(kick >= 150 && kick <= 400);
    }
}

/* The chip draws the same second in 30 frames or in 60. */
static void sliding_does_not_depend_on_frame_rate(void)
{
    float x[2], v[2], w[2];
    for (int k = 0; k < 2; k++) {
        const int hz = k ? 60 : 30;
        spill_start(&s, 123);
        s.n = 1;
        s.c[0] = (cube_t){.p = {0,-227,0}, .v = {200,0,0}, .w = {0,0,4}, .size = 10};
        for (int i = 0; i < hz / 2; i++) spill_step(&s, down, 1.f / hz);
        x[k] = s.c[0].p.x; v[k] = s.c[0].v.x; w[k] = s.c[0].w.z;
    }
    CHECK(x[1] > 40);
    NEAR(x[0], x[1], 5);
    NEAR(v[0], v[1], 2);
    NEAR(w[0], w[1], .1f);
}

static void knocks_accumulate_until_cleared(void)
{
    spill_start(&s, 123);
    s.n = 2;
    s.c[0] = (cube_t){.p = {-8,0,0}, .v = {180,0,0}, .size = 10};
    s.c[1] = (cube_t){.p = {8,0,0}, .v = {-180,0,0}, .size = 10};
    spill_step(&s, down, 1.f / 60);
    CHECK(s.hits == 2);
    NEAR(s.hit_strength, .4f, .001f);
    s.c[0].p.x = -226;
    s.c[0].v.x = -1000;
    spill_step(&s, down, 1.f / 60);
    CHECK(s.hits == 2 && s.hit_strength == 1);
    s.hits = 0;
    s.c[0].v.x = -100;
    spill_step(&s, down, 1.f / 60);
    CHECK(s.hits == 0 && s.hit_strength == 0);
}

static void no_two_cubes_overlap_by_more_than_half(void)
{
    for (uint32_t seed = 123; seed < 139; seed++) {
        spill_start(&s, seed);
        for (int j = 0; j < 180; j++) spill_step(&s, down, 1.f / 60);
        for (int i = 0; i < s.n; i++) for (int j = 0; j < i; j++)
            CHECK(v3_len(v3_sub(s.c[i].p, s.c[j].p)) >= (s.c[i].size + s.c[j].size) * .25f);
    }
}

static void never_nan(void)
{
    spill_start(&s, 0);
    for (int frame = 0; frame < 300; frame++) {
        if (frame % 7 == 0) spill_shake(&s, 1);
        spill_step(&s, v3(.6f, 0, -.8f), .05f);
        for (int i = 0; i < s.n; i++) {
            cube_t *c = &s.c[i];
            CHECK(isfinite(v3_len(c->p)) && isfinite(v3_len(c->v)));
            CHECK(isfinite(v3_len(c->r)) && isfinite(v3_len(c->w)) && isfinite(c->size));
        }
        CHECK(isfinite(s.hit_strength));
    }
}

static void they_come_to_rest(void)
{
    for (uint32_t seed = 123; seed < 139; seed++) {
        spill_start(&s, seed);
        for (int j = 0; j < 180; j++) spill_step(&s, down, 1.f / 60);
        float speed = 0;
        for (int i = 0; i < s.n; i++) speed += v3_len(s.c[i].v);
        CHECK(speed / s.n < 25);
    }
}

static void same_seed_same_result(void)
{
    static spill_t other;
    spill_start(&s, 456);
    spill_start(&other, 456);
    for (int j = 0; j < 90; j++) {
        if (j == 30) { spill_shake(&s, 1); spill_shake(&other, 1); }
        spill_step(&s, down, 1.f / 60);
        spill_step(&other, down, 1.f / 60);
    }
    CHECK(s.n == other.n && !memcmp(s.c, other.c, s.n * sizeof(cube_t)));
    CHECK(s.hits == other.hits && s.hit_strength == other.hit_strength && s.seed == other.seed);
}

int main(void)
{
    FILE *f = fopen(TEST_DATA "/../../../design/sprite.txt", "r");
    if (!f) return 1;
    for (int y = 0; y < SPRITE_H; y++)
        if (!fgets(sprite[y], sizeof sprite[y], f)) return 1;
    fclose(f);

    RUN(one_cube_per_sprite_pixel);
    RUN(cubes_start_on_the_lcd);
    RUN(cubes_stay_inside_rounded_screen);
    RUN(every_cube_follows_the_swing);
    RUN(cubes_fall_towards_gravity);
    RUN(sliding_does_not_depend_on_frame_rate);
    RUN(knocks_accumulate_until_cleared);
    RUN(no_two_cubes_overlap_by_more_than_half);
    RUN(never_nan);
    RUN(they_come_to_rest);
    RUN(same_seed_same_result);
    DONE();
}
