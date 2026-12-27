#include "motion.h"
#include "vec.h"
#include "test.h"

static const vec3 up = {0, 1, 0}, zero = {0}, flat = {0, 0, 1};
static const float dt = .01f;

static void start(motion_t *m, vec3 pose)
{
    motion_init(m);
    motion_feed(m, pose, zero, dt);
}

static void still_is_zero(void)
{
    motion_t m;
    vec3 pose = {.36f, .8f, .48f};
    start(&m, pose);
    for (int i = 0; i < 500; i++) {
        motion_feed(&m, pose, zero, dt);
        motion_out_t out = motion_read(&m);
        NEAR(out.tilt.x, 0, .0001);
        NEAR(out.tilt.y, 0, .0001);
        CHECK(out.shake == 0);
    }
}

static float replay(const char *path, float *max_tilt)
{
    FILE *f = fopen(path, "r");
    CHECK(f != NULL);
    if (!f) return 0;
    char header[64];
    CHECK(fgets(header, sizeof header, f) && !strcmp(header, "t,ax,ay,az,gx,gy,gz\n"));
    motion_t m;
    motion_init(&m);
    float strength = 0, t, last = -1;
    *max_tilt = 0;
    vec3 a, g;
    int i = 0;
    while (fscanf(f, "%f,%f,%f,%f,%f,%f,%f", &t, &a.x, &a.y, &a.z, &g.x, &g.y, &g.z) == 7) {
        NEAR(t, i * dt, .0001);
        motion_feed(&m, a, g, dt);
        motion_out_t out = motion_read(&m);
        *max_tilt = fmaxf(*max_tilt, fmaxf(fabsf(out.tilt.x), fabsf(out.tilt.y)));
        if (out.shake) {
            CHECK(t - last >= .499f && t >= .5f && t <= 2.f);
            last = t;
            strength = fmaxf(strength, out.shake);
        }
        i++;
    }
    CHECK(i == 500 && feof(f));
    fclose(f);
    return strength;
}

static vec3 right(float degrees)
{
    return v3(-sinf(degrees * RAD), cosf(degrees * RAD), 0);
}

static void slow_tilt_never_shakes(void)
{
    motion_t m;
    start(&m, up);
    for (int i = 1; i <= 100; i++) {
        vec3 a = right(.9f * i);
        motion_feed(&m, a, v3(0, 0, -90), dt);
        motion_out_t out = motion_read(&m);
        CHECK(out.shake == 0);
        NEAR(v3_len(v3_add(out.gravity, a)), 0, .002);
        NEAR(out.tilt.x, fminf(.9f * i / 35, 1), .003);
        NEAR(out.tilt.y, 0, .003);
    }
    float tilt;
    CHECK(replay(TEST_REC "/tilt_circle.csv", &tilt) == 0 && tilt > .4f);
    CHECK(replay(TEST_REC "/still.csv", &tilt) == 0 && tilt < .02f);
}

static void full_tilt_at_35_degrees(void)
{
    for (int sign = -1; sign <= 1; sign += 2) {
        motion_t m;
        start(&m, up);
        for (int i = 1; i <= 35; i++) motion_feed(&m, right(i * sign), v3(0, 0, -100 * sign), dt);
        NEAR(motion_read(&m).tilt.x, sign, .002);
        start(&m, up);
        for (int i = 1; i <= 35; i++) {
            float a = i * sign * RAD;
            motion_feed(&m, v3(0, cosf(a), -sinf(a)), v3(100 * sign, 0, 0), dt);
        }
        NEAR(motion_read(&m).tilt.y, sign, .002);
    }
}

static void single_knock_is_not_a_shake(void)
{
    motion_t m;
    start(&m, up);
    for (int i = 0; i < 100; i++) {
        float x = i < 3 ? 5 : i < 7 ? -2 : 0;
        motion_feed(&m, v3(x, 1, 0), zero, dt);
        motion_out_t out = motion_read(&m);
        CHECK(out.shake == 0);
        NEAR(out.gravity.x, 0, .02);
    }
}

