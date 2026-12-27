#include "rattle.h"
#include "lcd.h"
#include "test.h"

static rattle_t r;
static spill_t s;
static const vec3 down = {0, -1, 0};

static void starts_exactly_where_she_stood(void)
{
    rattle_start(&r, 5, 1);
    CHECK(r.n > 300 && r.n <= SPILL_MAX && r.size == 1 && r.a == 0);
    int i = 0;
    for (int y = 0; y < SPRITE_H; y++) for (int x = 0; x < SPRITE_W; x++) if (sprite_cell(x, y)) {
        NEAR(r.p.x + r.c[i].home.x, SPRITE_X + x * LCD_CELL + 4 - 240, .01f);
        NEAR(r.p.y + r.c[i].home.y, 240 - SPRITE_Y - y * LCD_CELL - 4, .01f);
        i++;
    }
}

/* Her solid parts stay inside the opening; what flops may brush the bezel. */
static void stays_inside_the_lcd(void)
{
    for (uint32_t seed = 1; seed < 60; seed++) {
        rattle_start(&r, seed, 1);
        for (int f = 0; f < 240; f++) {
            vec3 field = {3 * fsin(f * .21f + seed), 3 * fcos(f * .17f), 0};
            if (f % 40 == 39) rattle_shake(&r, 1);
            rattle_step(&r, field, f % 3 ? 1.f / 60 : .05f);
            if (f < 20) continue;                          /* still shrinking */
            const float c = fcos(r.a), sn = fsin(r.a);
            for (int i = 0; i < r.n; i++) {
                const vec2 h = r.c[i].home;
                const float x = r.p.x + (c * h.x - sn * h.y) * r.size, y = r.p.y + (sn * h.x + c * h.y) * r.size;
                CHECK(isfinite(x) && isfinite(y) && fabsf(x) < 156 && fabsf(y) < 156);
                CHECK(fabsf(r.c[i].off.x) <= 20 && fabsf(r.c[i].off.y) <= 20);
            }
        }
    }
}

static void she_hits_several_walls(void)
{
    for (uint32_t seed = 1; seed < 30; seed++) {
        rattle_start(&r, seed, .8f);
        float left = 0, right = 0, spin = 0;
        for (int f = 0; f < 100; f++) { rattle_step(&r, down, 1.f / 60); left = fminf(left, r.p.x); right = fmaxf(right, r.p.x); spin = fmaxf(spin, fabsf(r.a)); }
        CHECK(r.hits >= 3 && r.hit_strength > .2f);
        CHECK(right - left > 35 && spin > .25f);
    }
}

static void follows_the_hand(void)
{
    float x[2];
    for (int k = 0; k < 2; k++) {
        rattle_start(&r, 9, .5f);
        r.v = (vec2){0, 0}; r.w = 0;
        for (int f = 0; f < 15; f++) rattle_step(&r, v3(k ? 2 : -2, 0, 0), 1.f / 60);
        x[k] = r.p.x;
    }
    CHECK(x[1] > 30 && x[0] < -30);
}

static void bursts_from_where_she_is_towards_the_viewer(void)
{
    rattle_start(&r, 11, 1);
    for (int f = 0; f < 90; f++) rattle_step(&r, down, 1.f / 60);
    rattle_burst(&r, &s, 3);
    CHECK(s.n == r.n);
    float z = 0, cx = 0, cy = 0;
    for (int i = 0; i < s.n; i++) {
        CHECK(s.c[i].v.z > 0);
        z += s.c[i].v.z; cx += s.c[i].p.x; cy += s.c[i].p.y;
        CHECK(fabsf(s.c[i].p.x) < 190 && fabsf(s.c[i].p.y) < 190);
    }
    CHECK(z / s.n > 250);
    NEAR(cx / s.n, r.p.x, 30); NEAR(cy / s.n, r.p.y, 30);
}

int main(void)
{
    RUN(starts_exactly_where_she_stood); RUN(stays_inside_the_lcd); RUN(she_hits_several_walls); RUN(follows_the_hand);
    RUN(bursts_from_where_she_is_towards_the_viewer);
    DONE();
}
