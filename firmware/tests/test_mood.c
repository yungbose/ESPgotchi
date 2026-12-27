/* Her moods: see mood.h. */
#include "mood.h"
#include "test.h"

static const int N[MOOD_COUNT] = {0, 9, 12, 12, 18};    /* rest, alert, unsure, worried, droop */
#define DT (1 / 60.f)
static mooder_t m;
static uint32_t seed = 1;

static float rnd(void) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return (seed >> 8) / 16777216.f; }
static void init(void) { mood_init(&m, N, 30); }
static int shown(void) { int f = -1; return mood_showing(&m, &f) ? f : -1; }     /* -1 at rest */
static mood_t showing(void) { return shown() < 0 ? MOOD_REST : m.now; }
static void run(bool may, float secs) { for (int i = 0; i < (int)(secs * 60 + .5f); i++) mood_step(&m, may, DT); }
static bool up(mood_t which) { return showing() == which && shown() == N[which] - 1; }
/* Steps on, noting each new mood that shows (rest between them is not counted). Returns how many there were. */
static int story(mood_t *s, int max, float secs)
{
    int n = 0;
    mood_t was = showing();
    for (int i = 0; i < (int)(secs * 60); i++) {
        mood_step(&m, true, DT);
        if (showing() != MOOD_REST && showing() != was) { was = showing(); if (n < max) s[n] = was; n++; }
    }
    return n;
}

static void alert_is_up_within_a_fifth_of_a_second(void)
{
    init();
    CHECK(shown() == -1);
    mood_say(&m, MOOD_ALERT, 1);
    run(true, 2 * DT);
    CHECK(shown() >= 0 && shown() <= 3);                /* it plays, it does not jump there */
    run(true, 10 * DT);
    CHECK(up(MOOD_ALERT));                              /* 8 pictures at 45 a second: .18 s */
}

static void held_then_comes_down(void)
{
    init();
    mood_say(&m, MOOD_ALERT, 1);
    run(true, .9f);
    CHECK(up(MOOD_ALERT));
    int i = 0, first = -1, was = 8;
    for (; i < 180 && shown() >= 0; i++) {
        mood_step(&m, true, DT);
        const int f = shown();
        if (f >= 0) { CHECK(f <= was && was - f <= 1); was = f; }
        if (f >= 0 && f < 8 && first < 0) first = i;
    }
    CHECK(shown() == -1 && i < 60);                      /* down by 1.9 s */
    NEAR((i - first) * DT, .33f, .07f);                 /* 8 pictures at .8 times 30 */
    for (int k = 0; k < 2; k++) {                       /* the same again: the longer hold wins */
        init();
        mood_say(&m, MOOD_ALERT, k ? 2 : .3f);
        run(true, .25f);
        mood_say(&m, MOOD_ALERT, k ? .3f : 2);
        run(true, 1.55f);
        CHECK(up(MOOD_ALERT));
        run(true, 1.5f);
        CHECK(shown() == -1);
    }
}

static void one_mood_plays_out_before_the_next(void)
{
    init();
    mood_say(&m, MOOD_UNSURE, 5);
    run(true, .2f);
    CHECK(shown() >= 4 && shown() <= 8);                /* 30 a second in */
    run(true, .8f);
    CHECK(up(MOOD_UNSURE));
    mood_say(&m, MOOD_ALERT, 1);
    int i = 0, was = N[MOOD_UNSURE] - 1;
    for (; i < 60 && showing() == MOOD_UNSURE; i++) {
        mood_step(&m, true, DT);
        if (showing() == MOOD_UNSURE) { CHECK(shown() <= was); was = shown(); }
    }
    NEAR(i * DT, 11 / 48.f, .05f);                      /* 11 pictures back at 1.6 times speed */
    CHECK(was <= 1);
    run(true, DT);
    CHECK(showing() == MOOD_ALERT && shown() <= 2);
    run(true, .25f);
    CHECK(up(MOOD_ALERT));
    mood_t s[8];
    CHECK(story(s, 8, 5) == 0 && shown() == -1);
    init();                                             /* worried takes the place of what was waiting */
    mood_say(&m, MOOD_UNSURE, 5);
    run(true, 1);
    mood_say(&m, MOOD_ALERT, 1);
    mood_say(&m, MOOD_WORRIED, 1);
    const int n = story(s, 8, 8);
    CHECK(n == 2 && s[0] == MOOD_WORRIED && s[1] == MOOD_UNSURE && shown() == -1);
}