static void gyro_tracks_through_a_jolt_then_drift_decays(void)
{
    motion_t m;
    start(&m, up);
    for (int i = 1; i <= 10; i++)
        motion_feed(&m, v3_add(right(i), v3(3, 0, 0)), v3(0, 0, -100), dt);
    NEAR(motion_read(&m).gravity.x, sinf(10 * RAD), .003);
    /* A stationary 1 g reading should remove about 63% of a ten-degree error in 350 ms. */
    for (int i = 0; i < 35; i++) motion_feed(&m, up, zero, dt);
    NEAR(motion_read(&m).gravity.x, sinf(3.7f * RAD), .005);
}

static void shake_reports_once(void)
{
    motion_t m;
    start(&m, up);
    for (int i = 0; i <= 30; i++) {
        float x = i % 10 ? 0 : i % 20 ? -2 : 2;
        motion_feed(&m, v3(x, 1, 0), zero, dt);
        if (i < 30) {
            motion_out_t out = motion_read(&m);
            CHECK(out.shake == 0 && out.shaking == (i >= 20));
        }
    }
    float energy = 0;
    for (int i = 0; i <= 30; i++) energy += ((i % 10 ? 0 : 4) - energy) * (1-expf(-dt/.12f));
    NEAR(motion_read(&m).shake, .25f + .75f * (sqrtf(energy) - .6f) / 2.4f, .005);
    CHECK(motion_read(&m).shake == 0);
    for (int i = 0; i < 49; i++) {
        motion_feed(&m, v3(0, 1, i % 2 ? 4 : -4), zero, dt);
        CHECK(motion_read(&m).shake == 0);
    }
    for (int i = 0; i < 4; i++)
        motion_feed(&m, v3(0, 1, i % 2 ? 4 : -4), zero, dt);
    CHECK(motion_read(&m).shake == 1);
}

static void reversals_share_one_window_and_axis(void)
{
    motion_t m;
    start(&m, up);
    for (int i = 0; i <= 60; i++) {
        float z = i % 20 ? 0 : i % 40 ? -2 : 2;
        motion_feed(&m, v3(0, 1, z), zero, dt);
        CHECK(motion_read(&m).shake == 0);
    }
    motion_feed(&m, v3(2, 1, 0), zero, dt);
    CHECK(motion_read(&m).shake == 0);
    motion_feed(&m, v3(0, 1, 2), zero, dt);
    CHECK(motion_read(&m).shake > 0);
}

static void each_peak_must_clear_the_threshold(void)
{
    motion_t m;
    start(&m, up);
    for (int i = 0; i < 4; i++)
        motion_feed(&m, v3(i == 1 ? -.44f : i == 3 ? -2 : 2, 1, 0), zero, dt);
    CHECK(motion_read(&m).shake == 0);
}

static void harder_shake_is_stronger(void)
{
    float tilt;
    float normal = replay(TEST_REC "/shake.csv", &tilt);
    float hard = replay(TEST_REC "/hard_shake.csv", &tilt);
    CHECK(normal >= .25f && normal < hard);
    NEAR(hard, 1, .001);
}

static void gravity_correct_in_six_orientations(void)
{
    const vec3 poses[] = {{1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}, {0,0,1}, {0,0,-1}};
    for (int i = 0; i < 6; i++) {
        motion_t m;
        start(&m, poses[i]);
        motion_out_t out = motion_read(&m);
        NEAR(v3_len(v3_add(out.gravity, poses[i])), 0, .001);
        CHECK(out.tilt.x == 0 && out.tilt.y == 0);
    }
}

static void works_lying_flat(void)
{
    motion_t m;
    start(&m, flat);
    for (int i = 1; i <= 35; i++) {
        float a = i * RAD;
        motion_feed(&m, v3(-sinf(a), 0, cosf(a)), v3(0, 100, 0), dt);
        motion_out_t out = motion_read(&m);
        NEAR(out.tilt.x, i / 35.f, .002);
        NEAR(out.tilt.y, 0, .002);
    }
    start(&m, flat);
    for (int i = 1; i <= 35; i++) {
        float a = i * RAD;
        motion_feed(&m, v3(0, sinf(a), cosf(a)), v3(100, 0, 0), dt);
        motion_out_t out = motion_read(&m);
        NEAR(out.tilt.x, 0, .002);
        NEAR(out.tilt.y, i / 35.f, .002);
    }
}

