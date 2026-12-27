#include "wet.h"
#include "test.h"
#include <time.h>

/* Count heads and measure the surface without adding a test API. */
#define any has_layer
#define between interpolate_cells
#define drop light_drop
#define dry dry_layer
#include "../components/lebu_core/src/wet.c"
#undef drop
#undef dry
#undef between
#undef any

#define DT (1.f / 60)
#define GUARD 32        /* spare rows round the whole-screen picture, the same bands as the screen */
static const vec2 UPRIGHT = {0, 1}, FLAT = {0, 0}, NOWHERE = {0, 0};

static uint16_t row[480], full[(480 + 2 * GUARD) * 480];
static uint16_t *const img = full + GUARD * 480;

typedef struct { wet_t *w; void *mem, *ring; } rig_t;
static rig_t rig_filled(uint32_t seed, int junk)
{
    rig_t r;
    if (posix_memalign(&r.mem, 64, wet_size()) || posix_memalign(&r.ring, 64, WET_RING_BYTES)) exit(1);
    memset(r.mem, junk, wet_size()); memset(r.ring, junk, WET_RING_BYTES);
    r.w = r.mem;
    wet_init(r.w, seed, r.ring);
    return r;
}
static rig_t rig(uint32_t seed) { return rig_filled(seed, 0xA5); }
static void drop(rig_t r) { free(r.mem); free(r.ring); }

/* ---- drawing ---- */
static void background(uint16_t *px, int rows) { for (int y = 0; y < rows; y++) memcpy(px + y * 480, row, sizeof row); }
static bool frame(wet_t *w, uint16_t *px, int split, int box[4])
{
    int b[4] = {0};
    const bool any = wet_shape(w, b);
    if (box) memcpy(box, b, sizeof b);
    if (!any) return false;
    wet_fill(w, 0); wet_fill(w, 1);
    wet_seam(w, px, split);
    wet_draw(w, px, 0, split, split, 0);
    wet_draw(w, px, split, 480, split, 1);
    return true;
}
static bool changed(int x, int y) { return img[y * 480 + x] != row[x]; }
static int count(int x0, int y0, int x1, int y1)
{
    int n = 0;
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) n += changed(x, y);
    return n;
}
/* One frame over the bands; how many pixels it changed. */
static int shot(wet_t *w)
{
    background(full, 480 + 2 * GUARD);
    frame(w, img, 240, NULL);
    return count(0, 0, 480, 480);
}
/* How far a changed pixel is from the background, in 5-bit steps summed over the channels. */
static int differs(uint16_t a, uint16_t b) { return abs((a >> 11) - (b >> 11)) + abs((a >> 5 & 63) - (b >> 5 & 63)) / 2 + abs((a & 31) - (b & 31)); }

/* ---- time ---- */
static void step(wet_t *w, int n, vec2 g) { for (int i = 0; i < n; i++) wet_step(w, g, false, NOWHERE, DT); }

typedef struct { int squeaks, snaps; float strength; } heard_t;
static void hear(wet_t *w, heard_t *h)
{
    const wet_said_t s = wet_said(w);
    if (s.squeak) { h->squeaks++; h->strength = fmaxf(h->strength, s.strength); }
    h->snaps += s.snap;
}
static void finger_to(wet_t *w, vec2 at, heard_t *h) { wet_step(w, UPRIGHT, true, at, DT); if (h) hear(w, h); }
static vec2 between(vec2 a, vec2 b, float t) { return (vec2){a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t}; }
/* Down at a, to b at speed px/s, and up. Returns the steps it took, so that a twin can be left alone for as long. */
static int swipe(wet_t *w, vec2 a, vec2 b, float speed, heard_t *h)
{
    const int n = (int)ceilf(hypotf(b.x - a.x, b.y - a.y) * 60 / speed);
    for (int i = 0; i <= n; i++) finger_to(w, between(a, b, (float)i / n), h);
    wet_step(w, UPRIGHT, false, b, DT);
    if (h) hear(w, h);
    return n + 2;
}

/* ---- the tongue ---- */
/* The test path: an arc from (292, 366) to (230, 148) in 24 calls. */
static vec2 path(int i)
{
    const float k = i / 24.f, bow = sinf(3.14159265f * k);
    return (vec2){292 - 62 * k + 34 * bow, 366 - 218 * k - 14 * bow};
}
static wet_tongue_t tongue(int i)
{
    const vec2 a = path(i ? i - 1 : 0), b = path(i ? i : 1);
    const float press = i < 3 ? i / 3.f : i > 21 ? (24 - i) / 3.f : 1;
    return (wet_tongue_t){.at = path(i), .half = 55, .deep = 30, .dir = atan2f(b.y - a.y, b.x - a.x), .press = press};
}
static void lick_path(wet_t *w, int upto, vec2 g)
{
    for (int i = 1; i <= upto; i++) {
        const wet_tongue_t from = tongue(i - 1), to = tongue(i);
        wet_lick(w, &from, &to);
        step(w, 2, g);
    }
}
/* A straight lick, about 10 px a call. lift: the tongue then leaves the glass. */
static void stroke(wet_t *w, vec2 a, vec2 b, float press, vec2 g, bool lift)
{
    const int n = (int)ceilf(hypotf(b.x - a.x, b.y - a.y) / 10);
    wet_tongue_t from = {.at = a, .half = 55, .deep = 30, .dir = atan2f(b.y - a.y, b.x - a.x), .press = press}, to = from;
    for (int i = 1; i <= n; i++) {
        to.at = between(a, b, (float)i / n);
        wet_lick(w, &from, &to);
        step(w, 2, g);
        from = to;
    }
    if (!lift) return;
    to.press = 0;
    wet_lick(w, &from, &to);
    step(w, 2, g);
}
static float sum_at(const wet_t *w, int x0, int y0, int x1, int y1)
{
    float s = 0;
    for (int y = y0; y < y1; y += 3) for (int x = x0; x < x1; x += 3) s += wet_at(w, (vec2){x, y});
    return s;
}
static float from_path(float x, float y, int first, int last)
{
    float best = 1e9f;
    for (int i = first; i < last; i++) {
        const vec2 a = path(i), b = path(i + 1);
        const float dx = b.x - a.x, dy = b.y - a.y, t = fminf(1, fmaxf(0, ((x - a.x) * dx + (y - a.y) * dy) / (dx * dx + dy * dy)));
        best = fminf(best, hypotf(x - a.x - t * dx, y - a.y - t * dy));
    }
    return best;
}

/* ---- the tests ---- */
static void it_is_only_where_the_tongue_was(void)
{
    rig_t r = rig(1);
    const wet_tongue_t off = {.at = {100, 100}, .half = 55, .deep = 30}, off2 = {.at = {300, 300}, .half = 55, .deep = 30};
    wet_lick(r.w, &off, &off2);
    CHECK(shot(r.w) == 0 && sum_at(r.w, 0, 0, 480, 480) == 0);      /* no press, no spit */

    lick_path(r.w, 23, UPRIGHT);        /* the tongue is still down: no drips yet */
    CHECK(wet_active(r.w) && shot(r.w) > 5000);
    int stray = 0, middle = 0, covered = 0;
    for (int y = 0; y < 480; y++) for (int x = 0; x < 480; x++) {
        if (changed(x, y) && from_path(x, y, 0, 23) > 55 + 10) stray++;
        if (from_path(x, y, 4, 20) <= 20) { middle++; covered += changed(x, y); }
    }
    CHECK(stray == 0);
    CHECK(covered >= middle * 8 / 10);
    drop(r);

    r = rig(2);                         /* 40 px a tick, with a shallow tongue so that a gap would show */
    wet_tongue_t a = {.at = {60, 240}, .half = 55, .deep = 8, .press = 1};
    for (int x = 100; x <= 420; x += 40) {
        wet_tongue_t b = a;
        b.at.x = x;
        wet_lick(r.w, &a, &b);
        step(r.w, 1, UPRIGHT);
        a = b;
    }
    shot(r.w);
    for (int x = 66; x <= 414; x += 6) CHECK(count(x - 3, 225, x + 3, 255) > 6 * 30 / 2 && wet_at(r.w, (vec2){x, 240}) > 0);
    drop(r);
}

static void first_contact_can_be_stationary(void)
{
    rig_t r = rig(26);
    const wet_tongue_t off = {.at = {240, 240}, .half = 55, .deep = 30};
    wet_tongue_t on = off;
    on.press = 1;
    wet_lick(r.w, &off, &on);
    CHECK(wet_at(r.w, on.at) > 0 && shot(r.w) > 0);
    drop(r);
}

static void streaks_lie_along_the_path(void)
{
    for (int k = 0; k < 2; k++) {
        rig_t r = rig(3);
        const vec2 a = k ? (vec2){240, 90} : (vec2){90, 240}, b = k ? (vec2){240, 390} : (vec2){390, 240};
        stroke(r.w, a, b, 1, UPRIGHT, false);
        shot(r.w);
        float along = 0, across = 0;
        int n = 0;
        for (int u = 150; u <= 324; u += 3) for (int v = -35; v <= 29; v += 3, n++) {
            const vec2 p = k ? (vec2){240 + v, u} : (vec2){u, 240 + v}, q = k ? (vec2){240 + v, u + 6} : (vec2){u + 6, 240 + v}, s = k ? (vec2){240 + v + 6, u} : (vec2){u, 240 + v + 6};
            along += fabsf(wet_at(r.w, q) - wet_at(r.w, p));
            across += fabsf(wet_at(r.w, s) - wet_at(r.w, p));
        }
        CHECK(across / n > .005f);
        CHECK(across >= 2 * along);
        drop(r);
    }
}

