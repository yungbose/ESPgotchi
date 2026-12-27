/* Her shadow on the LCD: a soft, coarse copy of whatever is being drawn in front of it this frame, so it can never be
 * somewhere she is not. */
#pragma once
#include "cubes.h"
#include "sprites.h"
#define SHADE_N 120     /* the finished shadow: one step is four screen pixels */
#define SHADE_HALF 60   /* gathered and blurred at half that, which nobody can see in something this soft */
typedef struct { uint8_t a[SHADE_N * SHADE_N], h[SHADE_HALF * SHADE_HALF], t[SHADE_HALF * SHADE_HALF]; int x0, y0, x1, y1; } shade_t;
void shade_begin(shade_t *s);
/* Whichever is darker wins. skip: a box of the picture to leave out, or NULL. */
void shade_picture(shade_t *s, const picture_t *p, const xform_t *t, float alpha, const int16_t skip[4]);
void shade_cubes(shade_t *s, const cubelist_t *l);
void shade_soften(shade_t *s);     /* last: h into a */
