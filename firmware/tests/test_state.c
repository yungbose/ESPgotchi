#include "../components/lebu_core/src/lebu_private.h"
#include "lcd.h"
#include "host_jpeg.h"
#include "test.h"

#define TESTS \
    RUN(shake_starts_spill); \
    RUN(first_shake_rattles_pours_then_forms); \
    RUN(shaking_keeps_them_loose); \
    RUN(she_stands_when_the_hand_rests); \
    RUN(a_shake_while_she_comes_together_throws_her); \
    RUN(a_jerk_does_not_throw_her); \
    RUN(fur_after_rattle_pour_gather_and_last_block); \
    RUN(nothing_is_saved_up); \
    RUN(tilting_never_forms_her); \
    RUN(the_last_block_comes_home_once_a_burst); \
    RUN(a_heap_is_silent); \
    RUN(one_swipe_down_beside_her_and_she_sleeps); \
    RUN(a_fidgeting_hand_does_not_wake_her); \
    RUN(a_real_tip_a_jolt_or_a_touch_wakes_her); \
    RUN(only_her_head_turns_to_you); \
    RUN(the_four_hardest_hits); \
    RUN(a_tremor_drains_the_wait); \
    RUN(the_push_back_sounds_as_before); \
    RUN(a_claw_is_not_a_block); \
    RUN(the_crunch_is_at_the_first_bite); \
    RUN(stroking_is_quiet); \
    RUN(ai_short_returns_to_pixels_from_every_state); \
    RUN(changed_area_covers_every_changed_pixel); \
    RUN(three_buffers_show_no_leftovers); \
    RUN(cancelled_assembly_drops_queued_shake); \
    RUN(push_leaves_nothing_behind); \
    RUN(hearts_and_feeding); \
    RUN(moon_toggles_sleep);

enum { N = 480 * 480 };
static uint16_t buffers[3][N], black[N];
static uint8_t *pack;
static size_t bytes, used;
static _Alignas(64) uint8_t arena[8 << 20];
static lebu_t *pet;
static const lebu_input_t idle = {.motion.gravity.y = -1, .motion.still = true};
static const lebu_input_t shake = {.motion = {.gravity.y = -1, .shake = 1, .shaking = true, .swing = {2,1,0}}};

static void *alloc_test(size_t n, bool fast)
{
    (void)fast;
    size_t at = used;
    used += (n + 63) & ~(size_t)63;
    if (used > sizeof arena) abort();
    return arena + at;
}

static lebu_t *start(void)
{
    lebu_cfg_t cfg = {.cache_bytes = 512 * 1024, .seed = 123, .jpeg = fake_jpeg, .alloc = alloc_test};
    pet = lebu_create(&cfg, pack, bytes);
    if (!pet) abort();
    return pet;
}

static void ticks(int count, lebu_input_t in)
{
    while (count--) lebu_tick(pet, &in, 1.f/60);
}

static void shake_starts_spill(void)
{
    used = 0;
    start();
    ticks(5, idle);
    CHECK(lebu_state(pet) == LEBU_PIXEL);
    ticks(1, shake);
    CHECK(lebu_state(pet) == LEBU_SPILL);
}

/* Flat inside the LCD first, then loose cubes beyond its edges. */
static void first_shake_rattles_pours_then_forms(void)
{
    used = 0;
    start();
    ticks(1, shake);
    box_t b = {0, 0, 0, 0};
    for (int i = 0; i < 95; i++) { ticks(1, idle); b = lebu_draw(pet, buffers[0]); }
    CHECK(lebu_state(pet) == LEBU_SPILL && b.x0 >= LCD_ORIGIN - 8 && b.x1 <= LCD_ORIGIN + LCD_SIZE + 8);
    ticks(30, idle);
    b = lebu_draw(pet, buffers[0]);
    CHECK(b.x0 < 40 || b.x1 > 440 || b.y1 > 440);
    ticks(45, idle);
    CHECK(lebu_state(pet) == LEBU_SPILL);       /* time to fall and pile up */
    ticks(120, idle);
    CHECK(lebu_state(pet) == LEBU_BLOCKS);
}

/* Someone who keeps shaking keeps them loose, but not for ever. A real hand, through the real detector: it reports
 * a shake only every .5 to .85 s. */
