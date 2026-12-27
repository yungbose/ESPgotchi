/* Small vector maths and the one camera shared with design/lebu.py. Header only. */
#pragma once
#include <math.h>
#include "raster.h"

#define LEBU_Q 11.6f        /* pixels per model unit */
#define LEBU_FOCAL 826.7f   /* pixels */
#define LEBU_CENTRE_Y 17.9f /* model height at the middle of the screen */
#define LEBU_PITCH 6.f      /* degrees */
#define RAD 0.017453293f

typedef struct { float m[9]; } mat3;

/* The chip's own sinf works in double precision inside, in software: about 7 microseconds a call. These are good to 0.0002. */
static inline float fsin(float x)
{
    float n = x * .15915494f;
    x = (n - (float)(int)(n + (n < 0 ? -.5f : .5f))) * 6.2831853f;     /* -pi..pi */
    if (x > 1.5707963f) x = 3.1415927f - x; else if (x < -1.5707963f) x = -3.1415927f - x;
    const float q = x * x;
    return x * (1 + q * (-.16666542f + q * (.0083215f + q * -.00018606f)));
}
static inline float fcos(float x) { return fsin(x + 1.5707963f); }
static inline float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline float mixf(float a, float b, float t) { return a + (b - a) * t; }
static inline float ease(float t) { t = clampf(t, 0, 1); return t * t * (3 - 2 * t); }
static inline vec3 v3(float x, float y, float z) { return (vec3){x, y, z}; }
static inline vec3 v3_add(vec3 a, vec3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline vec3 v3_sub(vec3 a, vec3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline vec3 v3_scale(vec3 a, float k) { return v3(a.x * k, a.y * k, a.z * k); }
static inline float v3_dot(vec3 a, vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline float v3_len(vec3 a) { return sqrtf(v3_dot(a, a)); }

/* Rotation about x, then y, then z: the prototype's rot(). Its transpose is unrot(). */
static inline mat3 mat3_euler(vec3 r)
{
    float a = fcos(r.x), b = fsin(r.x), c = fcos(r.y), d = fsin(r.y), e = fcos(r.z), f = fsin(r.z);
    return (mat3){{e * c, e * d * b - f * a, e * d * a + f * b, f * c, f * d * b + e * a, f * d * a - e * b, -d, c * b, c * a}};
}
static inline vec3 mat3_mul(const mat3 *m, vec3 v)
{
    return v3(m->m[0] * v.x + m->m[1] * v.y + m->m[2] * v.z, m->m[3] * v.x + m->m[4] * v.y + m->m[5] * v.z,
              m->m[6] * v.x + m->m[7] * v.y + m->m[8] * v.z);
}
static inline vec3 mat3_tmul(const mat3 *m, vec3 v) /* transpose: undoes mat3_mul */
{
    return v3(m->m[0] * v.x + m->m[3] * v.y + m->m[6] * v.z, m->m[1] * v.x + m->m[4] * v.y + m->m[7] * v.z,
              m->m[2] * v.x + m->m[5] * v.y + m->m[8] * v.z);
}
static inline mat3 mat3_mat(const mat3 *a, const mat3 *b) /* a after b */
{
    mat3 r;
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++)
        r.m[i * 3 + j] = a->m[i * 3] * b->m[j] + a->m[i * 3 + 1] * b->m[3 + j] + a->m[i * 3 + 2] * b->m[6 + j];
    return r;
}
/* Camera turned by yaw and pitch degrees; yaw > 0 is Blender's `body:<yaw>`. Positions are pixels with +y up. */
static inline mat3 cam_matrix(float yaw, float pitch)
{
    mat3 y = mat3_euler(v3(0, -yaw * RAD, 0)), p = mat3_euler(v3(pitch * RAD, 0, 0));
    return mat3_mat(&p, &y);
}
/* Model units to the pixel space cam_matrix() works in. */
static inline vec3 model_px(vec3 v) { return v3(v.x * LEBU_Q, (v.y - LEBU_CENTRE_Y) * LEBU_Q, v.z * LEBU_Q); }
static inline vec2 project(vec3 p) { float k = LEBU_FOCAL / (LEBU_FOCAL - p.z); return (vec2){240 + p.x * k, 240 - p.y * k}; }
