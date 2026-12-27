/* Pixel Lebu knocked loose: still flat, thrown about inside the LCD and wobbling like jelly, before she breaks out. */
#pragma once
#include "cubes.h"

typedef struct { vec2 home, off, vel; float flex; } loose_t;   /* pixels from her middle; how far this pixel lags behind; 0..1 */
typedef struct {
    loose_t c[SPILL_MAX];
    int n;
    float t, a, w, size;    /* seconds, angle, spin, 1 = as she stood on the LCD */
    vec2 p, v;              /* her middle, +y up, from the screen's centre */
    grain_hits_t grains;
    int hits;
    float hit_strength;
} rattle_t;
void rattle_start(rattle_t *r, uint32_t seed, float strength);
/* field: gravity plus the hand's own movement, in g. */
void rattle_step(rattle_t *r, vec3 field, float dt);
void rattle_shake(rattle_t *r, float strength);
void rattle_add(cubelist_t *l, const rattle_t *r, vec2 shadow);
/* Every pixel becomes a cube where it is now, keeps its speed and bursts out towards the viewer. */
void rattle_burst(const rattle_t *r, spill_t *s, uint32_t seed);
