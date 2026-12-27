/* Hanging on. Slope is in degrees, positive when things fall to the right of the screen. */
#include "hang.h"
#include "test.h"

static const int N[HANG_CLIPS] = {12, 16, 18, 20};      /* skid, peek, dangle, climb */
#define DT (1 / 60.f)
static hang_t h;
static int caught, ups;
static uint32_t seed = 1;

static float rnd(void) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return (seed >> 8) / 16777216.f; }
static vec3 tip(float deg) { return (vec3){sinf(deg * RAD), -cosf(deg * RAD), 0}; }   /* +y up: (0,-1,0) is upright */
static float wrap(float a) { return remainderf(a, 6.2831853f); }
static void init(void) { hang_init(&h, N, 30); caught = ups = 0; }
static void step(vec3 g, vec3 jolt) { hang_step(&h, g, jolt, true, DT); caught += h.caught; ups += h.up; }
static void run(float deg, float secs) { for (int i = 0; i < (int)(secs * 60 + .5f); i++) step(tip(deg), (vec3){0, 0, 0}); }
/* Holds a slope until she is in a state. Returns the steps it took, or -1. */
static int until(hang_state_t s, float deg, float secs)
{
    for (int i = 1; i <= (int)(secs * 60); i++) { run(deg, DT); if (h.state == s) return i; }
    return -1;
}
/* Brings a fresh dog to a state, on the side dir (+1 right, -1 left). */
static void reach(hang_state_t s, float dir)
{
    init();
    if (s == HANG_DANGLE) { CHECK(until(s, dir * 170, 3) > 0); run(dir * 170, .5f); return; }
    if (s == HANG_CLIMB) { CHECK(until(HANG_PEEK, dir * 90, 3) > 0); CHECK(until(s, 0, 2) > 0); return; }
    CHECK(until(s, dir * 90, 3) > 0);
}

static void level_never_starts(void)
{
    const float slopes[] = {0, 20, 45, -45};
    for (int k = 0; k < 4; k++) {
        init();
        for (int i = 0; i < 600; i++) {
            step(tip(slopes[k]), (vec3){rnd() - .5f, rnd() - .5f, 0});
            CHECK(h.state == HANG_NONE && hang_clip(&h) == -1 && h.scrabble <= 0);
        }
        CHECK(!caught && !ups && h.x == 0);
    }
    init();                                             /* steep, but never long enough at a time */
    for (int i = 0; i < 10; i++) { run(90, .08f); run(0, .5f); }
    CHECK(h.state == HANG_NONE);
    init();                                             /* steep, but she is busy */
    for (int i = 0; i < 300; i++) { hang_step(&h, tip(90), (vec3){0, 0, 0}, false, DT); CHECK(h.state == HANG_NONE); }
}

static void flat_on_a_table_never_starts(void)
{
    /* all under .45 of gravity along the screen */
    const vec3 g[] = {{0, 0, -1}, {.3f, 0, -.954f}, {-.4f, 0, -.917f}, {0, .4f, -.917f}, {.28f, .28f, -.918f}};
    for (int k = 0; k < 5; k++) {
        init();
        for (int i = 0; i < 600; i++) { step(g[k], (vec3){0, 0, 0}); CHECK(h.state == HANG_NONE); }
    }
}

