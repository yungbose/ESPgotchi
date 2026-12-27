#include <math.h>
#include <string.h>
#include "visit.h"

#define LAND .78f       /* share of COME's pictures at which her paws meet the glass */
#define LIFT .12f       /* and of BACK's at which they let go */
#define LOOK_S 1.7f
#define WIPED .15f      /* of the lick is left: one pass of a finger leaves a fifth, so this takes a second here and there */
#define STAY_S 6.f      /* the longest one look lasts while she is wiped */
#define LATELY_S .5f    /* a finger lifted for less than this is still wiping */

void near_unpack(const int16_t *in, near_t *out)
{
    out->tongue = (wet_tongue_t){{in[0], in[1]}, in[2], in[3], in[4] * .001f, in[5] * .001f};
    for (int i = 0; i < 2; i++) out->paw[i] = (near_paw_t){{in[6 + 4 * i], in[7 + 4 * i]}, in[8 + 4 * i], in[9 + 4 * i] * .001f};
    out->breath = (vec2){in[14], in[15]};
    out->breath_r = in[16];
    out->breath_amount = in[17] * .001f;
    out->nose = (vec2){in[18], in[19]};
}

static vec2 mix2(vec2 a, vec2 b, float t) { return (vec2){mixf(a.x, b.x, t), mixf(a.y, b.y, t)}; }

near_t near_mix(const near_t *a, const near_t *b, float t)
{
    near_t x = *a, y = *b, m;
    /* What is not touching has no place of its own: it takes the other end's, and keeps its pressure of 0. */
    if (!x.tongue.press) { x.tongue = y.tongue; x.tongue.press = 0; }
    else if (!y.tongue.press) { y.tongue = x.tongue; y.tongue.press = 0; }
    for (int i = 0; i < 2; i++) {
        if (!x.paw[i].press) { x.paw[i] = y.paw[i]; x.paw[i].press = 0; }
        else if (!y.paw[i].press) { y.paw[i] = x.paw[i]; y.paw[i].press = 0; }
        m.paw[i] = (near_paw_t){mix2(x.paw[i].at, y.paw[i].at, t), mixf(x.paw[i].r, y.paw[i].r, t), mixf(x.paw[i].press, y.paw[i].press, t)};
    }
    if (!x.breath_amount) { x.breath = y.breath; x.breath_r = y.breath_r; }
    else if (!y.breath_amount) { y.breath = x.breath; y.breath_r = x.breath_r; }
    float turn = y.tongue.dir - x.tongue.dir;
    turn -= 6.2831853f * roundf(turn * .15915494f);
    m.tongue = (wet_tongue_t){mix2(x.tongue.at, y.tongue.at, t), mixf(x.tongue.half, y.tongue.half, t), mixf(x.tongue.deep, y.tongue.deep, t),
                              x.tongue.dir + turn * t, mixf(x.tongue.press, y.tongue.press, t)};
    m.breath = mix2(x.breath, y.breath, t);
    m.nose = mix2(x.nose, y.nose, t);
    m.breath_r = mixf(x.breath_r, y.breath_r, t);
    m.breath_amount = mixf(x.breath_amount, y.breath_amount, t);
    return m;
}

void visit_init(visit_t *v, const int frames[NEAR_CLIPS], float fps)
{
    *v = (visit_t){.fps = fps};
    memcpy(v->frames, frames, sizeof v->frames);
    if (frames[NEAR_LICK] >= 48) v->repeat_from = 12;
}

void visit_start(visit_t *v)
{
    v->on = true;
    v->clip = NEAR_COME;
    v->t = v->dwell = 0;
    v->licks = v->again = 0;
    v->leave = v->landed = v->off = v->over = v->full = false;
    v->unwiped = 1;
}

void visit_leave(visit_t *v) { v->leave = true; }

void visit_step(visit_t *v, float left, bool wiping, float dt)
{
    v->landed = v->off = v->over = false;
    if (!v->on) return;
    v->unwiped = wiping ? 0 : v->unwiped + dt;
    if (v->clip == NEAR_LOOK && !v->leave) {
        if (left > .5f) v->full = true;
        else if (left < WIPED && v->full) {
            v->full = false;
            if (!v->again && v->unwiped <= LATELY_S) v->again = v->licks = 1;    /* wiped off, not dried */
        }
    }
    while (dt > 0) {
        const int n = v->frames[v->clip];
        const float was = v->t * v->fps;
        int end = n;
        float speed = 1;
        if (v->clip == NEAR_LICK) {
            if (!v->repeat_from) speed = .9f;
            else if (v->leave) {
                if (was < v->repeat_from - .001f) speed = -2;
                else if (was < 37 - .001f) end = 37;   /* finish the stroke, then hurry through the stare */
                else speed = 2;
            }
        } else if (v->leave && (v->clip == NEAR_SNIFF || (v->clip == NEAR_COME && was < LAND * n))) speed = -2;
        else if (v->leave && v->clip == NEAR_LOOK) speed = 2;
        v->t += speed * dt;
        const float at = v->t * v->fps;
        if (v->clip == NEAR_COME && was < LAND * n && at >= LAND * n) v->landed = true;
        if (v->clip == NEAR_BACK && was < LIFT * n && at >= LIFT * n) v->off = true;
        if (v->clip == NEAR_LOOK) v->dwell += dt;
        if (speed < 0 ? at > .001f : at < end - .001f) return;
        if (v->clip == NEAR_BACK || (v->clip == NEAR_COME && speed < 0)) {
            v->on = false;
            v->over = true;
            return;
        }
        /* Spend the rest of this tick at the new speed. Even that fraction can cross LIFT. */
        dt = fmaxf(0, (at - (speed < 0 ? 0 : end)) / (speed * v->fps));
        if (end < n) { v->t = end / v->fps; continue; }
        v->t = 0;
        if (v->clip == NEAR_LOOK) v->dwell -= dt;
        if (v->leave) { v->clip = NEAR_BACK; v->licks = 0; }
        else if (v->clip == NEAR_COME) v->clip = NEAR_SNIFF;
        else if (v->clip == NEAR_SNIFF) { v->clip = NEAR_LICK; v->licks = 1; }
        else if (v->clip == NEAR_LICK) {
            v->licks = 0; v->clip = NEAR_LOOK; v->dwell = 0; v->full = left > .5f;
        } else if (v->licks) { v->clip = NEAR_LICK; v->t = v->repeat_from / v->fps; }
        else if (v->dwell + .0001f >= (v->unwiped <= LATELY_S ? STAY_S : LOOK_S)) v->clip = NEAR_BACK;   /* she stays between two swipes */
    }
}

float visit_frame(const visit_t *v)
{
    float f = v->t * v->fps;
    /* Adding seconds can leave a whole picture a few millionths short of its index. */
    if (ceilf(f) - f < .0001f) f = ceilf(f);
    return clampf(f, 0, v->frames[v->clip] - 1);
}
