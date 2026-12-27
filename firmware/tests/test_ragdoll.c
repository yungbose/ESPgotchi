#include "test.h"
#include "ragdoll.h"
#include "lcd.h"

__attribute__((weak)) bool sprite_cell(int x, int y)
{
    static char sprite[SPRITE_H][SPRITE_W + 2];
    if (!sprite[0][0]) {
        FILE *f = fopen(TEST_DATA "/../../../design/sprite.txt", "r");
        if (!f) exit(1);
        for (int i = 0; i < SPRITE_H; i++) if (!fgets(sprite[i], sizeof sprite[i], f)) exit(1);
        fclose(f);
    }
    return sprite[y][x] == '#';
}

/* Observe the actual centres before hidden faces and off-screen cubes are culled.
 * Include the implementation here to inspect joints without a second public API. */
static vec3 centres[BLOCKS_MAX + 28];
static rgb_t colours[BLOCKS_MAX + 28];
static float scales[BLOCKS_MAX + 28];
static int count;
static void observe(cubelist_t *list, const cube_rot_t *rot, vec3 p, float size, uint8_t hide,
                    rgb_t colour, float light, float rims)
{
    colours[count] = colour;
    scales[count] = size;
    centres[count++] = p;
    if (list) cubelist_add(list, rot, p, size, hide, colour, light, rims);
}
#define cubelist_add observe
#include "../components/lebu_core/src/ragdoll.c"
#undef cubelist_add

static ragdoll_t dog;
static cubelist_t *faces;
static uint16_t px[480 * 480];
static const vec3 down = {0, -1, 0};
static const float tick = 1.f / 60;
static const pose_t neutral = {0};
static const pose_t curled = {.pos = {1,-3,2}, .rot = {{.1f, .5f, 3.1f}, {.25f, .3f, .2f},
    {0,0,.5f}, {0,0,-.5f}, {1,0,-1}, {1,0,0}, {1,0,0}, {-1,0,0}, {-1,0,0}}};

static void frame(const char *name, float yaw, float reveal, float push, vec2 shift)
{
    count = 0;
    cubelist_begin(faces);
    ragdoll_add(faces, &dog, yaw, LEBU_PITCH, reveal, push, shift);
    memset(px, 0, sizeof px);
    cubelist_draw(&(surf_t){px,480,480,0,480}, faces);
    char path[512];
    snprintf(path, sizeof path, TEST_OUT "/ragdoll_%s.565", name);
    FILE *f = fopen(path, "wb");
    if (!f) exit(1);
    CHECK(fwrite(px, sizeof *px, 480 * 480, f) == 480 * 480);
    fclose(f);
}

static void pose_round_trip(void)
{
    int16_t packed[POSE_INTS];
    for (int i = 0; i < POSE_INTS; i++) packed[i] = (int16_t)(i * 53 - 700);
    pose_t pose;
    pose_unpack(packed, &pose);
    ragdoll_pose(&dog, &pose);
    for (int i = 0; i <= LIMBS; i++) {
        vec3 v = i ? dog.rot[i-1] : dog.p;
        float k = i ? 1000.f : 100.f / LEBU_Q;
        NEAR(v.x * k, packed[i*3], .001);
        NEAR(v.y * k, packed[i*3+1], .001);
        NEAR(v.z * k, packed[i*3+2], .001);
    }
}

static void neutral_blocks_match_the_model(void)
{
    size_t bytes;
    uint8_t *data = slurp(TEST_DATA "/blocks.bin", &bytes);
    block_t *b = (block_t *)(data + 3 * LIMBS * sizeof(int16_t));
    ragdoll_pose(&dog, &neutral);
    for (int yaw = -24; yaw <= 24; yaw += 24) {
        mat3 cam = cam_matrix(yaw, LEBU_PITCH);
        count = 0;
        ragdoll_add(NULL, &dog, yaw, LEBU_PITCH, 0, 0, (vec2){0});
        CHECK(count == 1489);
        for (int i = 0; i < count; i++) {
            vec2 want = project(mat3_mul(&cam, model_px(v3(b[i].x, b[i].y + .5f, b[i].z))));
            vec2 got = project(centres[i]);
            CHECK(hypotf(got.x - want.x, got.y - want.y) <= .75f);
        }
    }
    free(data);
    frame("lifting", -12, .35f, 0, (vec2){0});
    CHECK(count > 0 && count < 1489);
}

