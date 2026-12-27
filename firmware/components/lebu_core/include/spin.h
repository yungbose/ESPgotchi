/* A picture turned to any angle about one of its own points. */
#pragma once
#include "shade.h"

/* The point (px, py) of the 480x480 picture lands on (x, y) of the screen, turned by angle: radians, positive anticlockwise. */
typedef struct {
    float px, py, x, y, angle;
    float shear;     /* private: add shear * (picture y - py) to picture x before turning */
} spin_t;

/* The two picture axes on screen. The shear preserves area, so the inverse
 * has rows (vy, -vx) and (s, c). */
typedef struct { float c, s, vx, vy; } spin_axes_t;
static inline spin_axes_t spin_axes(const spin_t *t)
{
    float c = fcos(t->angle), s = fsin(t->angle);
    if (fabsf(s) < .5f / 65536) { s = 0; c = c < 0 ? -1 : 1; }
    if (fabsf(c) < .5f / 65536) { c = 0; s = s < 0 ? -1 : 1; }
    return (spin_axes_t){c, s, s + t->shear * c, c - t->shear * s};
}
void spin_draw(const surf_t *s, const picture_t *p, const spin_t *t, float alpha);     /* alpha 0..1 */
bool spin_bounds(const picture_t *p, const spin_t *t, int box[4]);                      /* x0,y0,x1,y1 inside the screen; false if off it */
void spin_shade(shade_t *s, const picture_t *p, const spin_t *t, float alpha);          /* as shade_picture() */