/* The test path left alone, upright, photographed every tenth of a second until nothing is left. */
static struct { int cov[310], n, after; bool ended; } dry;
static void run_dry(void)
{
    if (dry.n) return;
    rig_t r = rig(4);
    lick_path(r.w, 24, UPRIGHT);
    while (dry.n < 300 && !dry.ended) {
        dry.cov[dry.n] = shot(r.w);
        if (!wet_active(r.w)) { dry.ended = true; dry.after = dry.cov[dry.n]; }
        else step(r.w, 6, UPRIGHT);
        dry.n++;
    }
    drop(r);
}
static void it_dries_gradually(void)
{
    run_dry();
    int peak = 0;
    for (int i = 0; i < dry.n; i++) if (dry.cov[i] > peak) peak = dry.cov[i];
    CHECK(peak > 5000 && dry.ended);
    for (int i = 11; i < dry.n; i++) CHECK(dry.cov[i - 1] - dry.cov[i] <= peak * 4 / 100);
    for (int i = dry.n - 11; i >= 0 && i < dry.n - 1; i++) CHECK(dry.cov[i] < peak * 2 / 100);
}
static void gone_in_nine_to_twelve_seconds(void)
{
    run_dry();
    CHECK(dry.ended);
    const float t = (dry.n - 1) * .1f;
    CHECK(t >= 9 && t <= 12);
    CHECK(dry.after == 0);
}

static void invisible_film_stops_drawing(void)
{
    run_dry();
    int last = dry.n - 1;
    while (last > 0 && !dry.cov[last]) last--;
    CHECK(dry.n - 1 - last <= 5);       /* allow the rolling pass to reach the last row */
}

static void thin_goes_before_thick(void)
{
    rig_t r = rig(5), once = rig(6), twice = rig(6);
    const vec2 a = {240, 120}, b = {240, 260};
    stroke(once.w, a, b, .4f, UPRIGHT, true); step(once.w, 2 * (14 * 2 + 2), UPRIGHT);
    stroke(twice.w, a, b, .4f, UPRIGHT, true); stroke(twice.w, a, b, .4f, UPRIGHT, true); step(twice.w, 14 * 2 + 2, UPRIGHT);
    shot(once.w); shot(twice.w);
    CHECK(sum_at(twice.w, 200, 140, 280, 220) > 1.1f * sum_at(once.w, 200, 140, 280, 220));     /* a second lick adds */

    stroke(r.w, (vec2){130, 120}, (vec2){130, 260}, .4f, UPRIGHT, true);
    stroke(r.w, (vec2){350, 120}, (vec2){350, 260}, 1, UPRIGHT, true);
    shot(r.w);
    CHECK(sum_at(r.w, 310, 140, 390, 220) > 1.3f * sum_at(r.w, 90, 140, 170, 220));
    float gone[2] = {0, 0};
    for (int i = 1; i <= 80 && (!gone[0] || !gone[1]); i++) {
        step(r.w, 12, UPRIGHT);
        shot(r.w);
        for (int k = 0; k < 2; k++) {
            float most = 0;
            for (int y = 140; y < 220; y += 3) for (int x = 90 + 220 * k; x < 170 + 220 * k; x += 3) most = fmaxf(most, wet_at(r.w, (vec2){x, y}));
            if (!gone[k] && most < .05f) gone[k] = i * .2f;
        }
    }
    CHECK(gone[0] > 0 && gone[1] > 0);
    CHECK(gone[0] + 1.2f <= gone[1]);         /* the thin one is also half a second the older */
    drop(r); drop(once); drop(twice);
}

static void paw_marks_go_last(void)
{
    rig_t r = rig(7);
    const vec2 paw[2] = {{85, 110}, {400, 110}};
    wet_paw(r.w, paw[0], 26); wet_paw(r.w, paw[1], 26);
    shot(r.w);
    CHECK(count(40, 65, 130, 155) > 200 && count(355, 65, 445, 155) > 200);
    CHECK(wet_at(r.w, paw[0]) == 0 && wet_at(r.w, paw[1]) == 0);
    lick_path(r.w, 24, UPRIGHT);
    float last_paw = 0, last_rest = 0;
    bool ended = false;
    for (int i = 0; i < 150 && !ended; i++) {
        const int all = shot(r.w), marks = count(40, 65, 130, 155) + count(355, 65, 445, 155);
        if (marks) last_paw = i * .2f;
        if (all - marks) last_rest = i * .2f;
        ended = !wet_active(r.w);
        step(r.w, 12, UPRIGHT);
    }
    CHECK(ended && last_rest > 5);
    printf("paw marks linger %.1f s after the spit\n", last_paw - last_rest);
    NEAR(last_paw - last_rest, 4, .5);
    drop(r);
}

/* A wide lick across the screen, not quite full, for a finger to go along. */
static void band(wet_t *w, float press)
{
    stroke(w, (vec2){100, 240}, (vec2){380, 240}, press, UPRIGHT, true);
    step(w, 12, UPRIGHT);
}
/* A level film makes the finger's own streaks measurable. */
static void level_film(wet_t *w)
{
    for (int y = 30; y <= 130; y++) for (int x = 30; x <= 130; x++)
        put_spit(w, x, y, 200, loss(&w->spit, y));
}
static void the_first_wipe_leaves_streaks(void)
{
    rig_t r = rig(8);
    level_film(r.w);
    for (int x = 48; x <= 432; x += 6) wet_step(r.w, FLAT, true, (vec2){x, 240}, DT);
    float left = 0, across = 0, along = 0;
    for (int y = 213; y <= 267; y += 3) for (int x = 120; x <= 360; x += 3) {
        const float v = wet_at(r.w, (vec2){x, y});
        left += v;
        if (y > 213) across += fabsf(v - wet_at(r.w, (vec2){x, y - 3}));
        along += fabsf(v - wet_at(r.w, (vec2){x - 3, y}));
    }
    left /= sum_at(r.w, 120, 141, 363, 198);
    CHECK(left >= .15f && left <= .25f);
    CHECK(across > 15 && across > 2 * along);
    CHECK(wet_at(r.w, (vec2){240, 210}) == wet_at(r.w, (vec2){240, 150}));
    drop(r);
}

static void the_second_leaves_nothing(void)
{
    const vec2 a = {60, 240}, b = {420, 240};
    for (int lift_first = 0; lift_first <= 1; lift_first++) {
        rig_t r = rig(8);
        level_film(r.w);
        /* The film may already have sagged. The pad and trace stay put. */
        if (lift_first) r.w->sag.y = 12;
        wet_paw(r.w, (vec2){210, 240}, 22);
        cloud(r.w, (vec2){300, 240}, 22, 1, true);
        wet_step(r.w, FLAT, true, a, DT);
        wet_step(r.w, FLAT, true, b, DT);
        CHECK(sum_at(r.w, 150, 219, 330, 261) > 0);
        if (lift_first) {
            step(r.w, 1, FLAT);
            wet_step(r.w, FLAT, true, b, DT);
        }
        wet_step(r.w, FLAT, true, a, DT);
        CHECK(sum_at(r.w, 150, 213, 330, 268) == 0);
        for (int y = 71; y <= 89; y++) for (int x = 50; x < 110; x++)
            CHECK(!r.w->trace.c[y * N + x] && !r.w->paw.c[y * N + x]);
        shot(r.w);
        CHECK(count(150, 222, 330, 258) == 0);
        /* A new trace has its own first pass. */
        step(r.w, 1, FLAT);
        cloud(r.w, (vec2){300, 240}, 22, 1, true);
        wet_step(r.w, FLAT, true, a, DT);
        wet_step(r.w, FLAT, true, b, DT);
        CHECK(r.w->trace.c[80 * N + 100] > 0 && r.w->trace.c[80 * N + 100] < 60);
        drop(r);
    }
}

static void a_fast_wipe_has_no_gaps(void)
{
    rig_t r = rig(11);
    level_film(r.w);
    wet_step(r.w, FLAT, true, (vec2){30, 30}, DT);
    wet_step(r.w, FLAT, true, (vec2){450, 450}, DT);
    for (int x = 135; x <= 345; x += 3) for (int off = -42; off <= 42; off += 3) {
        const float here = wet_at(r.w, (vec2){x, x + off});
        if (abs(off) <= 39) CHECK(here > .09f && here < .21f);
        else CHECK(here > .75f);
    }
    drop(r);
}