static vec3 noise(float rms)
{
    static uint32_t seed = 12345;
    float n[3];
    for (int i = 0; i < 3; i++) {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        n[i] = (seed * 0x1p-31f - 1) * 1.7320508f * rms;
    }
    return v3(n[0], n[1], n[2]);
}

static void noise_stays_under_0_02(void)
{
    motion_t m;
    start(&m, up);
    for (int i = 0; i < 500; i++) {
        vec3 a = v3_add(up, noise(.01f));
        motion_feed(&m, a, noise(.2f), dt);
        motion_out_t out = motion_read(&m);
        CHECK(fabsf(out.tilt.x) < .02f && fabsf(out.tilt.y) < .02f && out.shake == 0);
    }
}

static vec3 tremor(int i) { return v3(i & 1 ? 2 : -2, 0, 0); }
static void recentres_slowly(void)
{
    motion_t m;
    start(&m, up);
    /* A hand is never as still as a table: that would make her begin again. */
    for (int i = 0; i < 200; i++) motion_feed(&m, up, tremor(i), dt);
    for (int i = 1; i <= 35; i++) motion_feed(&m, right(i), v3(0, 0, -100), dt);
    for (int i = 0; i < 500; i++) motion_feed(&m, right(35), tremor(i), dt);
    NEAR(motion_read(&m).tilt.x, 1, .005);
    for (int i = 0; i < 700; i++) motion_feed(&m, right(35), tremor(i), dt);
    NEAR(motion_read(&m).tilt.x, .37, .05);
    for (int i = 0; i < 2400; i++) motion_feed(&m, right(35), tremor(i), dt);
    motion_out_t out = motion_read(&m);
    NEAR(out.tilt.x, 0, .02);
    NEAR(v3_len(v3_add(out.gravity, right(35))), 0, .001);
}

/* Jerk the device to the right and what is inside is thrown to the left. Held still, nothing is. */
static void a_jerk_throws_things_the_other_way(void)
{
    motion_t m;
    motion_init(&m);
    for (int i = 0; i < 100; i++) motion_feed(&m, v3(0, 1, 0), v3(0, 0, 0), .01f);
    CHECK(v3_len(motion_read(&m).jolt) < .02f);
    for (int i = 0; i < 8; i++) motion_feed(&m, v3(1.5f, 1, 0), v3(0, 0, 0), .01f);
    motion_out_t o = motion_read(&m);
    CHECK(o.jolt.x < -.9f && fabsf(o.jolt.y) < .3f);
}

enum { SAMPLES = 7300 };
static motion_out_t hand[SAMPLES];
static float period, gain;
static vec3 push[SAMPLES];
static float energy[SAMPLES];
/* Fixed recording landmarks, independent of how the detector estimates gravity. */
static const int pushes[][2] = {{808,1268},{1494,2029},{2252,2657}};

/* When the wrist turns further, gravity in the new screen axes turns with it.
 * Change only the acceleration left after taking gravity out of the recording. */
static void play_hand(float strength, float speed)
{
    FILE *f = fopen(TEST_REC "/hand.csv", "r");
    if (!f) exit(1);
    char line[100];
    if (!fgets(line, sizeof line, f)) exit(1);
    motion_t original, m;
    motion_init(&original);
    motion_init(&m);
    period = dt / speed;
    gain = strength;
    vec3 gravity = up;
    for (int i = 0; i < SAMPLES; i++) {
        vec3 a, g;
        float t;
        if (fscanf(f, "%f,%f,%f,%f,%f,%f,%f", &t,&a.x,&a.y,&a.z,&g.x,&g.y,&g.z) != 7) exit(1);
        NEAR(t, i * dt, .0001);
        motion_feed(&original, a, g, dt);
        if (strength != 1) {
            mat3 turn = mat3_euler(v3_scale(g, -RAD * dt * strength));
            gravity = i ? mat3_mul(&turn,gravity) : original.grav;
            gravity = v3_scale(gravity,1/v3_len(gravity));
            a = v3_add(gravity, v3_scale(original.fast, strength));
        }
        motion_feed(&m, a, v3_scale(g, strength * speed), period);
        push[i] = v3_sub(a, m.grav);
        float power = v3_dot(push[i], push[i]);
        float prev = i ? energy[i-1] : 0;
        energy[i] = prev + (power-prev) * (1-expf(-period/.12f));
        motion_t copy = m;
        m.pending = 0;  /* as in device.c */
        hand[i] = motion_read(&copy);
        motion_out_t again = motion_read(&copy), live = motion_read(&m);
        CHECK(!again.shake && !live.shake && !v3_len(again.swing) && !v3_len(live.swing));
    }
    fclose(f);
}

