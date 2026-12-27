#include "../components/lebu_core/src/lebu_private.h"
#include "host_jpeg.h"
#include "test.h"

/* Whoever films the demo holds the device and talks: tilting, voices and people nearby must not end it. */
enum { STOPS, GOES_ON };
static const struct { const char *name; int expected; lebu_input_t in; } stops[] = {
    {"touch", STOPS, {.touch = {true, 40, 200}}},
    {"voice", GOES_ON, {.voice = true}},
    {"short AI", STOPS, {.ai_short = true}},
    {"long AI", STOPS, {.ai_long = true}},
    {"hard shake", STOPS, {.motion.shake = 1}},
    {"gentle shake", STOPS, {.motion.shake = .4f}},
    {"tilt", GOES_ON, {.motion.tilt.x = 1}},
    {"left pad", STOPS, {.pad_left = true}},
    {"right pad", STOPS, {.pad_right = true}},
    {"presence", GOES_ON, {.presence = true}},
};

static lebu_t *pet;
static const lebu_input_t still = {.motion.gravity.y = -1};
static uint16_t screen[480 * 480];
static int loops, duration[2], impacts[2], chips[2];
static unsigned states[2], moves[2], wags[2];
static bool slept[2], on_back[2];

/* Tail tiles in states.pak have a different x for each wag angle. */
static bool tag_tail(void *ctx, const pak_item_t *it, uint16_t *rgb, uint8_t *a)
{
    fake_jpeg(ctx, it, rgb, a);
    if (it->x >= 336)
        for (int i = 0; i < it->w*it->h; i++) rgb[i] = 0xf81f - (it->x-336)/16;
    return true;
}

static lebu_info_t tick(lebu_input_t in)
{
    lebu_tick(pet, &in, 1.f/60);
    return lebu_info(pet);
}

static void the_demo_still_bounces_her(void)
{
    for (int j = 0; j < 2; j++) {
        CHECK(impacts[j] >= 3 && chips[j] > 0);
        /* Original states.pak loop times, seed 17. */
        NEAR(duration[j]/60.f, j ? 78.28f : 79.08f, 4.f);
    }
}

static void demo_visits_every_state_and_move(void)
{
    lebu_input_t start = still;
    start.ai_long = true;
    lebu_info_t i = tick(start);
    CHECK(i.demo);
    int begin = -1;
    for (int f = 0; f < 240*60 && i.demo && loops < 2; f++) {
        lebu_state_t prev = i.state;
        i = tick(still);
        if (prev == LEBU_PIXEL && i.state == LEBU_SPILL) {
            if (begin >= 0) duration[loops++] = f - begin;
            begin = f;
            if (loops == 2) break;
        }
        if (begin < 0) continue;
        states[loops] |= 1u << i.state;
        bool opening = i.state == LEBU_BLOCKS && !(states[loops] & (1u << LEBU_FREE));
        lebu_event_t e;
        while (lebu_event(pet, &e)) if (opening && e.id == EV_KNOCK) impacts[loops]++;
        if (opening) chips[loops] += ragdoll_hits(pet->rag)->chips;
        if (i.state != LEBU_FREE) continue;
        moves[loops] |= 1u << i.move;
        slept[loops] |= i.place == GP_CURL;
        on_back[loops] |= i.place == GP_BACK;
        if (i.reveal == 1 && !(f%4) && (wags[loops] & (wags[loops]-1)) == 0) {
            lebu_draw(pet, screen);
            for (int p = 0; p < 480*480; p++) {
                int w = 0xf81f - screen[p];
                if (w >= 0 && w < 7) wags[loops] |= 1u << w;
            }
        }
    }
    const unsigned required = (1u<<M_TILT) | (1u<<M_PAW) | (1u<<M_SPIN) |
                              (1u<<M_FLOP) | (1u<<M_CURL);
    for (int j = 0; j < 2; j++) {
        CHECK(states[j] == 15);
        CHECK((moves[j] & required) == required);
        CHECK(slept[j] && on_back[j]);
        CHECK(wags[j] & (wags[j]-1));
    }
}

static void demo_loops(void)
{
    CHECK(loops == 2 && lebu_info(pet).demo);
}

static void demo_never_waits_out_its_timeout(void)
{
    for (int j = 0; j < 2; j++) {
        printf("loop %d took %.2f s\n", j+1, duration[j]/60.);
        CHECK(duration[j] > 0 && duration[j] < 95*60);
    }
}

static void one_shake_even_when_the_next_frame_is_slower(void)
{
    demo_t d;
    demo_start(&d);
    lebu_input_t in;
    lebu_info_t info = {.state = LEBU_PIXEL};
    for (int f = 0; f < 180; f++) {
        demo_step(&d, &in, &info, 1.f / 60);
        if (in.motion.shake > 0) {
            info.state = LEBU_SPILL;
            demo_step(&d, &in, &info, 1.f / 30);
            CHECK(in.motion.shake == 0);
            return;
        }
    }
    CHECK(0);
}

static void the_demo_plays_both_shakes(void)
{
    const int rates[] = {20,30,60};
    for (int j = 0; j < 3; j++) {
        lebu_jump(pet,LEBU_PIXEL);
        demo_start(&pet->demo);
        int hz = rates[j], limp[2] = {0}, heap = 0, last = 0;
        bool left = false, right = false;
        for (int f = 0; f < 100*hz && heap < 2; f++) {
            demo_t script = pet->demo;
            lebu_input_t hand;
            lebu_info_t info = lebu_info(pet);
            demo_step(&script,&hand,&info,1.f/hz);
            lebu_tick(pet,&still,1.f/hz);
            if (pet->state == LEBU_SPILL && pet->pour > 0) {
                left |= pet->gravity.x < -.6f;
                right |= pet->gravity.x > .6f;
            }
            if (hand.motion.shaking && pet->state == LEBU_BLOCKS && ragdoll_info(pet->rag).fly > 0) limp[heap]++;
            lebu_event_t e;
            while (lebu_event(pet,&e)) {
                if (e.id == EV_HEAP) heap++;
                if (e.id == EV_LAST) last++;
            }
        }
        CHECK(left && right && last == 1 && heap == 2);
        NEAR(limp[0]/(float)hz,1.6f,.15f);
        NEAR(limp[1]/(float)hz,1.2f,.15f);
    }
}

static void any_input_stops_it(void)
{
    for (size_t j = 0; j < sizeof stops / sizeof *stops; j++) {
        if (!lebu_info(pet).demo) {
            lebu_input_t start = still;
            start.ai_long = true;
            tick(start);
        }
        for (int k = 0; k < 15; k++) tick(still);
        CHECK(lebu_info(pet).demo);
        lebu_input_t in = stops[j].in;
        in.motion.gravity.y = -1;
        bool stopped = !tick(in).demo;
        CHECK(stopped == (stops[j].expected == STOPS));
    }
}

int main(void)
{
    size_t n;
    uint8_t *pack = slurp(TEST_DATA "/states.pak", &n);
    lebu_cfg_t cfg = {.cache_bytes = 512 * 1024, .seed = 17, .jpeg = tag_tail};
    pet = lebu_create(&cfg, pack, n);
    if (!pet) return 1;
    RUN(demo_visits_every_state_and_move);
    RUN(the_demo_still_bounces_her);
    RUN(demo_loops);
    RUN(demo_never_waits_out_its_timeout);
    RUN(one_shake_even_when_the_next_frame_is_slower);
    RUN(the_demo_plays_both_shakes);
    RUN(any_input_stops_it);
    DONE();
}