static void tip_makes_her_skid_to_the_low_side(void)
{
    for (int dir = -1; dir <= 1; dir += 2) {
        init();
        const int n = until(HANG_SKID, dir * 55.f, 1);
        CHECK(n >= 7 && n <= 12);                       /* .12 s is 7.2 steps */
        init();
        CHECK(until(HANG_SKID, dir * 70.f, 1) > 0);
        CHECK(hang_clip(&h) == HANG_CLIP_SKID);
        float x[64], last = -1;
        int t = 0, pulses = 0;
        x[0] = h.x;
        while (h.state == HANG_SKID && t < 60) {
            run(dir * 70.f, DT); t++;
            if (h.state != HANG_SKID) break;
            x[t] = h.x;
            CHECK(dir * (x[t] - x[t - 1]) >= -.5f);
            CHECK(fabsf(h.vx) <= 470);                  /* about 420 at most */
            CHECK(h.scrabble <= 1);
            if (h.scrabble > 0) {
                if (last >= 0) CHECK(t * DT - last > .045f && t * DT - last < .11f);
                last = t * DT; pulses++;
            }
        }
        CHECK(h.state == HANG_SLIP && hang_clip(&h) == HANG_CLIP_CLIMB);
        CHECK(pulses >= 2);
        CHECK(t > 9 && t <= 34);                        /* about .45 s, or past 95 px sooner */
        CHECK(t >= 23 || dir * h.x >= 85);
        CHECK(dir * h.x > 10 && dir * h.x <= 110);
        if (t > 9) CHECK(dir * (x[9] - x[6]) > dir * (x[3] - x[0]));      /* starts slowly, speeds up */
        init();                                         /* past 100 degrees she slips after .2 s */
        CHECK(until(HANG_SKID, dir * 120.f, 1) > 0);
        const int s = until(HANG_SLIP, dir * 120.f, 1);
        CHECK(s >= 11 && s <= 16);
    }
}

static void she_never_leaves_the_edge(void)
{
    init();
    for (int i = 0; i < 6; i++) for (int k = 0; k < 600; k++) { step(tip(i & 1 ? -90.f : 90.f), (vec3){i & 1 ? -2 : 2, 0, 0}); CHECK(fabsf(h.x) <= 130.5f); }
    for (int r = 0; r < 40; r++) {
        init();
        float deg = 0; vec3 j = {0, 0, 0};
        for (int i = 0; i < 1800; i++) {
            if (rnd() < .03f) deg = rnd() * 360 - 180;
            if (rnd() < .1f) j = (vec3){rnd() * 6 - 3, rnd() * 6 - 3, rnd() * 6 - 3};
            step(tip(deg), j);
            CHECK(fabsf(h.x) <= 130.5f);
        }
    }
}

static void on_its_side_she_peeks(void)
{
    for (int dir = -1; dir <= 1; dir += 2) {
        init();
        CHECK(until(HANG_SKID, dir * 90.f, 1) > 0);
        int seen = 0, slip = 0, when = 0;
        for (int i = 0; i < 480; i++) {
            hang_step(&h, tip(dir * 90.f), (vec3){0, 0, 0}, false, DT);     /* once started, she carries on */
            CHECK(h.state == HANG_SKID || h.state == HANG_SLIP || h.state == HANG_PEEK);
            CHECK((int)h.state >= seen);                /* SKID, SLIP, PEEK in that order */
            seen = h.state;
            slip += h.state == HANG_SLIP;
            if (h.state == HANG_PEEK && !when) when = i;
        }
        CHECK(when > 0 && when < 90);
        CHECK(slip >= 8 && slip <= 13);                /* 20 pictures at 30 a second, 2.2 times as fast: .29 s */
        CHECK(h.state == HANG_PEEK && hang_clip(&h) == HANG_CLIP_PEEK);
        CHECK(dir * h.x > 0 && fabsf(h.x) <= 130.5f);
        for (int i = 0; i < 180; i++) { run(dir * 100.f, DT); CHECK(h.state == HANG_PEEK); }
        CHECK(until(HANG_DANGLE, dir * 112.f, .5f) > 0);
    }
}