static void shaking_keeps_them_loose(void)
{
    for (int hz = 3; hz <= 6; hz++) {
        used = 0;
        start();
        motion_t m;
        motion_init(&m);
        int out = 0, formed = 0;
        for (int f = 0; f < 600 && !formed; f++) {
            const float a = 3 * sinf(6.2831853f * hz * f / 60);
            motion_feed(&m, v3(a, 1, 0), v3(0, 0, 0), 1.f/60);
            ticks(1, (lebu_input_t){.motion = motion_read(&m)});
            if (!out && lebu_state(pet) == LEBU_SPILL) out = f;
            if (out && lebu_state(pet) == LEBU_BLOCKS) formed = f - out;
        }
        CHECK(formed > 5.8f * 60 && formed < 7 * 60);
    }
}

static bool until(lebu_state_t state, float reveal, int most)
{
    while (most-- && (lebu_state(pet) != state || lebu_info(pet).reveal < reveal)) ticks(1, idle);
    return lebu_state(pet) == state;
}

static void she_stands_when_the_hand_rests(void)
{
    used = 0;
    start();
    ticks(1, shake);
    CHECK(until(LEBU_BLOCKS, 0, 300));
    lebu_event_t e;
    while (lebu_event(pet, &e)) { }
    int standing = 0;
    for (int f = 0; f < 180 && lebu_state(pet) == LEBU_BLOCKS; f++) {
        ticks(1, idle);
        ragdoll_info_t r = ragdoll_info(pet->rag);
        CHECK(!r.fly && !r.at.x && !ragdoll_hits(pet->rag)->chips);
        while (lebu_event(pet, &e)) CHECK(e.id != EV_THUMP && e.id != EV_CLICK && e.id != EV_POP);
        if (ragdoll_settled(pet->rag) > 0) {
            CHECK(!r.at.y);
            standing++;
        }
    }
    NEAR(standing / 60.f, 1.1f, .034f);
    CHECK(lebu_state(pet) == LEBU_FREE && lebu_info(pet).reveal < .05f);
    ticks(90, idle);
    CHECK(lebu_info(pet).reveal == 1);
}

static void a_shake_while_she_comes_together_throws_her(void)
{
    used = 0;
    start();
    lebu_jump(pet, LEBU_BLOCKS);
    ticks(10, idle);
    bool flew = false, chips = false;
    for (int f = 0; f < 120; f++) {
        ticks(1, f < 42 ? shake : idle);
        flew |= ragdoll_info(pet->rag).fly > 0;
        chips |= ragdoll_hits(pet->rag)->chips > 0;
    }
    CHECK(flew && chips);
}

static void a_jerk_does_not_throw_her(void)
{
    used = 0;
    start();
    lebu_jump(pet, LEBU_BLOCKS);
    lebu_input_t jerk = idle;
    jerk.motion.jolt = v3(2, 2, 0);
    for (int f = 0; f < 156 && lebu_state(pet) == LEBU_BLOCKS; f++) {
        ticks(1, f % 10 ? idle : jerk);
        CHECK(!ragdoll_info(pet->rag).fly && !ragdoll_hits(pet->rag)->chips);
    }
    CHECK(lebu_state(pet) == LEBU_FREE);
}

static void fur_after_rattle_pour_gather_and_last_block(void)
{
    for (int hz = 20; hz <= 60; hz += 10) for (int repeats = 0; repeats <= 6; repeats += 6) {
        used = 0;
        start();
        lebu_tick(pet, &shake, 1.f/hz);
        for (int i = 0; i < repeats; i++) {
            for (int f = 1; f < hz/3; f++) lebu_tick(pet, &idle, 1.f/hz);
            lebu_tick(pet, &shake, 1.f/hz);
        }
        for (int f = 0; f < 73*hz/10 && !lebu_info(pet).reveal; f++) lebu_tick(pet, &idle, 1.f/hz);
        CHECK(lebu_info(pet).reveal > 0 && pet->has_body);
    }
}