static void push_ends_on_the_sprite(void)
{
    ragdoll_pose(&dog, &curled);
    for (int d = -9; d <= 9; d += 9) {
        frame("push", 24, 0, 1, (vec2){d,-d});
        int lit = 0, ink = rgb565(36,42,28);
        for (int y = 0; y < SPRITE_H; y++) for (int x = 0; x < SPRITE_W; x++) {
            int i = (SPRITE_Y + y * LCD_CELL + 4 - d) * 480 + SPRITE_X + x * LCD_CELL + 4 + d;
            CHECK(px[i] == (sprite_cell(x,y) ? ink : 0));
            lit += sprite_cell(x,y);
        }
        CHECK(count == lit);
        int painted = 0;
        for (int y = 0; y < 480; y++) for (int x = 0; x < 480; x++) if (px[y*480+x]) {
            int dx = abs(2*x-479) - (LCD_SIZE-52), dy = abs(2*y-479) - (LCD_SIZE-52);
            dx = dx > 0 ? dx : 0; dy = dy > 0 ? dy : 0;
            CHECK(dx*dx + dy*dy <= 52*52);
            CHECK(px[y*480+x] == ink);
            painted++;
        }
        CHECK(painted == 49 * lit);
    }
}

static void reveal_one_draws_nothing(void)
{
    int box[4];
    cubelist_begin(faces);
    count = 0;
    ragdoll_add(faces, &dog, -24, 6, 1, 0, (vec2){0});
    CHECK(!count && !cubelist_bounds(faces, box));
}

static void launch_during_assembly_is_safe(void)
{
    spill_t spill = {.n = 2, .c = {{.cx=32,.cy=0,.p={50,40,20}}, {.cx=3,.cy=0,.p={-80,50,10}}}};
    ragdoll_assemble(&dog, &spill);
    count = 0;
    ragdoll_add(NULL, &dog, 0, 6, 0, 0, (vec2){0});
    CHECK(count == 2);
    NEAR(centres[0].x, -80, .1f); NEAR(centres[1].x, 50, .1f);
    spill.n = 0;
    for (int y = 0; y < SPRITE_H; y++) for (int x = 0; x < SPRITE_W; x++) if (sprite_cell(x,y)) {
        int n = spill.n++;
        spill.c[n] = (cube_t){.cx=x, .cy=y, .p={n%35*12-204, n/35*12-216, 0}};
    }
    ragdoll_assemble(&dog, &spill);
    for (int i = 0; i < (int)(.58f * 60 * RAGDOLL_ASSEMBLE_S); i++) ragdoll_step(&dog, down, tick);
    frame("assembling", 0, 0, 0, (vec2){0});
    CHECK(count > spill.n && count < 1489);
    CHECK(ragdoll_settled(&dog) == 0);
    ragdoll_hand(&dog,true,v3(0,0,0));
    CHECK(!dog.moving);
    for (int i = 0; i < 360; i++) {
        ragdoll_step(&dog, down, tick);
        if (i == 18) ragdoll_hand(&dog,true,v3(2,2,0));
        if (i == 48) ragdoll_hand(&dog,false,v3(0,0,0));
        if (i == 7) frame("lift", 0, 0, 0, (vec2){0});
        if (i == 17) frame("flight", 9, 0, 0, (vec2){0});
        if (i == 42) frame("tumble", -12, 0, 0, (vec2){0});
        if (i == 99) frame("return", 0, 0, 0, (vec2){0});
    }
    CHECK(ragdoll_settled(&dog) > RAGDOLL_STILL_S);
    CHECK(ragdoll_impact(&dog) > 0 && ragdoll_impact(&dog) == 0);
    ragdoll_assemble(&dog, NULL);
    for (int i = 0; i < (int)roundf(60 * RAGDOLL_ASSEMBLE_S); i++) ragdoll_step(&dog, down, tick);
    frame("whole", 0, 0, 0, (vec2){0});
    CHECK(count == 1489);
    CHECK(ragdoll_settled(&dog) < tick);
    CHECK(dog.p.y > 0 && dog.p.y < 40);
    int squashes = 0;
    bool compressed = false;
    for (int f = 0; f < 15; f++) {
        ragdoll_step(&dog, down, tick);
        if (!compressed && dog.sq.y < 1) squashes++;
        compressed = dog.sq.y < 1;
        CHECK(dog.sq.y > .85f && dog.sq.y <= 1);
        if (compressed) {
            part_t part[PARTS];
            skeleton(&dog, part, 0, 0, LEBU_Q);
            NEAR(transform(part, v3(0,0,0)).y, -LEBU_CENTRE_Y*LEBU_Q, .1);
        }
    }
    CHECK(squashes == 1 && !compressed);
    NEAR(ragdoll_impact(&dog), .35f, .001f);
    frame("landed", 0, 0, 0, (vec2){0});
    static uint16_t whole[480 * 480];
    memcpy(whole, px, sizeof px);
    ragdoll_pose(&dog, &neutral);
    frame("neutral", 0, 0, 0, (vec2){0});
    CHECK(!memcmp(whole, px, sizeof px));
}

