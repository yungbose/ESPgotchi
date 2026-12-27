#include "lean.h"

static const vec3 base = {0, 3.5f, -1}, neck = {0, 15, .2f};

void lean_stroke(lean_t *l, vec2 at, vec2 delta)
{
    l->stroked = true;
    l->since = 0;
    l->gx = clampf((at.x - 240) / 95 + delta.x * .045f, -1, 1);
    l->gy = clampf((235 - at.y) / 105 - delta.y * .04f, -1, 1);
    l->vx += delta.x * .05f;
    l->vy -= delta.y * .05f;
    l->vsquash += fminf(6, sqrtf(delta.x * delta.x + delta.y * delta.y)) * .012f;
}

/* As in Math.round, a tie goes towards the more positive pose. */
static int sides(const lean_t *l) { return l->sides ? l->sides : 4; }
static int heights(const lean_t *l) { return l->heights ? l->heights : 1; }
int lean_side(const lean_t *l) { return (int)floorf(clampf(l->x, -1, 1) * sides(l) + .5f); }
int lean_height(const lean_t *l) { return (int)floorf(clampf(l->y, -1, 1) * heights(l) + .5f); }
float lean_turn(const lean_t *l) { return (float)lean_side(l) / sides(l); }

static vec3 rotate_about(const mat3 *r, vec3 p, vec3 pivot)
{
    return v3_add(pivot, mat3_mul(r, v3_sub(p, pivot)));
}

static int pose_index(int side, int height) { return 1000 + side + 32 * height; }   /* never 0 */

static void set_pose(lean_t *l, int side, int height)
{
    float u = (float)side / sides(l), h = (float)height / heights(l);
    l->spine = mat3_euler(v3((2 - 3 * h) * RAD, 7 * u * RAD, -8 * u * RAD));
    l->head = mat3_euler(v3((2 - 13 * h) * RAD, 15 * u * RAD, -9 * u * RAD));
    l->neck = rotate_about(&l->spine, neck, base);
    l->pose = pose_index(side, height);
}

void lean_step(lean_t *l, bool held, bool busy, float dt)
{
    l->since += dt;
    held = held || (l->stroked && l->since < .18f);
    if (!held) l->gx = l->gy = 0;
    l->vx += ((l->gx - l->x) * 95 - l->vx * 9) * dt;
    l->vy += ((l->gy - l->y) * 95 - l->vy * 9) * dt;
    l->vsquash += (-l->squash * 170 - l->vsquash * 9) * dt;
    l->x += l->vx * dt;
    l->y += l->vy * dt;
    l->squash += l->vsquash * dt;
    if (busy || (!held && fabsf(l->x) + fabsf(l->y) < .12f)) l->on = fmaxf(0, l->on - dt * 7);
    else if (held) l->on = fminf(1, l->on + dt * 7);
    if (l->on > .5f) {
        int side = lean_side(l), height = lean_height(l);
        if (l->pose != pose_index(side, height)) set_pose(l, side, height);
    }
}

vec3 lean_carry(const lean_t *l, vec3 p)
{
    if (l->on <= .5f) return p;
    int side = lean_side(l), height = lean_height(l);
    lean_t local = {.sides = l->sides, .heights = l->heights};
    if (l->pose != pose_index(side, height)) {
        /* A pose supplied directly, before lean_step. */
        set_pose(&local, side, height);
        l = &local;
    }
    float wh = ease((p.y - neck.y + 1.5f) * .25f), ws = ease((p.y - base.y) * .125f);
    /* Her front legs stay planted: the same weights as the rig. */
    ws *= 1 - clampf((p.z - 2) * .5f, 0, 1) * clampf((9.5f - p.y) * (1.f/3), 0, 1);
    vec3 full = rotate_about(&l->spine, p, base);
    vec3 q = v3_add(p, v3_scale(v3_sub(full, p), fmaxf(ws, wh)));
    if (wh > 0) {
        vec3 head = rotate_about(&l->head, q, l->neck);
        q = v3_add(q, v3_scale(v3_sub(head, q), wh));
    }
    return q;
}
