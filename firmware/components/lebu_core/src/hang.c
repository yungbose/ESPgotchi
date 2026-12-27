#include "hang.h"
#include <string.h>

#define SLIDE 1400.f        /* pixels per second per second, for the whole of gravity along the edge */
#define GRIP .7f            /* friction, tan 35 degrees: under that she can stop */
#define TOP_SPEED 420.f
#define BRAKE 2100.f
#define CORNER 100.f        /* where she peeks with the device right on its side */
#define REACH 128.f         /* half the LCD less its 7 px wall and 21 px inner radius */
#define SLIPS_FROM .55f     /* of the climb, played backwards: any later and she would sit up nicely before she falls */
#define SWING_W2 48.7f      /* (2 pi / .9 s) squared */
#define SWING_DAMP 5.8f

static float rnd(hang_t *h)
{
    h->seed ^= h->seed << 13; h->seed ^= h->seed >> 17; h->seed ^= h->seed << 5;
    return (h->seed >> 8) / 16777216.f;
}
void hang_init(hang_t *h, const int frames[HANG_CLIPS], float fps)
{
    memset(h, 0, sizeof *h);
    for (int i = 0; i < HANG_CLIPS; i++) h->frames[i] = (float)frames[i];
    h->fps = fps;
    h->seed = 0x2545F491;
}
void hang_drop(hang_t *h)
{
    h->state = HANG_NONE;
    h->x = h->vx = h->grip = h->angle = h->spin = h->kick = h->ready = h->scrabble = 0;
    h->caught = h->up = false;
}
int hang_clip(const hang_t *h)
{
    static const int8_t clip[] = {-1, HANG_CLIP_SKID, HANG_CLIP_CLIMB, HANG_CLIP_PEEK, HANG_CLIP_DANGLE, HANG_CLIP_CLIMB};
    return clip[h->state];
}
int hang_frame(const hang_t *h)
{
    const int c = hang_clip(h);
    return c < 0 ? 0 : (int)clampf(h->at, 0, h->frames[c] - 1);
}

static void enter(hang_t *h, hang_state_t state, float at)
{
    h->state = state;
    h->at = at;
    h->t = h->level = 0;
}
static void peek(hang_t *h)
{
    enter(h, HANG_PEEK, 0);
    h->base = h->x;
    h->vx = h->kick = 0;
}
static void climb(hang_t *h, float from)
{
    enter(h, HANG_CLIMB, from);
    h->base = h->x; h->from = from; h->vx = 0; h->back = false;
    /* A long way from the middle with only the end of the clip left, she takes it slower rather than shoot across. */
    const float left = h->frames[HANG_CLIP_CLIMB] - from, secs = left / h->fps, across = fabsf(h->x) / 420;
    h->rate = left / (secs * .62f > across ? secs * .62f : across);
}
static void slide(hang_t *h, float dt)
{
    h->x += h->vx * dt;
    if (fabsf(h->x) > REACH) { h->x = clampf(h->x, -REACH, REACH); h->vx = 0; }
}
static void loop(hang_t *h, float rate, float dt)
{
    const float n = h->frames[hang_clip(h)];
    h->at += rate * dt;
    if (h->at >= n) h->at -= n;
}

/* Down and across are the cosine and signed sine of the slope. The swing
 * still feels the actual strength of gravity along the screen. */