static void nothing_is_saved_up(void)
{
    const int rates[] = {20,30,60};
    for (int j = 0; j < 3; j++) for (int fur = 0; fur <= 1; fur++) {
        used = 0;
        start();
        lebu_jump(pet, fur ? LEBU_FREE : LEBU_BLOCKS);
        int hz = rates[j];
        for (int f = 0; f < 4*hz; f++) {
            lebu_tick(pet, f ? &idle : &shake, 1.f/hz);
            CHECK(!ragdoll_info(pet->rag).fly);
            lebu_event_t e;
            while (lebu_event(pet,&e)) CHECK(e.id != EV_KNOCK && e.id != EV_HEAP);
        }
        CHECK(lebu_state(pet) == LEBU_FREE && lebu_info(pet).reveal == 1);
    }
}

static const int hz_list[] = {20,30,60};
static void tilting_never_forms_her(void)
{
    FILE *file = fopen(TEST_REC "/hand.csv","r");
    if (!file) exit(1);
    char line[100];
    if (!fgets(line,sizeof line,file)) exit(1);
    static motion_out_t kept[2][2700];
    motion_t m, hard;
    motion_init(&m);
    motion_init(&hard);
    for (int i = 0; i < 5600; i++) {
        vec3 a, g;
        float t;
        if (fscanf(file,"%f,%f,%f,%f,%f,%f,%f",&t,&a.x,&a.y,&a.z,&g.x,&g.y,&g.z) != 7) exit(1);
        motion_feed(&m,a,g,.01f);
        motion_feed(&hard,v3_add(m.grav,v3_scale(m.fast,1.3f)),g,.01f);     /* the same turning, pushed harder */
        motion_out_t out = motion_read(&m), harder = motion_read(&hard);
        if (i >= 2900) { kept[0][i-2900] = out; kept[1][i-2900] = harder; }
    }
    fclose(file);
    for (int j = 0; j < 6; j++) {
        const motion_out_t *tilt = kept[j / 3];
        used = 0;
        start();
        ticks(1,shake);
        ticks(108,idle);
        int hz = hz_list[j % 3];
        for (int f = 0; f < 40*hz; f++) {
            lebu_input_t in = {.motion = tilt[f*100/hz % 2700]};
            lebu_tick(pet,&in,1.f/hz);
            CHECK(pet->state == LEBU_SPILL && pet->pour > 0);
        }
        for (int f = 0; f < 4*hz && pet->state == LEBU_SPILL; f++) lebu_tick(pet,&idle,1.f/hz);
        CHECK(pet->state == LEBU_BLOCKS && spill_speed(pet->spill) < 60);
        /* Nor does tilting shake her fur off. */
        for (int f = 0; f < 10*hz && (pet->state != LEBU_FREE || pet->rv < 1); f++) lebu_tick(pet,&idle,1.f/hz);
        for (int f = 0; f < 27*hz; f++) {
            lebu_input_t in = {.motion = tilt[f*100/hz % 2700]};
            lebu_tick(pet,&in,1.f/hz);
            CHECK(pet->state == LEBU_FREE && !pet->closing);
        }
    }
}

static void the_last_block_comes_home_once_a_burst(void)
{
    for (int j = 0; j < 3; j++) for (int limp = 0; limp <= 1; limp++) {
        int hz = hz_list[j], notes[EV_COUNT] = {0}, at[EV_COUNT] = {0};
        used = 0;
        start();
        int burst = 0, first = 0, knock = -hz;
        for (int f = 0; f < 16*hz; f++) {
            lebu_input_t in = idle;
            if (!f || (limp && f == (int)(1.21f*hz)+1)) in = shake;
            if (limp && f < 5*hz) in.motion.still = false;
            if ((limp && f >= 5*hz && f < 8*hz) || (f >= 12*hz && f < 14*hz)) {
                in.motion.still = false;
                in.motion.shaking = true;
                if (!(f % (hz/2))) in.motion.shake = 1;     /* as motion.c repeats it */
                if (!(f % (hz/5))) in.motion.swing = v3(f % (hz*2/5) ? 3 : -3,1,0);
            }
            lebu_tick(pet,&in,1.f/hz);
            if (!burst && pet->pour > 0) burst = f;
            if (!first && pet->state == LEBU_BLOCKS) first = f;
            lebu_event_t e;
            while (lebu_event(pet,&e)) {
                CHECK(e.id != EV_THUMP && e.id != EV_CLICK && e.id != EV_POP);
                if (e.id == EV_HOP && notes[e.id]) NEAR((f-at[e.id])/(float)hz,.2f,1.01f/hz);
                if (e.id == EV_KNOCK) {
                    CHECK(f-knock >= .09f*hz && e.strength > 0 && e.strength <= 1);
                    knock = f;
                }
                if (e.id == EV_UP) CHECK(pet->state == LEBU_FREE && pet->rv < .1f);      /* as her fur begins to come, not before */
                notes[e.id]++;
                at[e.id] = f;
            }
            if (f == 11*hz) CHECK(pet->state == LEBU_FREE);
        }
        CHECK(notes[EV_BURST] == 1 && notes[EV_HOP] == 2 && notes[EV_LAST] == 1);
        CHECK(notes[EV_HEAP] == 1+limp && notes[EV_UP] == 2 && notes[EV_KNOCK] > 0);
        NEAR((burst-at[EV_BURST])/(float)hz, .42f, 1.01f/hz);
        NEAR((first-burst)/(float)hz,limp ? 4.5f : 3,1.1f/hz);
        NEAR((at[EV_LAST]-at[EV_HOP])/(float)hz,.2f,1.01f/hz);
        CHECK(pet->state == LEBU_FREE);
    }
}