static void every_shake_is_noticed(void)
{
    for (int k = 0; k < 3; k++) {
        int a = pushes[k][0], b = pushes[k][1], i = a;
        while (i <= b && !hand[i].shaking) i++;
        int begin = i, reports = 0, last = -100;
        while (i < SAMPLES && hand[i].shaking) {
            if (hand[i].shake) {
                CHECK((i-last)*period >= .4999f && hand[i].shake >= .25f && hand[i].shake <= 1);
                last = i;
                reports++;
            }
            i++;
        }
        printf("  shake %d from %.2f to %.2f, %d reports, onset %.3f tail %.3f\n", k, begin*dt, i*dt, reports,(begin-a)*period,(i-b)*period);
        CHECK(reports > 0);
        if (k == 1 && gain < 1 && ((begin-a)*period > .6f || i <= b)) {
            /* The softened stroke can miss the second reversal or die away mid-run. */
            CHECK((begin-a)*period <= 1 && i > (a+b)/2);
            CHECK(hand[b].shaking);
            if (period <= dt) CHECK(i > b);
            if (i < b) i = b;
            while (i < SAMPLES && hand[i].shaking) i++;
        } else CHECK((begin-a)*period <= .6001f && i > b);
        /* At greater strength the RMS can take longer to decay even after
         * the final push. follows_the_thresholds checks the precise end. */
        if (k == 2 && gain > 1) CHECK((i-b)*period <= .6001f);
        else CHECK((i-b)*period <= .5001f);
    }
}

static void tilting_is_not_shaking(void)
{
    int run = 0;
    for (int i = 2900; i < 5600; i++) {
        run = hand[i].shaking ? run+1 : 0;
        CHECK(!hand[i].shake);
        /* A much harder turn can itself cross both reversal and energy
         * thresholds. Even then it must never reach the LCD trigger. */
        if (i < 4600) CHECK(!run);
        else if (run*period >= 1) CHECK(gain > 1 && !hand[i].still && run*period < 2);
    }
}
static void still_means_still(void)
{
    for (int i = 100; i <= 650; i++) CHECK(hand[i].still);
    for (int i = 5800; i <= 6400; i++) CHECK(hand[i].still);
    int run = 0;
    for (int i = 800; i < 5600; i++) {
        bool active = i >= 2900;
        for (int k = 0; k < 3; k++) active |= i >= pushes[k][0] && i <= pushes[k][1];
        run = active && hand[i].still ? run+1 : 0;
        CHECK(run*period < 1.5f);
    }
}
static void putting_it_down_is_not_a_shake(void)
{
    for (int i = 6900; i < SAMPLES; i++) CHECK(!hand[i].shaking && !hand[i].shake);
}
static void swings_point_the_right_way(void)
{
    int n = 0;
    vec3 last = zero;
    for (int i = pushes[2][0]; i <= pushes[2][1]; i++) {
        vec3 v = hand[i].swing, j = hand[i].jolt;
        if (!v3_len(v)) continue;
        CHECK(hand[i].shaking && v3_dot(v,j) >= .5f*v3_len(v)*v3_len(j));
        CHECK(!n || v3_dot(v,last) < 0);
        last = v;
        n++;
    }
    CHECK(n >= 5 * period * (pushes[2][1]-pushes[2][0]));
}
/* Check even the scaled parts that cross a threshold against the literal rules.
 * Search backwards for alternating pushes, independently of the live detector. */