/* "Gets stuck on one corner ... tiltint left and then right it doesnt seem to respond quickly" */
static void tipped_the_other_way_she_goes_straight_across(void)
{
    for (int dir = -1; dir <= 1; dir += 2) for (int pace = 0; pace < 3; pace++) {
        const float secs = (float[]){.25f, .5f, .9f}[pace];
        reach(HANG_PEEK, dir);
        run(dir * 80.f, 1);
        CHECK(dir * h.x > 60);
        ups = 0;
        float was = h.x;
        for (int i = 0; i < secs * 60; i++) { run(dir * (80 - 160 * i / (secs * 60)), DT); CHECK(fabsf(h.x - was) <= 10); was = h.x; }
        CHECK(h.state == HANG_PEEK);                /* without popping up on the way */
        int n = 0;
        for (; n < 90 && dir * h.x > -60; n++) { run(dir * -80.f, DT); CHECK(fabsf(h.x - was) <= 10); was = h.x; }
        CHECK(n * DT < .75f);                       /* in the other corner within three quarters of a second of the hand */
    }
}

/* Pictures the clip moves on in so many steps, holding a slope. */
static int played(float deg, int steps)
{
    int sum = 0, was = hang_frame(&h);
    for (int i = 0; i < steps; i++) {
        run(deg, DT);
        const int f = hang_frame(&h);
        sum += (f - was + N[HANG_CLIP_DANGLE]) % N[HANG_CLIP_DANGLE]; was = f;
    }
    return sum;
}
static void upside_down_she_dangles(void)
{
    init();
    CHECK(until(HANG_DANGLE, 180, 2) > 0);
    CHECK(hang_clip(&h) == HANG_CLIP_DANGLE);
    CHECK(fabsf(wrap(h.angle)) < .3f);                  /* starts below the edge and swings into view */
    CHECK(h.kick > .85f && h.kick <= 1);
    const int early = played(180, 30);
    run(180, 1);                                        /* 1.5 s in */
    CHECK(h.kick > .15f && h.kick < .4f);
    const int late = played(180, 90);
    CHECK(late >= 29 && late <= 84);                    /* 1.5 s at .7 to 1.8 times 30 a second */
    CHECK(early * 3 > late * 1.15f);
    const float calm = h.kick;
    float most = 0;
    for (int i = 0; i < 30; i++) { step(tip(180), (vec3){i & 4 ? -1.f : 1.f, 0, 0}); if (h.kick > most) most = h.kick; CHECK(h.kick <= 1); }
    CHECK(most > calm + .05f);
    for (int i = 0; i < 600; i++) { run(180, DT); CHECK(h.state == HANG_DANGLE); }
    for (int i = 0; i < 300; i++) { run(95, DT); CHECK(h.state == HANG_DANGLE); }          /* not under 88 */
    float before = h.angle;
    int i = 0;
    for (; i < 600 && h.state == HANG_DANGLE; i++) { before = h.angle; run(60, DT); }
    CHECK(h.state == HANG_PEEK);
    CHECK(fabsf(wrap(before)) < 85 * RAD || fabsf(wrap(h.angle)) < 80 * RAD);
}

static void the_body_hangs_the_way_things_fall(void)
{
    const float slopes[] = {120, 150, 180, -150, -120};
    for (int k = 0; k < 5; k++) {
        init();
        run(slopes[k], 30);
        CHECK(h.state == HANG_DANGLE);
        for (int i = 0; i < 60; i++) { run(slopes[k], DT); NEAR(wrap(h.angle - slopes[k] * RAD), 0, 4 * RAD); }
        CHECK(fabsf(h.x) < 40);                         /* eased towards the middle */
    }
    init();                                             /* a small swing has a period of about .9 s */
    run(150, 30);
    float at[3] = {0}, was = wrap(h.angle - 3.1415927f);
    int n = 0;
    for (int i = 1; i < 240 && n < 3; i++) {
        run(180, DT);
        const float d = wrap(h.angle - 3.1415927f);
        if ((d > 0) != (was > 0)) at[n++] = i * DT;
        was = d;
    }
    CHECK(n == 3);
    if (n == 3) CHECK(at[2] - at[0] > .75f && at[2] - at[0] < 1.1f);
    for (int dir = -1; dir <= 1; dir += 2) {            /* upside down, thrown to the right she goes right: sin(angle) > 0 */
        init();
        run(180, 30);
        for (int i = 0; i < 9; i++) step(tip(180), (vec3){dir * .6f, 0, 0});
        CHECK(dir * sinf(h.angle) > .01f);
    }
}

