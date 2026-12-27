#include "cubes.h"
#include "lcd.h"
#include <string.h>

_Static_assert(sizeof(spill_t) < 80 * 1024, "spill must fit in 80 KiB");

static float random01(spill_t *s)
{
    uint32_t x = s->seed;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s->seed = x;
    return (float)(x >> 8) * (1.f / 16777216);
}

void spill_start(spill_t *s, uint32_t seed)
{
    s->seed = seed ? seed : 0x9e3779b9u;
    s->gravity = v3(0, -1, 0);
    s->n = s->hits = s->grains.n = 0;
    s->t = s->hit_strength = 0;
    memset(s->head, -1, sizeof s->head);
    memset(s->contact, 0, sizeof s->contact);
    for (int y = 0; y < SPRITE_H; y++) for (int x = 0; x < SPRITE_W; x++) {
        if (!sprite_cell(x, y)) continue;
        cube_t *c = &s->c[s->n++];
        c->cx = x;
        c->cy = y;
        c->p = v3(SPRITE_X + x * LCD_CELL + LCD_CELL / 2 - 240,
                  240 - SPRITE_Y - y * LCD_CELL - LCD_CELL / 2, 0);
        c->v.x = (random01(s) - .5f) * 260;
        c->v.y = random01(s) * 170;
        c->v.z = (random01(s) - .2f) * 220;
        c->r = v3(0, 0, 0);
        c->w.x = (random01(s) - .5f) * 14;
        c->w.y = (random01(s) - .5f) * 14;
        c->w.z = (random01(s) - .5f) * 14;
        c->size = 8;
        c->wait = random01(s) * .3f + y * .006f;
    }
}

void spill_swing(spill_t *s, vec3 swing)
{
    float g = v3_len(swing);
    if (!g) return;
    float speed = fminf(700,260*g);
    vec3 push = v3_scale(swing,speed/g);
    for (int i = 0; i < s->n; i++) {
        float k = .6f + .8f*random01(s);
        vec3 kick = v3_scale(push,k);
        /* A little scatter across the stroke, none against it. */
        float side = (random01(s)-.5f)*.25f;
        kick.x -= push.y*side;
        kick.y += push.x*side;
        s->c[i].v = v3_add(s->c[i].v,kick);
    }
}

void spill_shake(spill_t *s, float strength)
{
    spill_swing(s, v3_scale(s->gravity,-2*strength));
}

static void knock(spill_t *s, int i, float speed)
{
    uint32_t bit = 1u << (i & 31);
    if (!(s->pressed[i >> 5] & bit)) grain_hit(&s->grains,i,speed,s->c[i].p.x);
    if (!(s->struck[i >> 5] & bit)) {
        s->struck[i >> 5] |= bit;
        s->hits++;
    }
    float strength = speed * (1.f / 900);
    if (strength > s->hit_strength) s->hit_strength = strength > 1 ? 1 : strength;
}

/* A grain nearer the eye looks bigger and further out, so the glass closes in towards the front: it always lands on screen. */
static inline float narrow(float z) { return z > 0 ? 1 - z * (1 / LEBU_FOCAL) : 1; }

static void corner(spill_t *s, int i, float lim)
{
    cube_t *c = &s->c[i];
    const float at = 180 * lim, round = 53 * lim;
    float x = fabsf(c->p.x) - at, y = fabsf(c->p.y) - at;
    if (x <= 0 || y <= 0) return;
    float d2 = x * x + y * y;
    if (d2 <= round * round) return;
    float inv = 1 / sqrtf(d2);
    float nx = copysignf(x * inv, c->p.x), ny = copysignf(y * inv, c->p.y);
    float speed = c->v.x * nx + c->v.y * ny;
    s->contact[i >> 5] |= 1u << (i & 31);
    if (speed > 120) knock(s, i, speed);
    c->p.x = copysignf(at, nx) + nx * round;
    c->p.y = copysignf(at, ny) + ny * round;
    /* Slide round the corner: lose only the part of the speed that points into it. */
    if (speed > 0) { c->v.x -= nx * speed * 1.3f; c->v.y -= ny * speed * 1.3f; }
}

