/* Turned pictures. Angles are positive anticlockwise as seen on the screen, so with +y down
 * a picture point (du, dv) from the pivot lands (du c + dv s, dv c - du s) from where the pivot lands. */
#include "spin.h"
#include "test.h"

#define R 90            /* a disc with a soft edge, centred on (240, 240) of the picture */
#define SIDE 192
#define AT 144
#define BG 0x1234
#define DEG(d) ((d) * RAD)

static uint16_t rgb[SIDE * SIDE], out[480 * 480], ref[480 * 480];
static uint8_t alpha[SIDE * SIDE];
static int16_t solid[SIDE][2];
static const picture_t disc = {{.x = AT, .y = AT, .w = SIDE, .h = SIDE}, rgb, alpha, (const int16_t (*)[2])solid};
static shade_t shade;

/* red top left, green top right, blue bottom left, yellow bottom right */
static uint16_t quarter(float u, float v) { return v < 240 ? (u < 240 ? 0xF800 : 0x07E0) : (u < 240 ? 0x001F : 0xFFE0); }
static void find_solid(void)
{
    for (int y = 0; y < SIDE; y++) {
        int best = 0, from = 0, n = 0;
        for (int x = 0; x < SIDE; x++) {
            n = alpha[y * SIDE + x] > 249 ? n + 1 : 0;
            if (n > best) { best = n; from = x + 1 - n; }
        }
        solid[y][0] = (int16_t)from; solid[y][1] = (int16_t)(from + best);
    }
}
/* colour: 0 quarters, 1 busy texture, 2 white, 3 quarters with a magenta dot on (200, 196) */
static void make(int colour)
{
    for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) {
        const int i = y * SIDE + x;
        const float u = AT + x + .5f, v = AT + y + .5f;
        rgb[i] = colour == 1 ? (uint16_t)(i * 7919) : colour == 2 ? 0xFFFF : quarter(u, v);
        if (colour == 3 && hypotf(u - 200, v - 196) < 4) rgb[i] = 0xF81F;
        alpha[i] = (uint8_t)(255 * clampf((R - hypotf(u - 240, v - 240)) / 6 + .5f, 0, 1));
    }
    find_solid();
}
static void fill(uint16_t *px, uint16_t c) { for (int i = 0; i < 480 * 480; i++) px[i] = c; }
static void draw(const picture_t *p, spin_t t, float a, uint16_t bg)
{
    fill(out, bg);
    spin_draw(&(surf_t){out, 480, 480, 0, 480}, p, &t, a);
}
static int changed(uint16_t bg) { int n = 0; for (int i = 0; i < 480 * 480; i++) n += out[i] != bg; return n; }
/* Which point of the picture lands under the middle of screen pixel (x, y). */
static void from(const spin_t *t, int x, int y, float *u, float *v)
{
    const float c = cosf(t->angle), s = sinf(t->angle), dx = x + .5f - t->x, dy = y + .5f - t->y;
    *u = t->px + dx * c - dy * s - t->shear * (dx * s + dy * c);
    *v = t->py + dx * s + dy * c;
}

static void no_turn_equals_a_plain_copy(void)
{
    make(1);
    const surf_t s = {ref, 480, 480, 0, 480};
    const int shift[][2] = {{0, 0}, {17, -9}, {-201, 230}};
    for (int k = 0; k < 3; k++) {
        xform_t x = XFORM_NONE;
        x.dx = shift[k][0]; x.dy = shift[k][1];
        fill(ref, BG);
        sprite_draw(&s, &disc, &x, 1, NULL, NULL);
        draw(&disc, (spin_t){240, 150, 240.f + shift[k][0], 150.f + shift[k][1], 0, 0}, 1, BG);
        CHECK(!memcmp(out, ref, sizeof out));
    }
}

