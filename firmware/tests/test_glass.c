/* Everything at the glass and over its edge, joined together, with the made-up pictures of full.pak. Every picture is decoded
 * as a block of its own colour, so a test can tell which one is on the screen. */
#include "../components/lebu_core/src/lebu_private.h"
#include "test.h"

enum { N = 480 * 480, TAG = 0x1000 };
#define DT (1.f / 60)
static uint8_t *full, *core, big[1 << 20];
static size_t full_n, core_n;
static _Alignas(64) uint8_t arena[20 << 20];
static size_t used;
static size_t fast_bytes[12];
static int fast_count;
static uint16_t fb[3][N], black[N], panel[N];
static lebu_t *pet;
static lebu_info_t info;
static const uint8_t *pack_now;
static const lebu_input_t still = {.motion.gravity.y = -1, .motion.still = true};
static int heard[EV_COUNT];
static float loudest[EV_COUNT];

static void *alloc_test(size_t n, bool fast)
{
    if (fast) fast_bytes[fast_count++] = n;
    const size_t at = used;
    used += (n + 63) & ~(size_t)63;
    if (used > sizeof arena) abort();
    return arena + at;
}
/* The colour is the picture's place in the directory. */
static bool tagged(void *ctx, const pak_item_t *it, uint16_t *rgb, uint8_t *a)
{
    (void)ctx;
    uint32_t count, off;
    memcpy(&count, pack_now + 8, 4);
    uint16_t c = 0;
    for (uint32_t i = 0; i < count; i++) { memcpy(&off, pack_now + 32 + i * 112 + 32, 4); if (pack_now + off == it->rgb) { c = (uint16_t)(TAG + i); break; } }
    for (int i = 0; i < it->w * it->h; i++) { rgb[i] = c; a[i] = 255; }
    return true;
}
/* The name of the picture seen there, or "". */
static const char *seen(const uint16_t *px, int x, int y)
{
    static char name[25];
    uint32_t count;
    memcpy(&count, pack_now + 8, 4);
    const int i = px[y * 480 + x] - TAG;
    name[0] = 0;
    if (i >= 0 && i < (int)count) memcpy(name, pack_now + 32 + i * 112, 24);
    return name;
}
/* The frame as it is, and as it would be with nothing on the glass. */
static uint16_t dry[N];
static void look(void)
{
    static uint8_t keep[1 << 20];
    memset(black, 0, sizeof black);
    lebu_draw(pet, black);
    memcpy(keep, pet->wet, wet_size());
    wet_clear(pet->wet);
    memset(dry, 0, sizeof dry);
    lebu_draw(pet, dry);
    memcpy(pet->wet, keep, wet_size());
}
static const char *head(void) { look(); return seen(dry, 250, 250); }

static void hear(void)
{
    lebu_event_t e;
    while (lebu_event(pet, &e)) { heard[e.id]++; loudest[e.id] = fmaxf(loudest[e.id], e.strength); }
}
static void hush(void) { memset(heard, 0, sizeof heard); memset(loudest, 0, sizeof loudest); }
static void step(lebu_input_t in, float dt) { lebu_tick(pet, &in, dt); info = lebu_info(pet); hear(); }
static void ticks(int n, lebu_input_t in) { while (n-- > 0) step(in, DT); }
static void start(const uint8_t *pack, size_t n, size_t cache)
{
    used = 0; fast_count = 0; pack_now = pack;
    const lebu_cfg_t cfg = {.cache_bytes = cache, .seed = 37, .jpeg = tagged, .alloc = alloc_test};
    pet = lebu_create(&cfg, pack, n);
    if (!pet) abort();
    info = lebu_info(pet);
    hush();
}
static void furry(void)
{
    start(full, full_n, 2 << 20);
    lebu_jump(pet, LEBU_FREE);
    ticks(30, still);
    CHECK(info.state == LEBU_FREE && info.reveal == 1 && !info.scene && !info.busy);
}
static lebu_input_t finger(float x, float y) { lebu_input_t in = still; in.touch = (touch_t){true, x, y}; return in; }
/* The device turned that many degrees, positive when things fall to the right, as the sensor reports it. */
static lebu_input_t rolled(float deg)
{
    lebu_input_t in = still;
    in.motion.gravity = v3(sinf(deg * RAD), -cosf(deg * RAD), 0);
    in.motion.tilt.x = clampf(deg / 35, -1, 1);
    return in;
}
static void visit(void)
{
    lebu_visit(pet);
    for (int f = 0; f < 60 && info.scene != 1; f++) ticks(1, still);
    CHECK(info.scene == 1 && info.clip == NEAR_COME);
}
static void until_clip(int scene, int clip, lebu_input_t in, int most)
{
    while (most-- > 0 && !(info.scene == scene && info.clip == clip)) ticks(1, in);
    CHECK(info.scene == scene && info.clip == clip);
}
static bool resting(void) { return info.state == LEBU_FREE && info.reveal == 1 && !info.scene && !info.busy && info.place == GP_SIT; }

/* Seconds into a whole outing: on her side, upside down, and level again. */
static float outing(float t)
{
    return t < .5f ? 0 : t < .9f ? 90 * (t - .5f) / .4f : t < 3 ? 90 : t < 3.5f ? 90 + 180 * (t - 3) : t < 5.5f ? 180 : t < 6 ? 180 - 360 * (t - 5.5f) : 0;
}
/* ---- the visit ---- */
static void visit_plays_through_and_she_sits_again(void)
{
    furry();
    visit();
    const int late = info.missing;
    int last = NEAR_COME, f = 0;
    for (; f < 600 && info.scene == 1; f++) {
        CHECK(info.busy && info.clip >= last && info.clip <= last + 1);
        last = info.clip;
        ticks(1, still);
    }
    CHECK(last == NEAR_BACK && resting());
    CHECK(heard[EV_PAD] == 1);
    CHECK(heard[EV_SLURP] == 1);
    NEAR(loudest[EV_PAD], .55f, .001f);
    ticks(10, still);
    CHECK(!strncmp(head(), "body/0/0", 24));
    CHECK(info.missing == late);
}

/* full.pak: the tongue goes from (240, 260) to (240, 212), 34 either side of it. */
static void spit_lands_where_the_numbers_say(void)
{
    furry();
    visit();
    until_clip(1, NEAR_LICK, still, 300);
    vec2 was[7] = {{0, 0}};
    int ticks_in = 0;
    bool touched = false;
    while (info.clip == NEAR_LICK) {
        touched |= pet->near_.tongue.press > 0;
        CHECK(heard[EV_SLURP] == (int)touched);
        /* Never ahead of where the tongue was a tenth of a second ago. */
        memmove(was + 1, was, sizeof was - sizeof *was);
        was[0] = pet->near_.tongue.at;
        const float front = ticks_in >= 6 ? was[6].y - 26 - 10 : 260 - 26 - 10;
        for (int y = 0; y < 480; y += 3) for (int x = 0; x < 480; x += 3) if (wet_at(pet->wet, (vec2){x, y}) > 0) {
            CHECK(fabsf(x - 240.f) <= 34 + 10 && y <= 260 + 26 + 10);
            CHECK(y >= front);
        }
        ticks_in++;
        ticks(1, still);
    }
    CHECK(ticks_in > 6);
    for (int y = 215; y < 258; y += 6) CHECK(wet_at(pet->wet, (vec2){240, y}) > .15f);
    CHECK(info.wet && wet_left(pet->wet) > .8f);
}

static void swipe_over(float y, bool right)
{
    for (int i = 0; i <= 24; i++) ticks(1, finger(right ? 180 + 5.f * i : 300 - 5.f * i, y));
    ticks(5, still);
}
static void finger_wipes_and_does_not_stroke(void)
{
    furry();
    visit();
    while (info.scene == 1) ticks(1, still);
    ticks(20, still);
    CHECK(info.wet && wet_left(pet->wet) > .3f);
    hush();
    const float before = wet_at(pet->wet, (vec2){240, 236});
    bool watched = false;
    for (int i = 0; i <= 40; i++) {     /* the first: down on the wet, on what is also her head */
        ticks(1, finger(222 + i, 236));
        CHECK(pet->wiping && pet->lean.on <= 0 && !pet->gest.down && info.push <= 0 && !info.move);
        if (i == 20) CHECK(lebu_rubbing(pet) >= .1f);
        watched |= pet->watch_a >= 1;
    }
    ticks(5, still);
    CHECK(watched);
    CHECK(wet_at(pet->wet, (vec2){240, 236}) < .8f * before);
    CHECK(!pet->wiping && heard[EV_SQUEAK] == 0);
    for (int i = 0; i < 3; i++) swipe_over(236, i & 1);
    CHECK(heard[EV_SQUEAK] == 0);
    /* A finger put down where it is dry still strokes her. */
    ticks(60, still);
    int b[4];
    CHECK(wet_shape(pet->wet, b));
    printf("left %.2f, wet from %d,%d to %d,%d\n", wet_left(pet->wet), b[0], b[1], b[2], b[3]);
    for (int i = 0; i < 30; i++) ticks(1, finger(150 + 20 * fabsf(sinf(i * .2f)), 380 + 40 * fabsf(sinf(i * .15f))));
    CHECK(!pet->wiping && pet->lean.on > .5f);
}
static void rubbing_follows_the_finger(void)
{
    furry();
    visit();
    until_clip(1, NEAR_LOOK, still, 400);
    for (int pass = 0; pass < 2; pass++) {
        ticks(1, finger(220,236));
        CHECK(!lebu_rubbing(pet));
        ticks(1, finger(240,236));
        CHECK(lebu_rubbing(pet) > .5f && lebu_rubbing(pet) <= 1);
        ticks(1, finger(240,236));                      /* the second tick of a long frame */
        CHECK(lebu_rubbing(pet) > .5f);
        ticks(3, finger(240,236));
        CHECK(!lebu_rubbing(pet));
        ticks(4, finger(430,236));
        CHECK(!lebu_rubbing(pet));
        ticks(4, still);
        CHECK(!lebu_rubbing(pet));
    }
    CHECK(!heard[EV_SQUEAK]);

    /* On a slow second wipe only the leading edge of the pad still meets film. */
    furry();
    visit();
    until_clip(1,NEAR_LOOK,still,400);
    for (int pass = 0; pass < 2; pass++) {
        for (int x = 180; x <= 300; x += 5) {
            ticks(1,finger(x,236));
            if (x >= 220 && x <= 240) NEAR(lebu_rubbing(pet),.3f,.01f);
        }
        ticks(4,still);
    }
}
static void wiping_at_the_glass_makes_her_lick_again(void)
{
    furry();
    visit();
    until_clip(1, NEAR_LOOK, still, 400);
    int licks = 0;
    for (int i = 0; i < 6 * 60 && !licks; i++) {
        const int k = i / 16;
        ticks(1, i % 16 < 13 ? finger(k & 1 ? 180 + 10 * (i % 16) : 300 - 10 * (i % 16), 208 + k % 4 * 20) : still);
        licks += info.clip == NEAR_LICK;
    }
    CHECK(licks && pet->visit.again == 1);
    for (int f = 0; f < 600 && info.scene; f++) ticks(1, still);
    CHECK(resting());
}

/* Pictures decoded one every seventh of a second, far too slowly: she is always there, and while a picture stays so does
 * everything it touches the glass with. */
