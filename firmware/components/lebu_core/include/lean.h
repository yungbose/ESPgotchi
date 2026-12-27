/* She leans her chest and head into the hand. Two damped springs choose a rendered pose. */
#pragma once
#include "vec.h"
typedef struct {
    float x, y;        /* where she is leaning, about -1..1 */
    float vx, vy, gx, gy;
    float on;          /* 0..1: how much she is enjoying it; the lean pictures are used above .5 */
    float squash, vsquash;
    float since;       /* seconds since the hand last moved */
    bool stroked;
    int sides, heights; /* poses rendered each way from the middle; 0 means the core pack's 4 and 1 */
    int pose;          /* cached rotations for the hair, zero until first used */
    mat3 spine, head;
    vec3 neck;
} lean_t;
void lean_stroke(lean_t *l, vec2 at, vec2 delta);
void lean_step(lean_t *l, bool held, bool busy, float dt);   /* busy: a clip, a push or a shake wants her upright */
int lean_side(const lean_t *l);                              /* -sides..sides: picture lean/<side>/<height> */
int lean_height(const lean_t *l);                            /* -heights..heights */
float lean_turn(const lean_t *l);                            /* the side of that picture, -1..1 */
/* Moves a rest-pose point the way the rendered lean pose moves it. */
vec3 lean_carry(const lean_t *l, vec3 p);