static void swing_settles_then_a_jolt_moves_her(void)
{
    const float slopes[] = {120, 150, 180, -150, -120};
    for (int k = 0; k < 5; k++) {
        const float deg = slopes[k];
        init();
        CHECK(until(HANG_DANGLE, deg, 2) > 0);
        const float side = h.spin < 0 ? -1.f : 1.f;
        int overshoots = 0;
        for (int i = 1; i <= 180; i++) {
            const float before = side * h.spin;
            run(deg, DT);
            const float offset = side * wrap(h.angle - deg * RAD) / RAD;
            if (before > 0 && side * h.spin <= 0 && offset > 5) overshoots++;
            if (i >= 120) CHECK(fabsf(offset) < 5);
        }
        CHECK(overshoots >= 1 && overshoots <= 2);
        const float calm = h.kick;
        for (int i = 0; i < 6; i++) step(tip(deg), (vec3){.8f, 0, 0});
        run(deg, .1f);
        CHECK(sinf(h.angle) > sinf(deg * RAD) + .04f);
        CHECK(h.kick > calm);
    }
}

static void she_turns_before_she_catches(void)
{
    for (int deg = 105; deg <= 255; deg += 5) {
        init();
        CHECK(until(HANG_PEEK, 90, 2) > 0);
        CHECK(until(HANG_DANGLE, deg, .1f) > 0);
        int ticks = 0;
        while (h.grip < 1 && ticks++ < 27) {
            run(deg, DT);
            if (h.grip >= 1) NEAR(wrap(h.angle - deg * RAD) / RAD, 0, 35);
        }
        CHECK(h.grip == 1 && h.t <= .4501f);
    }
}

static void one_swing_then_rest(void)
{
    for (int deg = 105; deg <= 255; deg += 5) {
        init();
        CHECK(until(HANG_DANGLE, deg, 2) > 0);
        const int side = h.spin < 0 ? -1 : 1;
        float first = 0, next = 0;
        for (int i = 0; i < 180; i++) {
            run(deg, DT);
            const float off = side * wrap(h.angle - deg * RAD) / RAD;
            if (h.grip == 1) {
                first = fmaxf(first, off);
                if (first > 0) next = fmaxf(next, -off);
            }
            if (h.t >= 1.6f) CHECK(fabsf(off) < 3);
        }
        CHECK(first >= 20 && first <= 30 && next >= 3 && next <= 10);
    }
}

static void level_from_perfect_balance(void)
{
    init();
    CHECK(until(HANG_DANGLE, 180, 2) > 0);
    h.angle = 180 * RAD;
    h.spin = 0;
    run(0, 6);
    CHECK(h.state == HANG_NONE && ups == 1);
}

static void same_swing_at_three_frame_rates(void)
{
    const float slopes[] = {120, 180, -150};
    const float dt[] = {1 / 60.f, 1 / 30.f, 1 / 20.f};
    for (int k = 0; k < 3; k++) {
        hang_t dog[3];
        int grabs[3] = {0}, climbs[3] = {0};
        for (int j = 0; j < 3; j++) hang_init(&dog[j], N, 30);
        for (int i = 0; i < 70; i++) {
            const vec3 gravity = i < 35 ? tip(slopes[k]) : (vec3){0, 0, -1};
            const vec3 jolt = {i == 26 ? .8f : 0, 0, 0};
            for (int j = 0; j < 3; j++) {
                for (int n = 0; n < 6; n += j + 1) {
                    hang_step(&dog[j], gravity, jolt, true, dt[j]);
                    grabs[j] += dog[j].caught;
                    climbs[j] += dog[j].up;
                }
                NEAR(wrap(dog[j].angle - dog[0].angle), 0, 3 * RAD);
                NEAR(dog[j].x, dog[0].x, 4);
            }
        }
        for (int j = 0; j < 3; j++) CHECK(grabs[j] == 1 && climbs[j] == 1 && dog[j].state == HANG_NONE);
    }
}

