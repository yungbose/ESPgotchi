#include "../include/rattle.h"
#include <string.h>
#include "../include/lcd.h"

/* The LCD inside its bezel, and how round its corners are. */
#define HALF 148.f
#define ROUND 22.f
#define SMALL .6f           /* she shrinks to this as she is knocked back into the screen, which leaves room to fly */
#define INERTIA (66.f * 66.f)

static float unit(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; *s = x; return (float)(x >> 8) * (1.f / 16777216); }

void rattle_start(rattle_t *r, uint32_t seed, float strength)
{
    seed = seed ? seed : 1;
    memset(r, 0, sizeof *r);
    for (int y = 0; y < SPRITE_H; y++) for (int x = 0; x < SPRITE_W; x++) {
        if (!sprite_cell(x, y)) continue;
        loose_t *c = &r->c[r->n++];
        c->home = (vec2){(x - 17.5f) * LCD_CELL, (15 - y) * LCD_CELL};
        /* Ears, tail and paws flop about; her middle hardly does. */
        c->flex = clampf((sqrtf(c->home.x * c->home.x + c->home.y * c->home.y) - 30) * (1 / 110.f), .06f, 1);
    }
    r->size = 1;
    r->p = (vec2){0, 240 - SPRITE_Y - 15.5f * LCD_CELL};
    const float side = unit(&seed) < .5f ? -1 : 1, k = .6f + .4f * strength;
    r->v = (vec2){side * 620 * k, 430 * k};
    r->w = -side * 5.5f * k;
}

void rattle_shake(rattle_t *r, float strength)
{
    const float k = .5f + strength * .5f;
    r->v.x += (r->v.x < 0 ? 520 : -520) * k;
    r->v.y += 460 * k;
    r->w = clampf(-r->w * 1.2f, -9, 9);
}

/* How far a point is outside the LCD's rounded opening, and which way is out. */
static float outside(vec2 q, vec2 *n)
{
    const float x = fabsf(q.x) - (HALF - ROUND), y = fabsf(q.y) - (HALF - ROUND);
    if (x > 0 && y > 0) {
        const float d = sqrtf(x * x + y * y);
        *n = (vec2){copysignf(x / d, q.x), copysignf(y / d, q.y)};
        return d - ROUND;
    }
    if (x > y) { *n = (vec2){copysignf(1, q.x), 0}; return x - ROUND; }
    *n = (vec2){0, copysignf(1, q.y)};
    return y - ROUND;
}

static float collide(rattle_t *r)
{
    /* Ear tips, the ends of the ear fringe, paws and tail: the points that can touch a wall. */
    static const int8_t HULL[][2] = {{-14, 15}, {14, 15}, {-17, 10}, {17, 10}, {-17, 3}, {17, 3}, {-9, -15}, {5, -15}, {11, -14}, {17, -8}};
    const float c = fcos(r->a), s = fsin(r->a), k = r->size * LCD_CELL, inertia = INERTIA * r->size * r->size;
    vec2 push = {0, 0};
    float deepest = 0;
    for (unsigned i = 0; i < sizeof HULL / sizeof *HULL; i++) {
        const float hx = HULL[i][0] * k, hy = HULL[i][1] * k;
        const vec2 arm = {c * hx - s * hy, s * hx + c * hy}, at = {r->p.x + arm.x, r->p.y + arm.y};
        vec2 n;
        const float d = outside(at, &n);
        if (d <= 0) continue;
        if (d > deepest) { deepest = d; push = n; }
        const float speed = (r->v.x - r->w * arm.y) * n.x + (r->v.y + r->w * arm.x) * n.y;
        if (speed <= 0) continue;
        const float lever = arm.x * n.y - arm.y * n.x;
        const float j = (speed > 60 ? 1.68f : 1) * speed / (1 + lever * lever / inertia);
        r->v.x -= j * n.x; r->v.y -= j * n.y;
        r->w = clampf(r->w - lever * j / inertia, -9, 9);
        /* Her body stops; the floppy parts carry on for a moment. */
        for (int q = 0; q < r->n; q++) { r->c[q].vel.x += j * n.x * r->c[q].flex * .75f; r->c[q].vel.y += j * n.y * r->c[q].flex * .75f; }
        grain_hit(&r->grains,(int)i,speed,at.x);
        if (speed > 90) { r->hits++; r->hit_strength = fmaxf(r->hit_strength, clampf(speed / 800, .2f, 1)); }
    }
    r->p.x -= push.x * deepest; r->p.y -= push.y * deepest;
    return deepest;
}

