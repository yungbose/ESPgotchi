#include "test.h"
#include <pthread.h>
#include "../components/lebu_core/src/hair.c"

static const vec2 zero = {0}, origin = {240, 446}, unit = {1, 1};
static const lean_t rest = {0};
static uint16_t pixels[480 * 480], whole[480 * 480];
static const surf_t screen = {pixels, 480, 480, 0, 480};
static hair_t *hair;

static void hair_returns_to_rest_within_3s(void)
{
    hair_rest(hair);
    hair_stroke(hair, (vec2){240, 330}, (vec2){12, -6}, 0, 6, &rest);
    hair_step(hair, 1.f/60);
    CHECK(hair_prepare(hair, 0, 6, &rest, 3000) > 0);
    for (int i = 1; i < 180; i++) hair_step(hair, 1.f/60);
    CHECK(hair_prepare(hair, 0, 6, &rest, 3000) == 0);
    CHECK(hair->nawake == 0);
}

static void segment_lengths_never_change(void)
{
    for (int i = 0; i < hair->count; i++) {
        const guide_t *g = &hair->guide[i];
        float length = hair->strand[i].len;
        for (int j = -1; j <= 1; j++) {
            vec3 q[4];
            bend(g, v3(.7f*j*length, .6f*j*length, .2f*length), q);
            for (int k = 0; k < 3; k++) {
                float original = v3_len(v3_sub(g->p[k+1], g->p[k]));
                NEAR(v3_len(v3_sub(q[k+1], q[k])), original, .02f*original);
            }
        }
    }
}

static void untouched_hair_draws_nothing(void)
{
    hair_rest(hair);
    hair_step(hair, 1.f/60);
    CHECK(hair_prepare(hair, 0, 6, &rest, 3000) == 0);
    memset(pixels, 0, sizeof pixels);
    hair_draw(&screen, hair, origin, zero, unit);
    for (int i = 0; i < 480*480; i++) CHECK(!pixels[i]);
}

static void stroke_moves_hair_under_the_finger_only(void)
{
    hair_rest(hair);
    vec2 at = {215, 325};
    hair_stroke(hair, at, (vec2){9, 4}, 12, 14, &rest);
    hair_step(hair, 1.f/60);
    mat3 cam = cam_matrix(12, 14);
    int moved = 0;
    for (int i = 0; i < hair->count; i++) {
        const strand_t *s = &hair->strand[i];
        vec2 p = project(mat3_mul(&cam, model_px(hair->guide[i].p[1])));
        bool near = hypotf(p.x-at.x, p.y-at.y) < 44;
        bool towards = s->n.z*cosf(12*RAD) + s->n.x*sinf(12*RAD) > .12f;
        CHECK((v3_len(s->o) > 0) == (near && towards));
        moved += v3_len(s->o) > 0;
    }
    CHECK(moved > 0 && moved == hair->nawake && moved < hair->count);
}

/* Ear fringe drawn over the rendered ear looked like flat slabs. It moves as part of the picture instead. */
static void nothing_is_drawn_over_the_ears(void)
{
    const lean_t none = {.since = 9};
    hair_rest(hair);
    for (int i = 0; i < 40; i++) {
        hair_stroke(hair, (vec2){120 + i*6, 170}, (vec2){6, 0}, 0, LEBU_PITCH, &none);
        hair_step(hair, 1.f/60);
    }
    CHECK(hair->nawake > 0);
    for (int i = 0; i < hair->nawake; i++) CHECK(hair->strand[hair->awake[i]].kind != 2);
    /* Short coat grows on the ears too. Anything rooted well out on an ear belongs to the picture. */
    for (int i = 0; i < hair->nawake; i++) {
        const vec3 root = hair->guide[hair->awake[i]].p[0];
        CHECK(!(fabsf(root.x) > 6.7f && root.y > 22.7f));
    }
}

static void lean_follows_finger_side(void)
{
    lean_t l = {0};
    for (int i = 0; i < 30; i++) lean_step(&l, false, false, 1.f/60);
    CHECK(l.on == 0);
    for (int side = -4; side <= 4; side++) {
        lean_stroke(&l, (vec2){240 + 95*side/4.f, 130}, zero);
        for (int i = 0; i < 60; i++) lean_step(&l, true, false, 1.f/60);
        CHECK(lean_side(&l) == side && lean_height(&l) == 1 && l.on == 1);
    }
    for (int i = 0; i < 12; i++) lean_step(&l, true, true, 1.f/60);
    CHECK(l.on == 0);
}