static void level_again_and_she_climbs_back(void)
{
    for (int s = HANG_SKID; s <= HANG_CLIMB; s++) for (int dir = -1; dir <= 1; dir += 2) {
        reach((hang_state_t)s, dir);
        ups = 0;
        float was = h.x;
        for (int i = 0; i < 360; i++) { run(0, DT); CHECK(fabsf(h.x - was) <= 10); was = h.x; }
        CHECK(h.state == HANG_NONE && hang_clip(&h) == -1);
        CHECK(ups == 1);
        NEAR(h.x, 0, .5);
    }
    for (int phase = 0; phase < 16; phase++) {          /* whatever the peek loop shows when the device is levelled */
        reach(HANG_PEEK, 1);
        run(90, phase * 2 * DT);
        int peek = hang_frame(&h), i = 0;
        while (h.state == HANG_PEEK && i < 120) { peek = hang_frame(&h); run(0, DT); i++; }
        CHECK(h.state == HANG_CLIMB && hang_clip(&h) == HANG_CLIP_CLIMB);
        CHECK(i * DT > .10f && i * DT < .34f);          /* .12 s level, then at most .15 s to finish the loop */
        CHECK(peek <= 3 || peek >= N[HANG_CLIP_PEEK] - 4);
        CHECK(hang_frame(&h) <= 1);
        const int c = until(HANG_NONE, 0, 2);
        CHECK(c * DT > .35f && c * DT < .5f);           /* 20 pictures, hurrying: the hand may already be on its way over */
    }
    reach(HANG_PEEK, 1);                                /* a moment level, or not quite level, is not enough */
    run(0, .08f);
    CHECK(h.state == HANG_PEEK);
    for (int i = 0; i < 180; i++) { run(40, DT); CHECK(h.state == HANG_PEEK); }
    for (int i = 0; i < 180; i++) step((vec3){0, 0, -1}, (vec3){0, 0, 0});     /* laid flat counts as level */
    CHECK(h.state == HANG_NONE && ups == 1);
}

static void caught_once_per_fall(void)
{
    init();
    for (int i = 0; i < 300; i++) {
        const hang_state_t was = h.state;
        run(90, DT);
        if (h.caught) CHECK(was == HANG_SLIP && h.state == HANG_PEEK);
    }
    CHECK(caught == 1);
    for (int i = 0; i < 2; i++) { CHECK(until(HANG_DANGLE, 180, 3) > 0); run(180, 2); CHECK(until(HANG_PEEK, 60, 8) > 0); run(60, 1); }
    CHECK(caught == 1);
    run(0, 6);
    CHECK(caught == 1 && ups == 1);
    run(90, 3);
    CHECK(caught == 2);
    init();
    run(180, 4);
    CHECK(caught == 1);
}

static void a_small_correction_saves_her(void)
{
    const float back[] = {0, 25, -25};
    for (int k = 0; k < 3; k++) for (int dir = -1; dir <= 1; dir += 2) {
        init();
        CHECK(until(HANG_SKID, dir * 70.f, 1) > 0);
        run(dir * 70.f, .15f);
        int i = 0, entered = -1;
        for (; i < 120 && h.state != HANG_NONE; i++) {
            run(back[k], DT);
            CHECK(h.state == HANG_SKID || h.state == HANG_CLIMB || h.state == HANG_NONE);
            if (h.state == HANG_CLIMB && entered < 0) { entered = i; CHECK(hang_frame(&h) >= 12); }  /* the last third of 20 */
        }
        CHECK(entered >= 0 && entered <= 21);           /* stops within about .2 s */
        CHECK(h.state == HANG_NONE && ups == 1 && !caught);
        NEAR(h.x, 0, .5);
    }
    init();                                             /* 42 degrees is not enough of a correction */
    CHECK(until(HANG_SKID, 70, 1) > 0);
    run(70, .15f);
    CHECK(until(HANG_PEEK, 42, 2) > 0);
    CHECK(caught == 1);
}