static void only_the_second_swipe_squeaks(void)
{
    float strength[2] = {0, 0};
    for (int k = 0; k < 2; k++) {
        rig_t r = rig(9);
        band(r.w, 1);
        heard_t first = {0}, second = {0};
        swipe(r.w, (vec2){40, 240}, (vec2){440, 240}, 500, &first);
        for (int i = 0; i < 6; i++) { step(r.w, 1, UPRIGHT); hear(r.w, &first); }
        CHECK(first.squeaks == 0);
        swipe(r.w, (vec2){40, 240}, (vec2){440, 240}, k ? 700 : 200, &second);
        CHECK(second.squeaks == 1);
        strength[k] = second.strength;
        drop(r);
    }
    CHECK(strength[0] > 0 && strength[1] > strength[0]);

    rig_t r = rig(9), twin = rig(9);       /* dabbing to and fro over 20 px is one swipe */
    band(r.w, 1); band(twin.w, 1);
    heard_t h = {0};
    for (int i = 0; i < 72; i++) {
        const int p = i % 12;
        finger_to(r.w, (vec2){230 + (p < 6 ? p : 12 - p) * (20.f / 6), 240}, &h);
    }
    step(twin.w, 72, UPRIGHT);
    CHECK(h.squeaks == 0);
    shot(r.w); shot(twin.w);
    CHECK(sum_at(r.w, 232, 232, 250, 250) > .10f * sum_at(twin.w, 232, 232, 250, 250));
    drop(r); drop(twin);
}

static void lifting_leaves_no_string(void)
{
    rig_t r = rig(10), twin = rig(10);
    level_film(r.w); level_film(twin.w);
    for (int i = 0; i < 30; i++) wet_step(r.w, FLAT, true, (vec2){240, 240}, DT);
    step(twin.w, 30, FLAT);
    CHECK(!memcmp(r.w->spit.c, twin.w->spit.c, N * N));
    step(r.w, 1, FLAT);
    CHECK(!drips(r.w));
    step(r.w, 300, FLAT);
    CHECK(!wet_said(r.w).snap);
    drop(r); drop(twin);
}

static void a_touched_drip_is_wiped_off(void)
{
    rig_t r = rig(12);
    wet_fling(r.w, (vec2){240, 150}, FLAT, 15, .1f);
    step(r.w, 30, FLAT);
    CHECK(r.w->nb == 1);
    const vec2 p = r.w->b[0].p;
    wet_step(r.w, FLAT, true, (vec2){60, p.y}, DT);
    wet_step(r.w, FLAT, true, (vec2){420, p.y}, DT);
    if (r.w->nb) NEAR(r.w->b[0].p.x, p.x, .01);
    step(r.w, 7, FLAT);
    CHECK(!drips(r.w) && shot(r.w) == 0);

    /* A tap does it too, without moving. */
    wet_clear(r.w);
    wet_fling(r.w, (vec2){240, 150}, FLAT, 15, .1f);
    step(r.w, 30, FLAT);
    CHECK(r.w->nb == 1);
    wet_step(r.w, FLAT, true, r.w->b[0].p, DT);
    step(r.w, 9, FLAT);
    CHECK(!drips(r.w));

    /* Cross just the neck, then the running head. */
    wet_clear(r.w);
    strand_t *s = &r.w->s[0];
    *s = (strand_t){.on = true, .a = {240, 90}, .m = {240, 180}, .h = {240, 270},
                    .r = 15, .r0 = 16, .neck = 5, .hv = {0, 60}};
    wet_step(r.w, UPRIGHT, true, (vec2){90, 180}, DT);
    wet_step(r.w, UPRIGHT, true, (vec2){390, 180}, DT);
    shot(r.w);
    CHECK(count(180, 160, 300, 200) == 0 && count(210, 85, 270, 140) > 0);
    CHECK(wet_at(r.w, (vec2){240, 272}) > .9f);
    CHECK(r.w->nb == 1 && wet_at(r.w, s->h) == 0);
    step(r.w, 15, UPRIGHT);
    CHECK(wet_at(r.w, (vec2){240, 288}) > .7f);
    wet_step(r.w, UPRIGHT, true, (vec2){390, 290}, DT);
    wet_step(r.w, UPRIGHT, true, (vec2){90, 290}, DT);
    step(r.w, 7, UPRIGHT);
    CHECK(shot(r.w) == 0);

    /* Touch the attached head at its rim. No detached copy may survive. */
    *s = (strand_t){.on = true, .a = {240, 90}, .m = {240, 150}, .h = {240, 210},
                    .r = 15, .r0 = 16, .neck = 5};
    wet_step(r.w, FLAT, true, (vec2){90, 252}, DT);
    wet_step(r.w, FLAT, true, (vec2){390, 252}, DT);
    step(r.w, 7, FLAT);
    CHECK(!drips(r.w) && shot(r.w) == 0);
    drop(r);
}

/* Three strips reaching the edge, with the thickest film 240 px back when upright. */
static void edge_lick(wet_t *w, vec2 g)
{
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
        const float t = (x * C - 240) * g.x + (y * C - 240) * g.y;
        const float side = (y * C - 240) * g.x - (x * C - 240) * g.y;
        if (t < -120 || (fabsf(side) > 12 && fabsf(fabsf(side) - 150) > 12)) continue;
        w->mark[y * N + x] = LAST;
        put_spit(w, x, y, 200 - (int)fminf(120, fabsf(t)), loss(&w->spit, y));
    }
    w->due = true;
    step(w, 1, g);
}

static void long_drips_run_at_least_190_px(void)
{
    const vec2 pull[] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}, {-.6f, .8f}};
    for (int k = 0; k < 5; k++) {
        rig_t r = rig(21);
        const vec2 g = pull[k];
        edge_lick(r.w, g);
        for (int i = 0; i < 3; i++) {
            const strand_t *s = &r.w->s[i];
            CHECK(s->on);
            const vec2 end = {s->a.x + 190 * g.x, s->a.y + 190 * g.y};
            CHECK(end.x >= 0 && end.x <= 480 && end.y >= 0 && end.y <= 480);
            if (k < 4) NEAR((s->a.x - 240) * g.x + (s->a.y - 240) * g.y, 0, 1);
        }
        if (k == 0) {
            int ran = 0;
            for (int j = 0; j < 8 * 60; j++) {
                step(r.w, 1, g);
                for (int b = 0; b < r.w->nb; b++) if (r.w->b[b].p.y >= 430 && r.w->b[b].flat == 0)
                    ran |= 1 << (int)(r.w->b[b].p.x / 160);
            }
            CHECK(ran == 7);
        }
        drop(r);
    }
}

static void long_drips_keep_apart(void)
{
    rig_t r = rig(23);
    /* Plenty of lanes, with tempting thicker patches over both eyes. */
    for (int x = 20; x <= 140; x++) {
        r.w->mark[60 * N + x] = LAST;
        put_spit(r.w, x, 60, x == 50 || x == 110 ? 255 : 180, loss(&r.w->spit, 60));
    }
    r.w->due = true;
    step(r.w, 1, UPRIGHT);
    const float radius[] = {18, 15, 13}, delay[] = {.10f, .45f, .90f};
    for (int i = 0; i < 3; i++) {
        const strand_t *s = &r.w->s[i];
        CHECK(s->on);
        NEAR(s->r0, radius[i], .01);
        NEAR(s->wait + DT, delay[i], .001);
        for (int j = 0; j < i; j++) CHECK(fabsf(s->a.x - r.w->s[j].a.x) >= 60);
        CHECK(fabsf(s->a.x - 150) >= 45 && fabsf(s->a.x - 330) >= 45);
    }
    step(r.w, 100, UPRIGHT);
    for (int i = 0; i < 3; i++) CHECK(r.w->s[i].h.y > 180 + 20);
    drop(r);
}

static void drips_stop_at_the_edge(void)
{
    static const vec2 G[4] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};
    static const vec2 A[4] = {{140, 245}, {140, 235}, {245, 140}, {235, 140}};
    static const vec2 B[4] = {{340, 245}, {340, 235}, {245, 340}, {235, 340}};
    static const int EDGE[4][4] = {{0, 468, 480, 480}, {0, 0, 480, 12}, {468, 0, 480, 480}, {0, 0, 12, 480}};
    static const int FAR[4][4] = {{0, 0, 480, 100}, {0, 380, 480, 480}, {0, 0, 100, 480}, {380, 0, 480, 480}};
    for (int k = 0; k < 4; k++) {
        rig_t r = rig(12);
        step(r.w, 30, G[k]);
        stroke(r.w, A[k], B[k], 1, G[k], true);
        int arrived = -1;
        bool stayed = false;
        for (int i = 0; i < 40 && !stayed; i++) {       /* every quarter second */
            shot(r.w);
            int box[4];
            if (wet_shape(r.w, box)) CHECK(box[0] >= 0 && box[1] >= 0 && box[2] <= 480 && box[3] <= 480);
            CHECK(count(FAR[k][0], FAR[k][1], FAR[k][2], FAR[k][3]) == 0);
            const int at_edge = count(EDGE[k][0], EDGE[k][1], EDGE[k][2], EDGE[k][3]);
            if (arrived < 0 && at_edge) arrived = i;
            if (arrived >= 0 && i == arrived + 4) { CHECK(at_edge > 0); stayed = true; }
            step(r.w, 15, G[k]);
        }
        CHECK(arrived >= 0);
        drop(r);
    }
}

static void diagonal_pull_reaches_the_corner(void)
{
    rig_t r = rig(27);
    const vec2 pull = {-.707f, .707f};
    stroke(r.w, (vec2){408, 374}, (vec2){464, 374}, 1, pull, true);
    shot(r.w);
    CHECK(count(0, 450, 480, 480) == 0);
    step(r.w, 360, pull);
    shot(r.w);
    CHECK(count(0, 450, 480, 480) > 40);
    drop(r);
}