static void lean_returns_to_zero(void)
{
    lean_t l = {0};
    lean_stroke(&l, (vec2){150, 325}, (vec2){-8, 6});
    for (int i = 0; i < 9; i++) lean_step(&l, false, false, 1.f/60);
    CHECK(l.on > .9f && l.x < 0 && l.y < 0 && l.squash > 0);
    for (int i = 0; i < 180; i++) lean_step(&l, false, false, 1.f/60);
    CHECK(l.on == 0 && lean_side(&l) == 0 && lean_height(&l) == 0);
    NEAR(l.x, 0, .001); NEAR(l.y, 0, .001); NEAR(l.squash, 0, .001);
}

static void carry_at_rest_changes_nothing(void)
{
    vec3 p = {4, 22, 3};
    vec3 q = lean_carry(&rest, p);
    CHECK(p.x == q.x && p.y == q.y && p.z == q.z);
}

/* Independent x, y, z rotations about a pivot, for side 4 and height 0. */
static void carry_matches_blender(void)
{
    /* Expected values printed by the prototype's own carry() with u = 1, h = 0. */
    lean_t l = {.x=1, .on=1, .gx=1};
    const vec3 in[] = {{0, 22, 0}, {3, 20, 5}}, want[] = {{3.879f, 21.496f, .611f}, {7.664f, 18.055f, 4.051f}};
    for (int i = 0; i < 2; i++) {
        NEAR(v3_len(v3_sub(lean_carry(&l, in[i]), want[i])), 0, .002);
        lean_step(&l, true, false, 1.f/60);
    }
}

static void bib_hair_never_crosses_her_chin(void)
{
    /* Same white tuft, first directly behind her chin, then well to the side. */
    int16_t data[] = {1, 0,1300,650, 0,1400,650, 0,1500,650, 0,1600,650, 0,0,1000, 1,240,232,222};
    hair_t *h = malloc(hair_size(1));
    for (int pass = 0; pass < 2; pass++) {
        for (int j = 0; j < 4; j++) data[1+3*j] = pass*650;
        CHECK(hair_init(h, data, sizeof data, 7));
        vec2 at = project(model_px(v3(pass*6.5f, 14, 6.5f)));
        hair_stroke(h, at, (vec2){0, -60}, 0, 0, &rest);
        hair_step(h, 1.f/60);
        CHECK(h->strand[0].o.y > .09f*3);
        CHECK(hair_prepare(h, 0, 0, &rest, 21) == pass*21);
    }
    free(h);
}

static void budget_keeps_the_most_bent_tuft_whole(void)
{
    int16_t data[] = {2,
        -500,900,0, -500,1000,0, -500,1100,0, -500,1200,0, 0,0,1000, 1,240,232,222,
         500,900,0,  500,1000,0,  500,1100,0,  500,1200,0, 0,0,1000, 1,240,232,222};
    hair_t *h = malloc(hair_size(2));
    CHECK(!hair_init(h, data, sizeof data-1, 7));
    CHECK(hair_init(h, data, sizeof data, 7));
    hair_stroke(h, project(model_px(v3(-5,10,0))), (vec2){12,0}, 0, 0, &rest);
    hair_stroke(h, project(model_px(v3(5,10,0))), (vec2){30,0}, 0, 0, &rest);
    hair_step(h, 1.f/60);
    CHECK(hair_prepare(h, 0, 0, &rest, 42) == 42);
    CHECK(hair_prepare(h, 0, 0, &rest, 20) == 0);
    CHECK(hair_prepare(h, 0, 0, &rest, 41) == 21);
    memset(pixels, 0, sizeof pixels);
    hair_draw(&screen, h, origin, (vec2){.25f,0}, (vec2){.5f,1});
    int drawn = 0;
    for (int i = 0; i < 480*480; i++) if (pixels[i]) {
        CHECK(i%480 >= 285 && i%480 <= 325);
        drawn++;
    }
    CHECK(drawn > 0);
    free(h);
}

static void two_bands_equal_one_pass(void)
{
    hair_rest(hair);
    for (int y = 100; y < 400; y += 50)
        hair_stroke(hair, (vec2){240, y}, (vec2){5, 22}, 0, 6, &rest);
    hair_step(hair, 1.f/60);
    CHECK(hair_prepare(hair, 0, 6, &rest, 12000) > 0);
    vec2 shear = {.035f, 0}, scale = {1.02f, .96f};
    memset(pixels, 0, sizeof pixels);
    hair_draw(&screen, hair, origin, shear, scale);
    memcpy(whole, pixels, sizeof pixels);
    for (int split = 130; split < 415; split++) {
        surf_t top = screen, bottom = screen;
        top.y1 = bottom.y0 = split;
        memset(pixels, 0, sizeof pixels);
        hair_draw(&bottom, hair, origin, shear, scale);
        hair_draw(&top, hair, origin, shear, scale);
        CHECK(!memcmp(whole, pixels, sizeof pixels));
    }
}