static void wall(spill_t *s, int i, float *p, float *v, float *a, float *b, float bound)
{
    if (fabsf(*p) <= bound) return;
    s->contact[i >> 5] |= 1u << (i & 31);
    if (*p * *v > 0 && fabsf(*v) > 120) knock(s, i, fabsf(*v));
    *p = copysignf(bound, *p);
    if (*v * *p > 0) *v *= fabsf(*v) > 90 ? -.6f : 0;
    *a *= s->grip;
    *b *= s->grip;
    s->c[i].w = v3_scale(s->c[i].w, s->brake);
}

static void push(spill_t *s, int i, vec3 u, vec3 dv)
{
    cube_t *c = &s->c[i];
    const float z = SPILL_DEPTH - c->size * .5f;
    c->p.z = clampf(c->p.z + u.z, -z, z);
    const float lim = narrow(c->p.z), b = 232 * lim - c->size * .5f;
    c->p.x = clampf(c->p.x + u.x, -b, b);
    c->p.y = clampf(c->p.y + u.y, -b, b);
    c->v.x = clampf(c->v.x + dv.x, -1300, 1300);
    c->v.y = clampf(c->v.y + dv.y, -1300, 1300);
    c->v.z = clampf(c->v.z + dv.z, -900, 900);
    c->w = v3_scale(c->w, s->air);
    corner(s, i, lim);
}

/* Two grains touching: push them apart, bounce them a little, and let them drag on each other so a heap flows as one. */
static void contact(spill_t *s, int i, int j)
{
    cube_t *a = &s->c[i], *b = &s->c[j];
    vec3 d = v3_sub(a->p, b->p);
    if (fabsf(d.x) >= 11.5f || fabsf(d.y) >= 11.5f || fabsf(d.z) >= 11.5f) return;
    float d2 = v3_dot(d, d);
    if (d2 >= 11.5f * 11.5f) return;
    if (d2 == 0) { d = v3(1, 0, 0); d2 = 1; }
    float inv = 1 / sqrtf(d2);
    vec3 rel = v3_sub(b->v, a->v);
    float speed = v3_dot(rel, d) * inv;
    s->contact[i >> 5] |= 1u << (i & 31);
    s->contact[j >> 5] |= 1u << (j & 31);
    if (speed > 120) {
        knock(s, i, speed);
        knock(s, j, speed);
    }
    vec3 u = v3_scale(d, (11.5f * inv - 1) * .5f);
    float hit = speed > 0 ? speed * .6f * inv : 0;
    vec3 dv = v3_add(v3_add(v3_scale(d, hit), v3_scale(u, 5)), v3_scale(rel, s->rub));
    push(s, i, u, dv);
    push(s, j, v3_scale(u, -1), v3_scale(dv, -1));
}

static float drag(float x)
{
    float a = 12 + x*x;
    return (a-6*x)/(a+6*x);
}