static void a_gentle_shake_lifts_her_even_during_the_squash(void)
{
    ragdoll_assemble(&dog, NULL);
    for (int f = 0; f < 120 && dog.sq.y > .95f; f++) ragdoll_step(&dog, down, tick);
    CHECK(dog.sq.y <= .95f && ragdoll_impact(&dog) > 0);
    ragdoll_hand(&dog,true,v3(0,.5f,0));
    ragdoll_step(&dog, down, tick);
    CHECK(dog.v.y > 0 && dog.p.y > 0 && !ragdoll_impact(&dog));
}

static const int rates[] = {20,30,60};

static void thrown_the_way_the_hand_threw(void)
{
    const vec3 pushes[] = {{1,0,0},{-1,0,0},{0,-2,0},{1,3,1},{0,0,-1}};
    for (int i = 0; i < 5; i++) {
        ragdoll_pose(&dog,&neutral);
        ragdoll_hand(&dog,true,pushes[i]);
        if (pushes[i].x && !pushes[i].y) CHECK(dog.v.x*pushes[i].x > 250);
        CHECK(dog.v.y > 370);                       /* off the floor, whichever way: that is the bounce */
        CHECK(fabsf(dog.w[0].z) > 3 && fabsf(dog.w[0].z) <= 11.1f);
    }
    ragdoll_pose(&dog,&neutral);
    dog.p.y = 130;
    ragdoll_hand(&dog,true,v3(1,0,0));
    CHECK(dog.v.y < -370);                          /* and off the ceiling */
}

/* Shaken, she bounces about like a rag doll: a hand that turns round seven times a second, as a real one does. */
static void she_flies_from_wall_to_wall(void)
{
    for (int j = 0; j < 3; j++) {
        const int hz = rates[j];
        ragdoll_pose(&dog,&neutral);
        float x0 = 0, x1 = 0, y1 = 0, turned = 0, splay = 0, way = 0;
        for (int f = 0; f < 5*hz; f++) {
            const int stroke = f*7/hz, before = (f-1)*7/hz;
            ragdoll_hand(&dog,true,!f || stroke != before ? v3(stroke & 1 ? -1.6f : 1.6f,.4f,.2f) : v3(0,0,0));
            const vec3 was = dog.p;
            ragdoll_step(&dog,down,1.f/hz);
            way += v3_len(v3_sub(dog.p,was));
            x0 = fminf(x0,dog.p.x); x1 = fmaxf(x1,dog.p.x); y1 = fmaxf(y1,dog.p.y);
            turned += fabsf(dog.w[0].z)/hz;
            splay += fabsf(dog.rot[5].x-dog.rot[6].x)/(5*hz);
        }
        CHECK(x1-x0 > 190 && y1 > 140);
        CHECK(way > 5*380);                         /* pixels: she is never just trembling */
        CHECK(turned > 3*6.28f);
        CHECK(splay > .5f);                         /* radians between her front legs */
    }
}

static void shaking_makes_her_limp_and_keeps_her_so(void)
{
    for (int j = 0; j < 3; j++) {
        int hz = rates[j];
        ragdoll_assemble(&dog,NULL);
        for (int f = 0; f < 6*hz; f++) {
            vec3 swing = f % (hz/5) ? v3(0,0,0) : v3(f % (hz*2/5) ? -3 : 3,1,0);
            ragdoll_hand(&dog,true,swing);
            ragdoll_step(&dog,down,1.f/hz);
            if (f+1 >= 3*hz/10) CHECK(!dog.assembling && dog.moving && dog.fly > 0);
            CHECK(!ragdoll_settled(&dog));
        }
        CHECK(v3_len(dog.rot[1]) > .01f && v3_len(dog.rot[2]) > .01f);
    }
}

