/* Her trip to the glass: see visit.h. */
#include "visit.h"
#include "test.h"

static const int N[NEAR_CLIPS] = {36, 24, 24, 24, 30};  /* come, sniff, lick, look, back, at 30 a second */
#define DT (1 / 60.f)
static visit_t v;
static uint32_t seed = 1;

static float rnd(void) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return (seed >> 8) / 16777216.f; }
static void start(void) { visit_init(&v, N, 30); visit_start(&v); }
static int picture(void) { return (int)(visit_frame(&v) + .01f); }
static void in_range(void)
{
    CHECK((int)v.clip >= 0 && v.clip < NEAR_CLIPS);
    CHECK(visit_frame(&v) >= 0 && visit_frame(&v) < N[v.clip]);
}
/* Steps until she is in a clip; returns false if she never is. */
static bool until(near_clip_t c, float left, bool wiping)
{
    for (int i = 0; i < 1200 && v.on; i++) { if (v.clip == c) return true; visit_step(&v, left, wiping, DT); }
    return false;
}
/* Steps for a while; counts the times LICK is entered from another clip. */
static int licked(float left, bool wiping, float secs)
{
    int n = 0;
    for (int i = 0; i < (int)(secs * 60 + .5f) && v.on; i++) {
        const near_clip_t was = v.clip;
        visit_step(&v, left, wiping, DT);
        n += v.on && v.clip == NEAR_LICK && was != NEAR_LICK;
    }
    return n;
}

static void parts_play_in_order_once(void)
{
    visit_init(&v, N, 30);
    CHECK(!v.on);
    for (int trip = 0; trip < 2; trip++) {
        visit_start(&v);
        CHECK(v.on && v.clip == NEAR_COME && picture() == 0);
        int clip = NEAR_COME, over = 0, was = 0;
        for (int i = 0; i < 900; i++) {
            visit_step(&v, 0, false, DT);
            over += v.over;
            if (v.over) CHECK(!v.on);
            if (!v.on) continue;
            in_range();
            if ((int)v.clip != clip) { CHECK((int)v.clip == clip + 1); clip = v.clip; was = 0; }
            const bool round = v.clip == NEAR_LOOK && picture() == 0 && was >= N[NEAR_LOOK] - 2;
            CHECK(round || (picture() >= was && picture() <= was + 1));
            was = picture();
        }
        CHECK(!v.on && over == 1 && clip == NEAR_BACK);
    }
}

static void every_picture_shows_at_30_frames(void)
{
    int seen[NEAR_CLIPS][64] = {{0}};
    start();
    for (int i = 0; i < 600 && v.on; i++) {
        seen[v.clip][picture()]++;
        visit_step(&v, 0, false, 1 / 30.f);
    }
    CHECK(!v.on);
    const near_clip_t c[] = {NEAR_COME, NEAR_SNIFF, NEAR_BACK};
    for (int k = 0; k < 3; k++) for (int f = 0; f < N[c[k]]; f++) CHECK(seen[c[k]][f] == 1);
}

static void whole_pictures_match_the_loader(void)
{
    start();
    for (int i = 0; i < N[NEAR_COME] + N[NEAR_SNIFF]; i++) {
        /* The loader takes the integer part directly. */
        CHECK((int)visit_frame(&v) == (i < N[NEAR_COME] ? i : i - N[NEAR_COME]));
        visit_step(&v, 0, false, 1 / 30.f);
    }
}

static void a_short_back_still_lifts_her_paws(void)
{
    const int short_clips[NEAR_CLIPS] = {6, 4, 5, 3, 6};
    visit_init(&v, short_clips, 30);
    visit_start(&v);
    CHECK(until(NEAR_SNIFF, 0, false));
    visit_leave(&v);
    visit_step(&v, 0, false, .05f);
    CHECK(v.clip == NEAR_BACK && v.off);         /* 1.5 pictures into BACK, past 12% */
    NEAR(visit_frame(&v), 1.5f, .001f);
    visit_step(&v, 0, false, DT);
    CHECK(!v.off);
}