static void flat_means_still(void)
{
    static uint16_t was[480 * 480];
    static float at[480 * 480];
    rig_t r = rig(13);
    lick_path(r.w, 24, FLAT);
    step(r.w, 60, FLAT);
    shot(r.w);
    memcpy(was, img, sizeof was);
    float mass[2] = {0}, cx[2] = {0}, cy[2] = {0};
    for (int y = 0; y < 480; y++) for (int x = 0; x < 480; x++) {
        const float a = at[y * 480 + x] = wet_at(r.w, (vec2){x, y});
        mass[0] += a; cx[0] += a * x; cy[0] += a * y;
    }
    step(r.w, 60, FLAT);
    shot(r.w);
    int wet = 0, moved = 0;
    for (int y = 0; y < 480; y++) for (int x = 0; x < 480; x++) {
        const float a = wet_at(r.w, (vec2){x, y});
        mass[1] += a; cx[1] += a * x; cy[1] += a * y;
        const uint16_t p = was[y * 480 + x], q = img[y * 480 + x];
        if (p == row[x] || q == row[x] || fabsf(a - at[y * 480 + x]) > .15f) continue;  /* dried, not moved */
        wet++;
        moved += abs((p >> 11) - (q >> 11)) > 4 || abs((p >> 5 & 63) - (q >> 5 & 63)) > 8 || abs((p & 31) - (q & 31)) > 4;
    }
    CHECK(wet > 3000);
    CHECK(moved < wet * 3 / 100);
    CHECK(mass[1] > 0);
    NEAR(cx[1] / mass[1], cx[0] / mass[0], 6);
    NEAR(cy[1] / mass[1], cy[0] / mass[0], 6);
    drop(r);
}

/* Changed pixels as a share of an annulus round the middle of the screen. */
static float misted(int r0, int r1)
{
    int n = 0, in = 0;
    for (int y = 0; y < 480; y++) for (int x = 0; x < 480; x++) {
        const int d = (x - 240) * (x - 240) + (y - 240) * (y - 240);
        if (d < r0 * r0 || d >= r1 * r1) continue;
        n++; in += changed(x, y);
    }
    return (float)in / n;
}
static void breath_fades_from_outside_in(void)
{
    rig_t r = rig(14);
    wet_breathe(r.w, (vec2){240, 240}, 100, 1);
    step(r.w, 6, UPRIGHT);
    shot(r.w);
    const float inner = misted(0, 25), outer = misted(62, 78);
    CHECK(wet_active(r.w) && inner > .8f && outer > .5f);
    CHECK(sum_at(r.w, 140, 140, 340, 340) == 0);        /* breath is not spit */
    float inner_gone = 0, outer_gone = 0, gone = 0;
    for (int i = 2; i <= 50 && !gone; i++) {
        step(r.w, 6, UPRIGHT);
        shot(r.w);
        if (!inner_gone && misted(0, 25) < .1f * inner) inner_gone = i * .1f;
        if (!outer_gone && misted(62, 78) < .1f * outer) outer_gone = i * .1f;
        if (!wet_active(r.w)) gone = i * .1f;
    }
    CHECK(outer_gone > 0 && inner_gone > 0 && outer_gone + .2f <= inner_gone);
    CHECK(gone >= 1.8f && gone <= 3.5f);
    drop(r);
}

static void drying_forgets_the_last_finger(void)
{
    rig_t r = rig(15);
    wet_breathe(r.w, (vec2){240, 240}, 60, .2f);
    for (int i = 0; i < 120 && wet_active(r.w); i++) finger_to(r.w, (vec2){100, 240}, NULL);
    CHECK(!wet_active(r.w));
    /* While dry she gets no wet_step, even on release. */
    wet_breathe(r.w, (vec2){240, 240}, 60, 1);
    finger_to(r.w, (vec2){370, 240}, NULL);
    shot(r.w);
    CHECK(misted(0, 20) > .9f);
    drop(r);
}

static void finger_draws_in_breath(void)
{
    rig_t r = rig(15), twin = rig(15);
    wet_breathe(r.w, (vec2){240, 240}, 110, 1);
    wet_breathe(twin.w, (vec2){240, 240}, 110, 1);
    step(twin.w, swipe(r.w, (vec2){90, 240}, (vec2){390, 240}, 700, NULL), UPRIGHT);
    long line[2] = {0}, beside[2] = {0};
    for (int k = 0; k < 2; k++) {
        shot(k ? twin.w : r.w);
        for (int x = 200; x < 280; x++) {
            for (int y = 228; y <= 252; y++) line[k] += differs(img[y * 480 + x], row[x]);
            for (int y = 180; y <= 190; y++) beside[k] += differs(img[y * 480 + x], row[x]) + differs(img[(480 - y) * 480 + x], row[x]);
        }
    }
    CHECK(line[1] > 0 && beside[1] > 0);
    CHECK(line[0] < line[1] / 2);
    CHECK(beside[0] > beside[1] * 7 / 10);
    drop(r); drop(twin);
}

static const vec2 SNEEZE = {240, 268};

/* Estimate the share of cool white in a patch by projecting all three
 * channels onto the change from the dry colour to the frost colour. */
static float frost(uint16_t dry, int x0, int y0, int width, int height)
{
    const int r = dry >> 11, g = dry >> 5 & 63, b = dry & 31;
    const int dr = 24 - r, dg = 52 - g, db = 26 - b;
    int sum = 0;
    for (int y = y0; y < y0 + height; y++) for (int x = x0; x < x0 + width; x++) {
        const int c = img[y * 480 + x];
        sum += ((c >> 11) - r) * dr + ((c >> 5 & 63) - g) * dg + ((c & 31) - b) * db;
    }
    return (float)sum / (width * height * (dr * dr + dg * dg + db * db));
}
static void solid(wet_t *w, uint16_t colour)
{
    for (int i = 0; i < 480 * 480; i++) img[i] = colour;
    frame(w, img, 268, NULL);
}
static void mist_is_plain_to_see(void)
{
    rig_t r = rig(31);
    wet_breathe(r.w, SNEEZE, 88, 1);
    solid(r.w, 0);
    NEAR(frost(0, 235, 263, 11, 11), .62, .025);
    const uint16_t thick = mix565(0, rgb565(198, 208, 214), 20);
    for (int y = 263; y <= 273; y++) for (int x = 235; x <= 245; x++)
        CHECK(differs(img[y * 480 + x], thick) <= 3);
    step(r.w, 9, UPRIGHT);
    const uint16_t colours[] = {0, 0xffff, rgb565(167, 178, 139)};
    for (int i = 0; i < 3; i++) {
        solid(r.w, colours[i]);
        const float middle = frost(colours[i], 210, 238, 60, 60);
        printf("sneeze over %04x at 0.15 s: %.3f\n", colours[i], middle);
        CHECK(middle >= .55f && middle <= .63f);
        for (int x = 210; x < 270; x += 10) CHECK(frost(colours[i], x, 263, 10, 10) >= .55f);
        CHECK(frost(colours[i], 304, 263, 10, 10) > .05f);
        CHECK(frost(colours[i], 331, 263, 10, 10) == 0);
    }
    step(r.w, 159, UPRIGHT);
    solid(r.w, 0);
    CHECK(frost(0, 230, 258, 20, 20) > .01f && frost(0, 300, 258, 20, 20) == 0);
    step(r.w, 42, UPRIGHT);
    CHECK(!wet_active(r.w));
    drop(r);
}

static void mist_softens_what_is_behind(void)
{
    rig_t r = rig(32);
    wet_breathe(r.w, SNEEZE, 88, 1);
    wet_breathe(r.w, (vec2){0, 0}, 34, 1);
    wet_breathe(r.w, (vec2){479, 479}, 34, 1);
    static uint16_t whole[480 * 480];
    const int splits[] = {480, 1, 267, 268, 479};
    for (int k = 0; k < 3; k++) {
        for (int s = 0; s < 5; s++) {
            for (int y = 0; y < 480; y++) for (int x = 0; x < 480; x++)
                img[y * 480 + x] = (k == 0 ? x : k == 1 ? y : x + y) & 1 ? 0xffff : 0;
            memset(r.ring, s, WET_RING_BYTES);
            frame(r.w, img, splits[s], NULL);
            if (!s) memcpy(whole, img, sizeof whole);
            else CHECK(!memcmp(whole, img, sizeof whole));
        }
        int contrast = 0;
        for (int y = 248; y < 288; y++) for (int x = 220; x < 260; x++) {
            const int i = y * 480 + x;
            contrast += abs((img[i] >> 11) - (img[i + (k == 1 ? 480 : 1)] >> 11));
        }
        CHECK(contrast < 5 * 40 * 40);     /* tint alone would leave twelve levels */
    }
    drop(r);
}