static void soft_edges_match_raster(void)
{
    /* Compare isolated strokes in both directions with the shared rasteriser. */
    surf_t reference = {whole, 480, 480, 0, 480};
    memset(pixels, 0, sizeof pixels);
    memset(whole, 0, sizeof whole);
    for (int i = 0; i < 45; i++) {
        vec2 a = {30.2f + 80*(i%6), 30.9f + 55*(i/6)};
        vec2 b = {a.x + 22*cosf(i*.7f), a.y + 22*sinf(i*.7f)};
        float width = 1.9f - (i%3)*.45f;
        ras_blend_line(&reference, a, b, width, 0xffffff99u);
        draw_segment(&screen, a, b, width, 0xffff, 4915);
    }
    int drawn = 0;
    for (int i = 0; i < 480*480; i++) {
        int a = pixels[i], b = whole[i];
        CHECK(abs((a >> 11) - (b >> 11)) <= 1 && abs((a >> 5 & 63) - (b >> 5 & 63)) <= 2);
        drawn += b != 0;
    }
    CHECK(drawn > 500);
}

static void never_nan(void)
{
    hair_rest(hair);
    lean_t l = {0};
    for (int i = 0; i < 100; i++) {
        vec2 at = {140+i*31%200, 100+i*83%300}, delta = {i%2 ? 480 : -480, i%3 ? -460 : 460};
        lean_stroke(&l, at, delta);
        lean_step(&l, true, false, .05f);
        CHECK(isfinite(l.x) && isfinite(l.y) && isfinite(l.squash));
        hair_stroke(hair, at, delta, 24, 14, &l);
        hair_step(hair, .05f);
        hair_prepare(hair, 24, 14, &l, 3000);
        for (int j = 0; j < hair->count; j++) {
            const strand_t *s = &hair->strand[j];
            CHECK(v3_len(s->o) <= .951f*s->len && isfinite(v3_len(s->u)));
        }
    }
}

static int jobs;
static void (*work)(void *, int);
static void *other_half(void *ctx)
{
    work(ctx, 1);
    return NULL;
}

static void both(void (*fn)(void *, int), void *ctx)
{
    pthread_t thread;
    jobs++;
    work = fn;
    if (pthread_create(&thread, NULL, other_half, ctx)) abort();
    fn(ctx, 0);
    if (pthread_join(thread, NULL)) abort();
}

static hair_t *second_coat(void)
{
    size_t bytes;
    uint8_t *data = slurp(TEST_DATA "/hair.bin", &bytes);
    hair_t *h = malloc(hair_size(hair->count));
    if (!hair_init(h, data, bytes, 123)) abort();
    free(data);
    return h;
}

/* The strongest bend is behind the chin, in the first worker's share.
 * Keep the second worker's paths and fetch one more visible tuft. */
static void hidden_winner_does_not_waste_a_slot(void)
{
    int16_t data[1 + 4*19] = {4};
    for (int i = 0; i < 4; i++) {
        int16_t *v = data + 1 + i*19;
        for (int j = 0; j < 4; j++) {
            v[3*j] = 0;
            v[3*j+1] = (i ? 600 : 1300) + 100*j;
            v[3*j+2] = 650;
        }
        v[14] = 1000;
        v[16] = 200;
    }
    hair_t *h = malloc(hair_size(4));
    CHECK(hair_init(h, data, sizeof data, 7));
    hair_set_both(h, both);
    hair_stroke(h, project(model_px(v3(0, 14, 6.5f))), (vec2){50, 0}, 0, 0, &rest);
    hair_stroke(h, project(model_px(v3(0, 7, 6.5f))), (vec2){20, 0}, 0, 0, &rest);
    CHECK(hair_frame(h, 1.f/60, 0, 0, &rest, 3*LINES) == 3*LINES);
    CHECK(h->part[0].ntufts == 1 && h->part[1].ntufts == 1);
    for (int i = 0; i < 3; i++) CHECK(h->tufts[i].path[0].xy[1] > 300*16);
    free(h);
}