static float length(float dt)
{
    start();
    int i = 0;
    for (; i < 2000 && v.on; i++) visit_step(&v, 0, false, dt);
    return i * dt;
}
static void time_is_the_same_at_any_frame_rate(void)
{
    /* 1.2 + .8 + .8/.9 + three looks of .8 (1.7 s, to the end of that loop) + 1 */
    const float want = 6.289f, at60 = length(DT);
    NEAR(at60, want, want * .03f);
    NEAR(length(1 / 36.f), at60, at60 * .03f);
    NEAR(length(1 / 25.f), at60, at60 * .03f);
}

static void paws_land_once(void)
{
    const float dts[] = {1 / 60.f, 1 / 30.f, 1 / 20.f};
    for (int k = 0; k < 3; k++) {
        start();
        int landed = 0, off = 0;
        for (int i = 0; i < 1000 && v.on; i++) {
            visit_step(&v, 0, false, dts[k]);
            const float f = visit_frame(&v), step = dts[k] * 30;
            /* 78% of 36 pictures, 12% of 30 */
            if (v.landed) { landed++; CHECK(v.clip == NEAR_COME && f >= .78f * 35 - .5f && f <= .78f * 36 + step + .5f); }
            if (v.off) { off++; CHECK(v.clip == NEAR_BACK && f >= .12f * 29 - .5f && f <= .12f * 30 + step + .5f); }
        }
        CHECK(landed == 1 && off == 1);
    }
}

static void start_lick(int frames)
{
    const int clips[NEAR_CLIPS] = {6, 4, frames, 6, 10};
    visit_init(&v, clips, 20);
    visit_start(&v);
    CHECK(until(NEAR_LICK, 0, false));
}

static void one_big_lick(void)
{
    for (int n = 48; n <= 60; n += 12) {
        start_lick(n);
        for (int i = 0; i < n; i++) {
            CHECK(v.clip == NEAR_LICK && v.licks == 1);
            CHECK((int)visit_frame(&v) == i);
            visit_step(&v, 1, false, 1.f / 20);
        }
        CHECK(v.clip == NEAR_LOOK && !v.licks);
    }
}

static void a_short_lick_plays_as_before(void)
{
    start_lick(47);
    CHECK(v.licks == 1);
    NEAR(visit_frame(&v), 0, .001f);
    for (int i = 0; i < 94; i++) visit_step(&v, 1, false, .025f / .9f);
    CHECK(v.clip == NEAR_LOOK);
    visit_step(&v, .1f, true, DT);
    CHECK(until(NEAR_LICK, .1f, false));
    CHECK(picture() == 0 && v.licks == 1);
}

static void licking_again_skips_the_wind_up(void)
{
    start_lick(60);
    CHECK(until(NEAR_LOOK, 1, false));
    visit_step(&v, .1f, true, DT);
    CHECK(until(NEAR_LICK, .1f, false));
    CHECK(v.again == 1 && v.licks == 1 && picture() == 12);
    int last = 12;
    for (int i = 0; i < 200 && v.clip == NEAR_LICK; i++) {
        CHECK(picture() >= last && picture() <= last + 1);
        last = picture();
        visit_step(&v, 1, false, DT);
    }
    CHECK(last == 59 && v.clip == NEAR_LOOK && !v.licks);
}

static void leaving_during_the_new_lick_joins_up(void)
{
    start_lick(60);
    const visit_t start = v;
    for (int f = 0; f < 60; f++) {
        v = start;
        v.t = f / v.fps;
        visit_leave(&v);
        if (f < 12) {
            for (int i = f; i > 0; i--) {
                NEAR(visit_frame(&v), i, .001f);
                visit_step(&v, 1, false, .025f);
            }
            if (!f) visit_step(&v, 1, false, .025f);
        } else {
            for (int i = f; i < 60; i++) {
                NEAR(visit_frame(&v), i, .001f);
                const float speed = i >= 37 ? 2 : 1;
                visit_step(&v, 1, false, .05f / speed);
            }
        }
        CHECK(v.clip == NEAR_BACK && !v.licks);
        NEAR(visit_frame(&v), f ? 0 : .5f, .001f);
    }
}