static void a_line_in_the_mist_is_clean(void)
{
    rig_t r = rig(33), twin = rig(33);
    wet_breathe(r.w, SNEEZE, 88, 1);
    wet_breathe(twin.w, SNEEZE, 88, 1);
    step(twin.w, swipe(r.w, (vec2){130, 268}, (vec2){350, 268}, 800, NULL), UPRIGHT);
    float beside[2];
    solid(twin.w, 0);
    for (int i = 0; i < 2; i++) beside[i] = frost(0, 210, 237 + 57 * i, 60, 6);
    solid(r.w, 0);
    for (int i = 0; i < 2; i++) CHECK(frost(0, 210, 237 + 57 * i, 60, 6) > beside[i] + .025f);
    shot(r.w);
    CHECK(count(160, 247, 320, 290) == 0);
    CHECK(count(210, 237, 270, 243) == 360 && count(210, 294, 270, 300) == 360);
    drop(r); drop(twin);
}

static void paw_mark_has_toes(void)
{
    rig_t r = rig(34);
    for (int radius = 24; radius <= 48; radius += 24) {
        wet_clear(r.w);
        wet_paw(r.w, (vec2){240, 240}, radius);
        solid(r.w, 0);
        CHECK(frost(0, 237, 237 + radius / 3, 7, 7) > .02f);
        for (int y = 240 - radius; y <= 240 + radius; y++)
            for (int x = 240 - radius; x <= 240 + radius; x++)
                CHECK(frost(0, x, y, 1, 1) <= .11f);
        int toes = 0;
        bool on_toe = false;
        for (int x = 240 - radius; x <= 240 + radius; x++) {
            bool above = false;
            for (int y = 240 - radius; y < 240 - radius / 5; y++) above |= frost(0, x, y, 1, 1) > .04f;
            if (above && !on_toe) toes++;
            on_toe = above;
        }
        CHECK(toes == 4);
        CHECK(frost(0, 240 - radius / 2, 240 + radius / 3, radius, 1) > .025f);
        CHECK(frost(0, 240 - radius, 240 - radius, 2 * radius, 1) < .02f);
    }
    drop(r);
}

static void paw_smudges_are_patchy_and_fade(void)
{
    rig_t r = rig(34);
    wet_paw(r.w, (vec2){240, 240}, 48);
    solid(r.w, 0);
    /* Look well inside the pad, away from the soft rim. */
    float faint = 1, bright = 0;
    for (int y = 249; y <= 263; y++) for (int x = 224; x <= 252; x++) {
        const float patch = frost(0, x, y, 5, 5);
        faint = fminf(faint, patch);
        bright = fmaxf(bright, patch);
    }
    CHECK(faint < .02f && bright > .065f);
    float previous = frost(0, 192, 192, 96, 96);
    for (int i = 1; i <= 4; i++) {
        step(r.w, 60, UPRIGHT);
        solid(r.w, 0);
        const float now = frost(0, 192, 192, 96, 96);
        CHECK(now < previous);
        previous = now;
    }
    step(r.w, 30, UPRIGHT);
    CHECK(!wet_active(r.w));
    drop(r);
}

static void mist_has_no_bands(void)
{
    rig_t r = rig(35);
    wet_breathe(r.w, SNEEZE, 88, 1);
    for (int t = 0; t < 6; t++) {
        solid(r.w, 0);
        int prev = 0;
        for (int y = 175; y <= 361; y++) {
            int sum = 0;
            for (int x = 210; x < 270; x++) sum += img[y * 480 + x] >> 11;
            CHECK(abs(sum - prev) < 2 * 60);
            prev = sum;
        }
        step(r.w, 30, UPRIGHT);
    }
    drop(r);
}

static void left_follows_wiping(void)
{
    rig_t r = rig(16), alone = rig(16);
    stroke(r.w, (vec2){100, 240}, (vec2){380, 240}, 1, UPRIGHT, false);
    CHECK(wet_left(r.w) >= .95f && wet_left(r.w) <= 1);
    stroke(alone.w, (vec2){100, 240}, (vec2){380, 240}, 1, UPRIGHT, true);
    const float fresh = wet_left(alone.w);
    step(alone.w, 300, UPRIGHT);
    const float later = wet_left(alone.w);
    step(alone.w, 600, UPRIGHT);
    CHECK(later < fresh - .1f && wet_left(alone.w) < .02f && wet_left(alone.w) >= 0);

    const wet_tongue_t end = {.at = {380, 240}, .half = 55, .deep = 30, .press = 1}, up = {.at = {380, 240}, .half = 55, .deep = 30};
    wet_lick(r.w, &end, &up);
    static const float Y[] = {240, 194, 286};
    for (int k = 0; k < 3; k++) swipe(r.w, (vec2){30, Y[k]}, (vec2){450, Y[k]}, 850, NULL);
    /* Adjacent strokes overlap and the first strip has dried for a second. */
    CHECK(wet_left(r.w) >= .06f && wet_left(r.w) <= .25f);
    for (int k = 0; k < 3; k++) swipe(r.w, (vec2){30, Y[k]}, (vec2){450, Y[k]}, 850, NULL);
    CHECK(wet_left(r.w) >= 0 && wet_left(r.w) < .08f);
    drop(r); drop(alone);
}

static void covered(wet_t *w)
{
    int b[4], outside = 0;
    background(full, 480 + 2 * GUARD);
    const bool any = frame(w, img, 240, b);
    CHECK(any);
    for (int y = 0; y < 480; y++) for (int x = 0; x < 480; x++) outside += changed(x, y) && (x < b[0] || x > b[2] || y < b[1] || y > b[3]);
    CHECK(outside == 0);
    for (int i = 0; i < GUARD * 480; i++) if (full[i] != row[i % 480] || img[480 * 480 + i] != row[i % 480]) { CHECK(0); break; }
}
static void box_covers_every_changed_pixel(void)
{
    rig_t r = rig(17);
    lick_path(r.w, 12, UPRIGHT); covered(r.w);
    lick_path(r.w, 24, UPRIGHT); covered(r.w);
    for (int i = 0; i < 4; i++) { step(r.w, 45, (vec2){.6f, .8f}); covered(r.w); }
    for (int i = 0; i < 20; i++) finger_to(r.w, (vec2){280, 260}, NULL);
    for (int i = 1; i <= 16; i++) { finger_to(r.w, (vec2){280 + 9 * i, 260 - 3 * i}, NULL); if (i % 4 == 0) covered(r.w); }
    step(r.w, 3, UPRIGHT); covered(r.w);
    wet_breathe(r.w, (vec2){90, 90}, 70, 1); wet_paw(r.w, (vec2){420, 430}, 30);
    covered(r.w);
    drop(r);
}

static void halves_equal_whole(void)
{
    static uint16_t whole[480 * 480];
    rig_t r = rig(18);
    wet_paw(r.w, (vec2){390, 110}, 30);
    lick_path(r.w, 24, UPRIGHT);
    wet_breathe(r.w, (vec2){170, 250}, 70, .7f);
    for (int moment = 0; moment < 2; moment++) {
        background(full, 480 + 2 * GUARD);
        if (wet_shape(r.w, (int[4]){0})) {      /* one part, all of it */
            wet_fill(r.w, 0); wet_fill(r.w, 1);
            wet_seam(r.w, img, 480);
            wet_draw(r.w, img, 0, 480, 480, 0);
        }
        CHECK(count(0, 0, 480, 480) > 3000);
        memcpy(whole, img, sizeof whole);
        static const int SPLIT[] = {100, 101, 163, 240, 317, 380};
        for (int i = 0; i < 6; i++) for (int order = 0; order < 2; order++) {
            const int split = SPLIT[i];
            background(full, 480 + 2 * GUARD);
            if (!wet_shape(r.w, (int[4]){0})) continue;
            wet_fill(r.w, order); wet_fill(r.w, !order);
            wet_seam(r.w, img, split);
            for (int n = 0; n < 2; n++) {
                const int part = n ^ order;
                wet_draw(r.w, img, part ? split : 0, part ? 480 : split, split, part);
            }
            CHECK(!memcmp(whole, img, sizeof whole));
        }
        step(r.w, 70, UPRIGHT);
        for (int i = 0; i < 12; i++) finger_to(r.w, (vec2){180 + 12 * i, 240}, NULL);
    }
    drop(r);
}

/* The bands hide a read from the wrong row. Give every row its own pattern and
 * draw the bottom half first, then check that the top stayed untouched. */
