#include "../include/demo.h"
#include "../include/visit.h"

typedef enum { IDLE, SWAY, JERK, SHAKE, TAP, TAP2, RUB_OVER, HOLD, VOICE, DARK, ROUND, OFFER, WIPE, TIP } act_t;
/* until: go on only once she is in this state with nothing playing. For touches (x,y) to (u,v) is the path. */
typedef struct { act_t act; float secs; lebu_state_t until; float x, y, u, v, k; } step_t;
static const step_t SCRIPT[] = {
    /* A little LCD pet, shaken out of her LCD. */
    {SWAY, 2.4f, LEBU_PIXEL, .8f, .5f, 0, 0, 2.6f},
    {SHAKE, .1f, LEBU_SPILL, .8f, 0, 0, 0, 0},
    {JERK, 5.f, LEBU_SPILL, 1.25f, 0, 0, 0, 1.8f},          /* rattles her about in the LCD, then pours her out and round */
    {SHAKE, 2.9f, LEBU_FREE, .8f, 0, 0, 0, 0},             /* a second to gather, .3 to snap, 1.6 limp */
    {IDLE, 3.2f, LEBU_FREE, 0, 0, 0, 0, 0},                 /* and is not sure what to make of it */
    /* Getting to know her. */
    {SWAY, 3.0f, LEBU_FREE, .9f, .5f, 0, 0, 2.1f},
    {RUB_OVER, 2.2f, LEBU_FREE, 195, 165, 285, 180, 5.f},   /* the top of her head */
    {RUB_OVER, 1.6f, LEBU_FREE, 150, 230, 190, 330, 4.f},   /* her cheek and side */
    {IDLE, .4f, LEBU_FREE, 0, 0, 0, 0, 0},
    {VOICE, .1f, LEBU_FREE, 0, 0, 0, 0, 0},
    {ROUND, 2.6f, LEBU_FREE, 0, 0, 0, 0, 0},                /* a finger goes round her, and she follows it */
    {TAP, .3f, LEBU_FREE, 240, 240, 0, 0, 0},               /* nose: a sneeze on the glass */
    {IDLE, .8f, LEBU_FREE, 0, 0, 0, 0, 0},                 /* let the mist clear */
    {TAP2, .5f, LEBU_FREE, 40, 300, 0, 0, 0},               /* beside her twice: treat */
    /* To the glass. */
    {OFFER, 1.0f, LEBU_FREE, 240, 40, 0, 0, 0},
    {WIPE, .6f, LEBU_FREE, 110, 300, 375, 235, 0},          /* smears it */
    {WIPE, .6f, LEBU_FREE, 375, 235, 110, 300, 0},          /* and wipes it clean */
    {IDLE, .1f, LEBU_FREE, 0, 0, 0, 0, 0},
    {IDLE, 1.5f, LEBU_FREE, 0, 0, 0, 0, 0},                /* see the drips after she sits back down */
    /* Over the edge. */
    {TIP, 7.2f, LEBU_FREE, 0, 0, 0, 0, 0},
    {TAP2, .5f, LEBU_FREE, 372, 300, 0, 0, 0},              /* tail twice: spin */
    {IDLE, 1.4f, LEBU_FREE, 0, 0, 0, 0, 0},
    /* Back in the warm. */
    {TAP, .3f, LEBU_FREE, 330, 130, 0, 0, 0},               /* one ear, then the other */
    {TAP, .3f, LEBU_FREE, 150, 130, 0, 0, 0},
    {TAP, .3f, LEBU_FREE, 270, 458, 0, 0, 0},               /* paw */
    {RUB_OVER, 2.4f, LEBU_FREE, 208, 320, 272, 372, 9.f},   /* chest and belly: over she goes */
    {RUB_OVER, 1.8f, LEBU_FREE, 200, 370, 290, 390, 5.f},
    {IDLE, 4.6f, LEBU_FREE, 0, 0, 0, 0, 0},                 /* she rolls back up by herself */
    {DARK, 2.3f, LEBU_FREE, 0, 0, 0, 0, 0},                 /* droops, and curls up to sleep */
    {IDLE, 5.0f, LEBU_FREE, 0, 0, 0, 0, 0},                 /* breathing on the glass */
    {VOICE, .1f, LEBU_FREE, 0, 0, 0, 0, 0},                 /* and wakes */
    /* Once more, and home. */
    {SHAKE, 1.5f, LEBU_BLOCKS, .75f, 0, 0, 0, 0},
    {IDLE, .1f, LEBU_FREE, 0, 0, 0, 0, 0},
    {IDLE, 3.5f, LEBU_FREE, 0, 0, 0, 0, 0},
    {HOLD, 2.1f, LEBU_PIXEL, 240, 330, 0, 0, 0},
};
enum { STEPS = sizeof SCRIPT / sizeof *SCRIPT };

void demo_start(demo_t *d) { *d = (demo_t){.on = true, .step = -1}; }