/* Is c, channel by channel, among what ref shows within a pixel of (x, y)? */
static bool among(uint16_t c, int x, int y)
{
    int lo[3] = {99, 99, 99}, hi[3] = {-99, -99, -99};
    for (int j = y - 1; j <= y + 1; j++) for (int i = x - 1; i <= x + 1; i++) {
        const uint16_t d = i < 0 || j < 0 || i >= 480 || j >= 480 ? 0 : ref[j * 480 + i];
        const int v[3] = {d >> 11, d >> 5 & 63, d & 31};
        for (int k = 0; k < 3; k++) { if (v[k] < lo[k]) lo[k] = v[k]; if (v[k] > hi[k]) hi[k] = v[k]; }
    }
    const int v[3] = {c >> 11, c >> 5 & 63, c & 31};
    for (int k = 0; k < 3; k++) if (v[k] < lo[k] - (k == 1 ? 4 : 2) || v[k] > hi[k] + (k == 1 ? 4 : 2)) return false;
    return true;
}
/* Quarter turns: 1 is 90 degrees anticlockwise, 2 half a turn, 3 is 90 degrees clockwise. */
static void turned(int quarters, int px, int py, int x, int y)
{
    fill(ref, 0);
    sprite_draw(&(surf_t){ref, 480, 480, 0, 480}, &disc, &XFORM_NONE, 1, NULL, NULL);
    draw(&disc, (spin_t){px, py, x, y, DEG(90.f * quarters), 0}, 1, 0);
    int bad = 0;
    for (int j = 0; j < 480; j++) for (int i = 0; i < 480; i++) {
        /* the formula at the top, undone for each quarter */
        const int u = quarters == 1 ? px + y - 1 - j : quarters == 2 ? px + x - 1 - i : px + j - y;
        const int v = quarters == 1 ? py + i - x : quarters == 2 ? py + y - 1 - j : py + x - 1 - i;
        bad += !among(out[j * 480 + i], u, v);
    }
    CHECK(bad == 0);
}
static void half_turn_is_upside_down(void)
{
    make(0);
    turned(2, 240, 240, 240, 240);
    turned(2, 200, 160, 260, 300);
}
static void quarter_turn(void)
{
    make(0);
    turned(1, 240, 240, 240, 240);
    turned(1, 200, 160, 260, 300);
    turned(3, 240, 240, 240, 240);
    turned(3, 200, 160, 260, 200);
}

static void the_pivot_stays_put(void)
{
    make(3);
    for (int k = 0; k < 24; k++) {
        draw(&disc, (spin_t){200, 196, 301, 177, DEG(15.f * k), 0}, 1, 0);
        float sx = 0, sy = 0; int n = 0;
        for (int i = 0; i < 480 * 480; i++) if (out[i] == 0xF81F) { sx += i % 480 + .5f; sy += i / 480 + .5f; n++; }
        CHECK(n > 25 && n < 80);                        /* a dot of radius 4 */
        if (n) { NEAR(sx / n, 301, 1); NEAR(sy / n, 177, 1); }
    }
}

/* Every pixel well inside the disc and clear of the seams must hold the quarter the formula says, mixed over bg by half
 * or not at all. */
static int wrong_inside(const spin_t *t, uint16_t bg, bool half)
{
    int bad = 0, seen = 0;
    for (int y = 0; y < 480; y++) for (int x = 0; x < 480; x++) {
        float u, v;
        from(t, x, y, &u, &v);
        if (hypotf(u - 240, v - 240) > R - 7 || fabsf(u - 240) < 3 || fabsf(v - 240) < 3) continue;
        seen++;
        const int c = quarter(u, v), o = out[y * 480 + x];
        if (!half) { bad += o != c; continue; }
        const float r = ((bg >> 11) + (c >> 11)) / 2.f, g = ((bg >> 5 & 63) + (c >> 5 & 63)) / 2.f, b = ((bg & 31) + (c & 31)) / 2.f;
        bad += fabsf((o >> 11) - r) > 1 || fabsf((o >> 5 & 63) - g) > 2 || fabsf((o & 31) - b) > 1;
    }
    return seen > 15000 ? bad : -1;
}
static void positive_is_anticlockwise(void)
{
    make(0);
    const float angles[] = {30, -30, 90, -90, 135, 251};
    for (int k = 0; k < 6; k++) {
        const float a = DEG(angles[k]);
        const spin_t t = {240, 150, 240, 240, a, 0};       /* the disc hangs 90 below the pivot */
        draw(&disc, t, 1, 0);
        float sx = 0, sy = 0; int n = 0;
        for (int i = 0; i < 480 * 480; i++) if (out[i]) { sx += i % 480 + .5f; sy += i / 480 + .5f; n++; }
        CHECK(n > 20000);
        /* straight below goes to the right when the angle is positive */
        if (n) { NEAR(sx / n, 240 + 90 * sinf(a), 2); NEAR(sy / n, 240 + 90 * cosf(a), 2); }
        CHECK(wrong_inside(&t, 0, false) == 0);
    }
}