static void wiped_clean_and_she_licks_again_once(void)
{
    for (int lifted = 0; lifted < 2; lifted++) {
        start();
        CHECK(until(NEAR_LOOK, .9f, false));
        CHECK(licked(.9f, true, .3f) == 0);
        int n;
        if (lifted) n = licked(.9f, false, .2f) + licked(.1f, false, 2.5f);      /* wiped within the last .5 s */
        else n = licked(.1f, true, .3f) + licked(.1f, false, 2.2f);
        CHECK(n == 1 && v.again == 1);
        CHECK(until(NEAR_LOOK, .9f, false));
        n = licked(.9f, true, .3f) + licked(.1f, true, .3f) + licked(.1f, false, 20);
        CHECK(n == 0 && v.again == 1);
        CHECK(!v.on);
    }
}

static void drying_is_not_wiping(void)
{
    start();
    CHECK(until(NEAR_LOOK, .9f, false));
    int n = 0;
    for (float left = .9f; left > 0; left -= .01f) n += licked(left, false, DT);
    n += licked(0, false, 20);
    CHECK(n == 0 && v.again == 0 && !v.on);
    start();                                           /* wiped, but long before it went */
    CHECK(until(NEAR_LOOK, .9f, false));
    n = licked(.9f, true, .2f) + licked(.9f, false, .8f) + licked(.1f, false, 20);
    CHECK(n == 0 && v.again == 0);
    start();                                           /* there was never much there */
    CHECK(until(NEAR_LOOK, .4f, false));
    n = licked(.4f, true, .3f) + licked(.1f, true, .3f) + licked(.1f, false, 20);
    CHECK(n == 0 && v.again == 0);
}

static void she_stays_between_two_swipes(void)
{
    /* Lifted for under half a second, the finger is coming back: the end of a loop must not send her away. */
    start();
    CHECK(until(NEAR_LOOK, .9f, false));
    licked(.9f, true, 2.3f);
    licked(.9f, false, .2f);
    CHECK(v.clip == NEAR_LOOK);
    licked(.9f, false, 2.f);        /* lifted for good: she goes at the end of a loop */
    CHECK(v.clip == NEAR_BACK || !v.on);
}

static void she_waits_while_you_wipe(void)
{
    start();
    CHECK(until(NEAR_LOOK, .9f, false));
    for (int i = 0; i < 240; i++) { visit_step(&v, .9f, true, DT); CHECK(v.on && v.clip == NEAR_LOOK); }
    int i = 0;
    for (; i < 600 && v.clip == NEAR_LOOK; i++) visit_step(&v, .9f, false, DT);
    CHECK(v.clip == NEAR_BACK && i <= 180);
    start();                                           /* but not for ever: 6 s in all */
    CHECK(until(NEAR_LOOK, .9f, false));
    for (i = 0; i < 900 && v.clip == NEAR_LOOK; i++) visit_step(&v, .9f, true, DT);
    CHECK(v.clip == NEAR_BACK);
    CHECK(i * DT > 5.5f && i * DT < 6.9f);
}

