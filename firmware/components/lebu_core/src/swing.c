/* Ears that swing: the rendered fur itself is moved, a few pixels at a time, so every hair keeps its light and detail. */
#include "../include/swing.h"
#include <string.h>

#define REACH 58.f          /* pixels from the root to where an ear moves fully */

void swing_step(swing_t *s, vec2 turn, vec2 lean, vec2 jolt, float dt)
{
    if (dt <= 0) return;        /* turn is a speed, and means nothing over no time */
    dt = fminf(dt, .05f);
    const int steps = dt > .02f ? 3 : 1;
    dt /= steps;
    /* The low ear hangs a little, turning leaves both behind, and a jerk of the hand flaps them. */
    const float side = clampf(lean.x * .035f + turn.x * .034f - jolt.x * .09f, -.17f, .17f), lift = clampf(turn.y * .022f - jolt.y * .07f, -.13f, .13f);
    for (int k = 0; k < steps; k++) for (int e = 0; e < 2; e++) {
        const float goal = side + (e ? -lift : lift);
        s->v[e] += ((goal - s->a[e]) * (e ? 118 : 104) - s->v[e] * 6.2f) * dt;    /* not quite in step with each other */
        s->a[e] = clampf(s->a[e] + s->v[e] * dt, -.2f, .2f);
    }
}

void swing_place(swing_t *s, vec2 right, vec2 left, float amount)
{
    s->root[0] = left; s->root[1] = right;
    for (int e = 0; e < 2; e++) s->now[e] = s->a[e] * amount;
    s->on = fabsf(s->now[0]) + fabsf(s->now[1]) > .006f;
    s->y0 = (int)fminf(left.y, right.y) - 112; s->y1 = (int)fmaxf(left.y, right.y) + 122;
    s->x0 = (int)left.x; s->x1 = (int)right.x;
}

void swing_from(const swing_t *s, int e, float x, float y, float *dx, float *dy)
{
    const float out = e ? x - s->root[1].x : s->root[0].x - x;
    float w = clampf(out * (1 / REACH), 0, 1);
    w = w * w * (3 - 2 * w);
    /* Nothing below the fringe moves: that is her shoulders. */
    w *= clampf((s->y1 - y) * (1 / 26.f), 0, 1) * s->now[e];
    const float ry = y - s->root[e].y, rx = x - s->root[e].x;
    *dx = w * ry; *dy = -w * rx;
}