static void bounds_hold_every_changed_pixel(void)
{
    static uint16_t c[48 * 64];
    static uint8_t a[48 * 64];
    for (int i = 0; i < 48 * 64; i++) { c[i] = 0xFFFF; a[i] = 255; }
    const picture_t card = {{.x = 216, .y = 208, .w = 48, .h = 64}, c, a, NULL};     /* solid to its very edges */
    make(0);
    /* pivot, where it lands, and 1: on the screen, 0: wholly off it */
    const struct { float px, py, x, y; int on; } at[] = {
        {240, 240, 240, 240, 1}, {240, 150, 200.5f, 180.25f, 1}, {240, 240, 20, 460, 1}, {240, 240, 470, 10, 1},
        {240, 240, -200, 240, 0}, {240, 240, 240, 700, 0}, {240, 240, 900, -400, 0},
    };
    for (int k = 0; k < 7; k++) for (int d = 0; d < 360; d += 5) {
        const spin_t t = {at[k].px, at[k].py, at[k].x, at[k].y, DEG((float)d), 0};
        const picture_t *p = d % 10 ? &card : &disc;
        int b[4] = {0, 0, 0, 0};
        const bool on = spin_bounds(p, &t, b);
        draw(p, t, 1, BG);
        if (!at[k].on) { CHECK(!on && !changed(BG)); continue; }
        if (p == &disc && k < 2) CHECK(on && changed(BG) > 20000);
        if (!on) { CHECK(!changed(BG)); continue; }
        CHECK(b[0] >= 0 && b[1] >= 0 && b[2] <= 480 && b[3] <= 480 && b[0] < b[2] && b[1] < b[3]);
        int outside = 0;
        for (int i = 0; i < 480 * 480; i++) outside += out[i] != BG && (i % 480 < b[0] || i % 480 >= b[2] || i / 480 < b[1] || i / 480 >= b[3]);
        CHECK(outside == 0);
    }
}

static void bands_join_without_a_seam(void)
{
    make(1);
    const float angles[] = {0, 33, 90, 137, 180, 270, -59};
    for (int k = 0; k < 14; k++) {
        const spin_t t = k & 1 ? (spin_t){240, 150, 30.5f, 440, DEG(angles[k % 7]), 0} : (spin_t){240, 150, 250.3f, 200.7f, DEG(angles[k % 7]), 0};
        const float a = k < 7 ? 1 : .6f;
        draw(&disc, t, a, BG);
        CHECK(changed(BG) > 100);
        for (int bands = 2; bands <= 20; bands += 18) {
            fill(ref, BG);
            for (int i = 0; i < bands; i++) spin_draw(&(surf_t){ref, 480, 480, i * 480 / bands, (i + 1) * 480 / bands}, &disc, &t, a);
            CHECK(!memcmp(out, ref, sizeof out));
        }
        fill(ref, BG);                                  /* one band alone writes nothing above itself or below */
        spin_draw(&(surf_t){ref, 480, 480, 201, 233}, &disc, &t, a);
        int stray = 0;
        for (int i = 0; i < 480 * 480; i++) stray += (i < 201 * 480 || i >= 233 * 480) && ref[i] != BG;
        CHECK(stray == 0);
    }
}

static void clear_stays_clear(void)
{
    make(0);
    const float angles[] = {0, 17, 45, 90, 180, 289};
    for (int k = 0; k < 6; k++) {
        const spin_t t = {240, 240, 240, 240, DEG(angles[k]), 0};
        draw(&disc, t, 0, BG);
        CHECK(!changed(BG));
        draw(&disc, t, 1, BG);
        int marked = 0;                                 /* the clear corners of the picture leave no mark */
        for (int i = 0; i < 480 * 480; i++) marked += out[i] != BG && hypotf(i % 480 + .5f - 240, i / 480 + .5f - 240) > R + 5;
        CHECK(marked == 0);
    }
    for (int faint = 0; faint <= 5; faint += 5) {       /* under 6 is nothing */
        memset(alpha, faint, sizeof alpha);
        find_solid();
        for (int k = 0; k < 6; k++) { draw(&disc, (spin_t){240, 240, 250, 230, DEG(angles[k]), 0}, 1, BG); CHECK(!changed(BG)); }
    }
}

static void half_alpha_mixes(void)
{
    const uint16_t grey = 0x39E7;
    const float angles[] = {0, 37, 90, 180, 251};
    for (int k = 0; k < 5; k++) {
        const spin_t t = {240, 240, 240, 240, DEG(angles[k]), 0};
        make(0);
        draw(&disc, t, .5f, grey);
        CHECK(wrong_inside(&t, grey, true) == 0);
        for (int i = 0; i < SIDE * SIDE; i++) if (alpha[i] == 255) alpha[i] = 128;
        find_solid();                                   /* nothing is solid any more */
        draw(&disc, t, 1, grey);
        CHECK(wrong_inside(&t, grey, true) == 0);
    }
}

/* One-pixel hairs, alternately bright and faint. At half a degree the light should
 * move to the next column as each hair turns, without blinking out or doubling. */
