#include "sprites.h"
#include "test.h"
#include <string.h>

static swing_t w;
static const vec2 O = {0, 0}, RIGHT = {299, 184}, LEFT = {181, 184};

static void they_come_to_rest(void)
{
    memset(&w, 0, sizeof w);
    for (int i = 0; i < 20; i++) swing_step(&w, (vec2){5, 1}, (vec2){1, 0}, O, 1 / 60.f);
    CHECK(fabsf(w.a[0]) > .05f && fabsf(w.a[1]) > .05f);
    for (int i = 0; i < 240; i++) swing_step(&w, O, O, O, i % 4 ? 1 / 60.f : .05f);
    CHECK(fabsf(w.a[0]) < .004f && fabsf(w.a[1]) < .004f);
    swing_place(&w, RIGHT, LEFT, 1);
    CHECK(!w.on);
}

/* A tick of no length asks how fast she turned in no time at all: 0/0. */
static void a_tick_of_no_length_changes_nothing(void)
{
    memset(&w, 0, sizeof w);
    w.v[0] = 1;
    swing_step(&w, (vec2){NAN, NAN}, O, O, 0);
    CHECK(w.a[0] == 0 && w.a[1] == 0 && w.v[0] == 1 && w.v[1] == 0);
}

/* The face, the shoulders and everything between the ears stay exactly where they are. */
static void only_ears_move(void)
{
    w.a[0] = .2f; w.a[1] = -.2f;
    swing_place(&w, RIGHT, LEFT, 1);
    CHECK(w.on);
    for (int y = 40; y < 480; y += 3) for (int x = 0; x < 480; x += 3) for (int e = 0; e < 2; e++) {
        float dx, dy;
        swing_from(&w, e, x, y, &dx, &dy);
        const bool still = (e ? x <= 299 : x >= 181) || y >= w.y1;
        CHECK(!still || (dx == 0 && dy == 0));
        if (x >= 60 && x <= 420 && y > 75) CHECK(fabsf(dx) < 26 && fabsf(dy) < 26);
    }
}

/* Drawing with ears that happen to be level must match drawing without them, pixel for pixel. */
static void level_ears_change_nothing(void)
{
    enum { W = 340, H = 300 };
    static uint16_t rgb[W * H], a[480 * 480], b[480 * 480];
    static uint8_t alpha[W * H];
    for (int i = 0; i < W * H; i++) { rgb[i] = (uint16_t)(i * 7919); alpha[i] = (uint8_t)(i % W < 40 ? i * 31 : 255); }
    const picture_t p = {{.x = 70, .y = 80, .w = W, .h = H}, rgb, alpha, NULL};
    memset(&w, 0, sizeof w);
    swing_place(&w, RIGHT, LEFT, 1);
    w.on = true;
    for (int k = 0; k < 2; k++) {
        xform_t t = XFORM_NONE;
        if (k) t.shear = .03f;
        for (int i = 0; i < 480 * 480; i++) a[i] = b[i] = 0x1234;
        const surf_t top = {a, 480, 480, 0, 211}, bottom = {a, 480, 480, 211, 480}, whole = {b, 480, 480, 0, 480};
        sprite_draw(&whole, &p, &t, 1, NULL, NULL);
        t.ears = &w;
        sprite_draw(&top, &p, &t, 1, NULL, NULL); sprite_draw(&bottom, &p, &t, 1, NULL, NULL);
        CHECK(!memcmp(a, b, sizeof a));
    }
}

int main(void) { RUN(they_come_to_rest); RUN(a_tick_of_no_length_changes_nothing); RUN(only_ears_move); RUN(level_ears_change_nothing); DONE(); }