static void worry_turns_to_unsure_then_rest(void)
{
    init();
    mood_say(&m, MOOD_WORRIED, 1);
    run(true, .8f);
    CHECK(up(MOOD_WORRIED));
    int i = 0, unsure = 0, top = 0;
    for (; i < 480; i++) {
        mood_step(&m, true, DT);
        const mood_t now = showing();
        CHECK(now == MOOD_REST || now == MOOD_UNSURE || (now == MOOD_WORRIED && !unsure));
        unsure += now == MOOD_UNSURE;
        top += up(MOOD_UNSURE);
    }
    CHECK(shown() == -1);
    CHECK(unsure * DT > 1.1f && unsure * DT < 2.1f);    /* held 1.2 s */
    CHECK(top * DT > .7f);
    mood_t s[8];
    init();                                             /* but not if something else waits as it goes */
    mood_say(&m, MOOD_WORRIED, 1);
    run(true, .8f);
    for (i = 0; i < 120 && shown() == N[MOOD_WORRIED] - 1; i++) mood_step(&m, true, DT);
    mood_say(&m, MOOD_ALERT, 1);
    for (i = 0; i < 360; i++) { mood_step(&m, true, DT); CHECK(showing() != MOOD_UNSURE); }
    init();                                             /* nor if it was pushed out before its hold ended */
    mood_say(&m, MOOD_WORRIED, 3);
    run(true, 1);
    mood_say(&m, MOOD_ALERT, 1);
    CHECK(story(s, 8, 6) == 1 && s[0] == MOOD_ALERT && shown() == -1);
}

static void droops_when_left_alone_and_perks_up_when_noticed(void)
{
    init();
    run(true, 11.5f);
    CHECK(shown() == -1);
    run(true, 1.5f);
    CHECK(showing() == MOOD_DROOP);
    CHECK(shown() >= 4 && shown() <= 13);               /* about a second at .3 times 30 */
    run(true, 30);
    CHECK(up(MOOD_DROOP));
    mood_noticed(&m);
    run(true, .32f);
    CHECK(shown() == -1);                               /* 17 pictures back at 2.5 times speed: .23 s */
    run(true, 11);
    CHECK(shown() == -1);
    run(true, 2);
    CHECK(showing() == MOOD_DROOP);
    run(true, 3);
    mood_say(&m, MOOD_ALERT, 1);
    run(true, .5f);
    CHECK(up(MOOD_ALERT));
    init();                                             /* noticing, or saying anything, starts the wait again */
    run(true, 8);
    mood_noticed(&m);
    run(true, 8);
    CHECK(shown() == -1);
    mood_say(&m, MOOD_ALERT, .5f);
    run(true, 8);
    CHECK(shown() == -1);
    init();                                             /* time she is not free does not count */
    run(false, 20);
    run(true, 10);
    CHECK(shown() == -1);
}

static void droop_never_interrupts(void)
{
    init();
    mood_say(&m, MOOD_ALERT, 1);
    run(true, .4f);
    mood_say(&m, MOOD_DROOP, 5);
    run(true, .5f);
    CHECK(up(MOOD_ALERT));
    init();
    mood_say(&m, MOOD_UNSURE, 5);
    run(true, 1);
    mood_say(&m, MOOD_ALERT, 1);
    mood_say(&m, MOOD_DROOP, 5);
    run(true, .6f);
    CHECK(up(MOOD_ALERT));
}

static void not_allowed_clears_fast(void)
{
    init();
    mood_say(&m, MOOD_WORRIED, 10);
    run(true, 1);
    CHECK(up(MOOD_WORRIED));
    int was = shown(), i = 0;
    for (; i < 30 && shown() > 0; i++) {                /* to frame 0 or rest */
        mood_step(&m, false, DT);
        if (shown() > 0) { CHECK(showing() == MOOD_WORRIED && shown() <= was && was - shown() <= 3); was = shown(); }
    }
    CHECK(i >= 4 && i <= 9);                            /* 11 pictures at 4 times 30: .09 s */
    for (i = 0; i < 120; i++) { mood_step(&m, false, DT); CHECK(shown() <= 0); }
    run(true, 1);
    CHECK(shown() == -1);
}