static void two_cores_give_the_same_hair(void)
{
    hair_t *other = second_coat();
    CHECK((uintptr_t)&other->part[1] % 64 == 0);
    CHECK((uintptr_t)&other->strand[other->split] % 64 == 0);
    CHECK((uintptr_t)&other->heap[other->split] % 64 == 0);
    CHECK((uintptr_t)other->centre % 64 == 0);
    CHECK((uintptr_t)&other->tufts[2] % 64 == 0);
    hair_set_both(other, both);
    hair_rest(hair);
    lean_t l = {0};
    jobs = 0;
    int full = 0;
    for (int f = 0; f < 60; f++) {
        vec2 at = {190 + f*13%100, 140 + f*29%240}, delta = {13, 29};
        float yaw = f%13 - 6, dt = f%2 ? .05f : 1.f/60;
        if (f < 40) {
            hair_stroke(hair, at, delta, yaw, 6, &l);
            hair_stroke(other, at, delta, yaw, 6, &l);
            lean_stroke(&l, at, delta);
        }
        lean_step(&l, f < 40, false, dt);
        int before = jobs;
        int lines = hair_frame(hair, dt, yaw, 6, &l, 3600);
        CHECK(hair_frame(other, dt, yaw, 6, &l, 3600) == lines);
        if (lines == 3591) {
            CHECK(jobs >= before + 2);    /* springs and paths */
            full++;
        }
        CHECK(other->nawake == hair->nawake);
        CHECK(!memcmp(hair->awake, other->awake, hair->nawake * sizeof *hair->awake));
        for (int i = 0; i < hair->count; i++) {
            CHECK(!memcmp(&hair->strand[i].o, &other->strand[i].o, sizeof(vec3)));
            CHECK(!memcmp(&hair->strand[i].u, &other->strand[i].u, sizeof(vec3)));
        }
        CHECK(!memcmp(hair->box, other->box, sizeof hair->box));
        CHECK(!memcmp(hair->tufts, other->tufts, lines/LINES * sizeof(tuft_t)));
        memset(pixels, 0, sizeof pixels);
        hair_draw(&screen, hair, origin, zero, unit);
        memcpy(whole, pixels, sizeof pixels);
        memset(pixels, 0, sizeof pixels);
        hair_draw(&screen, other, origin, zero, unit);
        CHECK(!memcmp(whole, pixels, sizeof pixels));
    }
    CHECK(full > 0);
    free(other);
}

/* Reference brush from before the fast rejection pass. */
static void old_stroke(hair_t *h, vec2 at, vec2 delta, float yaw, float pitch, const lean_t *lean)
{
    mat3 cam = cam_matrix(yaw, pitch);
    view_t view = directions(yaw, lean);
    float part = 2.6f * fminf(1, sqrtf(delta.x*delta.x + delta.y*delta.y) / 3);
    float c = fcos(yaw*RAD), sn = fsin(yaw*RAD);
    for (int i = 0; i < h->count; i++) {
        strand_t *s = &h->strand[i];
        if (s->ear || !faces(s, view)) continue;
        vec3 m = lean_carry(lean, h->guide[i].p[1]);
        vec3 p = mat3_mul(&cam, model_px(m));
        float z = 1 - p.z * (1 / LEBU_FOCAL);
        float x = (240 - at.x)*z + p.x, y = (240 - at.y)*z - p.y;
        float d2 = x*x + y*y;
        if (d2 >= 44*44*z*z) continue;
        float scale = 1 / z, d = sqrtf(d2) * scale;
        float w = fmaxf(0, 1 - d * (1.f/44));
        w = sqrtf(w * sqrtf(w));
        float gain = (16 / LEBU_Q) * fminf(1.6f, .5f + s->len * .35f) * w;
        float spread = part * w * scale / (d + 6);
        float fx = delta.x * gain + x * spread, fy = -delta.y * gain - y * spread, fz = 1.2f * w;
        if (m.y < 15.8f && fy > 0) fy *= .3f;
        s->u = v3_add(s->u, v3(c*fx + sn*fz, fy, c*fz - sn*fx));
        s->awake = s->brushed = true;
    }
}