static void late_pictures_hold_what_touches_the_glass(void)
{
    furry();
    pet->cfg.threaded = true;
    int held = 0, shown = 0;
    near_t was = {0};
    for (int f = 0; f < 60 * 14; f++) {
        if (f == 10) lebu_visit(pet);
        ticks(1, f < 400 ? still : rolled(outing((f - 400) * DT)));
        if (f % 9 == 0) lebu_work(pet);
        CHECK(pet->has_body);
        char due[24];
        if (info.scene == 1 && scene_picture(pet, due)) {
            shown++;
            if (strcmp(due, pet->body.now)) { held++; CHECK(!memcmp(&was, &pet->near_, sizeof was)); }
        }
        was = pet->near_;
        if (f % 5 == 0) lebu_draw(pet, fb[0]);
    }
    printf("%d of %d ticks at the glass with a late picture\n", held, shown);
    CHECK(held > 20);
}

/* ---- a finger beside her ---- */
static void finger_beside_her_is_watched(void)
{
    furry();
    int f = 0;
    while (f < 40 && strcmp(head(), "watch/1/0")) { ticks(1, finger(440, 230)); f++; }
    CHECK(f > 7 && f < 32);
    CHECK(info.move == M_NONE && pet->lean.on <= 0);
    /* Round the other side and up, with no picture skipped on the way back through the middle. */
    char last[25] = "watch/1/0";
    bool middle = false;
    for (int i = 0; i < 60; i++) {
        ticks(1, i < 20 ? finger(440, 230 - i * 10) : finger(440 - (i - 20) * 10.5f, 30));
        const char *now = head();
        middle |= !strncmp(now, "watch/0/", 8);
        CHECK(!strncmp(now, "watch/", 6));
        snprintf(last, sizeof last, "%s", now);
    }
    CHECK(middle && !strcmp(last, "watch/-1/1"));
    ticks(15, still);
    CHECK(!strncmp(head(), "watch/", 6));
    ticks(25, still);
    CHECK(!strncmp(head(), "body/", 5));
    /* On her it is a stroke, never a look. */
    for (int i = 0; i < 40; i++) { ticks(1, finger(200 + i, 250)); CHECK(pet->watch_a <= 0); }
}
static void a_trembling_finger_never_flickers(void)
{
    furry();
    ticks(60, finger(240 + 37, 40));        /* half a step to the right */
    int changes = 0, was = pet->look_x;
    for (int i = 0; i < 120; i++) { ticks(1, finger(240 + 37 + 5 * sinf(i * .9f), 40)); changes += pet->look_x != was; was = pet->look_x; }
    CHECK(changes <= 1);
}
static void swipes_and_taps_beside_her_still_work(void)
{
    furry();
    for (int i = 0; i <= 20; i++) ticks(1, finger(36, 200 + 7 * i));
    ticks(20, still);
    CHECK(info.move == M_CURL);
    ticks(180, still);
    CHECK(info.place == GP_CURL);
    for (int i = 0; i <= 20; i++) ticks(1, finger(36, 340 - 7 * i));
    ticks(120, still);
    CHECK(info.place == GP_SIT);
    for (int k = 0; k < 2; k++) { ticks(9, finger(40, 300)); ticks(8, still); }      /* slow taps: long enough to be looked at */
    ticks(15, still);
    CHECK(info.move == M_TREAT);
}
static void hold_near_the_top_calls_her(void)
{
    furry();
    ticks(30, finger(240, 40));
    CHECK(!info.scene && !pet->calling);
    ticks(40, finger(242, 42));
    CHECK(info.scene == 1);
    furry();
    for (int i = 0; i < 90; i++) ticks(1, finger(100 + i * 2, 40));     /* moving: she only watches */
    CHECK(!info.scene && !pet->calling && pet->watch_a >= 1);
}
static void content_she_comes_by_herself(void)
{
    furry();
    int f = 0;
    for (; f < 40 * 60 && info.scene != 1; f++) ticks(1, f % 400 > 20 ? still : finger(210 + f % 20 * 3, 200));
    CHECK(f > 20 * 60 && f < 36 * 60);
    /* Nobody has touched her: she stays where she is. */
    furry();
    for (f = 0; f < 29 * 60; f++) { ticks(1, still); CHECK(!info.scene); }
}

/* ---- the shelf ---- */
static struct { float ready_at, clock; int changes; } shelf;
static void shelf_rank(void *ctx, const char *group, int rank)
{
    (void)ctx; (void)group; (void)rank;
    shelf.changes++;
}
static bool shelf_ready(void *ctx, const char *group)
{
    (void)ctx;
    /* Every other part, including look and back, is already here. */
    return strcmp(group, "near/sniff") || shelf.clock >= shelf.ready_at;
}
static void waits(float ready_at)
{
    furry();
    memset(&shelf, 0, sizeof shelf);
    shelf.ready_at = ready_at;
    lebu_shelf(pet, &(lebu_shelf_t){shelf_rank, shelf_ready, NULL});
}
static void shelf_tick(void) { ticks(1, still); shelf.clock += DT; }
static void she_waits_for_her_pictures(void)
{
    waits(3);
    lebu_visit(pet);
    bool alert = false;
    while (shelf.clock < 2.9f) { shelf_tick(); alert |= info.mood == MOOD_ALERT; CHECK(!info.scene && info.busy); }
    CHECK(alert && info.mood == MOOD_ALERT);
    while (shelf.clock < 3.6f) shelf_tick();
    CHECK(info.scene == 1);
    for (int f = 0; f < 900 && info.scene; f++) shelf_tick();
    CHECK(resting() && !shelf.changes);

    waits(1e9f);
    lebu_visit(pet);
    while (shelf.clock < 6.9f) { shelf_tick(); CHECK(!info.scene); }
    CHECK(info.busy);
    while (shelf.clock < 8.5f) shelf_tick();
    CHECK(!info.scene && !pet->calling && !shelf.changes && info.mood == MOOD_REST);
}

static void a_second_request_does_not_restart_the_trip(void)
{
    furry();
    lebu_play(pet, M_LIE);
    ticks(20, still);
    CHECK(info.move == M_LIE);
    lebu_visit(pet);
    lebu_visit(pet);
    until_clip(1, NEAR_COME, still, 240);
    lebu_visit(pet);
    until_clip(1, NEAR_LOOK, still, 240);
    ticks(300, still);
    CHECK(resting() && heard[EV_PAD] == 1);
}

static void a_hand_on_the_glass_stays_there_until_lifted(void)
{
    furry();
    visit();
    ticks(300, finger(240, 236));
    CHECK(pet->wiping && !pet->gest.down && info.push == 0);
    for (int f = 0; f < 300 && info.scene; f++) ticks(1, still);
    CHECK(resting());

    /* A dry spot during the visit must not turn into a push when she sits again. */
    furry();
    visit();
    for (int f = 0; f < 600 && info.scene; f++) ticks(1, finger(240, 150));
    ticks(90, finger(240, 150));
    CHECK(resting() && info.push == 0);
    ticks(6, still);
    for (int f = 0; f < 24; f++) ticks(1, finger(200 + 2 * f, 150));
    CHECK(pet->lean.on > 0);
}

static void a_glancing_touch_is_watched_but_never_a_swipe(void)
{
    furry();
    for (int i = 0; i <= 30; i++) ticks(1, finger(420 - i * 3, 225));
    CHECK(pet->watch_a >= 1 && pet->lean.on == 0);
    CHECK(!strcmp(head(), "watch/1/0"));
    ticks(5, still);
    for (int i = 0; i <= 24; i++) ticks(1, finger(240, 6 + 5 * i));
    CHECK(pet->watching && pet->lean.on == 0);
    ticks(60, still);
    CHECK(resting());

    lebu_play(pet, M_LIE);
    ticks(120, still);
    CHECK(info.place == GP_LIE);
    ticks(1, finger(60, 470));
    ticks(1, finger(60, 300));    /* both samples outside, crossing her between them */
    ticks(60, still);
    CHECK(info.place == GP_LIE && !info.move);
}

static void a_stroke_can_start_above_her_head(void)
{
    furry();
    for (int i = 0; i <= 24; i++) ticks(1, finger(240, 80 + 6 * i));
    CHECK(!pet->watching && pet->lean.on > .5f && pet->love > 90);
    ticks(90, still);
    CHECK(resting());

    furry();
    for (int i = 0; i <= 60; i++) ticks(1, finger(420 - i * 3, 225));
    CHECK(!pet->watching && pet->lean.on > .5f);
    for (int i = 0; i <= 30; i++) ticks(1, finger(240 + 7 * i, 225));
    CHECK(!pet->watching && pet->lean.on > .5f);

    furry();
    for (int y = 40; y <= 130; y += 5) ticks(1, finger(240, y));
    CHECK(pet->watching && pet->love == 0);   /* exactly 30 of 90 pixels on her */
    ticks(1, finger(240, 135));
    CHECK(!pet->watching && pet->love > 0);
}

static void a_hand_stops_a_skid_but_not_a_blink(void)
{
    furry();
    pet->blink = .08f;
    lebu_input_t in = rolled(65);
    in.touch = (touch_t){true, 240, 180};
    ticks(10, in);
    CHECK(!info.scene && !info.push && pet->blink == 0);
}

static void gestures_and_breath_survive_clock_wrap(void)
{
    furry();
    pet->clock = 154 - 5.5f * DT;
    ticks(4, finger(240, 240));
    ticks(1, still);                     /* release still awaiting confirmation */
    lebu_draw(pet, black);
    const float height = pet->xf.sy;
    ticks(1, still);
    lebu_draw(pet, black);
    CHECK(pet->clock < 100);
    NEAR(pet->xf.sy, height, .00016f);
    ticks(22, still);
    CHECK(info.move == M_SNEEZE);

    furry();
    pet->clock = 154 - .2f;
    ticks(5, finger(40, 300));
    ticks(12, still);
    ticks(5, finger(40, 300));
    ticks(22, still);
    CHECK(info.move == M_TREAT);

    furry();
    pet->clock = 154 - .2f;
    ticks(15, finger(240, 180));
    CHECK(!pet->pushing);
    ticks(6, finger(240, 180));
    CHECK(pet->pushing);
}

static void tongue_delay_survives_clock_wrap(void)
{
    furry();
    visit();
    until_clip(1, NEAR_SNIFF, still, 300);
    pet->clock = 154 - (pet->visit.frames[NEAR_SNIFF] / pet->visit.fps - pet->visit.t) - .05f;
    until_clip(1, NEAR_LICK, still, 60);
    CHECK(pet->clock > 153);
    ticks(5, still);
    CHECK(pet->clock < 100 && wet_left(pet->wet) == 0);
    ticks(2, still);
    CHECK(wet_left(pet->wet) > .9f);
}

/* ---- over the edge ---- */
static void tip_peek_dangle_climb_shake(void)
{
    furry();
    int order[16], n = 0, shakes = 0;
    bool unsure = false;
    float up_at = 0, reached = 0;
    for (float t = 0; t < 14; t += DT) {
        ticks(1, rolled(outing(t)));
        if (info.scene == 2 && (!n || order[n - 1] != info.clip) && n < 16) order[n++] = info.clip;
        reached = fmaxf(reached, info.hang_x);
        if (n && !info.scene && !up_at) up_at = t;
        shakes += info.move == M_SHAKE;
        unsure |= up_at > 0 && info.mood == MOOD_UNSURE;
        if (info.scene) CHECK(!info.move && info.mood == MOOD_REST && info.busy && !pet->has_blink && info.push <= 0);
    }
    const int want[] = {HANG_CLIP_SKID, HANG_CLIP_CLIMB, HANG_CLIP_PEEK, HANG_CLIP_DANGLE, HANG_CLIP_PEEK, HANG_CLIP_CLIMB};
    CHECK(n == 6);
    for (int i = 0; i < 6 && i < n; i++) CHECK(order[i] == want[i]);
    CHECK(up_at > 6 && up_at < 8 && reached > 10);
    CHECK(shakes > 0 && unsure && resting());
    CHECK(loudest[EV_GRAB] > .69f && loudest[EV_CLAW] > .2f && loudest[EV_CLAW] < .351f);
}
static void never_two_of_her_at_the_glass_or_hanging(void)
{
    furry();
    pet->blink = .1f;
    visit();
    for (int i = 0; i < 600 && pet->visit.on; i++) {
        CHECK(!pet->has_old && !pet->has_blink && !pet->has_over);
        ticks(1, still);
    }
    CHECK(!pet->visit.on && !pet->has_old && !strncmp(pet->body.now, "body/", 5));

    int cuts = 0;
    for (int i = 0; i < 600; i++) {
        const bool climb = !strncmp(pet->body.now, "hang/climb/", 11);
        const bool swing = is_dangle(pet->body.now);
        ticks(1, rolled(outing(i * DT)));
        const bool peek = !strncmp(pet->body.now, "hang/peek/", 10);
        if (swing != is_dangle(pet->body.now)) cuts++;
        if (peek || swing || is_dangle(pet->body.now) || (climb && !is_scene(pet->body.now)))
            CHECK(!pet->has_old);
    }
    CHECK(cuts == 2 && !pet->hang.state);
}