/* Is going from one picture to the next one of the joins the brief allows? */
static bool joins(near_clip_t a, float fa, near_clip_t b, float fb)
{
    const float step = 3;                               /* the most any picture may move in 1/60 s */
    const bool a_ends = fa >= N[a] - 1 - step, a_begins = fa <= step, b_begins = fb <= step;
    if (a == b) {
        if (fabsf(fb - fa) <= step) return true;
        if (a == NEAR_LOOK) return N[a] - fabsf(fb - fa) <= step;
        return false;
    }
    if (!b_begins) return false;
    if (a == NEAR_COME) return (b == NEAR_SNIFF || b == NEAR_BACK) && a_ends;     /* one picture: end, start and BACK */
    if (a == NEAR_SNIFF) return b == NEAR_LICK ? a_ends : (b == NEAR_LOOK || b == NEAR_BACK) && a_begins;   /* or backed out */
    if (a == NEAR_LICK) return (b == NEAR_LOOK || b == NEAR_BACK) && a_ends;
    if (a == NEAR_LOOK) return (b == NEAR_BACK || b == NEAR_LICK) && (a_begins || a_ends);
    return false;
}
static void leave_at(int at, bool wiping)
{
    start();
    near_clip_t clip = NEAR_COME, left_in = NEAR_COME;
    float frame = 0, left_at = 0;
    bool landed = false, early = false, gone = false;
    int after = 0, over = 0, again = 0;
    for (int i = 0; i < 1500 && v.on; i++) {
        if (i == at) { visit_leave(&v); gone = true; left_in = clip; left_at = frame; early = clip == NEAR_COME && !landed; }
        visit_step(&v, .9f, wiping, DT);
        landed |= v.landed;
        over += v.over;
        after += gone;
        if (!v.on) break;
        in_range();
        const float f = visit_frame(&v);
        CHECK(joins(clip, frame, v.clip, f));
        if (gone) {
            again += v.clip == NEAR_LICK && (clip != NEAR_LICK || f < frame - 3);
            CHECK(left_in == NEAR_BACK || left_in == NEAR_COME || v.clip != NEAR_COME);
            if (early) CHECK(v.clip == NEAR_COME && f <= frame + .01f && f >= frame - 1.5f);    /* backwards, twice as fast */
        }
        clip = v.clip; frame = f;
    }
    CHECK(!v.on && over == 1);
    if (!gone) return;
    CHECK(after * DT <= 2.5f);
    CHECK(again == 0);                                  /* no lick after the one she is in */
    if (early) { CHECK(clip == NEAR_COME && frame <= 3); NEAR(after * DT, left_at / 60, .1f); }
    else CHECK(clip == NEAR_BACK && frame >= N[NEAR_BACK] - 4);
}
static void leaving_early_joins_up(void)
{
    for (int at = 0; at < 420; at++) leave_at(at, false);
    for (int at = 120; at < 420; at += 3) leave_at(at, true);       /* a finger does not keep her */
}

static void unpack_reads_every_number(void)
{
    const int16_t in[30] = {101, 102, 103, 104, 1571, 500, 201, 202, 203, 250, 301, 302, 303, 750, 401, 402, 403, 900, 501, 502};
    near_t n;
    memset(&n, 0x55, sizeof n);
    near_unpack(in, &n);
    CHECK(n.tongue.at.x == 101 && n.tongue.at.y == 102 && n.tongue.half == 103 && n.tongue.deep == 104);
    NEAR(n.tongue.dir, 1.571, 1e-4); NEAR(n.tongue.press, .5, 1e-4);
    CHECK(n.paw[0].at.x == 201 && n.paw[0].at.y == 202 && n.paw[0].r == 203);
    NEAR(n.paw[0].press, .25, 1e-4);
    CHECK(n.paw[1].at.x == 301 && n.paw[1].at.y == 302 && n.paw[1].r == 303);
    NEAR(n.paw[1].press, .75, 1e-4);
    CHECK(n.breath.x == 401 && n.breath.y == 402 && n.breath_r == 403);
    NEAR(n.breath_amount, .9, 1e-4);
    CHECK(n.nose.x == 501 && n.nose.y == 502);
}