static int side = 36;
static void swipe_down(void)
{
    lebu_input_t in = idle;
    for (int i = 0; i <= 12; i++) { in.touch = (touch_t){true, side, 200 + i * 12}; ticks(1, in); }
    ticks(10, idle);
}
static void one_swipe_down_beside_her_and_she_sleeps(void)
{
    for (int x = 36; x <= 440; x += 404) {
        used = 0;
        start();
        lebu_jump(pet, LEBU_FREE);
        ticks(120, idle);
        side = x;
        swipe_down();
        for (int i = 0; i < 180; i++) { ticks(1, idle); CHECK(!pet->move || pet->move == M_CURL); }     /* nothing in between */
        CHECK(pet->place == GP_CURL && !pet->move);
        ticks(600, idle);
        CHECK(pet->place == GP_CURL);
        lebu_input_t in = idle;
        in.voice = true;
        ticks(1, in);
        ticks(180, idle);
        CHECK(pet->place == GP_SIT);
    }
}
static void asleep(void)
{
    used = 0;
    start();
    lebu_jump(pet, LEBU_FREE);
    ticks(120, idle);
    side = 36;
    swipe_down();
    ticks(180, idle);
    CHECK(pet->place == GP_CURL && !pet->move);
}
static lebu_input_t leaning(float degrees)
{
    lebu_input_t in = idle;
    in.motion.gravity = v3(fsin(degrees * RAD), -fcos(degrees * RAD), 0);
    in.motion.tilt.x = clampf(degrees / 35, -1, 1);
    in.motion.still = false;
    return in;
}
static void a_fidgeting_hand_does_not_wake_her(void)
{
    asleep();
    for (int i = 0; i < 1200; i++) {            /* to and fro by 18 degrees at up to 70 a second, and small knocks */
        lebu_input_t in = leaning(18 * fsin(i * .065f));
        in.motion.jolt = v3(i % 50 ? 0 : .6f, 0, 0);
        ticks(1, in);
        CHECK(pet->place == GP_CURL && !pet->move);
    }
    for (int i = 0; i < 1200; i++) { ticks(1, leaning(i * .035f)); CHECK(pet->place == GP_CURL && !pet->move); }     /* slowly, a long way */
}
static void a_real_tip_a_jolt_or_a_touch_wakes_her(void)
{
    for (int how = 0; how < 3; how++) {
        asleep();
        lebu_input_t in = how ? idle : leaning(42);
        if (how == 1) in.motion.jolt = v3(0, 1.3f, 0);
        if (how == 2) in.touch = (touch_t){true, 240, 400};
        ticks(how ? 3 : 40, in);
        ticks(180, how ? idle : in);
        CHECK(pet->place == GP_SIT);
    }
    /* Long asleep, a jolt used to wake her only for her to curl straight up again. */
    asleep();
    ticks(45 * 60, idle);
    lebu_input_t in = idle;
    in.motion.jolt = v3(0, 1.5f, 0);
    ticks(3, in);
    ticks(600, idle);
    CHECK(pet->place == GP_SIT);
}
static void only_her_head_turns_to_you(void)
{
    used = 0;
    start();
    lebu_jump(pet, LEBU_FREE);
    ticks(200, idle);
    lebu_input_t in = idle;
    in.motion.tracked = true;
    const int want[] = {0, 1, 2, 3, 3};
    for (int dir = -1; dir <= 1; dir += 2) for (int i = 0; i < 5; i++) {
        in.motion.you = (vec2){dir * (float[]){4, 11, 21, 33, 70}[i], 30};      /* above her as well: she stays level */
        ticks(90, in);
        CHECK(!pet->yaw_i && !strcmp(pet->body.now, "body/0/0"));
        if (!pet->watch_x) continue;
        CHECK(pet->gazing == (want[i] > 0));
        if (want[i]) CHECK(pet->look_x == dir * want[i] && !pet->look_y && pet->watch_a >= 1);
    }
    /* A trembling hand on the border between two pictures: she keeps one. */
    int flips = 0, was = pet->look_x;
    for (int i = 0; i < 300; i++) { in.motion.you = (vec2){10.5f + .4f * fsin(i * .9f), 0}; ticks(1, in); flips += i > 60 && pet->look_x != was; was = pet->look_x; }
    CHECK(flips <= 1);
    in.motion.you = (vec2){0, 0};
    in.motion.roll = in.motion.tilt.x = .8f;                       /* a wheel: all of her turns to the low side, and there is no gazing */
    ticks(40, in);                              /* at once, before she thinks of something else to do */
    CHECK(!pet->gazing && pet->yaw_i < -15);
}