static void the_tail_does_not_double(void)
{
    furry();
    CHECK(pet->has_tail);
    visit();
    for (int i = 0; i < 600; i++) {
        if (is_scene(pet->body.now)) CHECK(!pet->live_tail && !pet->has_tail);
        if (pet->has_tail) CHECK(!pet->has_old || !is_scene(pet->body.old));
        ticks(1, still);
    }
    CHECK(pet->has_tail && !pet->visit.on);
}

/* Measure a clear column of the actual LCD, without the dog obscuring it. */
static float wall_middle(float tilt)
{
    const lcd_view_t view = {.tilt.y = tilt};
    lcd_draw(&(surf_t){panel, 480, 480, 370, 396}, &view);
    int rows = 0;
    for (int y = 395; y >= 370; y--) {
        const uint16_t c = panel[y * 480 + 240];
        if ((c >> 11) > 10) break;
        rows++;
    }
    CHECK(rows <= 17);
    return 396 - rows * .5f;
}

static vec2 on_screen(spin_t t, int x, int y)
{
    const float v = y - t.py, u = x - t.px + t.shear * v;
    return (vec2){t.x + u * cosf(t.angle) + v * sinf(t.angle), t.y + v * cosf(t.angle) - u * sinf(t.angle)};
}

enum grip_check { CONTACT, FREE_SIDE, SLIDE };
static void check_grip(enum grip_check check)
{
    const int rates[] = {20, 30, 60};
    for (int k = 0; k < 3; k++) for (int deg = 105; deg <= 255; deg += 5) {
        furry();
        const int hz = rates[k];
        lebu_input_t in = rolled(deg);
        in.motion.tilt.y = (deg - 180) / 75.f;
        lebu_input_t peek = rolled(deg > 180 ? -90 : 90);
        peek.motion.tilt.y = in.motion.tilt.y;
        ticks(180, peek);
        CHECK(pet->hang.state == HANG_PEEK);
        const float wall = wall_middle(in.motion.tilt.y);
        int frames = 0;
        bool held[2] = {false, false};
        vec2 last[2] = {0};
        for (int j = 0; j < hz * 4; j++) {
            in.motion.jolt.x = j == 2 * hz ? 1.6f : j == 3 * hz ? -1.6f : 0;
            const spin_t was = pet->dangle;
            step(in, 1.f / hz);
            const spin_t now = pet->dangle;
            if (check == SLIDE && !frames) {
                const int x = deg > 180 ? 285 : 195;
                const vec2 a = on_screen(was, x, 48), b = on_screen(now, x, 48);
                CHECK(hypotf(a.x - b.x, a.y - b.y) <= 24.001f);
            }
            if (pet->hang.state != HANG_DANGLE || pet->hang.grip < 1) continue;
            frames++;
            if (frames == 1) {
                CHECK(j <= .45f * hz + .001f);
                NEAR(remainderf(info.hang_angle / RAD - deg, 360), 0, 35);
            }
            CHECK(is_dangle(pet->body.now));
            const float a = info.hang_angle;
            const bool both = fabsf(a) >= 170 * RAD;
            for (int p = 0; p < 2; p++) {
                const vec2 at = on_screen(pet->dangle, p ? 285 : 195, 48);
                const bool holds = both || (p == (a < 0));
                if (check == SLIDE) {
                    if (holds && held[p]) CHECK(hypotf(at.x - last[p].x, at.y - last[p].y) <= 2);
                } else if (check == FREE_SIDE) {
                    if (!holds) CHECK(at.y <= wall + 1.5f);
                    if (!holds && fabsf(a) < 165 * RAD) CHECK(at.y < wall - 5);
                } else if (holds) {
                    NEAR(at.y, wall, 1.5f);
                    NEAR(at.x, (p ? 195 : 285) + info.hang_x, 1.5f);
                    CHECK(at.x >= 112 && at.x <= 368);
                }
                held[p] = holds;
                last[p] = at;
            }
        }
        CHECK(frames > hz * 2);
    }
}
static void a_paw_is_always_on_the_frame(void) { check_grip(CONTACT); }
static void the_free_paw_is_on_the_green_side(void) { check_grip(FREE_SIDE); }
static void holding_paws_do_not_slide(void) { check_grip(SLIDE); }

static void the_dangle_holds_the_frame(void)
{
    furry();
    ticks(240, rolled(180));
    for (int deg = 0; deg < 360; deg += 15) {
        lebu_input_t in = rolled(180);
        in.motion.tilt = (vec2){cosf(deg * RAD), sinf(deg * RAD)};
        step(in, DT);
        lebu_draw(pet, black);
        CHECK(pet->hang.state == HANG_DANGLE);
        const spin_t grip = pet->dangle;
        CHECK(grip.px == 240 && grip.py == 48);
        NEAR(grip.x, 240 + info.hang_x, 1);
        /* Against the wall that is really drawn: dark grey between the green and the black, in a column clear of her. */
        int rows = 0, sum = 0;
        for (int y = 370; y < 410; y++) {
            const uint16_t c = black[y * 480 + 116];
            const int r = (c >> 11) * 8, g = (c >> 5 & 63) * 4;
            if (r >= 16 && r <= 72 && abs(r - g) < 16) { rows++; sum += y; }
        }
        if (rows) NEAR(grip.y, (float)sum / rows + .5f, 1.6f);
        else CHECK(grip.y >= 394 && grip.y <= 396);
        /* The solid test picture is centred about 200 px below its grip before turning. */
        int x = (int)grip.x, y = (int)grip.y - 200;
        CHECK(!strncmp(seen(black, x, y), "hang/dangle/", 12));
        CHECK(pet->view.shadow_a[y / 4 * SHADE_N + x / 4] > 128);
    }
}

static void the_grip_travels_smoothly(void)
{
    const int rates[] = {60, 30, 20};
    for (int k = 0; k < 3; k++) for (int side = -1; side <= 1; side += 2) {
        const float dt = 1.f / rates[k];
        furry();
        lebu_input_t peek = rolled(side * 90);
        peek.motion.tilt.y = -1;     /* settle the LCD at the far end of its travel before she reaches */
        ticks(240, peek);
        CHECK(pet->hang.state == HANG_PEEK);
        NEAR(pet->dangle.y, 474, 1);
        for (int back = 0; back < 2; back++) {
            lebu_input_t in = rolled(side * (back ? 60 : 160));
            in.motion.tilt.y = -1;
            const hang_state_t state = back ? HANG_PEEK : HANG_DANGLE;
            float elapsed = 0;
            for (int i = 0; i < 5 * rates[k]; i++) {
                const spin_t was = pet->dangle;
                step(in, dt);
                const spin_t now = pet->dangle;
                /* Compare the same point on the rim when the pivot switches paws. */
                CHECK(hypotf((now.x + now.px) - (was.x + was.px), now.y - was.y) <= 24.001f);
                if (pet->hang.state != state) continue;
                if (!back) CHECK(fabsf(info.hang_x) <= 128);
                /* No peeking face over the swinging one in the first tenth of the return. */
                if (back && elapsed + dt <= .1f) CHECK(is_dangle(pet->body.now) || (pet->has_old && !pet->body.fade));
                CHECK(back ? now.y >= was.y : now.y <= was.y);
                if (fabsf(now.y - (back ? 474 : 388.f)) < .1f) break;
                if (rates[k] == 60 && elapsed <= dt) CHECK(fabsf(now.y - was.y) < 3);
                elapsed += dt;
            }
            if (back) NEAR(elapsed, .22f, dt + .001f);
            else CHECK(elapsed <= .4501f);
            NEAR(pet->dangle.y, back ? 474 : 388.f, .1f);
            for (int i = 0; i < rates[k]; i++) step(in, dt);
        }
    }
    /* Change direction twice with her paws part of the way across. */
    furry();
    ticks(180, rolled(90));
    ticks(7, rolled(160));
    CHECK(pet->dangle.y > 393 && pet->dangle.y < 474);
    for (int i = 0; i < 32; i++) {
        const spin_t was = pet->dangle;
        ticks(1, rolled(i < 3 ? 60 : 160));
        CHECK(hypotf((pet->dangle.x + pet->dangle.px) - (was.x + was.px), pet->dangle.y - was.y) <= 24.001f);
        if (i == 2) CHECK(pet->hang.state == HANG_PEEK);
    }
    NEAR(pet->dangle.y, 392.5f, 1);
}

static void gravity_decides_where_her_body_hangs(void)
{
    const float slopes[] = {75, -75, 130, 180, -150};
    for (int k = 0; k < 5; k++) {
        furry();
        for (int f = 0; f < 60 * 9; f++) ticks(1, rolled(slopes[k] * fminf(1, f / 30.f)));
        CHECK(info.scene == 2 && info.clip == (fabsf(slopes[k]) < 105 ? HANG_CLIP_PEEK : HANG_CLIP_DANGLE));
        if (info.clip == HANG_CLIP_PEEK) { CHECK(slopes[k] > 0 ? info.hang_x > 5 : info.hang_x < -5); continue; }
        const float off = info.hang_angle / RAD - slopes[k];
        NEAR(off - 360 * roundf(off / 360), 0, 5);
        /* And that is where she is drawn: her made-up picture hangs 176 to 240 below her paws. */
        memset(black, 0, sizeof black);
        lebu_draw(pet, black);
        const vec2 centre = on_screen(pet->dangle, 240, 248);
        const vec2 rim = on_screen(pet->dangle, 240, 48);
        const float angle = atan2f(centre.x - rim.x, centre.y - rim.y);
        NEAR(remainderf(angle / RAD - slopes[k], 360), 0, 3);
        CHECK(!strncmp(seen(black, (int)centre.x, (int)centre.y), "hang/dangle/", 12));
    }
}
static void lying_down_she_sits_up_first(void)
{
    const move_t moves[] = {M_LIE, M_FLOP, M_CURL};
    for (int k = 0; k < 3; k++) {
        furry();
        lebu_play(pet, moves[k]);
        ticks(150, still);
        CHECK(info.place != GP_SIT);
        bool rose = false;
        for (int f = 0; f < 60 * 6 && info.scene != 2; f++) { ticks(1, rolled(fminf(90, f * 3.f))); rose |= info.move == moves[k]; }
        CHECK(rose && info.scene == 2);
    }
}
static void tipping_in_the_dark_keeps_her_awake(void)
{
    lebu_input_t in = rolled(-75);
    in.dark = 3;
    furry();
    lebu_input_t level = still;
    level.dark = 3;
    ticks(1, level);    /* sleep is queued, but she has not yet started to curl */
    CHECK(pet->want == M_CURL);
    ticks(18, in);
    CHECK(info.move != M_CURL && info.scene == 2);
    furry();
    ticks(180, in);
    CHECK(info.scene == 2 && info.clip == HANG_CLIP_PEEK);
    in.voice = true;
    ticks(1, in);
    CHECK(info.scene == 2 && !info.move && !info.mood && !pet->then);
    for (int k = 0; k < 10; k++) {
        ticks(12, still);
        ticks(18, rolled(k & 1 ? -120 : 120));
    }
    ticks(360, still);
    CHECK(resting());

    start(core, core_n, 1 << 20);
    lebu_jump(pet, LEBU_FREE);
    in.voice = false;
    ticks(180, in);
    CHECK(!info.scene && info.place == GP_CURL);
}
static void tipping_her_ends_a_visit_first(void)
{
    for (int at = 0; at < 5 * 60; at += 25) {
        furry();
        visit();
        ticks(at, still);
        int f = 0;
        for (; f < 60 * 6 && info.scene != 2; f++) ticks(1, rolled(fminf(90, f * 4.f)));
        CHECK(info.scene == 2 && f < 60 * 5);
    }
}