static void she_is_up_1_1_s_after_the_hand_stops(void)
{
    const vec3 axes[] = {{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
    for (int j = 0; j < 3; j++) for (int k = 0; k < 6; k++) {
        int hz = rates[j];
        ragdoll_pose(&dog,&neutral);
        ragdoll_hand(&dog,true,v3(-1,2,.5f));
        for (int f = 0; f < hz; f++) ragdoll_step(&dog,axes[k],1.f/hz);
        ragdoll_hand(&dog,false,v3(0,0,0));
        vec3 heap = {0};
        int flop = 0;
        for (int f = 1; f <= hz*11/10; f++) {
            event_id_t e = ragdoll_step(&dog,axes[k],1.f/hz);
            if (e == EV_HEAP) flop = f;
            CHECK(e != EV_UP);                      /* the climbing beads are her fur's */
            if (f == hz/2) {
                heap = dog.p;
                CHECK(v3_len(dog.v) < .1f && v3_len(dog.rot[5]) > .4f);
            }
            if (f > hz/2 && f < hz*.65f) NEAR(v3_len(v3_sub(heap,dog.p)),0,.1);
        }
        CHECK(flop && flop <= hz/2);
        CHECK(!dog.fly && v3_len(dog.p) < .1f);
        for (int i = 0; i < LIMBS; i++) CHECK(v3_len(dog.rot[i]) < .01f);
    }
}

static void limp_again_without_a_jump(void)
{
    for (int j = 0; j < 3; j++) for (int at = 0; at < 22; at++) {
        int hz = rates[j];
        ragdoll_pose(&dog,&neutral);
        ragdoll_hand(&dog,true,v3(2,1,0));
        for (int f = 0; f < hz/3; f++) ragdoll_step(&dog,down,1.f/hz);
        ragdoll_hand(&dog,false,v3(0,0,0));
        for (int f = 0; f < at*hz/20; f++) ragdoll_step(&dog,down,1.f/hz);
        count = 0;
        ragdoll_add(NULL,&dog,0,6,0,0,(vec2){0});
        static vec2 before[BLOCKS_MAX];
        for (int i = 0; i < dog.n; i++) before[i] = project(centres[i]);
        ragdoll_hand(&dog,true,v3(-3,1,0));
        ragdoll_step(&dog,down,1.f/hz);
        count = 0;
        ragdoll_add(NULL,&dog,0,6,0,0,(vec2){0});
        CHECK(dog.moving && !ragdoll_settled(&dog));
        float jump = 0;
        for (int i = 0; i < dog.n; i++) {
            vec2 p = project(centres[i]);
            jump = fmaxf(jump,hypotf(p.x-before[i].x,p.y-before[i].y));
        }
        if (jump > 40) {
            printf("at %d, %d Hz: %.2f px\n",at,hz,jump);
            CHECK(jump <= 40);
        }
    }
}

static void the_toe_hops_twice(void)
{
    ragdoll_pose(&dog,&neutral);
    count = 0;
    ragdoll_add(NULL,&dog,0,6,0,0,(vec2){0});
    vec2 home = project(centres[dog.toe]);
    CHECK(dog.piece[dog.toe].b.limb == 5 && colours[dog.toe].r > 220);
    ragdoll_assemble(&dog,NULL);
    ragdoll_last(&dog);
    for (int f = 0; !dog.still && f < 100; f++) ragdoll_step(&dog,down,tick);
    float first = 0, second = 0;
    for (int f = 1; f <= 66; f++) {
        count = 0;
        ragdoll_add(NULL,&dog,0,6,0,0,(vec2){0});
        vec2 at = project(centres[dog.toe]);
        if (f < 30) CHECK(at.x >= 240+80+60 && at.x <= 240+80+90 && at.y > 435);
        if (f == 30) NEAR(dog.rot[1].y/RAD,25,1);
        if (f == 36) first = at.y;
        if (f == 48) second = at.y;
        if (f >= 54) NEAR(hypotf(at.x-home.x,at.y-home.y),0,6);
        ragdoll_step(&dog,down,tick);
    }
    CHECK(first < 440 && second < first-10 && ragdoll_ready(&dog));
}

static void interrupted_last_block(void)
{
    for (int j = 0; j < 3; j++) for (int f = 1; f <= 10; f++) {
        int hz = rates[j];
        ragdoll_assemble(&dog,NULL);
        ragdoll_last(&dog);
        for (int i = 0; i < 3*hz && dog.still < f*.1f; i++) ragdoll_step(&dog,down,1.f/hz);
        count = 0;
        ragdoll_add(NULL,&dog,0,6,0,0,(vec2){0});
        vec2 toe = project(centres[dog.toe]);
        ragdoll_hand(&dog,true,v3(2,0,0));
        ragdoll_step(&dog,down,1.f/hz);
        count = 0;
        ragdoll_add(NULL,&dog,0,6,0,0,(vec2){0});
        vec2 next = project(centres[dog.toe]);
        CHECK(hypotf(toe.x-next.x,toe.y-next.y) <= 40);
        ragdoll_hand(&dog,false,v3(0,0,0));
        for (int i = 0; i < 3*hz; i++) {
            event_id_t e = ragdoll_step(&dog,down,1.f/hz);
            CHECK(e != EV_HOP && e != EV_LAST);
        }
        CHECK(ragdoll_ready(&dog));
    }
}

/* A heap in the bottom corners swings wide as it turns, but never out of the picture. */
static void gathering_stays_on_screen(void)
{
    for (int side = -1; side <= 1; side += 2) {
        spill_t spill = {0};
        for (int y = 0; y < SPRITE_H; y++) for (int x = 0; x < SPRITE_W; x++) if (sprite_cell(x,y)) {
            int n = spill.n++;
            spill.c[n] = (cube_t){.cx=x, .cy=y, .size=10, .v={side*(n%5)*60, 0, 0}, .p={side*(217 - n%20*12), -217 + n/20%12*12, n%5*30-60}};
        }
        ragdoll_assemble(&dog, &spill);
        for (int i = 0; i < 84; i++) {
            count = 0;
            ragdoll_add(NULL, &dog, 0, 6, 0, 0, (vec2){0});
            for (int j = 0; j < count; j++) {
                const vec2 p = project(centres[j]);
                CHECK(p.x > 8 && p.x < 472 && p.y > 8 && p.y < 472);
            }
            ragdoll_step(&dog, down, tick);
        }
    }
}

static void launch_from_a_posed_state_settles(void)
{
    ragdoll_pose(&dog, &curled);
    ragdoll_hand(&dog,true,v3(1,2,0));
    NEAR(dog.rot[0].z, curled.rot[0].z, .001);
    NEAR(dog.rot[5].x, curled.rot[5].x, .001);
    ragdoll_step(&dog,down,tick);
    ragdoll_hand(&dog,false,v3(0,0,0));
    for (int i = 0; i < 360; i++) ragdoll_step(&dog, down, tick);
    CHECK(ragdoll_settled(&dog) > RAGDOLL_STILL_S);
    CHECK(v3_len(dog.p) < .5f);
    for (int i = 0; i < LIMBS; i++) CHECK(v3_len(dog.rot[i]) < .01f);
}

static float sample(void)
{
    static uint32_t seed = 4783;
    seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
    return (seed >> 8) * (1.f / 16777216);
}

/* Share the trajectories so even the screen check can visit every frame. */
static int unsettled, tilted, invalid, clipped, wrong_gravity, late;
static void launches(void)
{
    const vec3 axes[] = {{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
    for (int n = 0; n < 1000; n++) {
        vec3 g = v3(2*sample()-1, 2*sample()-1, 2*sample()-1);
        g = n < 6 ? axes[n] : n % 3 ? v3_scale(g, 1 / v3_len(g)) : down;
        float yaw = 48 * sample() - 24;
        int hz = n < 6 || n % 2 ? 60 : 20;
        ragdoll_pose(&dog, &neutral);
        ragdoll_hand(&dog,true,v3(4*sample()-2,1+sample(),sample()-.5f));
        vec3 initial = dog.v;

        for (int i = 0; i < hz * 6; i++) {
            if (i == hz/2) ragdoll_hand(&dog,false,v3(0,0,0));
            ragdoll_step(&dog, g, 1.f/hz);
            ragdoll_info_t info = ragdoll_info(&dog);
            float impact = ragdoll_impact(&dog);
            if (i + 1 > hz * 1.2f) late += impact > 0;
            if (i + 1 == 2 * hz) late += !ragdoll_settled(&dog) || info.fly || v3_len(dog.p) > .5f;
            if (i == 0 && hz == 60) {
                /* Later ticks include the spring in depth. */
                vec3 dv = v3_sub(dog.v, initial);
                vec3 expected = v3_scale(g, .62f*1100/hz);
                wrong_gravity += v3_len(v3_sub(dv,expected)) > .001f;
            }
            invalid += !isfinite(v3_dot(dog.v,dog.v) + info.fly + ragdoll_settled(&dog));
            for (int j = 0; j < LIMBS; j++) invalid += !isfinite(v3_dot(dog.rot[j],dog.rot[j]));
            clipped += fabsf(info.at.x) > 112 || info.at.y < 0 || info.at.y > 165 || fabsf(dog.p.z) > 60;
            count = 0;
            ragdoll_add(NULL, &dog, yaw, 6, 0, 0, (vec2){0});
            int inside = 0;
            for (int j = 0; j < count; j++) {
                vec2 p = project(centres[j]);
                invalid += !isfinite(p.x + p.y);
                inside += p.x >= 0 && p.x < 480 && p.y >= 0 && p.y < 480;
            }
            clipped += count != 1489 || inside * 10 < count * 9;
        }
        unsettled += !(ragdoll_settled(&dog) > 0);
        tilted += !(v3_len(dog.rot[0]) < .01f);
        wrong_gravity += !(v3_len(dog.p) < .5f && ragdoll_settled(&dog) > 0);
    }
}
static void always_settles_within_6s(void) { NEAR(unsettled, 0, 0); }
static void ends_upright(void) { NEAR(tilted, 0, 0); }
static void all_launches_meet_the_deadlines(void) { NEAR(late, 0, 0); }
static void never_nan(void) { NEAR(invalid, 0, 0); }
static void stays_on_screen(void) { NEAR(clipped, 0, 0); }
static void settles_with_gravity_in_any_direction(void) { NEAR(wrong_gravity, 0, 0); }

/* A single normal impact, on a still dog, with no second wall in reach. */
static void strike(int x, int y, float speed)
{
    ragdoll_hand(&dog,true,v3(0,0,0));
    dog.p = v3(112*x, y > 0 ? 165 : y < 0 ? 0 : 80, 0);
    dog.v = v3(speed*x, speed*y, 0);
    ragdoll_step(&dog, v3(0,0,0), tick);
    ragdoll_contacts(&dog, 20, 12);
    count = 0;
    ragdoll_add(NULL, &dog, 20, 12, 0, 0, (vec2){0});
}

static void chips_start_at_the_edge_she_hit(void)
{
    for (int k = 0; k < 4; k++) {
        int x = k == 0 ? -1 : k == 1, y = k == 2 ? -1 : k == 3;
        ragdoll_pose(&dog, &neutral);
        strike(x,y,780);
        CHECK(count == dog.n + 14);
        vec2 at = project(centres[dog.n]);
        if (x) NEAR(at.x, 240 + 240*x, .1);
        else NEAR(at.y, 240 - 240*y, .1);
        float far = 0;
        for (int j = dog.n; j < count; j++) {
            int i = ragdoll_hits(&dog)->chip[j-dog.n].block;
            vec2 p = project(centres[i]);
            far = fmaxf(far, hypotf(p.x-at.x,p.y-at.y));
            CHECK(!memcmp(&colours[j], &colours[i], sizeof(rgb_t)));
            CHECK(scales[j] >= scales[i]*.69f && scales[j] <= scales[i]*1.16f);
            NEAR(project(centres[j]).x, at.x, .01);
            NEAR(project(centres[j]).y, at.y, .01);
        }
        int closer = 0;
        for (int i = 0; i < dog.n; i++) {
            vec2 p = project(centres[i]);
            closer += hypotf(p.x-at.x,p.y-at.y) < far - .5f;
        }
        CHECK(closer < 14);
        ragdoll_step(&dog, down, .05f);
        count = 0;
        ragdoll_add(NULL, &dog, 20, 12, 0, 0, (vec2){0});
        for (int j = dog.n; j < count; j++) {
            vec2 p = project(centres[j]);
            CHECK((at.x-p.x)*x + (p.y-at.y)*y > 0);
        }
    }
}

static void chips_come_home(void)
{
    ragdoll_pose(&dog, &neutral);
    strike(1,0,500);
    int n = count;
    CHECK(n > dog.n + 5 && n < dog.n + 14);
    for (int k = 1; k <= 42; k++) {
        ragdoll_step(&dog, down, tick);
        count = 0;
        ragdoll_add(NULL, &dog, -15, 9, 0, 0, (vec2){0});
        CHECK(count == (k < 42 ? n : dog.n));
        for (int i = dog.n; i < count; i++) {
            int block = ragdoll_hits(&dog)->chip[i-dog.n].block;
            float d = v3_len(v3_sub(centres[i], centres[block]));
            if (k == 15) CHECK(d > 10);
            if (k == 41) CHECK(d < 2);
        }
    }
}

static void never_more_than_28(void)
{
    ragdoll_pose(&dog, &neutral);
    for (int k = 0; k < 8; k++) {
        strike(k%2 ? 1 : -1,0,780);
        CHECK(count == dog.n + (k ? 28 : 14));
        for (int j = 0; j < count-dog.n; j++) CHECK(ragdoll_hits(&dog)->chip[j].age <= tick);
    }
}

static void corner_chips_fly_inwards(void)
{
    /* A hit beside a corner must not throw half the fan off the adjacent edge. */
    hits_t h = {0};
    hit_point_t near[14] = {{0,4}};
    hits_start(&h,-1,0,780,near,14,43);
    for (int i = 0; i < h.chips; i++) {
        const chip_t *c = &h.chip[i];
        CHECK(c->from.x + c->travel.x > -240);
        CHECK(c->from.y + c->travel.y < 240);
    }
}

static void a_soft_touch_does_nothing(void)
{
    hits_t *h = ragdoll_hits(&dog);
    ragdoll_pose(&dog, &neutral);
    strike(1,0,140);
    CHECK(!ragdoll_impact(&dog) && !h->chips);
    ragdoll_pose(&dog, &neutral);
    strike(1,0,141);
    CHECK(ragdoll_impact(&dog) > 0 && h->chips == 5);
    ragdoll_pose(&dog, &neutral);
    ragdoll_hand(&dog,true,v3(0,0,0));
    dog.p.z = 60;
    dog.v.z = 500;
    ragdoll_step(&dog, down, tick);
    CHECK(!ragdoll_contacts(&dog, 0, 6));  /* depth alone is not a screen edge */
    CHECK(ragdoll_impact(&dog) > 0 && !h->chips);
}

int main(void)
{
    size_t bytes;
    uint8_t *data = slurp(TEST_DATA "/blocks.bin", &bytes);
    if (ragdoll_size() >= 160 * 1024 || !ragdoll_init(&dog, data, bytes, 42)) return 1;
    free(data);
    faces = cubelist_init(malloc(cubelist_size(3 * BLOCKS_MAX)), 3 * BLOCKS_MAX);
    RUN(pose_round_trip);
    RUN(neutral_blocks_match_the_model);
    RUN(push_ends_on_the_sprite);
    RUN(reveal_one_draws_nothing);
    RUN(launch_during_assembly_is_safe);
    RUN(a_gentle_shake_lifts_her_even_during_the_squash);
    RUN(thrown_the_way_the_hand_threw);
    RUN(she_flies_from_wall_to_wall);
    RUN(shaking_makes_her_limp_and_keeps_her_so);
    RUN(she_is_up_1_1_s_after_the_hand_stops);
    RUN(limp_again_without_a_jump);
    RUN(the_toe_hops_twice);
    RUN(interrupted_last_block);
    RUN(gathering_stays_on_screen);
    RUN(launch_from_a_posed_state_settles);
    launches();
    RUN(chips_start_at_the_edge_she_hit);
    RUN(chips_come_home);
    RUN(never_more_than_28);
    RUN(all_launches_meet_the_deadlines);
    RUN(a_soft_touch_does_nothing);
    RUN(corner_chips_fly_inwards);
    RUN(always_settles_within_6s);
    RUN(ends_upright);
    RUN(never_nan);
    RUN(stays_on_screen);
    RUN(settles_with_gravity_in_any_direction);
    free(faces);
    DONE();
}