static void a_request_waits_a_moment_when_not_allowed(void)
{
    init();
    run(false, .5f);
    mood_say(&m, MOOD_ALERT, 1);
    for (int i = 0; i < 60; i++) { mood_step(&m, false, DT); CHECK(shown() <= 0); }
    run(true, .3f);
    CHECK(up(MOOD_ALERT));
    run(true, .5f);
    CHECK(up(MOOD_ALERT));                              /* its hold was kept too */
    init();
    run(false, .5f);
    mood_say(&m, MOOD_ALERT, 1);
    run(false, 2);
    for (int i = 0; i < 60; i++) { mood_step(&m, true, DT); CHECK(shown() == -1); }
}

static void a_repeat_as_her_head_becomes_busy_waits_too(void)
{
    init();
    mood_say(&m, MOOD_ALERT, .4f);
    run(true, .3f);
    CHECK(up(MOOD_ALERT));
    mood_say(&m, MOOD_ALERT, 1);
    run(false, .6f);
    CHECK(shown() == -1);
    run(true, 1);
    CHECK(up(MOOD_ALERT));
    run(true, 1);
    CHECK(shown() == -1);
}

static void zero_hold_still_plays_the_clip(void)
{
    init();
    mood_say(&m, MOOD_UNSURE, 0);
    run(true, 11 / 30.f);
    CHECK(up(MOOD_UNSURE));
    run(true, .5f);
    CHECK(shown() == -1);
}

static void missing_artwork_is_quiet(void)
{
    const int none[MOOD_COUNT] = {0, 0, 12, 0, 0};      /* only unsure was drawn */
    mood_init(&m, none, 30);
    const mood_t gone[] = {MOOD_ALERT, MOOD_WORRIED, MOOD_DROOP};
    for (int k = 0; k < 3; k++) {
        mood_say(&m, gone[k], 2);
        for (int i = 0; i < 180; i++) { mood_step(&m, true, DT); CHECK(shown() == -1); }
    }
    for (int i = 0; i < 1800; i++) { mood_step(&m, true, DT); CHECK(shown() == -1); }      /* nor left alone */
    mood_say(&m, MOOD_UNSURE, 2);
    run(true, 1);
    CHECK(up(MOOD_UNSURE));
    mood_say(&m, MOOD_ALERT, 2);
    run(true, .5f);
    CHECK(up(MOOD_UNSURE));
    const int only[MOOD_COUNT] = {0, 0, 0, 12, 0};      /* worried, with no unsure to follow it */
    mood_init(&m, only, 30);
    mood_say(&m, MOOD_WORRIED, 1);
    run(true, .8f);
    CHECK(up(MOOD_WORRIED));
    run(true, 3);
    CHECK(shown() == -1);
}

static void frames_never_jump(void)
{
    for (int r = 0; r < 20; r++) {
        init();
        mood_t was = MOOD_REST;
        int frame = 0;
        bool may = true;
        for (int i = 0; i < 3600; i++) {
            if (rnd() < DT * 2) mood_say(&m, (mood_t)(1 + (int)(rnd() * 4)), rnd() * 2);
            if (rnd() < DT * .3f) mood_noticed(&m);
            if (rnd() < DT * (may ? .3f : 1.5f)) may = !may;
            mood_step(&m, may, DT);
            const mood_t now = showing();
            const int f = now == MOOD_REST ? 0 : shown();
            CHECK(now == MOOD_REST || (now < MOOD_COUNT && f >= 0 && f < N[now]));
            if (now == was) CHECK(abs(f - frame) <= 5);
            else CHECK(frame <= 2 && f <= 2);           /* changes only at frame 0 or rest, to within one step */
            was = now; frame = f;
        }
    }
}

int main(void)
{
    RUN(alert_is_up_within_a_fifth_of_a_second);
    RUN(held_then_comes_down);
    RUN(one_mood_plays_out_before_the_next);
    RUN(worry_turns_to_unsure_then_rest);
    RUN(droops_when_left_alone_and_perks_up_when_noticed);
    RUN(droop_never_interrupts);
    RUN(not_allowed_clears_fast);
    RUN(a_request_waits_a_moment_when_not_allowed);
    RUN(a_repeat_as_her_head_becomes_busy_waits_too);
    RUN(zero_hold_still_plays_the_clip);
    RUN(missing_artwork_is_quiet);
    RUN(frames_never_jump);
    DONE();
}
