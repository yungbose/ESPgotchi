/* Drawing many small cubes, and the spill of loose pixels. */
#pragma once
#include <stddef.h>
#include "vec.h"
#include "lebu.h"

/* ---- drawing ---- */
typedef struct { uint8_t r, g, b; } rgb_t;
typedef struct cubelist cubelist_t;     /* faces sorted back to front, ready to be drawn by either core */
size_t cubelist_size(int max_faces);
cubelist_t *cubelist_init(void *mem, int max_faces);
void cubelist_begin(cubelist_t *l);
/* A rotation shared by many cubes: work out its corners and face light once. half: half the cube's size in pixels. */
typedef struct { vec3 corner[8], n[6]; float key[6], rim[6], cool[6]; } cube_rot_t;
void cube_rot(cube_rot_t *r, const mat3 *m, float half);
/* centre: pixels, +y up, origin at screen centre, already turned by the camera. scale resizes this one cube.
 * hide: bit i set = face i is against a neighbour (+x,-x,+y,-y,+z,-z). light: brightness. rims: 0..1 coloured edge light. */
void cubelist_add(cubelist_t *l, const cube_rot_t *r, vec3 centre, float scale, uint8_t hide, rgb_t c, float light, float rims);
/* Shrink or shift everything already in the list about a point on screen. Call once, after the last add. */
void cubelist_scale(cubelist_t *l, float ox, float oy, float k, float dx);
int cubelist_count(const cubelist_t *l);
/* Rows covered by the list, so callers can clear and send only that part of the screen. False if empty. */
bool cubelist_bounds(const cubelist_t *l, int box[4]);
void cubelist_draw(const surf_t *s, const cubelist_t *l);

/* New contacts, one per block, in order of incoming speed. */
typedef struct {
    int n;
    struct { int block; float speed, x; } hit[GRAINS];
} grain_hits_t;

static inline void grain_hit(grain_hits_t *h, int block, float speed, float x)
{
    if (speed <= 120 || (h->n == GRAINS && speed <= h->hit[GRAINS-1].speed)) return;
    int i = 0;
    while (i < h->n && h->hit[i].block != block) i++;
    if (i < h->n && speed <= h->hit[i].speed) return;
    if (i == GRAINS) i--;
    else if (i == h->n) h->n++;
    while (i && speed > h->hit[i-1].speed) { h->hit[i] = h->hit[i-1]; i--; }
    h->hit[i].block = block;
    h->hit[i].speed = speed;
    h->hit[i].x = x;
}

/* ---- spill ---- */
#define SPILL_MAX 640
#define SPILL_DEPTH 70.f       /* the box is this deep either side of the screen */
typedef struct { vec3 p, v, r, w; float size, wait; int16_t cx, cy; } cube_t;  /* pixels, +y up, origin at screen centre */
typedef struct {
    cube_t c[SPILL_MAX];
    int n;
    float t;
    uint32_t seed;
    grain_hits_t grains;
    int hits;
    float hit_strength;
    vec3 gravity;
    float grip, brake, air, rub;       /* what this step's length makes of the drag */
    int16_t head[40 * 40 * 12], next[SPILL_MAX];
    uint32_t struck[SPILL_MAX / 32];
    uint32_t pressed[SPILL_MAX / 32], contact[SPILL_MAX / 32];
} spill_t;
void spill_start(spill_t *s, uint32_t seed);               /* one cube per sprite pixel, at home on the LCD */
void spill_step(spill_t *s, vec3 gravity, float dt);       /* gravity in g, with the hand's own movement in it; counts new knocks in hits */
void spill_swing(spill_t *s, vec3 swing);                 /* throw along the hand, in g */
void spill_shake(spill_t *s, float strength);
void spill_add(cubelist_t *l, const spill_t *s);
rgb_t spill_colour(const cube_t *c);
float spill_speed(const spill_t *s);                       /* on average, pixels a second */