static void the_four_hardest_hits(void)
{
    used = 0;
    start();
    ticks(1,shake);
    ticks(110,idle);
    spill_t *s = pet->spill;
    spill_start(s,42);
    s->n = 7;
    const float speed[] = {650,120,480,350,820,1000,530};
    for (int i = 0; i < s->n; i++)
        s->c[i] = (cube_t){.p = {i*40-120,226,0}, .v.y = speed[i], .size = 10};
    ticks(1,(lebu_input_t){0});
    lebu_grain_t g[GRAINS];
    CHECK(lebu_grains(pet,g) == 4);
    const int hardest[] = {5,4,0,6};
    for (int i = 0; i < 4; i++) {
        int b = hardest[i];
        NEAR(g[i].across,(b*40-120)/240.f,.001f);
        NEAR(g[i].strength,fminf(1,speed[b]/900),.001f);
        CHECK(!g[i].lcd);
    }
    ticks(1,idle);
    CHECK(!lebu_grains(pet,g));
}

static void a_tremor_drains_the_wait(void)
{
    for (int j = 0; j < 3; j++) {
        used = 0;
        start();
        int hz = hz_list[j];
        lebu_input_t tilt = {.motion.gravity.y = -1};
        ticks(1,shake);
        ticks(300,tilt);
        for (int f = 0; f < hz; f++) lebu_tick(pet,&idle,1.f/hz);
        for (int f = 0; f < hz/10; f++) lebu_tick(pet,&tilt,1.f/hz);
        int f = 0;
        while (pet->state == LEBU_SPILL && f < hz*2) { lebu_tick(pet,&idle,1.f/hz); f++; }
        NEAR(f/(float)hz,.7f,1.01f/hz);
    }
}

static void a_heap_is_silent(void)
{
    for (int j = 0; j < 3; j++) {
        used = 0;
        start();
        int hz = hz_list[j], lcd = 0, loose = 0;
        for (int f = 0; f < 7*hz; f++) {
            lebu_input_t in = {.motion.gravity.y = -1};  /* keep them loose */
            lebu_tick(pet,f ? &in : &shake,1.f/hz);
            lebu_grain_t g[GRAINS];
            int n = lebu_grains(pet,g);
            CHECK(n >= 0 && n <= GRAINS);
            for (int i = 0; i < n; i++) {
                CHECK(g[i].strength > 120.f/900 && g[i].strength <= 1 && fabsf(g[i].across) <= 1);
                CHECK(!i || g[i].strength <= g[i-1].strength);
                if (g[i].lcd) lcd++; else loose++;
            }
            if (pet->pour > 4) CHECK(n == 0);
        }
        CHECK(lcd > 0 && loose > 0 && pet->state == LEBU_SPILL);
    }
}