void spill_step(spill_t *s, vec3 gravity, float dt)
{
    s->grains.n = 0;
    /* A block needs a tick clear of the pile before another squeeze counts as a hit. */
    memcpy(s->pressed,s->contact,sizeof s->pressed);
    memset(s->contact,0,sizeof s->contact);
    s->t += dt;
    s->gravity = gravity;
    if (!s->hits) {
        memset(s->struck, 0, sizeof s->struck);
        s->hit_strength = 0;
    }
    vec3 dv = v3_scale(gravity, 1500 * dt);
    const float f60 = dt * 60;
    /* Exponential drag at 60 Hz, using the [2/2] Padé approximation on 0..0.67. */
    s->grip = drag(.046044f*f60);
    s->brake = drag(.223144f*f60);
    s->air = drag(.015114f*f60);
    s->rub = .035f*f60;
    int16_t occupied[SPILL_MAX];
    int n = 0;
    for (int i = 0; i < s->n; i++) {
        cube_t *c = &s->c[i];
        if (s->t < c->wait) continue;
        c->size += (10 - c->size) * dt * 3;
        c->v = v3_add(c->v, dv);
        c->p.z += c->v.z * dt;
        wall(s, i, &c->p.z, &c->v.z, &c->v.x, &c->v.y, SPILL_DEPTH - c->size * .5f);
        c->r.z += c->w.z * dt;
        const float lim = narrow(c->p.z), b = 232 * lim - c->size * .5f;
        c->p.x += c->v.x * dt;
        wall(s, i, &c->p.x, &c->v.x, &c->v.y, &c->v.z, b);
        c->r.x += c->w.x * dt;
        c->p.y += c->v.y * dt;
        wall(s, i, &c->p.y, &c->v.y, &c->v.x, &c->v.z, b);
        c->r.y += c->w.y * dt;
        corner(s, i, lim);

        int x = (int)((c->p.x + 240) * (1.f / 12));
        int y = (int)((c->p.y + 240) * (1.f / 12));
        int z = (int)((c->p.z + 72) * (1.f / 12));
        /* Keep the outer cells empty even if a centre rounds to exactly 228. */
        int k = (x < 39 ? x : 38) + (y < 39 ? y : 38) * 40 + z * 1600;
        if (s->head[k] < 0) occupied[n++] = k;
        s->next[i] = s->head[k];
        s->head[k] = i;
    }

    /* Visit the next column, next row and next depth slice, so each pair is tested once. */
    static const int16_t offset[] = {1, 39, 40, 41, 1559, 1560, 1561, 1599, 1600, 1601, 1639, 1640, 1641};
    for (int cell = 0; cell < n; cell++) {
        int k = occupied[cell], neighbours = k < 11 * 1600 ? 13 : 4;
        for (int i = s->head[k]; i >= 0; i = s->next[i]) {
            for (int j = s->next[i]; j >= 0; j = s->next[j]) contact(s, i, j);
            for (int a = 0; a < neighbours; a++)
                for (int j = s->head[k + offset[a]]; j >= 0; j = s->next[j]) contact(s, i, j);
        }
    }
    for (int cell = 0; cell < n; cell++) s->head[occupied[cell]] = -1;
}

/* Loose, they show the colours of her coat: near-black grains would be lost against the black frame. */
rgb_t spill_colour(const cube_t *c)
{
    const unsigned h = (unsigned)(c->cx * 73 + c->cy * 151) * 2654435761u >> 24;
    return h < 104 ? (rgb_t){240, 232, 222} : h < 136 ? (rgb_t){150, 82, 40} : h < 200 ? (rgb_t){74, 70, 84} : (rgb_t){44, 41, 52};
}
float spill_speed(const spill_t *s)
{
    float sum = 0;
    for (int i = 0; i < s->n; i++) sum += fabsf(s->c[i].v.x) + fabsf(s->c[i].v.y);
    return s->n ? sum / s->n : 0;
}
void spill_add(cubelist_t *l, const spill_t *s)
{
    cube_rot_t rotated;
    for (int i = 0; i < s->n; i++) {
        const cube_t *c = &s->c[i];
        /* From ink on glass to a lit cube in a fifth of a second. */
        const float solid = clampf((s->t - c->wait) * 5, 0, 1);
        const rgb_t fur = spill_colour(c);
        const mat3 m = mat3_euler(c->r);
        cube_rot(&rotated, &m, c->size * .5f);
        cubelist_add(l, &rotated, c->p, 1, 0, (rgb_t){(uint8_t)mixf(36, fur.r, solid), (uint8_t)mixf(42, fur.g, solid), (uint8_t)mixf(28, fur.b, solid)}, 1.25f, solid);
    }
}