static void splits_at_the_edges(void)
{
    static uint16_t original[480 * 480], whole[480 * 480];
    static uint8_t top[WET_RING_BYTES / 2];
    for (int i = 0; i < 480 * 480; i++) original[i] = (uint16_t)(i * 137);
    rig_t r = rig(23);
    stroke(r.w, (vec2){0, 2}, (vec2){180, 2}, 1, FLAT, true);
    lick_path(r.w, 24, UPRIGHT);
    step(r.w, 180, UPRIGHT);
    stroke(r.w, (vec2){300, 478}, (vec2){479, 478}, 1, FLAT, true);
    memcpy(whole, original, sizeof whole);
    CHECK(frame(r.w, whole, 480, NULL));
    const int splits[] = {0, 1, 7, 15, 16, 217, 241, 378, 410, 464, 465, 478, 479};
    for (size_t i = 0; i < sizeof splits / sizeof *splits; i++) {
        const int split = splits[i];
        memcpy(img, original, sizeof original);
        memset(r.ring, i, WET_RING_BYTES);
        wet_seam(r.w, img, split);
        memcpy(top, r.ring, sizeof top);
        wet_draw(r.w, img, split, 480, split, 1);
        CHECK(!memcmp(r.ring, top, sizeof top));
        CHECK(!memcmp(img, original, split * sizeof row));
        wet_draw(r.w, img, 0, split, split, 0);
        CHECK(!memcmp(img, whole, sizeof whole));

        /* Just the seam is ready. As each strip is drawn, the previous one can refract it. */
        memset(img, 0, sizeof whole);
        memset(r.ring, 0, WET_RING_BYTES);
        int lo = split < WET_REACH ? 0 : split - WET_REACH;
        int hi = split > 480 - WET_REACH ? 480 : split + WET_REACH;
        memcpy(img + lo * 480, original + lo * 480, (hi - lo) * sizeof row);
        wet_seam(r.w, img, split);
        for (int y = split; y < 480; y += WET_REACH) {
            int next = hi + WET_REACH < 480 ? hi + WET_REACH : 480;
            memcpy(img + hi * 480, original + hi * 480, (next - hi) * sizeof row);
            wet_draw(r.w, img, y, hi, split, 1);
            hi = next;
        }
        for (int y = split; y > 0; y -= WET_REACH) {
            int next = lo > WET_REACH ? lo - WET_REACH : 0;
            memcpy(img + next * 480, original + next * 480, (lo - next) * sizeof row);
            wet_draw(r.w, img, lo, y, split, 0);
            lo = next;
        }
        CHECK(!memcmp(img, whole, sizeof whole));
    }
    drop(r);
}

static void new_rows_after_twenty_minutes(void)
{
    rig_t r = rig(24);
    for (int i = 0; i < 20 * 60 * 20; i++) {
        if (i % 20 == 0) wet_breathe(r.w, (vec2){80, 40}, 20, 1);
        wet_step(r.w, FLAT, false, NOWHERE, 1.f / 20);
    }
    wet_breathe(r.w, (vec2){240, 240}, 60, 1);
    shot(r.w);
    CHECK(misted(0, 25) > .8f);
    for (int i = 0; i < 80; i++) wet_step(r.w, FLAT, false, NOWHERE, 1.f / 20);
    CHECK(!wet_active(r.w));
    drop(r);
}

static void flat_lick_can_be_licked_again(void)
{
    rig_t r = rig(25);
    for (int k = 0; k < 2; k++) {
        for (int i = 1; i <= 24; i++) {
            const wet_tongue_t a = tongue(i - 1), b = tongue(i);
            wet_lick(r.w, &a, &b);
            wet_step(r.w, FLAT, false, NOWHERE, 1.f / 20);
        }
        CHECK(wet_left(r.w) > .95f);
    }
    for (int i = 0; i < 80; i++) wet_step(r.w, FLAT, false, NOWHERE, 1.f / 20);
    CHECK(shot(r.w) > 5000 && count(0, 410, 480, 480) == 0);
    for (int i = 0; i < 300; i++) wet_step(r.w, FLAT, false, NOWHERE, 1.f / 20);
    CHECK(!wet_active(r.w) && wet_left(r.w) == 0);
    drop(r);
}

static void clear_is_dry(void)
{
    rig_t r = rig(19);
    wet_paw(r.w, (vec2){100, 100}, 30);
    lick_path(r.w, 24, UPRIGHT);
    wet_breathe(r.w, (vec2){240, 240}, 100, 1);
    step(r.w, 60, UPRIGHT);
    for (int i = 0; i < 20; i++) finger_to(r.w, (vec2){240 + 4 * i, 250}, NULL);
    wet_clear(r.w);
    CHECK(!wet_active(r.w) && shot(r.w) == 0);
    CHECK(sum_at(r.w, 0, 0, 480, 480) == 0 && wet_left(r.w) == 0);
    for (int i = 0; i < 20; i++) finger_to(r.w, (vec2){320 - 4 * i, 250}, NULL);
    step(r.w, 60, UPRIGHT);
    CHECK(!wet_active(r.w) && shot(r.w) == 0);
    lick_path(r.w, 24, UPRIGHT);
    CHECK(wet_active(r.w) && shot(r.w) > 5000);
    drop(r);
}

static uint32_t seed;
static float any(float lo, float hi)
{
    seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
    return lo + (hi - lo) * ((seed >> 8) * (1.f / 16777216.f));
}
static void a_wipe_makes_nothing_new(void)
{
    rig_t r = rig(19);
    seed = 98765;
    lick_path(r.w, 24, FLAT);
    int peak = 32767;
    uint8_t before[N * N];
    for (int i = 0; i < 10; i++) {
        const int n = i % 3 == 0 ? 48 : i % 3 == 1 ? 2 : 12;
        const float y = any(140, 360);
        for (int j = 0; j <= n; j++) {
            memcpy(before, r.w->spit.c, sizeof before);
            const vec2 p = {100 + 300.f * j / n, y + (n == 12 ? any(-22, 22) : 0)};
            wet_step(r.w, FLAT, true, p, DT);
            CHECK(!drips(r.w));
            for (int k = 0; k < N * N; k++) CHECK(r.w->spit.c[k] <= before[k]);
            int box[4], now = 0;
            if (wet_shape(r.w, box)) {
                wet_fill(r.w, 0); wet_fill(r.w, 1);
                for (int k = 0; k < M * M; k++) if (r.w->h[k] > now) now = r.w->h[k];
            }
            CHECK(now <= peak);
            peak = now;
        }
        step(r.w, 1, FLAT);
        CHECK(!drips(r.w));
    }
    drop(r);
}

static void never_nan_and_never_outside(void)
{
    CHECK(wet_size() <= 260 * 1024);
    rig_t r = rig(20);
    uint16_t *px = malloc(480 * 480 * 2);       /* exactly the screen, so that the checker sees a step outside */
    seed = 987654321;
    for (int pass = 0; pass < 2; pass++) {
        const float dt = pass ? 1.f / 20 : DT;
        vec2 g = UPRIGHT, at = {240, 240}, v = {0, 0}, f = {240, 240}, fv = {0, 0};
        int licking = 0;
        bool down = false;
        for (int i = 0; i < (pass ? 400 : 1200); i++) {
            if (!licking && any(0, 1) < .03f) {
                licking = (int)any(3, 30);
                at = (vec2){any(0, 480), any(0, 480)};
                v = (vec2){any(-28, 28), any(-28, 28)};         /* at most 40 px a tick */
            }
            if (licking) {
                const float dir = atan2f(v.y, v.x);
                const wet_tongue_t a = {at, any(20, 70), any(8, 40), dir, any(0, 1)};
                at = (vec2){fminf(520, fmaxf(-40, at.x + v.x)), fminf(520, fmaxf(-40, at.y + v.y))};
                wet_tongue_t b = a;
                b.at = at;
                if (--licking == 0) b.press = 0;
                wet_lick(r.w, &a, &b);
            }
            if (any(0, 1) < .02f) wet_breathe(r.w, (vec2){any(0, 480), any(0, 480)}, any(10, 160), any(0, 1));
            if (any(0, 1) < .02f) wet_paw(r.w, (vec2){any(0, 480), any(0, 480)}, any(8, 50));
            if (any(0, 1) < .002f) wet_clear(r.w);
            if (any(0, 1) < .02f) g = any(0, 1) < .25f ? FLAT : (vec2){any(-2, 2), any(-2, 2)};
            if (any(0, 1) < .04f) down = !down;
            if (any(0, 1) < .10f) fv = any(0, 1) < .3f ? FLAT : (vec2){any(-35, 35), any(-35, 35)};
            f = (vec2){fminf(479, fmaxf(0, f.x + fv.x)), fminf(479, fmaxf(0, f.y + fv.y))};
            wet_step(r.w, g, down, f, dt);
            const wet_said_t said = wet_said(r.w);
            CHECK(!said.squeak || isfinite(said.strength));
            const float here = wet_at(r.w, licking ? at : f), left = wet_left(r.w);
            CHECK(here >= 0 && here <= 1 && left >= 0 && left <= 1);
            if (i % (pass ? 4 : 12)) continue;
            background(px, 480);
            int box[4];
            if (frame(r.w, px, (int)any(100, 381), box)) CHECK(box[0] >= 0 && box[1] >= 0 && box[2] <= 480 && box[3] <= 480 && box[0] <= box[2] && box[1] <= box[3]);
        }
    }
    free(px);
    drop(r);
}

static void same_seed_same_picture(void)
{
    static uint16_t first[480 * 480];
    rig_t r[2] = {rig_filled(21, 0x00), rig_filled(21, 0x5A)};
    for (int k = 0; k < 2; k++) wet_paw(r[k].w, (vec2){110, 120}, 30);
    for (int i = 1; i <= 24; i++) for (int k = 0; k < 2; k++) {
        const wet_tongue_t from = tongue(i - 1), to = tongue(i);
        wet_lick(r[k].w, &from, &to);
        step(r[k].w, 2, UPRIGHT);
    }
    for (int i = 0; i < 180; i++) {             /* step about: nothing may be shared between the two */
        for (int k = 0; k < 2; k++) wet_step(r[k].w, (vec2){.3f, .9f}, i >= 60 && i < 90, (vec2){100 + 4.f * i, 260}, DT);
        if (i == 30) for (int k = 0; k < 2; k++) wet_breathe(r[k].w, (vec2){240, 240}, 90, 1);
        if (i % 30 != 29) continue;
        shot(r[0].w);
        memcpy(first, img, sizeof first);
        shot(r[1].w);
        CHECK(!memcmp(first, img, sizeof first));
    }
    drop(r[0]); drop(r[1]);
}