static void the_push_back_sounds_as_before(void)
{
    for (int button = 0; button <= 1; button++) {
        used = 0;
        start();
        lebu_jump(pet,LEBU_FREE);
        int n = button;
        const event_id_t expected[] = {EV_SQUEAK,EV_CLICK,EV_POP};
        for (int f = 0; f < 150 && pet->state != LEBU_PIXEL; f++) {
            lebu_input_t in = idle;
            if (button) in.ai_short = !f;
            else in.touch = (touch_t){true,240,370};
            ticks(1,in);
            lebu_event_t e;
            while (lebu_event(pet,&e)) {
                CHECK(n < 3 && e.id == expected[n]);
                NEAR(e.strength,n ? 1 : .6f,.001f);
                n++;
            }
        }
        CHECK(n == 3 && pet->state == LEBU_PIXEL);
    }
}

static void a_claw_is_not_a_block(void)
{
    size_t n;
    uint8_t *full = slurp(TEST_DATA "/full.pak",&n);
    for (int j = 0; j < 3; j++) {
        used = 0;
        lebu_cfg_t cfg = {.cache_bytes = 2 << 20, .seed = 37, .jpeg = fake_jpeg, .alloc = alloc_test};
        pet = lebu_create(&cfg,full,n);
        lebu_jump(pet,LEBU_FREE);
        ticks(30,idle);
        lebu_input_t roll = {.motion.gravity.x = 1};
        int claw = 0, grab = 0;
        for (int f = 0; f < hz_list[j]*3; f++) {
            lebu_tick(pet,&roll,1.f/hz_list[j]);
            lebu_event_t e;
            while (lebu_event(pet,&e)) {
                CHECK(e.id != EV_CLICK && e.id != EV_THUMP);
                claw += e.id == EV_CLAW;
                grab += e.id == EV_GRAB;
            }
        }
        CHECK(claw > 0 && grab == 1);
    }
    free(full);
}

static void the_crunch_is_at_the_first_bite(void)
{
    for (int j = 0; j < 3; j++) {
        used = 0;
        start();
        int n = 0, hz = hz_list[j];
        for (int f = 0; f < 3*hz; f++) {
            lebu_input_t in = idle;
            in.touch = (touch_t){f < 2,316,104};
            lebu_tick(pet,&in,1.f/hz);
            lebu_event_t e;
            while (lebu_event(pet,&e)) {
                CHECK(e.id == EV_CRUNCH && pet->act == ACT_FEED);
                NEAR(pet->act_t,1.1f,1.01f/hz);
                n++;
            }
        }
        CHECK(n == 1);
    }
}

static void stroking_is_quiet(void)
{
    used = 0;
    start();
    lebu_jump(pet, LEBU_FREE);
    ticks(5, idle);
    lebu_event_t e;
    while (lebu_event(pet, &e)) { }
    for (int f = 0; f < 600; f++) {
        lebu_input_t in = idle;
        in.touch = (touch_t){true, 240 + 60*sinf(f*.1f), 200};
        ticks(1, in);
        while (lebu_event(pet, &e)) CHECK(e.id == EV_NONE);
    }
}

static void ai_short_returns_to_pixels_from_every_state(void)
{
    enum { PIXEL, SPILL, ASSEMBLY, REVEAL, FREE, MOVE, PUSH, SLEEP, TUMBLE };
    const lebu_state_t from[] = {LEBU_PIXEL, LEBU_SPILL, LEBU_BLOCKS, LEBU_FREE,
        LEBU_FREE, LEBU_FREE, LEBU_FREE, LEBU_FREE, LEBU_BLOCKS};
    for (int j = PIXEL; j <= TUMBLE; j++) {
        used = 0;
        start();
        if (j != PIXEL) ticks(1, shake);
        if (j == SPILL) ticks(30, idle);
        if (j == ASSEMBLY) { until(LEBU_BLOCKS, 0, 300); ticks(20, idle); }
        if (j >= REVEAL) until(LEBU_FREE, j == REVEAL ? .3f : 1, 900);
        if (j == MOVE) { lebu_play(pet, M_SPIN); ticks(30, idle); CHECK(lebu_info(pet).move == M_SPIN); }
        if (j == PUSH) {
            lebu_input_t in = idle;
            in.touch = (touch_t){true, 240, 370};
            ticks(40, in);
            CHECK(lebu_info(pet).push > 0);
        }
        if (j == SLEEP) { ticks(34*60, idle); CHECK(lebu_info(pet).place == GP_CURL); }
        if (j == TUMBLE) { ticks(30, shake); CHECK(ragdoll_info(pet->rag).fly > 0); }
        if (j == REVEAL) CHECK(lebu_info(pet).reveal > 0 && lebu_info(pet).reveal < 1);
        CHECK(lebu_state(pet) == from[j]);
        lebu_input_t button = idle;
        button.ai_short = true;
        ticks(1, button);
        ticks(89, idle);
        CHECK(lebu_state(pet) == LEBU_PIXEL && lebu_info(pet).place == GP_PIXEL);
    }
}