static void follows_the_thresholds(void)
{
    bool active = false;
    int low = 0;
    for (int i = 0; i < SAMPLES; i++) {
        if (!active && energy[i] > .6f*.6f) {
            int sign[3] = {0}, changes[3] = {0};
            for (int j = i; j >= 0 && (i-j)*period <= .50001f; j--) {
                float a[] = {push[j].x, push[j].y, push[j].z};
                for (int k = 0; k < 3; k++) if (fabsf(a[k]) > .45f) {
                    int dir = a[k] > 0 ? 1 : -1;
                    if (sign[k] && sign[k] != dir) changes[k]++;
                    sign[k] = dir;
                    if (changes[k] >= 2) active = true;
                }
            }
        }
        low = energy[i] < .3f*.3f ? low+1 : 0;
        if (low*period >= .09999f) active = false;
        CHECK(hand[i].shaking == active);
    }
}
static void a_different_hand(void)
{
    const float strength[] = {.85f,1,1.15f,1.3f}, speed[] = {.8f,1,1.25f};
    for (int i = 0; i < 4; i++) for (int j = 0; j < 3; j++) {
        if (i == 1 && j == 1) continue;
        printf("strength %.2f speed %.2f\n", strength[i],speed[j]);
        play_hand(strength[i],speed[j]);
        follows_the_thresholds();
        every_shake_is_noticed();
        tilting_is_not_shaking();
        still_means_still();
        putting_it_down_is_not_a_shake();
        swings_point_the_right_way();
    }
}

static void recorded_hand(void)
{
    play_hand(1,1);
    follows_the_thresholds();
}

/* The device in a hand: turned about the world's vertical, leaned back, then rolled like a wheel. Degrees. */
static mat3 held(float turn, float lean, float roll)
{
    const mat3 a = mat3_euler(v3(0,turn*RAD,0)), b = mat3_euler(v3(-lean*RAD,0,0)), c = mat3_euler(v3(0,0,roll*RAD));
    const mat3 ab = mat3_mat(&a,&b);
    return mat3_mat(&ab,&c);
}
static mat3 pose;
static motion_out_t hold(motion_t *m, float turn, float lean, float roll, float secs)
{
    static float from[3];
    const float to[] = {turn,lean,roll};
    motion_out_t out = {0};
    const int n = (int)(secs*100+.5f), move = n < 40 ? n : 40;
    for (int i = 1; i <= n; i++) {
        float now[3];
        const float k = i < move ? (float)i/move : 1;
        for (int j = 0; j < 3; j++) now[j] = from[j]+(to[j]-from[j])*k;
        const mat3 next = held(now[0],now[1],now[2]);
        /* gyro: the small turn from the last pose to this one, in the screen's axes */
        const vec3 x = mat3_tmul(&pose,mat3_mul(&next,v3(1,0,0))), y = mat3_tmul(&pose,mat3_mul(&next,v3(0,1,0)));
        const vec3 w = v3_scale(v3(y.z,-x.z,x.y),100/RAD);
        const vec3 tremor = v3(2*fsin(i*.31f),2*fsin(i*.23f+1),2*fsin(i*.17f+2));
        motion_feed(m,mat3_tmul(&next,v3(0,1,0)),v3_add(w,tremor),.01f);
        pose = next;
        out = motion_read(m);
    }
    memcpy(from,to,sizeof from);
    return out;
}
static motion_t in_hand(float lean)
{
    motion_t m;
    motion_init(&m);
    pose = held(0,lean,0);
    hold(&m,0,lean,0,2);
    return m;
}