/* For the lead to look at; nothing is compared with them. */
static void save_picture(const char *name)
{
    char p[512];
    snprintf(p, sizeof p, "%s/%s.565", TEST_OUT, name);
    FILE *f = fopen(p, "wb");
    CHECK(f);
    if (f) { CHECK(fwrite(img, 2, 480 * 480, f) == 480 * 480); CHECK(fclose(f) == 0); }
}
static void save(wet_t *w, const char *name)
{
    shot(w);
    save_picture(name);
}
static void mist_pictures(void)
{
    size_t bytes;
    uint8_t *lcd = slurp(TEST_GOLDEN "/lcd_neutral.565", &bytes);
    CHECK(bytes == 480 * sizeof row);
    rig_t r = rig(36);
    const int times[] = {9, 60, 120};
    const char *names[2][3] = {{"mist_015", "mist_1s", "mist_2s"}, {"mist_line_015", "mist_line_1s", "mist_line_2s"}};
    for (int line = 0; line <= 1; line++) {
        wet_clear(r.w);
        wet_breathe(r.w, SNEEZE, 88, 1);
        int tick = line ? swipe(r.w, (vec2){146, 297}, (vec2){334, 239}, 1700, NULL) : 0;
        for (int i = 0; i < 3; i++) {
            step(r.w, times[i] - tick, UPRIGHT);
            memcpy(img, lcd, bytes);
            frame(r.w, img, 260, NULL);
            save_picture(names[line][i]);
            tick = times[i];
        }
    }
    wet_clear(r.w);
    wet_breathe(r.w, (vec2){292, 392}, 40, .63f);
    /* Move the LCD down so its fine grid is under her sleeping nose. */
    memset(img, 0, bytes);
    memcpy(img + 144 * 480, lcd, (480 - 144) * sizeof row);
    frame(r.w, img, 260, NULL);
    save_picture("mist_sleep");
    wet_clear(r.w);
    wet_paw(r.w, (vec2){150, 206}, 42);
    wet_paw(r.w, (vec2){330, 206}, 42);
    memcpy(img, lcd, bytes);
    frame(r.w, img, 260, NULL);
    save_picture("mist_paws");
    free(lcd);
    drop(r);
}
static void time_mist(void)
{
    rig_t r = rig(36);
    wet_breathe(r.w, SNEEZE, 88, 1);
    background(img, 480);
    const clock_t start = clock();
    for (int i = 0; i < 300; i++) frame(r.w, img, 260, NULL);
    printf("mist %.2f us/frame, wet_size %zu\n", (clock() - start) * 1e6 / (300 * CLOCKS_PER_SEC), wet_size());
    drop(r);
}
/* Checksums of the two RGB565 pictures from before broad tongues were added. */
static uint32_t picture_hash(void)
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < 480 * 480 * 2; i++) h = (h ^ ((const uint8_t *)img)[i]) * 16777619u;
    return h;
}
static void a_narrow_tongue_is_unchanged(void)
{
    /* Exact steps along one axis keep the reference independent of libm and
     * whether the compiler combines a multiply and an add on the curved path. */
    rig_t r = rig(22);
    wet_tongue_t t = {.at = {100, 240}, .half = 55, .deep = 30, .press = 1};
    for (int i = 0; i < 8; i++) {
        wet_tongue_t from = t;
        t.at.x += 32;
        wet_lick(r.w, &from, &t);
        if (i == 0 || i == 7) {
            shot(r.w);
            CHECK(picture_hash() == (i ? 0x7aa1f9adu : 0x001d649fu));
        }
    }
    drop(r);
}
static void pictures(void)
{
    rig_t r = rig(22);
    lick_path(r.w, 24, UPRIGHT);
    save(r.w, "wet_lick");
    step(r.w, 180, UPRIGHT);
    save(r.w, "wet_3s_later");
    wet_clear(r.w);
    lick_path(r.w, 24, UPRIGHT);
    step(r.w, 30, UPRIGHT);
    swipe(r.w, (vec2){130, 260}, (vec2){410, 250}, 500, NULL);
    save(r.w, "wet_one_swipe");
    drop(r);
}

static void pressed_edge_fades_outside_the_patch(void)
{
    rig_t r = rig(41);
    wet_breathe(r.w, (vec2){240, 240}, 150, 1);
    wet_tongue_t t = {.at = {240, 240}, .half = 60, .deep = 90, .press = 1};
    wet_press(r.w, t);
    shot(r.w);
    for (int side = -1; side <= 1; side += 2) {
        CHECK(!changed(240, 240 + side * 60) && !changed(240 + side * 90, 240));
        const int mid = differs(img[(240 + side * 63) * 480 + 240], row[240]);
        const int full = differs(img[(240 + side * 66) * 480 + 240], row[240]);
        CHECK(mid > 0 && full > mid);
    }
    t.press = 0;
    wet_press(r.w, t);
    shot(r.w);
    CHECK(changed(240, 240));
    wet_clear(r.w);
    wet_paw(r.w, t.at, 40);
    CHECK(shot(r.w) > 100);
    t.press = 1;
    wet_press(r.w, t);
    CHECK(shot(r.w) == 0);
    drop(r);
}

/* At the first splat the tongue is almost stationary and overlaps the bottom of the glass. */
static void the_splat_has_soft_uneven_edges(void)
{
    rig_t r = rig(7);
    wet_tongue_t t = {.at = {258, 462}, .half = 93, .deep = 90, .dir = -90 * RAD, .press = 1};
    wet_lick(r.w, &t, &t);
    for (int side = -1; side <= 1; side += 2) {
        int nearest = 100, furthest = 0;
        for (int y = 411; y <= 453; y += 3) {
            int width = 0;
            for (int d = 0; d <= 96; d += 3)
                if (wet_at(r.w, (vec2){258 + side * d, y}) > .02f) width = d;
            nearest = least(nearest, width);
            furthest = most(furthest, width);
        }
        CHECK(furthest - nearest >= 9);
    }
    int soft = 0;
    for (int x = 180; x <= 336; x += 3) {
        const float bottom = wet_at(r.w, (vec2){x, 477});
        CHECK(bottom < .08f);
        soft += wet_at(r.w, (vec2){x, 450}) > .15f;
    }
    CHECK(soft > 10);
    drop(r);
}

static void a_broad_film_breaks_open_softly(void)
{
    rig_t r = rig(22);
    for (int half = 60; half <= 90; half += 30) {
        wet_clear(r.w);
        wet_tongue_t a = {.at = {240, 360}, .half = half, .deep = 100, .dir = -90 * RAD, .press = 1};
        for (int i = 1; i <= 24; i++) {
            wet_tongue_t b = a;
            b.at.y -= 10;
            if (i == 24) b.press = 0;
            wet_lick(r.w, &a, &b);
            step(r.w, 2, UPRIGHT);
            a = b;
        }
        shot(r.w);
        /* Sample the inner 80% to exclude the ragged outline. Follow each
         * column for the full 240 px, before the drips reach it. */
        const int width = half * 4 / 5;
        int run[WET_N] = {0}, clear = 0, visible = 0, total = 0, longest = 0, bold = 0, edges = 0;
        for (int y = 120; y < 360; y += WET_CELL) {
            int last_clear = 0, last_bold = 0;
            for (int x = 240 - width; x <= 240 + width; x += WET_CELL) {
                const float thick = wet_at(r.w, (vec2){x, y});
                total++;
                visible += differs(img[y * 480 + x], row[x]) <= 3;
                const int col = x / WET_CELL;
                run[col] = thick <= .06f ? run[col] + WET_CELL : 0;
                if (run[col] > longest) longest = run[col];

                /* Across the stroke, measure from the last clear cell to
                 * the first bold one, and likewise on the way back. */
                if (thick <= .06f) {
                    if (last_bold) { edges++; CHECK(x - last_bold >= 9); }
                    last_clear = x; last_bold = 0; clear++;
                } else if (thick >= .5f) {
                    if (last_clear) { edges++; CHECK(x - last_clear >= 9); }
                    last_bold = x; last_clear = 0; bold++;
                }
            }
        }
        printf("half %d: %.1f%% thin, %.1f%% visibly clear, longest %d px, %d edges, %.1f%% bold\n",
               half, 100.f * clear / total, 100.f * visible / total, longest, edges, 100.f * bold / total);
        CHECK(clear * 100 >= total * 18 && clear * 100 <= total * 28);
        CHECK(visible * 100 >= total * 18 && visible * 100 <= total * 28);
        CHECK(longest <= 120);
        CHECK(edges > 50);
        CHECK(bold * 4 >= total);
    }
    save_picture("wet_broad");
    step(r.w, 120, UPRIGHT);
    save(r.w, "wet_broad_2s");
    drop(r);
}