/* ---- moods ---- */
static bool feels(mood_t m, int most, lebu_input_t in) { while (most-- > 0 && info.mood != m) ticks(1, in); return info.mood == m; }
static void moods_follow_what_happens(void)
{
    start(full, full_n, 2 << 20);
    lebu_input_t shake = still;
    shake.motion.shake = 1;
    ticks(1, shake);
    for (int f = 0; f < 900 && info.state != LEBU_FREE; f++) ticks(1, still);
    CHECK(feels(MOOD_UNSURE, 130, still));
    ticks(6, still);
    CHECK(!strncmp(head(), "clip/unsure/", 12));
    ticks(130, still);
    CHECK(info.mood == MOOD_REST);
    ticks(1, shake);
    for (int f = 0; f < 60 && info.state == LEBU_FREE; f++) ticks(1, still);
    CHECK(info.state == LEBU_BLOCKS);
    for (int f = 0; f < 900 && info.state != LEBU_FREE; f++) ticks(1, still);
    CHECK(feels(MOOD_WORRIED, 130, still));
    CHECK(feels(MOOD_UNSURE, 130, still));

    furry();
    lebu_input_t in = still;
    in.presence = true;
    ticks(1, in);
    CHECK(feels(MOOD_ALERT, 20, still));
    ticks(120, still);
    CHECK(info.mood == MOOD_REST);
    in = still;
    in.motion.jolt.x = 1.3f;
    ticks(2, in);
    CHECK(feels(MOOD_UNSURE, 20, still));
    ticks(75, still);
    CHECK(info.mood == MOOD_REST);
    ticks(2, in);
    CHECK(!feels(MOOD_UNSURE, 20, still));      /* not again so soon */
    ticks(120, still);
    while (info.busy) ticks(1, still);
    ticks(2, in);
    CHECK(feels(MOOD_UNSURE, 20, still));
}
static void voice_raises_her_ears_within_a_fifth_of_a_second(void)
{
    furry();
    ticks(60, still);
    lebu_input_t in = still;
    in.voice = true;
    ticks(1, in);
    ticks(11, still);
    CHECK(!strcmp(head(), "clip/alert/2"));     /* its last */
    int f = 0;
    for (; f < 120 && info.move != M_TILT; f++) { CHECK(info.busy); ticks(1, still); }
    CHECK(info.move == M_TILT && f > 30 && f < 75);
}
static void droop_then_sleep(void)
{
    furry();
    int f = 30;
    for (; f < 20 * 60 && info.mood != MOOD_DROOP; f++) ticks(1, still);
    CHECK(f > 11.9f * 60 && f < 16 * 60);
    ticks(60, still);
    CHECK(!strcmp(head(), "clip/droop/2"));
    for (; f < 40 * 60 && info.move != M_CURL; f++) { ticks(1, still); CHECK(info.mood == MOOD_DROOP || info.move || info.busy); }
    CHECK(info.move == M_CURL);
    ticks(120, still);
    CHECK(info.place == GP_CURL && info.mood == MOOD_REST);
    /* A touch, or any sign of you, and she perks up. */
    furry();
    for (f = 0; f < 20 * 60 && info.mood != MOOD_DROOP; f++) ticks(1, still);
    ticks(30, still);
    ticks(3, finger(40, 300));
    ticks(20, still);
    CHECK(info.mood != MOOD_DROOP);
}
static void turned_away_she_faces_you_to_droop(void)
{
    furry();
    int f = 0;
    for (; f < 20 * 60 && info.mood != MOOD_DROOP; f++) ticks(1, rolled(20));
    CHECK(info.mood == MOOD_DROOP && f < 16 * 60);
    ticks(5, rolled(20));
    CHECK(info.mood == MOOD_DROOP && !strncmp(head(), "clip/droop/", 11));
}

/* ---- the glass ---- */
static int misty(void)
{
    look();
    int n = 0;
    for (int i = 0; i < N; i++) n += black[i] != dry[i];
    return n;
}
/* Red in the tagged pictures is nearly black. Measure its lift towards 24/31. */
static float white_at(int x, int y)
{
    int lift = 0, full = 0;
    for (int j = y - 4; j <= y + 4; j++) for (int i = x - 4; i <= x + 4; i++) {
        const int p = j * 480 + i;
        lift += (black[p] >> 11) - (dry[p] >> 11);
        full += 24 - (dry[p] >> 11);
    }
    return (float)lift / full;
}
static void sneeze_mists_and_finger_draws(void)
{
    furry();
    ticks(4, finger(240, 240));
    for (int f = 0; f < 60 && !heard[EV_SNEEZE]; f++) ticks(1, still);
    CHECK(heard[EV_SNEEZE] == 1);
    ticks(2, still);
    const int before = misty();
    printf("mist covers %d pixels\n", before);
    CHECK(before > 6000);
    CHECK(white_at(240, 268) >= .55f && white_at(240, 198) > .05f);
    CHECK(white_at(240, 172) == 0);
    for (int i = 0; i < 24; i++) ticks(1, finger(200 + i * 4, 268));
    CHECK(pet->wiping && !pet->gest.down && pet->love == 0);
    CHECK(misty() < before * .85f);
    CHECK(white_at(240, 268) == 0);
    ticks(45, finger(340, 268));      /* off the mist, still the same finger */
    CHECK(pet->wiping && pet->watch_a >= 1 && !pet->gest.down && !info.push);
    ticks(5, still);
    ticks(1, finger(240, 268));       /* the clean line */
    CHECK(!pet->wiping && pet->gest.on_her);
    ticks(200, still);
    CHECK(!info.wet);
}
static void only_thick_sneeze_mist_takes_the_touch(void)
{
    furry();
    lebu_play(pet, M_SNEEZE);
    ticks(60, still);
    look();
    CHECK(white_at(240, 268) > .25f && white_at(240, 198) < .25f);
    ticks(1, finger(240, 198));
    CHECK(!pet->wiping && pet->gest.on_her);
    ticks(1, finger(240, 268));
    CHECK(!pet->wiping && pet->gest.down);
    ticks(5, still);

    furry();
    lebu_play(pet, M_SNEEZE);
    ticks(150, still);
    look();
    CHECK(white_at(240, 268) > 0 && white_at(240, 268) < .25f);
    ticks(1, finger(240, 268));
    CHECK(!pet->wiping && pet->gest.on_her);
}
static void asleep_her_breath_comes_and_goes(void)
{
    furry();
    lebu_play(pet, M_CURL);
    ticks(130, still);
    CHECK(info.place == GP_CURL);
    int most = 0, least = N;
    for (int f = 0; f < 7 * 60; f += 6) { ticks(6, still); if (f > 60) { const int n = misty(); if (n > most) most = n; if (n < least) least = n; } }
    printf("breath covers %d to %d pixels\n", least, most);
    CHECK(info.place == GP_CURL && most > 500 && least < most / 2);
}
static void sleeping_breath_comes_and_goes(void)
{
    furry();
    lebu_play(pet, M_CURL);
    for (int i = 0; i < 180 && info.place != GP_CURL; i++) ticks(1, still);
    CHECK(info.place == GP_CURL);
    int peak_area = 0;
    for (int t = 1; t <= 100; t++) {     /* ten seconds, including three full puffs */
        ticks(6, still);
        const int phase = t % 34;
        const int area = misty();
        const float centre = white_at(292, 392);
        if (phase == 2) CHECK(white_at(258, 408) > .03f && centre == 0);
        if (phase == 4) CHECK(white_at(268, 403) > .08f && centre < .04f && area < 2200);
        if (phase == 9) {
            NEAR(centre, .38, .04);
            CHECK(area > 3300 && area < 5300);
            CHECK(white_at(322, 392) > .035f && white_at(338, 392) == 0);
            peak_area = area;
        }
        if (phase == 19) CHECK(centre > .05f && centre < .26f && area < peak_area);
        if (phase >= 31) CHECK(!area);
    }
    CHECK(info.place == GP_CURL);
    ticks(66, still);
    look();
    CHECK(white_at(292, 392) > .25f);
    ticks(1, finger(292, 392));
    CHECK(!pet->wiping && info.move == M_CURL);  /* a sleeping breath still lets her feel the touch */
    ticks(5, still);
    lebu_jump(pet, LEBU_FREE);                 /* even if she stops sleeping before it fades */
    ticks(1, finger(292, 392));
    CHECK(!pet->wiping && pet->gest.down);
}
static void grow_pack(void);
static void breath_before_the_lick(void)
{
    grow_pack();
    visit();
    until_clip(1, NEAR_SNIFF, still, 300);
    pet->visit.fps = 12;     /* keep the four test pictures for a full quarter second */
    float peak = 0, wide = 0;
    for (int t = 0; t < 60 && info.clip == NEAR_SNIFF; t++) {
        look();
        peak = fmaxf(peak, white_at(240, 212));
        if (t < 6) CHECK(peak < .11f);
        wide = fmaxf(wide, white_at(303, 230));
        CHECK(white_at(330, 230) == 0);
        ticks(1, still);
    }
    printf("sniff: %.3f over the nose, %.3f at 63 px\n", peak, wide);
    CHECK(peak > .13f && peak <= .21f);
    CHECK(wide > .025f && wide < peak);
}
static void glass_stays_wet_when_she_goes_home(void)
{
    furry();
    visit();
    until_clip(1, NEAR_LOOK, still, 400);
    lebu_input_t in = still;
    in.ai_short = true;
    ticks(1, in);
    CHECK(info.state == LEBU_PIXEL && info.wet);
    ticks(60, still);
    CHECK(info.wet && misty() > 2000);
    /* A finger there wipes, and presses no icon. */
    ticks(20, finger(240, 236));
    CHECK(pet->wiping);
    ticks(30, still);
    ticks(20 * 60, still);
    CHECK(!info.wet);
    /* Out again: right through whatever is on the glass. */
    furry();
    visit();
    until_clip(1, NEAR_LOOK, still, 400);
    ticks(1, in);
    lebu_input_t shake = still;
    shake.motion.shake = 1;
    ticks(1, shake);
    CHECK(info.state == LEBU_SPILL && info.wet);
    for (int f = 0; f < 110 && info.wet; f++) ticks(1, still);
    CHECK(info.state == LEBU_SPILL && pet->pour > 0 && !info.wet);
}