static void a_drop_ends_it_at_once(void)
{
    for (int s = HANG_SKID; s <= HANG_CLIMB; s++) {
        reach((hang_state_t)s, 1);
        hang_drop(&h);
        CHECK(h.state == HANG_NONE && hang_clip(&h) == -1);
        caught = ups = 0;
        for (int i = 0; i < 120; i++) { run(0, DT); CHECK(h.state == HANG_NONE && h.scrabble <= 0); }
        CHECK(!caught && !ups);
    }
    init();                                             /* no more than one start in half a second */
    CHECK(until(HANG_SKID, 90, 1) > 0);
    hang_drop(&h);
    const int n = until(HANG_SKID, 90, 4);
    CHECK(n >= 28 && n <= 60);
}

/* Is going from one picture to the next one of the joins in the brief? */
static bool joins(int a, int fa, int b, int fb, hang_state_t now)
{
    const int skid = HANG_CLIP_SKID, peek = HANG_CLIP_PEEK, dangle = HANG_CLIP_DANGLE, climb = HANG_CLIP_CLIMB;
    if (a == b) {
        if (a < 0) return true;
        const int n = N[a], on = (fb - fa + n) % n;
        if (a == climb) return abs(fb - fa) <= 2;
        if (a == peek) return on <= 3 || on >= n - 3;   /* may hurry back to frame 0 */
        return on <= 3;
    }
    if (a < 0) return b == skid;
    if (a == skid) return b == climb && (now == HANG_SLIP ? fb >= 9 && fb <= 12 : fb >= 12);
    if (a == climb && b == peek) return fa <= 2 && fb <= 1;
    if (a == climb && b == dangle) return fa <= 2;
    if (a == climb && b < 0) return fa >= 17;
    if (a == peek && b == climb) return (fa <= 3 || fa >= N[peek] - 3) && fb <= 1;
    if (a == peek && b == dangle) return true;
    if (a == dangle && b == peek) return fb <= 1;
    return false;
}
static int clip = -1, frame, broke;
static void logged(float deg, float secs)
{
    for (int i = 0; i < (int)(secs * 60 + .5f); i++) {
        run(deg, DT);
        const int c = hang_clip(&h), f = c < 0 ? 0 : hang_frame(&h);
        CHECK(c < 0 || (c < HANG_CLIPS && f >= 0 && f < N[c]));
        if (!joins(clip, frame, c, f, h.state) && broke++ < 5) printf("  jump from clip %d frame %d to clip %d frame %d\n", clip, frame, c, f);
        clip = c; frame = f;
    }
}
static void fresh(void) { init(); clip = -1; frame = 0; }
/* Levels the device until CLIMB shows this picture, or later. */
static void climb_to(int picture)
{
    for (int i = 0; i < 180 && !(h.state == HANG_CLIMB && hang_frame(&h) >= picture); i++) logged(0, DT);
    CHECK(h.state == HANG_CLIMB);
}
static void clips_join_without_a_jump(void)
{
    broke = 0;
    for (int dir = -1; dir <= 1; dir += 2) {
        fresh(); logged(dir * 90.f, 3); logged(0, 4);
        fresh(); logged(dir * 180.f, 4); logged(dir * 70.f, 4); logged(dir * 180.f, 3); logged(0, 6);
        fresh(); logged(dir * 70.f, .35f); logged(0, 3);
        fresh(); logged(dir * 90.f, 2); climb_to(6); ups = caught = 0;   /* tipped again early: back to PEEK */
        logged(dir * 90.f, 3);
        CHECK(h.state == HANG_PEEK && hang_clip(&h) == HANG_CLIP_PEEK && !ups && !caught);
        fresh(); logged(dir * 90.f, 2); climb_to(16); ups = 0;           /* too late: she finishes */
        logged(dir * 90.f, .3f);
        CHECK(ups == 1);
        fresh(); logged(dir * 90.f, 2); climb_to(6); ups = 0;            /* 48 degrees is under 60 */
        logged(dir * 48.f, 1);
        CHECK(ups == 1 && h.state == HANG_NONE);
    }
    const float slopes[] = {0, 0, 20, 45, 55, 70, 90, 100, 115, 150, 180};
    for (int r = 0; r < 60; r++) {
        fresh();
        for (int i = 0; i < 20; i++) {
            const float deg = slopes[(int)(rnd() * 11)] * (rnd() < .5f ? -1 : 1);
            logged(deg, .05f + rnd() * rnd() * 3);
        }
    }
    CHECK(broke == 0);
}