static void advance(hang_t *h, vec3 gravity, vec3 jolt, bool may, float dt, bool flat, float down, float across)
{
    const float side = across < 0 ? -1.f : 1.f;
    const float climbs = h->frames[HANG_CLIP_CLIMB];
    h->wait = h->wait > dt ? h->wait - dt : 0;
    h->t += dt;
    /* Level, and staying so: on its way over to the other side the device only passes through. */
    const float turned = fabsf(across * h->was_down - down * h->was_across);
    h->was_down = down; h->was_across = across;
    h->level = down > fcos(35 * RAD) && turned < 50 * RAD * dt ? h->level + dt : 0;

    if (h->state == HANG_DANGLE && h->grip < 1) {
        /* In free fall she turns towards the low side. Leave the last 20 degrees
         * and her momentum for the pendulum once her paw takes her weight. */
        const float left = (1 - h->grip) * HANG_REACH_S;
        const float turn = h->spin < 0 ? -1.f : 1.f;
        const float goal = atan2f(across, down) - turn * 20 * RAD;
        float delta = goal - h->angle;
        if (delta > 180 * RAD) delta -= 360 * RAD;
        if (delta < -180 * RAD) delta += 360 * RAD;
        const float part = left <= dt + .00001f ? 1 : dt / left;
        h->angle += delta * part;
        /* Reach a little uphill to leave room for her body on the low side.
         * Once she catches, keep this place even as the slope changes. */
        h->x = mixf(h->x, -38 * across, part);
        h->grip = mixf(h->grip, 1, part);
    } else if (h->grip > 0) {
        if (h->state != HANG_DANGLE) h->grip = fmaxf(0, h->grip - dt / HANG_RELEASE_S);
        const float s = fsin(h->angle), c = fcos(h->angle);
        /* Laid flat, gravity on the screen says nothing: draw her gently back below the edge. */
        float pull = flat ? -12 * h->angle - 4 * h->spin : SWING_W2 * (gravity.x * c + gravity.y * s) - SWING_DAMP * h->spin;
        /* A half turn can leave her balanced exactly above her paws, with
         * no torque to start the return swing. Let her tip off that point. */
        if (!flat && across * s + down * c < -.999f && fabsf(h->spin) < .1f)
            h->spin = pull > 0 ? .5f : -.5f;
        pull += SWING_W2 * (jolt.x * c + jolt.y * s);
        h->spin = clampf(h->spin + pull * dt, -20, 20);
        h->angle += h->spin * dt;
    }
    if (h->angle > 180 * RAD) h->angle -= 360 * RAD;
    else if (h->angle < -180 * RAD) h->angle += 360 * RAD;

    switch (h->state) {
    case HANG_NONE:
        h->ready = may && down < fcos(50 * RAD) ? h->ready + dt : 0;
        if (h->ready >= .12f && h->wait <= 0) {
            enter(h, HANG_SKID, 0);
            h->ready = h->claw = h->vx = 0;
            h->wait = .5f;
        }
        break;

    case HANG_SKID: {
        const bool stopping = down > fcos(35 * RAD);
        if (stopping) h->vx -= clampf(h->vx, -BRAKE * dt, BRAKE * dt);
        else {
            const float grip = down > 0 ? GRIP * down : 0;
            h->vx = clampf(h->vx + SLIDE * (across - side * grip) * dt, -TOP_SPEED, TOP_SPEED);
        }
        slide(h, dt);
        loop(h, h->fps, dt);
        h->claw -= dt;
        if (h->claw <= 0) {
            h->claw = .065f + .02f * rnd(h);
            h->scrabble = .4f + .6f * rnd(h);
        }
        if (h->level >= .18f) climb(h, climbs - (float)((int)climbs / 3));
        else if (!stopping && (h->t >= (down < fcos(100 * RAD) ? .2f : .45f) || fabsf(h->x) > 95)) enter(h, HANG_SLIP, climbs * SLIPS_FROM);
        break;
    }

    case HANG_SLIP:
        h->vx -= h->vx * clampf(20 * dt, 0, 1);
        slide(h, dt);
        h->at -= 2.2f * h->fps * dt;
        if (h->at <= 0) { peek(h); h->caught = true; }
        break;

    case HANG_PEEK: {
        if (down <= fcos(105 * RAD) + .00001f) {   /* cos 105 degrees, including the boundary */
            enter(h, HANG_DANGLE, 0);
            if (!h->grip) h->angle = 0;
            h->spin = 7 * (fabsf(across) < .0001f && h->x != 0 ? (h->x < 0 ? -1 : 1) : side);
            h->kick = 1;
            break;
        }
        /* She goes where the device is tipped, straight along the edge to the other corner if that is where it goes. */
        if (down < fcos(35 * RAD)) h->base += clampf((CORNER * across - h->base) * 7 * dt, -TOP_SPEED * dt, TOP_SPEED * dt);
        const float to = h->base + 5 * across + 8 * clampf(jolt.x, -1, 1);
        h->x = clampf(h->x + (to - h->x) * clampf(16 * dt, 0, 1), -REACH, REACH);
        const float n = h->frames[HANG_CLIP_PEEK];
        const bool going = h->level >= .12f;
        const float rate = going && n / .15f > h->fps ? n / .15f : h->fps;     /* round to frame 0 within .15 s */
        if (going && (h->at < 1 || h->at + rate * dt >= n)) climb(h, 0);
        else loop(h, rate, dt);
        break;
    }

    case HANG_DANGLE: {
        const float calmer = h->kick - .5f * dt;
        h->kick = clampf((calmer > .25f ? calmer : .25f) + 1.5f * v3_len(jolt) * dt, 0, 1);
        loop(h, h->fps * (.7f + 1.1f * h->kick), dt);
        if (down > fcos(88 * RAD) && fabsf(h->angle) < 80 * RAD) peek(h);
        break;
    }

    case HANG_CLIMB:
        if (h->at < climbs * 2 / 3 && down < fcos(60 * RAD)) h->back = true;
        h->at += (h->back ? -2 * h->fps : h->rate) * dt;
        if (h->back && h->at <= 0) peek(h);
        else if (h->at >= climbs) {
            h->state = HANG_NONE;
            h->x = h->angle = h->spin = 0;
            h->up = true;
        } else h->x = h->base * (1 - ease((h->at - h->from) / (climbs - 1 - h->from)));
        break;
    }
}

void hang_step(hang_t *h, vec3 gravity, vec3 jolt, bool may, float dt)
{
    const float g2 = gravity.x * gravity.x + gravity.y * gravity.y;
    const bool flat = g2 <= .45f * .45f;
    const float inv = flat ? 0 : 1 / sqrtf(g2);
    const float down = flat ? 1 : -gravity.y * inv;
    h->caught = h->up = false;
    h->scrabble = 0;
    /* Keep the release time as well as the swing in step on slower frames.
     * A tap or claw slip in any part of this frame must reach the caller. */
    const int steps = dt > 2.f / 60 ? 3 : dt > 1.f / 60 ? 2 : 1;
    for (int i = 0; i < steps; i++)
        advance(h, gravity, jolt, may, dt / steps, flat, down, gravity.x * inv);
}