static void fine_hairs_keep_their_light(void)
{
    memset(alpha, 0, sizeof alpha);
    memset(rgb, 0, sizeof rgb);
    for (int y = 32; y < 160; y++) for (int x = 20; x < 180; x += 8) {
        rgb[y * SIDE + x] = 0xffff;
        alpha[y * SIDE + x] = x & 8 ? 160 : 255;
    }
    find_solid();
    for (int k = -1; k <= 1; k++) {
        const spin_t t = {240, 240, 240, 240, DEG(180.f + .5f * k), 0};
        draw(&disc, t, 1, 0);
        int light = 0, bad = 0;
        for (int y = 0; y < 480; y++) for (int x = 0; x < 480; x++) {
            const int green = out[y * 480 + x] >> 5 & 63;
            light += green;
            float u, v;
            from(&t, x, y, &u, &v);
            if (v < AT + 33 || v > AT + 159) continue;
            const int column = (int)(u - AT);
            if (column < 16 || column >= 176) continue;
            const int hair = (column & ~7) + 4;
            const float weight = clampf(1 - fabsf(u - AT - hair - .5f), 0, 1);
            bad += fabsf(green - weight * (hair & 8 ? 40 : 63)) > 4;
        }
        CHECK(!bad);
        NEAR(light, 128 * 10 * (40 + 63), 3000);
    }
}

static void solid_runs_match_the_unaccelerated_picture(void)
{
    make(1);
    for (int y = 0; y < SIDE; y++) {
        alpha[y * SIDE + 50 + (y / 11) * 4] = 0;
        if (y % 47 == 0) memset(alpha + y * SIDE, 0, SIDE);
    }
    find_solid();
    picture_t plain = disc;
    plain.solid = NULL;
    const float angles[] = {0, 89.9f, 110, 150, 178, 180, 180.25f, 200, 255, 270, 359.8f};
    for (size_t k = 0; k < sizeof angles / sizeof *angles; k++) {
        const spin_t t = {240, 170, 169.75f, 370.25f, DEG(angles[k]), 0};
        draw(&plain, t, 1, BG);
        memcpy(ref, out, sizeof ref);
        draw(&disc, t, 1, BG);
        CHECK(!memcmp(out, ref, sizeof out));
    }
}

static void shear_precedes_the_turn(void)
{
    make(0);
    for (int deg = 110; deg <= 250; deg += 5) {
        const spin_t t = {195, 175, 285, 325, DEG(deg), deg <= 180 ? -.176327f : .176327f};
        draw(&disc, t, 1, 0);
        CHECK(!wrong_inside(&t, 0, false));
        fill(ref, 0);
        for (int y = 0; y < 480; y += 24)
            spin_draw(&(surf_t){ref, 480, 480, y, y + 24}, &disc, &t, 1);
        CHECK(!memcmp(out, ref, sizeof out));
        shade_begin(&shade);
        spin_shade(&shade, &disc, &t, 1);
        int box[4];
        CHECK(spin_bounds(&disc, &t, box));
        for (int y = 4; y < 480; y += 8) for (int x = 4; x < 480; x += 8) {
            float u, v;
            from(&t, x, y, &u, &v);
            float r = hypotf(u - 240, v - 240);
            if (r < R - 5) {
                CHECK(x >= box[0] && y >= box[1] && x < box[2] && y < box[3]);
                CHECK(shade.h[y / 8 * SHADE_HALF + x / 8] == 255);
            } else if (r > R + 5) CHECK(!out[y * 480 + x] && !shade.h[y / 8 * SHADE_HALF + x / 8]);
        }
    }
}

static void shade_follows(void)
{
    make(2);
    for (int k = 0; k < 8; k++) {
        const spin_t t = {240, 150, 240, 240, DEG(45.f * k), 0};
        draw(&disc, t, 1, 0);
        float w = 0, x = 0, y = 0, sw = 0, sx = 0, sy = 0;
        for (int i = 0; i < 480 * 480; i++) { const float g = out[i] >> 5 & 63; w += g; x += g * (i % 480 + .5f); y += g * (i / 480 + .5f); }
        shade_begin(&shade);
        spin_shade(&shade, &disc, &t, 1);
        shade_soften(&shade);
        for (int i = 0; i < SHADE_N * SHADE_N; i++) { sw += shade.a[i]; sx += shade.a[i] * (i % SHADE_N + .5f) * 4; sy += shade.a[i] * (i / SHADE_N + .5f) * 4; }
        CHECK(w > 0 && sw > 0);
        if (w > 0 && sw > 0) CHECK(hypotf(sx / sw - x / w, sy / sw - y / w) <= 8);
    }
}

int main(void)
{
    RUN(no_turn_equals_a_plain_copy);
    RUN(half_turn_is_upside_down);
    RUN(quarter_turn);
    RUN(the_pivot_stays_put);
    RUN(positive_is_anticlockwise);
    RUN(bounds_hold_every_changed_pixel);
    RUN(bands_join_without_a_seam);
    RUN(clear_stays_clear);
    RUN(half_alpha_mixes);
    RUN(fine_hairs_keep_their_light);
    RUN(solid_runs_match_the_unaccelerated_picture);
    RUN(shear_precedes_the_turn);
    RUN(shade_follows);
    DONE();
}