/* ---- at any moment ---- */
static bool scene_at(int kind, float t)
{
    furry();
    if (kind == 0) { lebu_visit(pet); for (float u = 0; u < t; u += DT) ticks(1, still); }
    else for (float u = 0; u < t; u += DT) ticks(1, rolled(outing(u + .5f)));
    return t < .5f || info.busy;
}
static void shake_at_any_moment_of_a_visit_or_hang_recovers(void)
{
    int runs = 0, straight = 0;
    for (int kind = 0; kind < 2; kind++) for (float t = 0; scene_at(kind, t); t += .1f) {
        const bool scene = info.scene;
        lebu_input_t shake = kind ? rolled(outing(t + .5f)) : still;
        shake.motion.shake = .8f;
        hush();
        ticks(1, shake);
        if (scene) {
            CHECK(info.state == LEBU_BLOCKS && !info.scene && heard[EV_POP] == 1);
            NEAR(loudest[EV_POP], .6f, .001f);
            lebu_draw(pet, fb[0]);
            ticks(6, still);
            CHECK(pet->burst <= 0);
            straight++;
        }
        bool worried = false;
        int f = 0;
        for (; f < 12 * 60 && !(resting() && worried); f++) { ticks(1, still); worried |= info.mood == MOOD_WORRIED; if (f % 40 == 0) lebu_draw(pet, fb[0]); }
        if (!resting() || !worried) printf("kind %d shaken at %.1f s: state %d scene %d busy %d mood %d\n", kind, t, info.state, info.scene, info.busy, info.mood);
        CHECK(resting() && worried);
        runs++;
    }
    printf("%d shakes, %d of them at the glass or hanging\n", runs, straight);
    CHECK(runs > 80 && straight > 70);
}
static void button_at_any_moment_goes_home(void)
{
    int runs = 0;
    for (int kind = 0; kind < 2; kind++) for (float t = 0; scene_at(kind, t); t += .1f) {
        const bool scene = info.scene;
        lebu_input_t in = kind ? rolled(outing(t + .5f)) : still;
        in.ai_short = true;
        ticks(1, in);
        if (scene) CHECK(info.state == LEBU_PIXEL);
        ticks(60, still);
        CHECK(info.state == LEBU_PIXEL && !info.scene && !info.busy && info.place == GP_PIXEL);
        runs++;
    }
    CHECK(runs > 80);
}
static void demo_starts_cleanly_in_every_scene(void)
{
    lebu_input_t start_demo = still;
    start_demo.ai_long = true;
    for (int kind = 0; kind < 2; kind++) {
        for (int clip = 0; clip < (kind ? HANG_CLIPS : NEAR_CLIPS); clip++) {
            furry();
            if (kind) until_clip(2, clip, rolled(clip == HANG_CLIP_DANGLE ? 180 : 75), 300);
            else { visit(); until_clip(1, clip, still, 300); }
            ticks(1, start_demo);
            CHECK(info.demo && info.state == LEBU_PIXEL && !info.busy && !info.scene);
            ticks(160, still);
            CHECK(info.demo && info.state == LEBU_SPILL);
        }
    }
}
static void pressing_her_at_any_moment_never_pushes(void)
{
    for (int kind = 0; kind < 2; kind++) for (float t = 0; scene_at(kind, t); t += .3f) {
        for (int f = 0; f < 90; f++) {
            lebu_input_t in = kind ? rolled(outing(t + .5f)) : still;
            in.touch = (touch_t){true, 240, 370};
            const bool scene = info.scene;
            ticks(1, in);
            if (scene && info.scene) CHECK(info.push <= 0 && !pet->pushing);
            if (info.push > .3f) break;
        }
        for (int f = 0; f < 10 * 60 && !resting() && info.state != LEBU_PIXEL; f++) ticks(1, still);
        CHECK(resting() || info.state == LEBU_PIXEL);
    }
}
static void a_new_pack_or_a_jump_ends_it_cleanly(void)
{
    for (int kind = 0; kind < 2; kind++) for (float t = .7f; t < 7; t += .7f) for (int how = 0; how < 3; how++) {
        if (!scene_at(kind, t)) continue;
        if (how == 0) lebu_use_file(pet, NULL);
        else lebu_jump(pet, how == 1 ? LEBU_FREE : LEBU_PIXEL);
        info = lebu_info(pet);
        CHECK(!info.scene && !pet->calling);
        ticks(3, still);
        lebu_draw(pet, fb[0]);
        CHECK(!info.scene);
        if (how < 2) { ticks(30, still); CHECK(!strncmp(head(), "body/", 5) || info.move); }
    }
}

/* ---- without the new pictures ---- */
static void core_pack_lives_without_the_new_pictures(void)
{
    start(core, core_n, 1 << 20);
    lebu_jump(pet, LEBU_FREE);
    ticks(30, still);
    lebu_visit(pet);
    lebu_play(pet, M_SHAKE);
    ticks(30, still);
    CHECK(!info.busy && !info.scene);
    ticks(90, finger(240, 40));
    CHECK(!info.scene && !info.busy && info.mood == MOOD_REST && pet->watch_a <= 0);
    ticks(120, rolled(90));
    ticks(120, rolled(180));
    CHECK(!info.scene && info.state == LEBU_FREE);
    ticks(60, still);
    lebu_input_t in = still;
    in.voice = true;
    ticks(1, in);
    ticks(21, still);
    CHECK(info.move == M_TILT);
    lebu_draw(pet, fb[0]);
}

/* ---- what is drawn ---- */
static void start_modified_pack(size_t cache)
{
    uint32_t crc = ~0u;
    for (size_t i = 32; i < full_n; i++) { crc ^= big[i]; for (int k = 0; k < 8; k++) crc = crc >> 1 ^ (crc & 1 ? 0xEDB88320u : 0); }
    crc = ~crc;
    memcpy(big + 16, &crc, 4);
    memset(big + 20, 0, 4);     /* only the whole-pack checksum */
    start(big, full_n, cache);
    lebu_jump(pet, LEBU_FREE);
    ticks(30, still);
}

static void no_spit_over_the_pressed_tongue(void)
{
    memcpy(big, full, full_n);
    uint32_t count;
    memcpy(&count, big + 8, 4);
    for (uint32_t i = 0; i < count; i++) {
        uint8_t *e = big + 32 + i * 112;
        if (strncmp((char *)e, "near/lick/", 10)) continue;
        const int f = atoi((char *)e + 10);
        const int16_t tongue[] = {270 - f * 20, 300 - f * 30, 68, 100, -2160, f < 4 ? 1000 : 0};
        memcpy(e + 48, tongue, sizeof tongue);
    }
    start_modified_pack(2 << 20);
    visit();
    until_clip(1, NEAR_LICK, still, 300);
    int hidden = 0, behind = 0, lifted = 0;
    while (info.clip == NEAR_LICK) {
        near_t shown;
        near_unpack(pet->pic_body.it.joints, &shown);
        const wet_tongue_t t = shown.tongue;
        const float c = cosf(t.dir), s = sinf(t.dir);
        look();
        for (int y = 100; y < 420; y++) for (int x = 90; x < 380; x++) {
            const float dx = x - t.at.x, dy = y - t.at.y;
            const float u = (dy * c - dx * s) / t.half;
            const float v = (dx * c + dy * s) / t.deep;
            const bool changed = black[y * 480 + x] != dry[y * 480 + x];
            if (t.press && u * u + v * v <= 1) {
                CHECK(!changed);
                hidden += wet_at(pet->wet, (vec2){x, y}) > .2f;
            } else if (changed && wet_at(pet->wet, (vec2){x, y}) > .2f) {
                if (t.press) behind++;
                else lifted++;
            }
        }
        ticks(1, still);
    }
    CHECK(hidden > 1000 && behind > 1000 && lifted > 1000);
}

static int by_name(const void *a, const void *b) { return memcmp(a, b, 24); }

static void a_short_run_up_works(void)
{
    const int lengths[] = {24, 36, 60};
    for (int k = 0; k < 3; k++) {
        const int n = lengths[k];
        memcpy(big, full, full_n);
        uint32_t count;
        memcpy(&count, big + 8, 4);
        int next = 6;
        for (uint32_t i = 0; i < count; i++) {
            uint8_t *e = big + 32 + i * 112;
            if (next < n && !strncmp((char *)e, "blink/", 6)) {
                memset(e, 0, 24);
                snprintf((char *)e, 24, "near/come/%d", next++);
                memset(e + 48, 0, 60);
                e[108] = 0; e[109] = 1;
            }
            if (!strncmp((char *)e, "near/", 5)) e[110] = 30;
        }
        CHECK(next == n);
        qsort(big + 32, count, 112, by_name);
        start_modified_pack(2 << 20);
        pet->cfg.threaded = true;
        lebu_visit(pet);
        for (int i = 0; i < 120 && !info.scene; i++) {
            step(still, 1.f / 30);
            lebu_work(pet);
        }
        CHECK(info.scene == 1 && pet->visit.frames[NEAR_COME] == n);
        const int late = info.missing;
        for (int f = 0; f < n; f++) {
            char name[24];
            snprintf(name, sizeof name, "near/come/%d", f);
            CHECK(info.clip == NEAR_COME && !strcmp(pet->body.now, name));
            CHECK(pet->visit.landed == (f == (int)ceilf(.78f * n)));
            step(still, 1.f / 30);
            lebu_work(pet);     /* one picture per tick, including the join into sniff */
        }
        CHECK(info.clip == NEAR_SNIFF && !strcmp(pet->body.now, "near/sniff/0"));
        CHECK(info.missing == late && heard[EV_PAD] == 1);
    }
}

/* Borrow blinks and a move for the full-length close-ups. Every picture takes 22 cache pages. */
static void close_ups(void)
{
    memcpy(big, full, full_n);
    uint32_t count;
    memcpy(&count, big + 8, 4);
    int lick = 5, look = 3, back = 6;
    for (uint32_t i = 0; i < count; i++) {
        uint8_t *e = big + 32 + i * 112;
        char *name = (char *)e;
        if (back < 38 && (!strncmp(name, "blink/", 6) || !strncmp(name, "clip/spin/", 10))) {
            memset(e, 0, 24);
            if (lick < 60) snprintf(name, 24, "near/lick/%d", lick++);
            else if (look < 20) snprintf(name, 24, "near/look/%d", look++);
            else snprintf(name, 24, "near/back/%d", back++);
            memset(e + 48, 0, 60);
        }
        if (strncmp(name, "near/", 5)) continue;
        memcpy(e + 24, (int16_t[]){0, 0, 480, 480}, 8);
        e[108] = 0; e[109] = 1; e[110] = 30;
        if (!strncmp(name, "near/lick/", 10)) {
            int f = atoi(name + 10);
            memcpy(e + 48, (int16_t[]){240, 280 - f, 36, 24, 0, f >= 15 && f <= 35 ? 1000 : 0}, 12);
            memcpy(e + 48 + 36, (int16_t[]){240, 200 + f}, 4);
        }
    }
    CHECK(back == 38);
    qsort(big + 32, count, 112, by_name);
    start_modified_pack(8 << 20);
}

static struct {
    int ms, look, back, changes[2], last, decoded[20], early, first, late, lick_changes;
} slow;

static void slow_tick(void)
{
    int before = info.missing;
    step(still, 1.f / 30);
    slow.ms = 7;
    if (!info.scene) return;
    CHECK(pet->has_body);
    const char *name = pet->body.now;
    if (info.clip == NEAR_LICK && !strncmp(name, "near/lick/", 10)) {
        int f = atoi(name + 10);
        CHECK(f >= slow.last && f <= (int)visit_frame(&pet->visit));
        slow.lick_changes += f != slow.last;
        slow.last = f;
    } else if (info.clip == NEAR_LOOK) {
        int f = !strncmp(name, "near/look/", 10) ? atoi(name + 10) : -1;
        if (f >= 0 && slow.look < 60) slow.changes[slow.look / 30] += !slow.look || f != slow.last;
        if (slow.look >= 20) CHECK(f == (slow.look % 20 & ~1));
        slow.look++;
        slow.last = f;
    } else if (info.clip == NEAR_BACK) {
        if (!slow.back) slow.first = !strcmp(name, "near/back/0");
        slow.back++;
        slow.late += info.missing - before;
    }
}