static void last_drip_spreads_and_fades(void)
{
    rig_t r = rig(22);
    lick_path(r.w, 24, UPRIGHT);
    /* Follow the last head: its start, size and route can all change. */
    vec2 at = {0};
    for (int i = 0; i < 12 * 60 && wet_active(r.w); i++) {
        if (r.w->nb == 1 && r.w->b[0].flat > 0) at = r.w->b[0].p;
        if (!r.w->nb && at.y > 0) break;
        step(r.w, 1, UPRIGHT);
    }
    CHECK(at.y > 0 && r.w->nb == 0);
    save(r.w, "wet_last_trace");
    const int x0 = most(0, (int)at.x - 30), x1 = least(480, (int)at.x + 30);
    const int y0 = most(0, (int)at.y - 18), y1 = least(480, (int)at.y + 18);
    int width = 0, peak = 0;
    for (int x = x0; x < x1; x++) {
        width += count(x, y0, x + 1, y1) > 0;
        for (int y = y0; y < y1; y++) peak = most(peak, differs(img[y * 480 + x], row[x]));
    }
    CHECK(width >= 20 && peak <= 8);
    step(r.w, 60, UPRIGHT);
    save(r.w, "wet_after_trace");
    CHECK(count(x0, y0, x1, y1) == 0);
    drop(r);
}

/* A grey screen makes the separate lamps in the middle of the lens easy to pick out. */
static int lamps(int x, int y, int *colours)
{
    int darkest = 93;
    *colours = 0;
    for (int j = -35; j <= 35; j++) for (int i = -35; i <= 35; i++) {
        const int c = img[(y + j) * 480 + x + i], r = c >> 11, g = c >> 6 & 31, b = c & 31;
        if (r + g + b < darkest) darkest = r + g + b;
        if (i * i + j * j > 100) continue;
        if (r > g + 8 && r > b + 8) *colours |= 1;
        if (g > b + 8 && g > r + 8) *colours |= 2;
        if (b > g + 8 && b > r + 8) *colours |= 4;
    }
    return darkest;
}
static void a_gob_is_drawn_as_a_drip(void)
{
    rig_t r = rig(12);
    const uint16_t grey = rgb565(128, 128, 128);
    const vec2 p = {240, 240};
    int colours;
    /* Let a heavy drip pass over several rows of lamps and sample its darkest pixel. */
    wet_fling(r.w, (vec2){240, 227}, FLAT, 16, .1f);
    step(r.w, 30, FLAT);
    int darkest = 93;
    for (int i = 0; i < 20; i++) {
        step(r.w, 1, UPRIGHT);
        solid(r.w, grey);
        const int low = lamps(240, 250, &colours);
        if (low < darkest) darkest = low;
    }
    CHECK(colours == 7);
    wet_clear(r.w);
    wet_fling(r.w, p, (vec2){600, 0}, 12, .3f);
    solid(r.w, grey);
    CHECK(lamps(240, 240, &colours) >= darkest && colours == 7);
    int wide = 0, high = 0;
    for (int i = -40; i <= 40; i++) {
        wide += img[240 * 480 + 240 + i] != grey;
        high += img[(240 + i) * 480 + 240] != grey;
    }
    CHECK(wide > 1.2f * high && wide <= 1.6f * high + 2);
    drop(r);
}

static void it_flies_slaps_and_runs(void)
{
    rig_t r = rig(13);
    const vec2 p = {150, 100}, hit = {150, 217};
    wet_fling(r.w, p, FLAT, 15, .3f);
    step(r.w, 12, (vec2){-1, 0});
    shot(r.w);
    CHECK(count(146, 148, 154, 156) == 64 && wet_at(r.w, (vec2){150, 152}) == 0);
    step(r.w, 6, FLAT);
    CHECK(wet_at(r.w, hit) > .99f);
    step(r.w, 7, FLAT);
    const int spread = shot(r.w);
    CHECK(wet_at(r.w, (vec2){150, 230}) > .8f);  /* carries some speed onto flat glass */
    step(r.w, 16, FLAT);
    CHECK(spread > shot(r.w) * 1.6f);
    step(r.w, 60, UPRIGHT);
    CHECK(sum_at(r.w, 130, 270, 170, 340) > 5);
    step(r.w, 12 * 60, UPRIGHT);
    CHECK(!wet_active(r.w));
    drop(r);
}

static void one_sits_on_her_nose_until_she_licks_it_off(void)
{
    rig_t r = rig(14);
    const vec2 from = {200, 88}, to = {240, 284}, moved = {310, 254};
    wet_perch(r.w, from, to, 15, .3f);
    for (int i = 0; i < 18; i++) { wet_nose(r.w, to); step(r.w, 1, UPRIGHT); }
    shot(r.w);
    CHECK(count(232, 280, 248, 288) == 128);
    /* The shadow extends below and right of the lens. Measure above and left. */
    const int width = count(210, 284, 240, 285);
    CHECK(width > 1.35f * count(240, 254, 241, 284));
    for (int i = 0; i < 180; i++) { wet_nose(r.w, moved); step(r.w, 1, UPRIGHT); }
    const int sat = shot(r.w);
    CHECK(count(210, 254, 270, 314) == 0 && count(302, 250, 318, 258) == 128);
    CHECK(count(280, 254, 310, 255) < width);
    wet_swallow(r.w);
    for (int i = 0; i < 3; i++) { wet_nose(r.w, moved); step(r.w, 1, UPRIGHT); }
    const int half = shot(r.w);
    CHECK(half > 0 && half < sat);
    step(r.w, 3, UPRIGHT);
    CHECK(!wet_active(r.w) && !shot(r.w));
    wet_perch(r.w, from, to, 15, .3f);
    wet_swallow(r.w);
    CHECK(!wet_active(r.w) && !shot(r.w));
    drop(r);
}

static void the_finger_leaves_flying_gobs_alone(void)
{
    rig_t a = rig(15), b = rig(15);
    const vec2 p = {120, 150}, v = {400, -260};
    wet_fling(a.w, p, v, 14, .4f);
    wet_fling(b.w, p, v, 14, .4f);
    step(b.w, swipe(a.w, (vec2){100, 140}, (vec2){200, 140}, 600, NULL), UPRIGHT);
    shot(a.w);
    const uint32_t untouched = picture_hash();
    CHECK(shot(b.w) > 0 && picture_hash() == untouched);
    drop(a); drop(b);
}

static void gobs_do_not_count_as_the_lick(void)
{
    rig_t r = rig(16);
    const vec2 nose = {150, 217};
    wet_fling(r.w, (vec2){150, 100}, FLAT, 15, .4f);
    wet_perch(r.w, (vec2){150, 100}, nose, 15, .3f);
    for (int i = 0; i < 20; i++) {
        wet_nose(r.w, nose);
        step(r.w, 1, UPRIGHT);
        CHECK(wet_left(r.w) == 0 && sum_at(r.w, 120, 0, 180, 300) == 0);
    }
    CHECK(shot(r.w) > 0);
    drop(r);
}

int main(void)
{
    for (int x = 0; x < 480; x++) row[x] = x / 32 % 3 == 0 ? rgb565(170, 60, 50) : x / 32 % 3 == 1 ? rgb565(50, 130, 70) : rgb565(40, 70, 150);
    RUN(it_is_only_where_the_tongue_was); RUN(streaks_lie_along_the_path); RUN(it_dries_gradually);
    RUN(gone_in_nine_to_twelve_seconds); RUN(thin_goes_before_thick); RUN(paw_marks_go_last);
    RUN(the_first_wipe_leaves_streaks); RUN(the_second_leaves_nothing); RUN(only_the_second_swipe_squeaks);
    RUN(a_wipe_makes_nothing_new); RUN(a_fast_wipe_has_no_gaps); RUN(lifting_leaves_no_string);
    RUN(a_touched_drip_is_wiped_off); RUN(long_drips_run_at_least_190_px); RUN(long_drips_keep_apart);
    RUN(drips_stop_at_the_edge); RUN(flat_means_still);
    RUN(breath_fades_from_outside_in); RUN(finger_draws_in_breath); RUN(left_follows_wiping);
    RUN(drying_forgets_the_last_finger);
    RUN(mist_is_plain_to_see); RUN(mist_softens_what_is_behind); RUN(a_line_in_the_mist_is_clean);
    RUN(paw_mark_has_toes); RUN(paw_smudges_are_patchy_and_fade); RUN(mist_has_no_bands);
    RUN(box_covers_every_changed_pixel); RUN(halves_equal_whole); RUN(clear_is_dry);
    RUN(never_nan_and_never_outside); RUN(same_seed_same_picture);
    RUN(last_drip_spreads_and_fades); RUN(flat_lick_can_be_licked_again);
    RUN(splits_at_the_edges); RUN(new_rows_after_twenty_minutes);
    RUN(invisible_film_stops_drawing);
    RUN(first_contact_can_be_stationary);
    RUN(diagonal_pull_reaches_the_corner);
    RUN(a_narrow_tongue_is_unchanged);
    RUN(pressed_edge_fades_outside_the_patch);
    RUN(a_broad_film_breaks_open_softly);
    RUN(the_splat_has_soft_uneven_edges);
    RUN(a_gob_is_drawn_as_a_drip); RUN(it_flies_slaps_and_runs);
    RUN(one_sits_on_her_nose_until_she_licks_it_off);
    RUN(the_finger_leaves_flying_gobs_alone); RUN(gobs_do_not_count_as_the_lick);
    RUN(pictures);
    RUN(mist_pictures);
    time_mist();
    DONE();
}