/* Original tick, independent of the new awake lists and frame integration. */
static void old_tick(hair_t *h, float dt)
{
    for (int i = 0; i < h->count; i++) {
        strand_t *s = &h->strand[i];
        if (!s->awake) continue;
        float k = s->len > 3 ? 46 : 95;
        s->u = v3_sub(v3_scale(s->u, 1 - 6.5f*dt), v3_scale(s->o, k*dt));
        s->o = v3_add(s->o, v3_scale(s->u, dt));
        float m2 = v3_dot(s->o, s->o), d = v3_dot(s->o, s->n), limit = s->len * .95f;
        if (d < 0) s->o = v3_sub(s->o, v3_scale(s->n, .8f*d));
        if (m2 > limit*limit) s->o = v3_scale(s->o, limit / sqrtf(m2));
        float quiet = s->len * .01f;
        if (!s->brushed && m2 < quiet*quiet && v3_dot(s->u, s->u) < 46*quiet*quiet) {
            s->awake = false;
            s->o = s->u = v3(0, 0, 0);
        }
        s->brushed = false;
    }
}

static void one_long_step_ends_where_two_short_ones_do(void)
{
    const int rates[] = {60, 30, 20};
    const mat3 cam = cam_matrix(0, 6);
    for (int r = 0; r < 3; r++) {
        hair_t *old = second_coat();
        hair_rest(hair);
        int hz = rates[r];
        float dt = 1.f/hz;
        lean_t lean = {.sides = 7, .heights = 2};
        for (int f = 0; f < hz*2; f++) {
            if (f < hz) {
                vec2 at = {180 + 120*f*dt, 135 + 270*f*dt}, delta = {120*dt, 270*dt};
                lean_stroke(&lean, at, delta);
                hair_stroke(hair, at, delta, 0, 6, &lean);
                old_stroke(old, at, delta, 0, 6, &lean);
            }
            lean_step(&lean, f < hz, false, dt);
            if (hz == 20) { old_tick(old, dt/2); old_tick(old, dt/2); }
            else old_tick(old, dt);
            hair_frame(hair, dt, 0, 6, &lean, 3600);
            float error = 0, screen_error = 0;
            int moved = 0;
            for (int i = 0; i < hair->count; i++) {
                if (!old->strand[i].awake && !hair->strand[i].awake) continue;
                error += LEBU_Q * v3_len(v3_sub(hair->strand[i].o, old->strand[i].o));
                const guide_t *g = &hair->guide[i];
                vec3 q[4], ref[4];
                bend(g, hair->strand[i].o, q);
                bend(g, old->strand[i].o, ref);
                vec3 carry = v3_sub(lean_carry(&lean, g->p[3]), g->p[3]);
                vec2 a = project(mat3_mul(&cam, model_px(v3_add(q[3], carry))));
                vec2 b = project(mat3_mul(&cam, model_px(v3_add(ref[3], carry))));
                screen_error += hypotf(a.x - b.x, a.y - b.y);
                moved++;
            }
            CHECK(moved > 0 && error <= .5f*moved && screen_error <= .5f*moved);
        }
        free(old);
    }
}

static void hairs_at_rest_cost_nothing(void)
{
    hair_rest(hair);
    hair_set_both(hair, both);
    jobs = 0;
    CHECK(hair_frame(hair, .05f, 0, 6, &rest, 3600) == 0);
    CHECK(!jobs && !hair->touched);
    hair_stroke(hair, (vec2){240, 330}, (vec2){12, -6}, 0, 6, &rest);
    CHECK(hair->nawake > 0 && hair->nawake < hair->count);
    for (int f = 0; f < 60; f++) {
        int active = hair->nawake;
        hair_frame(hair, .05f, 0, 6, &rest, 3600);
        CHECK(hair->touched == active);
    }
    CHECK(!hair->touched && !hair->nawake);
    hair_set_both(hair, NULL);
}

int main(void)
{
    size_t bytes;
    uint8_t *data = slurp(TEST_DATA "/hair.bin", &bytes);
    hair = malloc(hair_size(4034));
    if (!hair_init(hair, data, bytes, 123) || hair->count != 4034) return 1;
    RUN(hair_returns_to_rest_within_3s); RUN(segment_lengths_never_change);
    RUN(untouched_hair_draws_nothing); RUN(stroke_moves_hair_under_the_finger_only);
    RUN(nothing_is_drawn_over_the_ears); RUN(lean_follows_finger_side); RUN(lean_returns_to_zero);
    RUN(carry_at_rest_changes_nothing); RUN(carry_matches_blender); RUN(bib_hair_never_crosses_her_chin);
    RUN(budget_keeps_the_most_bent_tuft_whole); RUN(two_bands_equal_one_pass); RUN(soft_edges_match_raster);
    RUN(never_nan);
    RUN(two_cores_give_the_same_hair);
    RUN(hidden_winner_does_not_waste_a_slot);
    RUN(one_long_step_ends_where_two_short_ones_do);
    RUN(hairs_at_rest_cost_nothing);
    free(hair); free(data);
    DONE();
}