/* The decoder holds its slot across ticks. Only publish the picture after all 10 ms. */
static bool slow_decode(void *ctx, const pak_item_t *it, uint16_t *rgb, uint8_t *a)
{
    const char *name = it->joints ? (const char *)it->joints - 48 : "";
    if (!strncmp(name, "near/look/", 10)) slow.decoded[atoi(name + 10)]++;
    if (!strncmp(name, "near/back/", 10) && slow.look < 48) slow.early++;
    int left = 10;
    while (left > slow.ms) { left -= slow.ms; slow_tick(); }
    slow.ms -= left;
    return tagged(ctx, it, rgb, a);
}

static void slow_visit(void)
{
    close_ups();
    visit();
    until_clip(1, NEAR_LICK, still, 100);
    memset(&slow, 0, sizeof slow);
    CHECK(sprites_init(pet->sprites, pet->cache_bytes, &pet->pak, slow_decode, NULL));
    pet->cfg.threaded = true;
    /* Keep the picture on show as the loader starts. */
    slow.ms = 10;
    sprites_get(pet->sprites, pet->body.now);
    CHECK(lebu_work(pet));
    for (int i = 0; info.scene && i < 300; i++) {
        if (!slow.ms || !lebu_work(pet)) slow_tick();
    }
    CHECK(slow.look == 60 && slow.back == 38);
}

static void she_never_stands_still_when_decoding_is_slow(void)
{
    slow_visit();
    printf("7 ms per tick, 10 ms per picture: lick %d changes, look %d and %d, back %d late of %d\n",
           slow.lick_changes, slow.changes[0], slow.changes[1], slow.late, slow.back);
    CHECK(slow.changes[0] >= 12 && slow.changes[1] >= 12);
    CHECK(slow.lick_changes >= 30);
}

static void a_late_picture_never_goes_back(void)
{
    close_ups();
    visit();
    until_clip(1, NEAR_LICK, still, 100);
    pet->cfg.threaded = true;
    CHECK(sprites_set_pack(pet->sprites, pet->cache_bytes, &pet->pak));
    sprites_want(pet->sprites, "near/lick/0");
    sprites_want(pet->sprites, "near/lick/2");
    sprites_want(pet->sprites, "near/lick/4");
    sprites_want(pet->sprites, "near/lick/8");
    sprites_want(pet->sprites, "near/look/0");
    while (lebu_work(pet)) {}
    pet->visit.t = 5.5f / 30;
    step(still, 1.f / 30);
    CHECK(!strcmp(pet->body.now, "near/lick/4"));
    NEAR(pet->near_.nose.y, 204, .001f);
    NEAR(visit_frame(&pet->visit), 6.5f, .001f);
    step(still, 1.f / 30);
    CHECK(!strcmp(pet->body.now, "near/lick/4"));
    step(still, 1.f / 30);
    CHECK(!strcmp(pet->body.now, "near/lick/8"));
    NEAR(pet->near_.nose.y, 208.5f, .001f);
    visit_leave(&pet->visit);
    step(still, 1.f / 20);
    CHECK(!strcmp(pet->body.now, "near/lick/8"));
    step(still, 1.f / 30);
    CHECK(!strcmp(pet->body.now, "near/lick/4"));
    while (lebu_work(pet)) {}
    CHECK(!sprites_get(pet->sprites, "near/lick/3"));   /* already too late, only 2, 1, 0 are ahead */
}

static void nothing_is_decoded_twice_in_a_look(void)
{
    slow_visit();
    for (int i = 0; i < 20; i++) CHECK(slow.decoded[i] == (i % 2 == 0));
    CHECK(!slow.early);
}

static void a_late_head_move_catches_up_too(void)
{
    furry();
    l_play(pet, M_TILT, false);
    pet->cfg.threaded = true;
    sprites_want(pet->sprites, "clip/tilt/2");
    sprites_want(pet->sprites, "clip/tilt/5");
    while (lebu_work(pet)) {}
    pet->move_t_ = 3.f / 30;
    step(still, 1.f / 30);
    CHECK(pet->has_over && !strcmp(pet->over_now, "clip/tilt/2"));
    step(still, 1.f / 30);
    CHECK(pet->has_over && !strcmp(pet->over_now, "clip/tilt/5"));
}

static void back_starts_on_time(void)
{
    slow_visit();
    CHECK(slow.first && !slow.late);

    close_ups();
    visit();
    until_clip(1, NEAR_LOOK, still, 300);
    pet->visit.unwiped = 0;
    pet->visit.dwell = 2;
    pet->visit.t = 16.f / 30;
    CHECK(sprites_set_pack(pet->sprites, pet->cache_bytes, &pet->pak));
    CHECK(scene_prefetch(pet));
    while (lebu_work(pet)) {}
    CHECK(!sprites_get(pet->sprites, "near/back/0"));   /* another round while she is wiped */
    CHECK(sprites_set_pack(pet->sprites, pet->cache_bytes, &pet->pak));
    pet->visit.t = 0;
    visit_leave(&pet->visit);
    CHECK(scene_prefetch(pet));
    while (lebu_work(pet)) {}
    CHECK(sprites_get(pet->sprites, "near/back/0"));
}

/* full.pak has just four pictures per hang clip. Borrow blinks for the rest and approximate the larger pack's crops. */
static void make_hang_pack(bool full_body)
{
    memcpy(big, full, full_n);
    uint32_t count;
    memcpy(&count, big + 8, 4);
    const char *parts[] = {"skid", "climb", "peek", "dangle"};
    int part = 0, next = 4;
    for (uint32_t i = 0; i < count; i++) {
        uint8_t *e = big + 32 + i * 112;
        char *name = (char *)e;
        if (part < 4 && !strncmp(name, "blink/", 6)) {
            memset(name, 0, 24);
            snprintf(name, 24, "hang/%s/%d", parts[part], next++);
            e[108] = 0; e[109] = 1; e[110] = 30;
            if (next == (part ? 20 : 8)) { part++; next = 4; }
        }
        if (!strncmp(name, "hang/skid/", 10)) memcpy(e + 24, (int16_t[]){80, 128, 320, 320}, 8);
        else if (!strncmp(name, "hang/peek/", 10)) memcpy(e + 24, (int16_t[]){64, 304, 352, 176}, 8);
        else if (full_body && !strncmp(name, "body/", 5)) memcpy(e + 24, (int16_t[]){64, 48, 352, 416}, 8);
        else if (!strncmp(name, "hang/", 5) || !strncmp(name, "body/", 5)) memcpy(e + 24, (int16_t[]){80, 48, 320, 400}, 8);
    }
    CHECK(part == 4);
    qsort(big + 32, count, 112, by_name);
}

static void the_skid_is_ready_before_she_slides(void)
{
    make_hang_pack(false);
    /* A steady turn, then the demo's eased turn the other way at the usual tick rate. */
    for (int hz = 50; hz <= 60; hz += 10) {
        start_modified_pack(10 << 20);
        pet->cfg.threaded = true;
        int skid = 0, late = 0, dangle = 0, missed = 0;
        for (int f = 1; f <= 7 * hz / 2; f++) {
            const int before = info.missing;
            const float t = (float)f / hz, side = t / .5f, over = (t - 2.7f) / .6f;
            const float angle = hz == 50 ? 75 * fminf(1, side) + 105 * clampf(over, 0, 1) : -75 * ease(side) - 105 * ease(over);
            step(rolled(angle), 1.f / hz);
            if (pet->hang.state == HANG_SKID) {
                skid++;
                late += info.missing - before;
            }
            if (pet->hang.state == HANG_DANGLE && hang_frame(&pet->hang) < 6) {
                dangle |= 1 << hang_frame(&pet->hang);
                missed += info.missing - before;
            }
            if (f * 50 / hz > (f - 1) * 50 / hz) lebu_work(pet);   /* one picture every 20 ms */
        }
        printf("%d Hz late pictures: skid %d of %d, first six of dangle %d\n", hz, late, skid, missed);
        CHECK(skid >= 18 && late <= 1);
        CHECK(dangle == 0x3f && !missed);
    }
}

static void she_slides_only_when_her_pictures_are_ready(void)
{
    make_hang_pack(true);
    start_modified_pack((10 << 20) - 60 * 32768);    /* worst-case shelf shortfall */
    pet->cfg.threaded = true;
    int late = 0, skid = 0;
    bool startled = false;
    for (int f = 1; f <= 75; f++) {
        lebu_input_t in = rolled(fminf(75, 3.f * f));
        if (f == 1) in.motion.jolt.x = 1.3f;
        int before = info.missing;
        step(in, .02f);
        startled |= info.mood == MOOD_UNSURE;
        if (pet->hang.state == HANG_SKID) {
            if (!skid) {
                CHECK(f <= 33);
                for (int k = 0; k < 4; k++) {
                    char name[24];
                    snprintf(name, sizeof name, "hang/skid/%d", k);
                    CHECK(sprites_get(pet->sprites, name));
                }
            }
            skid++;
            late += info.missing - before;
        }
        lebu_work(pet);
    }
    printf("jolt and 20 ms loader: skid %d late of %d\n", late, skid);
    CHECK(startled && skid >= 18 && late <= 1);

    /* Only the first three are decoded. The usual .12 s has elapsed,
     * but the fourth is still missing. As soon as it arrives she slides. */
    furry();
    pet->cfg.threaded = true;
    for (int k = 0; k < 3; k++) {
        char name[24];
        snprintf(name, sizeof name, "hang/skid/%d", k);
        sprites_get(pet->sprites, name);
        while (lebu_work(pet)) {}
    }
    ticks(10, rolled(75));
    CHECK(!info.scene && info.place == GP_SIT && pet->yaw_i != 0);
    CHECK(!sprites_get(pet->sprites, "hang/skid/3"));
    while (lebu_work(pet)) {}
    ticks(1, rolled(75));
    CHECK(pet->hang.state == HANG_SKID);

    furry();
    pet->cfg.threaded = true;       /* no loader at all: wait at most .2 s extra */
    ticks(12, rolled(75));
    CHECK(!info.scene);
    ticks(8, rolled(75));
    CHECK(pet->hang.state == HANG_SKID);
}

static void edge_prefetch_follows_the_slope_and_yields_the_cache(void)
{
    furry();
    ticks(12, rolled(-25));
    CHECK(!sprites_get(pet->sprites, "hang/skid/0"));
    furry();
    ticks(1, rolled(-29));
    CHECK(sprites_get(pet->sprites, "hang/skid/0"));
    CHECK(!sprites_get(pet->sprites, "hang/peek/3"));
    CHECK(sprites_set_pack(pet->sprites, pet->cache_bytes, &pet->pak));
    ticks(12, rolled(-25));
    CHECK(sprites_get(pet->sprites, "hang/skid/3"));
    CHECK(sprites_get(pet->sprites, "hang/climb/2"));
    CHECK(sprites_get(pet->sprites, "hang/peek/3"));
    CHECK(sprites_set_pack(pet->sprites, pet->cache_bytes, &pet->pak));
    ticks(1, rolled(-19));
    ticks(12, rolled(-25));
    CHECK(!sprites_get(pet->sprites, "hang/skid/0"));

    furry();
    lebu_input_t held = rolled(65);
    held.touch = (touch_t){true, 240, 180};
    ticks(10, held);
    CHECK(!sprites_get(pet->sprites, "hang/skid/0"));

    furry();
    lebu_play(pet, M_PAW);
    ticks(10, rolled(45));
    CHECK(info.busy && !sprites_get(pet->sprites, "hang/skid/0"));
    furry();
    visit();
    ticks(5, rolled(45));
    CHECK(info.scene == 1 && !sprites_get(pet->sprites, "hang/skid/0"));

    furry();
    ticks(90, rolled(-75));
    CHECK(pet->hang.state == HANG_PEEK && !sprites_get(pet->sprites, "hang/dangle/0"));
    ticks(3, rolled(-81));
    CHECK(sprites_get(pet->sprites, "hang/dangle/3"));
    CHECK(sprites_set_pack(pet->sprites, pet->cache_bytes, &pet->pak));
    ticks(1, rolled(-19));
    ticks(3, rolled(-75));
    CHECK(pet->hang.state == HANG_PEEK && !sprites_get(pet->sprites, "hang/dangle/0"));
}