/* Separate renderers keep the reference draw from advancing dirty-buffer history. */
static void run_frames(bool compare_black)
{
    used = 0;
    lebu_t *rotating = start(), *fresh = compare_black ? start() : NULL;
    memset(buffers, compare_black ? 0xa5 : 0, sizeof buffers);
    unsigned seen = 0;
    int stroked = 0, shakes = 0;
    bool pushed = false;
    int missed = 0;
    for (int f = 0; f < 1800; f++) {
        lebu_input_t in = idle;
        lebu_info_t i = lebu_info(rotating);
        if (f == 6 || (i.state == LEBU_FREE && i.reveal == 1 && shakes == 1)) {
            in = shake;
            shakes++;
        } else if (i.state == LEBU_FREE && i.reveal == 1 && shakes == 2) {
            if (stroked < 60) in.touch = (touch_t){true, 235 + 65*sinf(stroked*.12f), 195};
            if (stroked >= 90) in.touch = (touch_t){true, 240, 370};
            stroked++;
        }
        if (stroked < 60) in.motion.tilt = (vec2){.9f*sinf(f*.04f), .6f*cosf(f*.05f)};
        lebu_tick(rotating, &in, 1.f/60);
        uint16_t *dst = buffers[f%3], *prev = buffers[(f+2)%3];
        box_t b = lebu_draw(rotating, dst);
        i = lebu_info(rotating);
        seen |= 1u << i.state;
        pushed |= i.push > .5f;
        if (compare_black) {
            lebu_tick(fresh, &in, 1.f/60);
            memset(black, 0, sizeof black);
            lebu_draw(fresh, black);
            if (memcmp(dst, black, sizeof black)) {
                if (missed++ == 0) {
                    int p = 0;
                    while (dst[p] == black[p]) p++;
                    printf("frame %d state %d hair %d leftover (%d,%d) %04x vs %04x\n",
                           f,i.state,i.hair_lines,p%480,p/480,dst[p],black[p]);
                }
            }
        } else {
            CHECK(b.x0 >= 0 && b.y0 >= 0 && b.x1 <= 480 && b.y1 <= 480);
            for (int p = 0; p < N; p++) if (dst[p] != prev[p]) {
                bool covered = p%480 >= b.x0 && p%480 < b.x1 && p/480 >= b.y0 && p/480 < b.y1;
                if (!covered && missed++ == 0)
                    printf("frame %d state %d hair %d (%d,%d) outside [%d,%d,%d,%d)\n",
                           f,i.state,i.hair_lines,p%480,p/480,b.x0,b.y0,b.x1,b.y1);
            }
        }
        if (pushed && i.state == LEBU_PIXEL && i.t > .25f) break;
    }
    CHECK(missed == 0);
    CHECK(seen == 15 && shakes == 2 && stroked > 90 && pushed && lebu_state(rotating) == LEBU_PIXEL);
}

static void cancelled_assembly_drops_queued_shake(void)
{
    used = 0;
    start();
    ticks(1, shake);
    CHECK(until(LEBU_BLOCKS, 0, 300));
    ticks(1, shake);
    lebu_input_t button = idle;
    button.ai_short = true;
    ticks(1, button);
    ticks(90, idle);
    CHECK(lebu_state(pet) == LEBU_PIXEL);
    ticks(1, shake);
    CHECK(lebu_state(pet) == LEBU_SPILL && until(LEBU_FREE, 1, 800));
}

static void changed_area_covers_every_changed_pixel(void) { run_frames(false); }
static void three_buffers_show_no_leftovers(void) { run_frames(true); }

