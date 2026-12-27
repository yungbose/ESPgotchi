/* Live hair: only strands that are moving are drawn, over the rendered coat and in its colours. */
#pragma once
#include <stddef.h>
#include "lean.h"

/* Pack item `hair`: uint16 count, then per strand 19 int16: root and three points (units * 100), normal (* 1000),
 * kind (0 black 1 white 2 ear), and r g b. */
#define HAIR_MAX 5000
typedef struct hair hair_t;
size_t hair_size(int count);
bool hair_init(hair_t *h, void *data, size_t bytes, uint32_t seed);   /* sized from the count in data */
void hair_set_both(hair_t *h, void (*both)(void (*fn)(void *, int), void *));  /* as in lebu_cfg_t */
void hair_rest(hair_t *h);
/* at and delta in screen pixels, as the finger moves. yaw, pitch and lean are the ones she is being drawn with. */
void hair_stroke(hair_t *h, vec2 at, vec2 delta, float yaw, float pitch, const lean_t *lean);
void hair_step(hair_t *h, float dt);
/* Works out this frame's lines; returns how many. Then hair_draw() may run on both cores, one band each. */
int hair_prepare(hair_t *h, float yaw, float pitch, const lean_t *lean, int max_lines);
/* Step and prepare in one pass over the awake springs. dt = 0 redraws the current pose. */
int hair_frame(hair_t *h, float dt, float yaw, float pitch, const lean_t *lean, int max_lines);
/* Screen box of the prepared lines, before the picture's transform. False if there are none. */
bool hair_bounds(const hair_t *h, int box[4]);
void hair_draw(const surf_t *s, const hair_t *h, vec2 origin, vec2 shear, vec2 scale);  /* same live transform as the picture under it */