static void long_lick(void)
{
    /* Borrow blink pictures for the missing frames. An arch leaves a dry gap between the two ends. */
    memcpy(big, full, full_n);
    uint32_t count;
    memcpy(&count, big + 8, 4);
    int f = 0;
    for (uint32_t i = 0; i < count; i++) {
        uint8_t *e = big + 32 + i * 112;
        if (strncmp((char *)e, "near/lick/", 10) && (f >= 55 || strncmp((char *)e, "blink/", 6))) continue;
        memset(e, 0, 24);
        snprintf((char *)e, 24, "near/lick/%d", f);
        const int16_t tongue[] = {120 + 12 * (f - 15), 120 + 18 * abs(f - 25), 18, 14, -1571, f >= 15 && f <= 35 ? 1000 : 0};
        memcpy(e + 48, tongue, sizeof tongue);
        /* Clear of the arch and of the other drips. She shifts her nose after the landing. */
        const int16_t nose[] = {f < 37 ? 200 : f < 45 ? 406 : 446, 383};
        memcpy(e + 48 + 18 * 2, nose, sizeof nose);
        e[108] = 0; e[109] = 1; e[110] = 20;
        f++;
    }
    CHECK(f == 60);
    qsort(big + 32, count, 112, by_name);
    start_modified_pack(512 << 10);
    visit();
    until_clip(1, NEAR_LICK, still, 100);
    CHECK(pet->visit.frames[NEAR_LICK] == 60);
}

static void fetch_across_the_lick(void)
{
    long_lick();
    visit_t *v = &pet->visit;
    const struct { near_clip_t clip; int at, left, next, direction; } cases[] = {
        {NEAR_LICK, 36, 1, 37, 1},
        {NEAR_LOOK, v->frames[NEAR_LOOK] - 1, 1, 12, 1},
        {NEAR_LICK, 9, 1, 8, -1},
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
        v->clip = cases[i].clip;
        v->t = cases[i].at / v->fps;
        v->licks = cases[i].left;
        if (cases[i].direction < 0) visit_leave(v);
        CHECK(sprites_set_pack(pet->sprites, pet->cache_bytes, &pet->pak));
        CHECK(scene_prefetch(pet));
        while (sprites_work(pet->sprites)) { }
        for (int k = 0; k < 5; k++) {
            char name[24];
            snprintf(name, sizeof name, "near/lick/%d", cases[i].next + k * cases[i].direction);
            CHECK(sprites_get(pet->sprites, name));
        }
    }
}

static void one_continuous_stroke(void)
{
    long_lick();
    int strokes = 0;
    float last_x = 0;
    for (int i = 0; i < 300 && info.clip == NEAR_LICK; i++) {
        ticks(1, still);
        if (pet->near_.tongue.press > 0) {
            const float x = pet->near_.tongue.at.x;
            CHECK(x >= last_x);
            if (!last_x) strokes++;
            last_x = x;
        } else last_x = 0;
        for (int y = 180; y < 330; y += 3) CHECK(wet_at(pet->wet, (vec2){240, y}) == 0);
    }
    CHECK(info.clip == NEAR_LOOK && strokes == 1);
    CHECK(wet_at(pet->wet, (vec2){240, 120}) > .1f);
    CHECK(pet->tongue_in == pet->tongue_out && !pet->laid.press);
}

static int wet_pixels(int x, int y, int r)
{
    int n = 0;
    for (int j = y - r; j <= y + r; j++) for (int i = x - r; i <= x + r; i++)
        n += black[j * 480 + i] != dry[j * 480 + i];
    return n;
}

static void one_lick_flings_once(void)
{
    long_lick();
    int throws = 0;
    for (int i = 0; i < 300 && info.clip == NEAR_LICK; i++) {
        const float was = visit_frame(&pet->visit);
        ticks(1, still);
        if (was >= 36 || visit_frame(&pet->visit) < 36) continue;
        look();
        CHECK(wet_pixels(131, 88, 10) > 150);
        CHECK(wet_pixels(223, 56, 10) > 150);
        CHECK(wet_pixels(159, 56, 10) > 150);
        CHECK(wet_pixels(247, 78, 10) > 150);
        throws++;
    }
    CHECK(throws == 1);
}

static void the_nose_gob_lands_on_picture_42_at_any_frame_rate(void)
{
    const int rates[] = {20, 30, 60};
    for (int k = 0; k < 3; k++) {
        long_lick();
        visit_t *v = &pet->visit;
        v->licks = 1;
        /* Start .3 s before 42 so even 20 Hz samples that exact picture of a 30 fps clip. */
        v->t = 33.f / v->fps;
        const float dt = 1.f / rates[k];
        int landed = -1, last = -1;
        for (int i = 0; i < 200 && v->clip == NEAR_LICK; i++) {
            step(still, dt);
            const int f = (int)visit_frame(v);
            if (f < 39 || f > 51) continue;
            look();
            if (wet_pixels(406, 375, 4) > 60 && landed < 0) landed = f;
            if (wet_pixels(446, 375, 4) > 0) last = f;
            if (f == 42) {
                CHECK(!strcmp(pet->body.now, "near/lick/42"));
                CHECK(wet_pixels(406, 375, 4) > 60);
                CHECK(wet_at(pet->wet, (vec2){406, 375}) == 0);
            }
            if (f == 46) CHECK(wet_pixels(446, 375, 4) > 60 && !wet_pixels(406, 375, 4));
        }
        CHECK(landed == 42 && last >= 48 && last < 51);
    }
}

static void it_falls_off_when_she_leaves(void)
{
    for (int tip = 0; tip < 2; tip++) {
        long_lick();
        visit_t *v = &pet->visit;
        v->licks = 1;
        for (int i = 0; i < 150 && visit_frame(v) < 43; i++) ticks(1, still);
        look();
        CHECK(wet_pixels(406, 375, 5) > 80 && wet_at(pet->wet, (vec2){406, 375}) == 0);
        if (!tip) { v->clip = NEAR_BACK; v->t = 0; }
        ticks(1, tip ? rolled(70) : still);
        CHECK(v->leave || v->clip == NEAR_BACK);
        CHECK(wet_at(pet->wet, (vec2){406, 375}) > .9f);
        ticks(60, still);
        CHECK(wet_at(pet->wet, (vec2){406, 375}) == 0);
    }
}

/* full.pak with her whole pictures at full size: 320x400 from (80, 48). */
static void grow_pack(void)
{
    memcpy(big, full, full_n);
    uint32_t count;
    memcpy(&count, big + 8, 4);
    for (uint32_t i = 0; i < count; i++) {
        uint8_t *e = big + 32 + i * 112;
        const char *n = (const char *)e;
        if (!strncmp(n, "near/", 5) || !strncmp(n, "hang/", 5) || !strncmp(n, "body/", 5) || !strncmp(n, "clip/shake", 10)) memcpy(e + 24, (int16_t[]){80, 48, 320, 400}, 8);
    }
    start_modified_pack(10 << 20);
}
static void solid_close_up_hides_the_lcd_and_its_shadow(void)
{
    grow_pack();
    visit();
    until_clip(1, NEAR_LOOK, still, 300);
    memset(pet->shade->a, 123, sizeof pet->shade->a);
    lebu_draw(pet, fb[0]);
    CHECK(pet->view.shadow == 0 && pet->shade->a[0] == 123);
    CHECK(!strncmp(seen(fb[0], 110, 120), "near/", 5));

    /* Uncover the upper edge. The shadow still visible must match a full redraw. */
    pet->pic_body.it.y = 112;
    pet->pic_body.it.h = 320;
    lebu_draw(pet, fb[1]);
    CHECK(pet->view.shadow > 0 && pet->shade->y1 < SHADE_HALF / 2);
    pet->pic_body.solid = NULL;
    lebu_draw(pet, fb[2]);
    CHECK(!memcmp(fb[1], fb[2], sizeof fb[1]));
}

static void hanging_hides_only_what_the_picture_covers(void)
{
    grow_pack();
    ticks(180, rolled(180));
    CHECK(info.clip == HANG_CLIP_DANGLE && !pet->has_old);
    const int16_t (*solid)[2] = pet->pic_body.solid;
    for (int deg = 105; deg <= 255; deg += 5) {
        pet->dangle.angle = deg * RAD;
        pet->dangle.shear = deg == 180 ? 0 : deg < 180 ? -.176327f : .176327f;
        pet->pic_body.solid = solid;
        lebu_draw(pet, fb[0]);
        CHECK(pet->hiding);
        if (deg == 180) CHECK(pet->hide[240][0] < 120 && pet->hide[240][1] > 360);
        pet->pic_body.solid = NULL;
        lebu_draw(pet, fb[1]);
        CHECK(!memcmp(fb[0], fb[1], sizeof fb[0]));
    }
}

static void fast_allocations_fit_the_device(void)
{
    furry();
    bool ring = false;
    for (int i = 0; i < fast_count; i++) {
        printf("fast allocation %d: %zu bytes\n", i, fast_bytes[i]);
        CHECK(fast_bytes[i] <= 70 * 1024);
        ring |= fast_bytes[i] == WET_RING_BYTES;
    }
    CHECK(fast_bytes[0] == sizeof *pet && ring);
}
static uint32_t elapsed_us;
static uint32_t now_us(void) { return elapsed_us += 100; }
static void both_ticks_of_a_slow_frame_are_timed(void)
{
    furry();
    pet->cfg.now_us = now_us;
    ticks(2, still);
    lebu_draw(pet, fb[0]);
    CHECK(lebu_info(pet).us[0] == 200);
    ticks(1, still);
    lebu_draw(pet, fb[1]);
    CHECK(lebu_info(pet).us[0] == 100);
}
static lebu_input_t acted(int f)
{
    if (f == 5) lebu_visit(pet);
    if (f > 160 && f < 260) return finger(240 + 90 * sinf(f * .2f), 230);
    if (f > 420) return rolled(outing((f - 420) * DT));
    return still;
}
static void drawn(bool leftovers)
{
    grow_pack();
    memset(fb, 0, sizeof fb); memset(panel, 0, sizeof panel);
    unsigned scenes = 0;
    int bad = 0;
    for (int f = 0; f < 420 + 11 * 60; f++) {
        const lebu_input_t in = acted(f);
        ticks(1, in);
        scenes |= 1u << (info.scene * 8 + (info.scene ? info.clip : 0));
        uint16_t *px = fb[f % 3];
        const box_t b = lebu_draw(pet, px);
        CHECK(b.x0 >= 0 && b.y0 >= 0 && b.x1 <= 480 && b.y1 <= 480);
        for (int y = b.y0; y < b.y1; y++) memcpy(panel + y * 480 + b.x0, px + y * 480 + b.x0, (size_t)(b.x1 - b.x0) * 2);
        const uint16_t *want = px;
        if (leftovers) {        /* the same moment on a black screen; it knows nothing of what was there */
            static uint8_t keep[sizeof pet->drawn + sizeof pet->last];
            memcpy(keep, pet->drawn, sizeof pet->drawn); memcpy(keep + sizeof pet->drawn, &pet->last, sizeof pet->last);
            memset(black, 0, sizeof black);
            pet->drawn[f % 3].px = black;
            lebu_draw(pet, black);
            memcpy(pet->drawn, keep, sizeof pet->drawn); memcpy(&pet->last, keep + sizeof pet->drawn, sizeof pet->last);
            want = black;
        }
        if (memcmp(leftovers ? px : panel, want, sizeof panel) && bad++ == 0) {
            const uint16_t *a = leftovers ? px : panel;
            int p = 0;
            while (a[p] == want[p]) p++;
            printf("frame %d scene %d clip %d wet %d: (%d,%d) %04x, wanted %04x; box %d,%d,%d,%d\n", f, info.scene, info.clip, info.wet, p % 480, p / 480, a[p], want[p], b.x0, b.y0, b.x1, b.y1);
        }
    }
    CHECK(bad == 0);
    CHECK((scenes >> 8 & 31) == 31 && (scenes >> 16 & 15) == 15);
}
static void changed_area_covers_every_changed_pixel_at_the_glass_and_hanging(void) { drawn(false); }
static void three_buffers_show_no_leftovers(void) { drawn(true); }