static void she_keeps_her_eyes_on_you(void)
{
    for (float lean = 0; lean <= 60; lean += 30) for (int dir = -1; dir <= 1; dir += 2) {
        motion_t m = in_hand(lean);
        motion_out_t o = hold(&m,0,lean,0,1);
        CHECK(o.tracked && fabsf(o.you.x) < 2 && fabsf(o.you.y) < 2 && fabsf(o.roll) < .05f);
        /* The screen faces 25 degrees to the right: you are off to its left. Leaned back, a part of that is up and down. */
        o = hold(&m,dir*25.f,lean,0,1);
        const vec3 v = mat3_tmul(&pose,v3_scale(v3(0,sinf(lean*RAD),cosf(lean*RAD)),1));
        NEAR(o.you.x,atan2f(v.x,v.z)/RAD,3);
        CHECK(dir*o.you.x < -10 && fabsf(o.roll) < .1f);
        o = hold(&m,dir*25.f,lean,0,6);
        CHECK(dir*o.you.x < -10);                       /* long enough for a shot */
        o = hold(&m,dir*25.f,lean,0,12);
        CHECK(fabsf(o.you.x) < 2);                      /* then this is straight on */
        o = hold(&m,0,lean,0,1);
        CHECK(dir*o.you.x > 9);
    }
    motion_t m = in_hand(20);
    CHECK(hold(&m,0,40,0,1).you.y < -14);               /* leaned back further, you are below what she faces */
}
static void turned_right_round_she_begins_again(void)
{
    motion_t m = in_hand(20);
    hold(&m,90,20,0,.5f);
    motion_out_t o = {0};
    for (int i = 0; i < 800; i++) {             /* and the hand never quite still */
        motion_feed(&m,mat3_tmul(&pose,v3(0,1,0)),v3(20*fsin(i*.1f),0,20*fsin(i*.13f)),.01f);
        o = motion_read(&m);
    }
    CHECK(fabsf(o.you.x) < 8);
}
static void nothing_in_makes_no_nan(void)
{
    motion_t m;
    motion_init(&m);
    motion_feed(&m,v3(0,1,0),zero,.01f);
    for (int i = 0; i < 50; i++) motion_feed(&m,v3(0,i & 1 ? -1 : 0,0),zero,.35f);
    const motion_out_t o = motion_read(&m);
    CHECK(isfinite(o.gravity.y) && isfinite(o.you.x) && isfinite(o.tilt.x));
}
static void a_wheel_is_not_a_turn(void)
{
    for (int dir = -1; dir <= 1; dir += 2) {
        motion_t m = in_hand(30);
        const motion_out_t o = hold(&m,0,30,dir*-25.f,1);   /* right edge down is positive */
        CHECK(fabsf(o.you.x) < 3 && fabsf(o.you.y) < 3);
        CHECK(dir*o.roll > .5f && dir*o.roll < .85f);
    }
}
static void picked_up_she_knows_at_once(void)
{
    motion_t m;
    motion_init(&m);
    for (int i = 0; i < 2000; i++) motion_feed(&m,v3(0,0,1),v3(.03f,-.09f,.04f),.01f);
    pose = held(0,90,0);
    hold(&m,0,90,0,.01f);
    motion_out_t o = hold(&m,40,30,0,2.2f);
    CHECK(fabsf(o.you.x) < 2 && fabsf(o.you.y) < 2 && fabsf(o.tilt.x) < .06f && fabsf(o.tilt.y) < .06f);
    /* On its side is no way to look at her. */
    motion_init(&m);
    pose = held(0,20,90);
    o = hold(&m,0,20,90,3);
    CHECK(m.lost);
    o = hold(&m,0,20,0,2);
    CHECK(!m.lost && fabsf(o.tilt.x) < .06f);
}

int main(void)
{
    RUN(recorded_hand);
    RUN(every_shake_is_noticed);
    RUN(tilting_is_not_shaking);
    RUN(still_means_still);
    RUN(putting_it_down_is_not_a_shake);
    RUN(swings_point_the_right_way);
    RUN(a_different_hand);
    RUN(still_is_zero);
    RUN(slow_tilt_never_shakes);
    RUN(full_tilt_at_35_degrees);
    RUN(single_knock_is_not_a_shake);
    RUN(gyro_tracks_through_a_jolt_then_drift_decays);
    RUN(shake_reports_once);
    RUN(reversals_share_one_window_and_axis);
    RUN(each_peak_must_clear_the_threshold);
    RUN(harder_shake_is_stronger);
    RUN(gravity_correct_in_six_orientations);
    RUN(works_lying_flat);
    RUN(noise_stays_under_0_02);
    RUN(recentres_slowly);
    RUN(a_jerk_throws_things_the_other_way);
    RUN(she_keeps_her_eyes_on_you);
    RUN(turned_right_round_she_begins_again);
    RUN(nothing_in_makes_no_nan);
    RUN(a_wheel_is_not_a_turn);
    RUN(picked_up_she_knows_at_once);
    DONE();
}