static void never_stuck_never_nan(void)
{
    for (int r = 0; r < 200; r++) {
        init();
        const float dt = r & 1 ? .05f : DT;
        vec3 g = {0, -1, 0}, j = {0, 0, 0};
        bool may = true;
        for (float t = 0; t < 20; t += dt) {
            if (rnd() < dt * 2) {
                g = tip(rnd() * 360 - 180);
                if (rnd() < .2f) { const float z = rnd() * 2 - 1, k = sqrtf(1 - z * z); g = (vec3){g.x * k, g.y * k, z}; }
                may = rnd() < .8f;
            }
            if (rnd() < dt * 4) j = rnd() < .5f ? (vec3){0, 0, 0} : (vec3){rnd() * 8 - 4, rnd() * 8 - 4, rnd() * 8 - 4};
            if (rnd() < dt * .1f) hang_drop(&h);
            hang_step(&h, g, j, may, dt);
            CHECK(isfinite(h.t) && isfinite(h.x) && isfinite(h.vx) && isfinite(h.angle) && isfinite(h.spin) && isfinite(h.ready) && isfinite(h.scrabble));
            CHECK(h.kick >= 0 && h.kick <= 1 && fabsf(h.x) <= 130.5f);
            const int c = hang_clip(&h);
            CHECK((c == -1) == (h.state == HANG_NONE) && c < HANG_CLIPS);
            if (c >= 0 && c < HANG_CLIPS) CHECK(hang_frame(&h) >= 0 && hang_frame(&h) < N[c]);
        }
        for (float t = 0; t < 6; t += dt) hang_step(&h, (vec3){0, -1, 0}, (vec3){0, 0, 0}, true, dt);
        CHECK(h.state == HANG_NONE && hang_clip(&h) == -1);
    }
}

int main(void)
{
    RUN(level_never_starts);
    RUN(flat_on_a_table_never_starts);
    RUN(tip_makes_her_skid_to_the_low_side);
    RUN(she_never_leaves_the_edge);
    RUN(on_its_side_she_peeks);
    RUN(tipped_the_other_way_she_goes_straight_across);
    RUN(upside_down_she_dangles);
    RUN(the_body_hangs_the_way_things_fall);
    RUN(swing_settles_then_a_jolt_moves_her);
    RUN(she_turns_before_she_catches);
    RUN(one_swing_then_rest);
    RUN(level_from_perfect_balance);
    RUN(same_swing_at_three_frame_rates);
    RUN(level_again_and_she_climbs_back);
    RUN(caught_once_per_fall);
    RUN(a_small_correction_saves_her);
    RUN(a_drop_ends_it_at_once);
    RUN(clips_join_without_a_jump);
    RUN(never_stuck_never_nan);
    DONE();
}