/* The device in a hand: on its side, then right over, a little swing there, and level again. Radians, positive when things
 * fall to the right. */
static float tipped(float t)
{
    const float side = 75 * RAD, over = 180 * RAD;
    if (t < 2.7f) return side * ease(t / .5f);
    if (t < 6.5f) return mixf(side, over, ease((t - 2.7f) / .6f)) + 12 * RAD * fsin((t - 3.3f) * 4.5f) * clampf(fminf(t - 3.3f, 6.5f - t) * 2, 0, 1);
    return over * (1 - ease((t - 6.5f) / .6f));
}

void demo_step(demo_t *d, lebu_input_t *in, const lebu_info_t *info, float dt)
{
    *in = (lebu_input_t){.motion.gravity = {0, -1, 0}};
    in->motion.still = true;
    if (d->step < 0) {                       /* begin in the LCD, whatever she was doing */
        if (info->state == LEBU_PIXEL) { d->step = 0; d->t = d->wait = 0; }
        else if ((d->wait -= dt) <= 0) { in->ai_short = true; d->wait = 2; }
        return;
    }
    const step_t *s = &SCRIPT[d->step];
    float t = d->t;
    if (s->act == WIPE && info->scene != 1) t = s->secs;        /* she never came, or has gone already */
    d->t += dt;
    if (t < s->secs) {
        float w = clampf(fminf(t, s->secs - t) * 4, 0, 1), a = fsin(t * s->k), p = clampf(t / .35f, 0, 1);
        in->motion.still = s->act != SWAY && s->act != JERK && s->act != SHAKE && s->act != TIP;
        switch (s->act) {
        case SWAY:
            in->motion.tilt = (vec2){s->x * a * w, s->y * fsin(t * s->k * .7f + .6f) * w};
            in->motion.gravity = v3(fsin(in->motion.tilt.x * .8f), -fcos(in->motion.tilt.x * .8f), 0);
            break;
        case JERK: {
            float roll = s->x * fsin(fmaxf(0,t-1.5f)*s->k) * w;
            in->motion.tilt.x = clampf(roll,-1,1);
            in->motion.gravity = v3(fsin(roll),-fcos(roll),0);
            in->motion.jolt = v3(.24f*a*w,.22f*fsin(t*4)*w,0);
            break;
        }
        case SHAKE: {
            if ((int)(t*2) != (int)((t-dt)*2) || t == 0) in->motion.shake = s->x;
            in->motion.shaking = true;
            int stroke = (int)(t*5);
            vec3 push = v3(stroke & 1 ? -2.8f : 2.8f,stroke & 2 ? -1.7f : 1.7f,.4f);
            in->motion.jolt = v3_scale(push,1-(t*5-stroke));
            if (t == 0 || (int)((t-dt)*5) != stroke) in->motion.swing = push;
            break;
        }
        case TAP: in->touch = (touch_t){t < .1f, s->x, s->y}; break;
        case TAP2: in->touch = (touch_t){t < .1f || (t > .22f && t < .32f), s->x, s->y}; break;
        case RUB_OVER: in->touch = (touch_t){t < s->secs - .1f, mixf(s->x, s->u, .5f - .5f * fcos(t * s->k)), mixf(s->y, s->v, .5f + .5f * fsin(t * s->k * .37f))}; break;
        case HOLD: in->touch = (touch_t){true, s->x, s->y}; break;
        case VOICE: in->voice = t == 0; break;
        case DARK: in->dark = t; break;
        case ROUND: {                        /* from her right, over her head to her left, and back */
            const float r = -1.9f * fcos(t * 2.4f);
            in->touch = (touch_t){t < s->secs - .1f, 240 + 225 * fsin(r), 240 - 232 * fcos(r)};
            break;
        }
        case OFFER: in->touch = (touch_t){t < s->secs - .1f, s->x, s->y}; break;
        case WIPE: in->touch = (touch_t){t < .42f, mixf(s->x, s->u, p), mixf(s->y, s->v, p)}; break;
        case TIP: {
            const float a = tipped(t);
            in->motion.gravity = v3(fsin(a), -fcos(a), 0);
            in->motion.tilt.x = clampf(a / (MOTION_FULL_TILT_DEG * RAD), -1, 1);
            break;
        }
        case IDLE: break;
        }
        return;
    }
    bool there = info->state == s->until && !info->busy && (info->state != LEBU_FREE || (info->reveal >= 1 && info->push <= 0));
    if (s->act == OFFER) there = !info->busy || (info->scene == 1 && info->clip == NEAR_LOOK);
    if (s->act == WIPE) there = true;
    d->wait += dt;
    if (!there && d->wait < (s->act == OFFER ? 16 : 9)) return;       /* never gets stuck: after a while it carries on */
    d->t = d->wait = 0;
    d->step = (d->step + 1) % STEPS;
}
