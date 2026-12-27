/* Chips knocked off at the edges during a tumble. */
#pragma once
#include "raster.h"

typedef struct {
    vec2 from, travel;          /* pixels from screen centre, +y up */
    float age, scale, turn;
    int block;
} chip_t;
typedef struct {
    int chips;
    chip_t chip[28];
} hits_t;

void hits_step(hits_t *h, float dt);
/* Projected block centres in quarter pixels, origin at top left. */
typedef struct { int16_t x, y; } hit_point_t;
void hits_start(hits_t *h, int x, int y, float speed, const hit_point_t *p, int n, uint32_t seed);