/* ---- the rest ---- */
static void settings_change_while_running(void)
{
    furry();
    /* A smaller cache, and back: she is there again at once, and it still all works. */
    CHECK(!lebu_cache(pet, 3 << 20) && !lebu_cache(pet, 64 << 10));
    CHECK(lebu_cache(pet, 1 << 20));
    ticks(2, still);
    CHECK(!strncmp(head(), "body/", 5));
    visit();
    CHECK(lebu_cache(pet, 2 << 20));
    for (int f = 0; f < 600 && info.scene; f++) ticks(1, still);
    CHECK(resting());
}

static void demo_shows_everything(void)
{
    start(full, full_n, 2 << 20);
    lebu_input_t in = still;
    in.ai_long = true;
    ticks(1, in);
    unsigned states = 0, moves = 0, moods = 0, parts = 0, hangs = 0;
    int shake = -1, spin = -1, big_move = -1, offer = -1;
    int f = 0;
    bool out = false;
    float wiped = 1;
    char was[80] = "";
    for (; f < 130 * 60; f++) {
        ticks(1, still);
        states |= 1u << info.state; moves |= 1u << info.move; moods |= 1u << info.mood;
        if (info.move == M_SHAKE) shake = pet->demo.step;
        if (info.move == M_SPIN && spin < 0) spin = pet->demo.step;
        if (offer < 0 && info.scene == 1) offer = pet->demo.step;
        if (offer < 0 && (info.move == M_SPIN || info.move == M_CURL || info.move == M_FLOP ||
                          info.move == M_RUB || info.move == M_LIE)) big_move = pet->demo.step;
        if (info.scene == 1) parts |= 1u << info.clip;
        hangs |= 1u << pet->hang.state;
        if (info.scene == 1 && info.clip == NEAR_LOOK) wiped = fminf(wiped, wet_left(pet->wet));
        char now[80];
        snprintf(now, sizeof now, "state %d scene %d clip %d move %d mood %d", info.state, info.scene, info.scene ? info.clip : 0, info.move, info.mood);
        if (getenv("DEMO_LOG") && strcmp(now, was)) printf("%6.2f step %d %s\n", f * DT, pet->demo.step, now);
        memcpy(was, now, sizeof was);
        out |= info.state == LEBU_FREE;
        if (out && info.state == LEBU_PIXEL) break;
    }
    printf("one loop took %.1f s; glass wiped down to %.2f\n", f * DT, wiped);
    CHECK(info.demo && f < 110 * 60 && f > 70 * 60);
    CHECK(states == 15);
    CHECK(offer >= 4 && big_move < offer - 4);
    CHECK(shake > offer && spin == shake + 1);
    CHECK((moves | 1u << M_GLANCE | 1u << M_LIE) == (1u << M_COUNT) - 1);     /* a glance is hers alone; nothing asks her to lie down any more */
    CHECK(moods == (1u << MOOD_COUNT) - 1);
    CHECK(parts == (1u << NEAR_CLIPS) - 1);
    CHECK(hangs == (1u << (HANG_CLIMB + 1)) - 1);
    CHECK(wiped < .5f);
}

static void a_full_demo_loop_fits_the_film(void)
{
    start(full, full_n, 2 << 20);
    lebu_input_t in = still;
    in.ai_long = true;
    step(in, DT);
    int begin = -1;
    for (int f = 0; f < 110 * 60; f++) {
        const lebu_state_t was = info.state;
        step(still, DT);
        if (was != LEBU_PIXEL || info.state != LEBU_SPILL) continue;
        if (begin >= 0) {
            printf("shake to shake %.2f s\n", (f - begin) * DT);
            CHECK(f - begin >= 80 * 60 && f - begin <= 100 * 60);
            return;
        }
        begin = f;
    }
    CHECK(0);
}

static uint32_t dice = 99;
static float rnd(void) { dice ^= dice << 13; dice ^= dice >> 17; dice ^= dice << 5; return (dice >> 8) / 16777216.f; }
static void never_nan(void)
{
    furry();
    float deg = 0, to = 0, x = 240, y = 240;
    bool down = false;
    for (int f = 0; f < 60 * 240; f++) {
        if (rnd() < .012f) to = rnd() < .5f ? 0 : rnd() * 400 - 200;
        deg += clampf(to - deg, -6, 6);
        lebu_input_t in = rolled(deg);
        if (rnd() < .002f) in.motion.gravity = v3(0, 0, -1);
        if (rnd() < .02f) in.motion.jolt = v3(rnd() * 4 - 2, rnd() * 4 - 2, rnd() * 4 - 2);
        if (rnd() < .0008f) in.motion.shake = rnd();
        if (rnd() < .002f) in.voice = true;
        if (rnd() < .0003f) in.ai_short = true;
        if (rnd() < .001f) in.presence = true;
        if (rnd() < .002f) lebu_visit(pet);
        if (rnd() < .02f) { down = !down; x = rnd() * 479; y = rnd() * 479; }
        x = clampf(x + rnd() * 20 - 10, 0, 479); y = clampf(y + rnd() * 20 - 10, 0, 479);
        in.touch = (touch_t){down, x, y};
        if (info.state == LEBU_PIXEL && rnd() < .02f) in.motion.shake = 1;
        step(in, rnd() < .3f ? .05f : DT);
        CHECK(isfinite(info.hang_x) && isfinite(info.hang_angle) && isfinite(info.push) && isfinite(info.t) && isfinite(pet->look.x) && isfinite(pet->near_.tongue.at.x));
        CHECK(fabsf(info.hang_x) <= 131 && fabsf(pet->look.x) < 5);
        CHECK(info.state != LEBU_FREE || pet->has_body || f < 2);
        if (f % 9 == 0) lebu_draw(pet, fb[f % 3]);
    }
    for (int f = 0; f < 20 * 60 && !resting() && info.state != LEBU_PIXEL; f++) ticks(1, still);
    CHECK(resting() || info.state == LEBU_PIXEL);
}

int main(int argc, char **argv)
{
    full = slurp(TEST_DATA "/full.pak", &full_n);
    core = slurp(TEST_DATA "/states.pak", &core_n);
    if (full_n > sizeof big) abort();
#define TRY(f) do { if (argc < 2 || strstr(#f, argv[1])) RUN(f); } while (0)
    TRY(visit_plays_through_and_she_sits_again);
    TRY(a_short_run_up_works);
    TRY(she_never_stands_still_when_decoding_is_slow);
    TRY(a_late_picture_never_goes_back);
    TRY(a_late_head_move_catches_up_too);
    TRY(nothing_is_decoded_twice_in_a_look);
    TRY(back_starts_on_time);
    TRY(spit_lands_where_the_numbers_say);
    TRY(no_spit_over_the_pressed_tongue);
    TRY(fetch_across_the_lick);
    TRY(one_continuous_stroke);
    TRY(one_lick_flings_once);
    TRY(the_nose_gob_lands_on_picture_42_at_any_frame_rate);
    TRY(it_falls_off_when_she_leaves);
    TRY(finger_wipes_and_does_not_stroke);
    TRY(rubbing_follows_the_finger);
    TRY(wiping_at_the_glass_makes_her_lick_again);
    TRY(late_pictures_hold_what_touches_the_glass);
    TRY(finger_beside_her_is_watched);
    TRY(a_trembling_finger_never_flickers);
    TRY(swipes_and_taps_beside_her_still_work);
    TRY(hold_near_the_top_calls_her);
    TRY(content_she_comes_by_herself);
    TRY(she_waits_for_her_pictures);
    TRY(a_second_request_does_not_restart_the_trip);
    TRY(a_hand_on_the_glass_stays_there_until_lifted);
    TRY(a_glancing_touch_is_watched_but_never_a_swipe);
    TRY(a_stroke_can_start_above_her_head);
    TRY(a_hand_stops_a_skid_but_not_a_blink);
    TRY(gestures_and_breath_survive_clock_wrap);
    TRY(tongue_delay_survives_clock_wrap);
    TRY(tip_peek_dangle_climb_shake);
    TRY(never_two_of_her_at_the_glass_or_hanging);
    TRY(the_tail_does_not_double);
    TRY(a_paw_is_always_on_the_frame);
    TRY(the_free_paw_is_on_the_green_side);
    TRY(holding_paws_do_not_slide);
    TRY(the_skid_is_ready_before_she_slides);
    TRY(she_slides_only_when_her_pictures_are_ready);
    TRY(edge_prefetch_follows_the_slope_and_yields_the_cache);
    TRY(the_dangle_holds_the_frame);
    TRY(the_grip_travels_smoothly);
    TRY(gravity_decides_where_her_body_hangs);
    TRY(lying_down_she_sits_up_first);
    TRY(tipping_in_the_dark_keeps_her_awake);
    TRY(tipping_her_ends_a_visit_first);
    TRY(moods_follow_what_happens);
    TRY(voice_raises_her_ears_within_a_fifth_of_a_second);
    TRY(droop_then_sleep);
    TRY(turned_away_she_faces_you_to_droop);
    TRY(sneeze_mists_and_finger_draws);
    TRY(only_thick_sneeze_mist_takes_the_touch);
    TRY(asleep_her_breath_comes_and_goes);
    TRY(sleeping_breath_comes_and_goes);
    TRY(breath_before_the_lick);
    TRY(glass_stays_wet_when_she_goes_home);
    TRY(shake_at_any_moment_of_a_visit_or_hang_recovers);
    TRY(button_at_any_moment_goes_home);
    TRY(demo_starts_cleanly_in_every_scene);
    TRY(pressing_her_at_any_moment_never_pushes);
    TRY(a_new_pack_or_a_jump_ends_it_cleanly);
    TRY(core_pack_lives_without_the_new_pictures);
    TRY(solid_close_up_hides_the_lcd_and_its_shadow);
    TRY(hanging_hides_only_what_the_picture_covers);
    TRY(fast_allocations_fit_the_device);
    TRY(both_ticks_of_a_slow_frame_are_timed);
    TRY(changed_area_covers_every_changed_pixel_at_the_glass_and_hanging);
    TRY(three_buffers_show_no_leftovers);
    TRY(settings_change_while_running);
    TRY(demo_shows_everything);
    TRY(a_full_demo_loop_fits_the_film);
    TRY(never_nan);
    free(full); free(core);
    DONE();
}