static void same_angle(float got, float want) { NEAR(cosf(got), cosf(want), 1e-3); NEAR(sinf(got), sinf(want), 1e-3); }
static void mix_goes_the_short_way_round(void)
{
    near_t a = {0}, b = {0};
    a.tongue.press = b.tongue.press = 1;
    a.tongue.dir = 3; b.tongue.dir = -3;                /* .283 apart, through pi */
    near_t m = near_mix(&a, &b, .5f);
    same_angle(m.tongue.dir, 3.14159f);
    m = near_mix(&a, &b, .25f);
    same_angle(m.tongue.dir, 3 + .25f * .28319f);
    m = near_mix(&b, &a, .25f);
    same_angle(m.tongue.dir, -3 - .25f * .28319f);
    a.tongue.dir = .1f; b.tongue.dir = 6.2f;            /* .183 apart, through 0 */
    m = near_mix(&a, &b, .5f);
    same_angle(m.tongue.dir, .1f - .5f * .18319f);
    a.tongue.at = (vec2){100, 200}; b.tongue.at = (vec2){200, 100};
    a.tongue.press = .2f;
    m = near_mix(&a, &b, .25f);
    NEAR(m.tongue.at.x, 125, .01); NEAR(m.tongue.at.y, 175, .01); NEAR(m.tongue.press, .4, 1e-4);
}

static void mix_keeps_a_place_when_one_end_is_off(void)
{
    near_t off = {0}, on = {0};
    on.tongue = (wet_tongue_t){{200, 300}, 30, 20, 1, .8f};
    on.paw[0] = (near_paw_t){{100, 400}, 40, .8f};
    on.paw[1] = (near_paw_t){{380, 410}, 44, .8f};
    for (int k = 0; k < 2; k++) {
        const near_t m = k ? near_mix(&on, &off, .25f) : near_mix(&off, &on, .25f);
        const float share = k ? .75f : .25f;
        NEAR(m.tongue.at.x, 200, .01); NEAR(m.tongue.at.y, 300, .01); NEAR(m.tongue.press, .8f * share, 1e-4);
        NEAR(m.paw[0].at.x, 100, .01); NEAR(m.paw[0].at.y, 400, .01); NEAR(m.paw[0].press, .8f * share, 1e-4);
        NEAR(m.paw[1].at.x, 380, .01); NEAR(m.paw[1].at.y, 410, .01); NEAR(m.paw[1].press, .8f * share, 1e-4);
    }
}

static void never_stuck(void)
{
    const float dts[] = {1 / 60.f, 1 / 30.f, 1 / 20.f};
    for (int r = 0; r < 500; r++) {
        const float dt = dts[r % 3];
        start();
        float left = 0, t = 0;
        bool wiping = false;
        int over = 0, landed = 0, off = 0;
        for (; t < 40 && v.on; t += dt) {
            if (rnd() < dt * 3) left = rnd();
            if (rnd() < dt * (wiping ? .3f : 2)) wiping = !wiping;
            if (rnd() < dt * .08f) visit_leave(&v);
            visit_step(&v, left, wiping, dt);
            over += v.over; landed += v.landed; off += v.off;
            if (v.on) in_range();
            CHECK(v.again >= 0 && v.again <= 1);
        }
        CHECK(!v.on && over == 1 && landed <= 1 && off <= 1);
        visit_step(&v, left, wiping, dt);
        CHECK(!v.on && !v.over && !v.landed && !v.off);
    }
}

int main(void)
{
    RUN(parts_play_in_order_once);
    RUN(every_picture_shows_at_30_frames);
    RUN(whole_pictures_match_the_loader);
    RUN(a_short_back_still_lifts_her_paws);
    RUN(time_is_the_same_at_any_frame_rate);
    RUN(paws_land_once);
    RUN(one_big_lick);
    RUN(a_short_lick_plays_as_before);
    RUN(licking_again_skips_the_wind_up);
    RUN(leaving_during_the_new_lick_joins_up);
    RUN(wiped_clean_and_she_licks_again_once);
    RUN(drying_is_not_wiping);
    RUN(she_stays_between_two_swipes);
    RUN(she_waits_while_you_wipe);
    RUN(leaving_early_joins_up);
    RUN(unpack_reads_every_number);
    RUN(mix_goes_the_short_way_round);
    RUN(mix_keeps_a_place_when_one_end_is_off);
    RUN(never_stuck);
    DONE();
}