/* The same check with full-size pictures: tiny stand-ins once hid a box that forgot she rises as she is pushed. */
static bool solid(void *ctx, const pak_item_t *it, uint16_t *rgb, uint8_t *a)
{
    (void)ctx;
    for (int i = 0; i < it->w * it->h; i++) { rgb[i] = 0xF81F; a[i] = 255; }
    return true;
}
static uint8_t big[1 << 20];
static void push_leaves_nothing_behind(void)
{
    /* Grow every picture in the pack to 320x400 at (80,80). */
    memcpy(big, pack, bytes);
    uint32_t count;
    memcpy(&count, big + 8, 4);
    for (uint32_t i = 0; i < count; i++) { uint8_t *e = big + 32 + i * 112; if (!(e[108] & PAK_RAW)) memcpy(e + 24, (int16_t[]){80, 80, 320, 400}, 8); }
    uint32_t crc = ~0u;
    for (size_t i = 32; i < bytes; i++) { crc ^= big[i]; for (int k = 0; k < 8; k++) crc = crc >> 1 ^ (crc & 1 ? 0xEDB88320u : 0); }
    crc = ~crc;
    memcpy(big + 16, &crc, 4);
    lebu_cfg_t cfg = {.cache_bytes = 12 << 20, .seed = 5, .jpeg = solid};
    static lebu_t *l;      /* she is never destroyed; keep her reachable for the leak checker */
    l = lebu_create(&cfg, big, bytes);
    CHECK(l != NULL);
    if (!l) return;
    static uint16_t panel[N], fb[3][N];
    memset(panel, 0, sizeof panel); memset(fb, 0, sizeof fb);
    lebu_jump(l, LEBU_FREE);
    int pushed = 0;
    for (int k = 0; k < 420; k++) {
        lebu_input_t in = idle;
        in.motion.tilt.x = k < 120 ? sinf(k * .1f) : 0;
        if (k > 120 && k < 180) in.touch = (touch_t){true, 200 + (k % 20) * 4, 200};
        if (k > 240) in.touch = (touch_t){true, 240, 330};
        lebu_tick(l, &in, 1 / 60.f);
        pushed += lebu_info(l).push > 0;
        uint16_t *px = fb[k % 3];
        box_t b = lebu_draw(l, px);
        for (int y = b.y0; y < b.y1; y++) memcpy(panel + y * 480 + b.x0, px + y * 480 + b.x0, (size_t)(b.x1 - b.x0) * 2);
        CHECK(!memcmp(panel, px, sizeof panel));
    }
    CHECK(pushed > 30 && lebu_state(l) == LEBU_PIXEL);
}

static void icon(int x)
{
    lebu_input_t in = idle;
    in.touch = (touch_t){true, x, 104};
    ticks(4, in);
    ticks(6, idle);
}

static void hearts_and_feeding(void)
{
    used = 0;
    start();
    care_t *c = lebu_care(pet);
    CHECK(c->hearts == 2);
    c->awake_s = 599.75f;
    ticks(16, idle);
    CHECK(c->hearts == 1);
    icon(316);
    ticks(150, idle);
    CHECK(c->hearts == 2);
    lebu_jump(pet, LEBU_FREE);
    ticks(90, idle);
    for (int f = 0; f < 240; f++) {
        lebu_input_t in = idle;
        in.touch = (touch_t){true, 240 + 62*sinf(f*.2f), 200};
        ticks(1, in);
    }
    ticks(10, idle);
    CHECK(c->hearts == 3);
    /* The interaction module's treat pad feeds her, as the treat gesture does. */
    c->hearts = 2;
    ticks(120, idle);
    lebu_input_t pad = idle;
    pad.pad_left = true;
    ticks(1, pad);
    ticks(5, idle);
    CHECK(c->hearts == 3);
}

static void moon_toggles_sleep(void)
{
    used = 0;
    start();
    ticks(1, idle);
    lebu_draw(pet, black);
    int day = black[350*480+106];
    icon(362);
    lebu_draw(pet, black);
    CHECK(black[350*480+106] < day);
    care_t *c = lebu_care(pet);
    c->awake_s = 599.75f;
    ticks(60, idle);
    CHECK(c->hearts == 2);
    icon(362);
    ticks(16, idle);
    lebu_draw(pet, black);
    CHECK(black[350*480+106] == day && c->hearts == 1);
}

int main(void)
{
    pack = slurp(TEST_DATA "/states.pak", &bytes);
    TESTS
    free(pack);
    DONE();
}
