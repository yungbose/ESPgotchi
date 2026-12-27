/* Two ears on springs, as a small shift of where each part of the picture is read from. */
#pragma once
#include "vec.h"

#define SWING_ROOM 22       /* pixels an ear can move beyond the picture */
typedef struct swing {
    float a[2], v[2];       /* the springs: radians, anticlockwise is negative. 0 is the ear on the screen's left */
    float now[2];           /* what to draw with */
    vec2 root[2];           /* where each ear joins her head, in the picture */
    int x0, x1, y0, y1;     /* rows y0..y1 left of x0 or right of x1 may move */
    bool on;
} swing_t;
/* turn: how fast she is turning (tilts per second), lean: the tilt itself, jolt: the hand's movement in g. */
void swing_step(swing_t *s, vec2 turn, vec2 lean, vec2 jolt, float dt);
void swing_place(swing_t *s, vec2 right, vec2 left, float amount);
/* The pixel shown at (x, y) of the picture is the one at (x + dx, y + dy). e: which ear. */
void swing_from(const swing_t *s, int e, float x, float y, float *dx, float *dy);