void rattle_step(rattle_t *r, vec3 field, float dt)
{
    r->grains.n = 0;
    const int steps = dt > .012f ? (int)(dt / .012f) + 1 : 1;
    dt /= steps;
    for (int i = 0; i < steps; i++) {
        r->t += dt;
        r->size += (SMALL - r->size) * fminf(1, dt * 11);
        const vec2 pull = {field.x * 1500, field.y * 1500};
        r->v.x = clampf(r->v.x + pull.x * dt, -1100, 1100) * (1 - .25f * dt);
        r->v.y = clampf(r->v.y + pull.y * dt, -1100, 1100) * (1 - .25f * dt);
        r->p.x += r->v.x * dt; r->p.y += r->v.y * dt;
        r->a += r->w * dt;
        for (int q = 0; q < 4 && collide(r) > 1; q++) { }       /* in a corner she touches two walls */
        for (int q = 0; q < r->n; q++) {
            loose_t *c = &r->c[q];
            c->vel.x += (-c->off.x * 420 - c->vel.x * 9) * dt; c->vel.y += (-c->off.y * 420 - c->vel.y * 9) * dt;
            c->off.x = clampf(c->off.x + c->vel.x * dt, -20, 20); c->off.y = clampf(c->off.y + c->vel.y * dt, -20, 20);
        }
    }
}

static vec2 where(const rattle_t *r, const loose_t *c, float cs, float sn)
{
    return (vec2){r->p.x + (cs * c->home.x - sn * c->home.y) * r->size + c->off.x, r->p.y + (sn * c->home.x + cs * c->home.y) * r->size + c->off.y};
}

void rattle_add(cubelist_t *l, const rattle_t *r, vec2 shadow)
{
    const float c = fcos(r->a), s = fsin(r->a), h = 3.5f * r->size;
    cube_rot_t flat = {.n[4] = {0, 0, 1}};
    for (int j = 0; j < 8; j++) { const float x = j & 1 ? h : -h, y = j & 2 ? h : -h; flat.corner[j] = v3(c * x - s * y, s * x + c * y, 0); }
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < r->n; i++) {
        const vec2 p = where(r, &r->c[i], c, s);
        if (pass) cubelist_add(l, &flat, v3(p.x, p.y, 0), 1, 0, (rgb_t){36, 42, 28}, 1 / .35f, 0);
        else cubelist_add(l, &flat, v3(p.x + shadow.x, p.y - shadow.y, -5), 1, 0, (rgb_t){127, 138, 102}, 1 / .35f, 0);
    }
}

void rattle_burst(const rattle_t *r, spill_t *s, uint32_t seed)
{
    spill_start(s, seed);
    const float c = fcos(r->a), sn = fsin(r->a);
    for (int i = 0; i < s->n; i++) {            /* both lists were filled in the same order */
        const vec2 p = where(r, &r->c[i], c, sn);
        const float dx = p.x - r->p.x, dy = p.y - r->p.y;
        cube_t *q = &s->c[i];
        q->p = v3(p.x, p.y, 0);
        q->r = v3(0, 0, r->a);
        q->size = LCD_CELL * r->size;
        q->wait = unit(&s->seed) * .09f;
        const float out = 3.2f + unit(&s->seed) * 3.4f;
        q->v = v3(r->v.x * .7f - r->w * dy + dx * out + (unit(&s->seed) - .5f) * 160,
                  r->v.y * .7f + r->w * dx + dy * out + 140 + (unit(&s->seed) - .5f) * 160, 160 + unit(&s->seed) * 420);
    }
}
