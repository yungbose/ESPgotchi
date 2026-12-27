#include "hair.h"
#include <stdlib.h>
#include <string.h>

enum { KIDS = 7, LINES = 3 * KIDS };
typedef struct { float diffuse, specular; } light_t;
typedef struct { vec3 offset, fan; float shade; } kid_t;   /* fan: how far its tip strays from the tuft */
typedef struct {
    vec3 p[4], colour;
    float seg[3];
    light_t light;
    kid_t kids[KIDS];
} guide_t;

/* Keep the springs together, away from the much larger rest and drawing data. */
typedef struct {
    vec3 o, u, n;
    float len, inv_len;
    uint8_t kind;
    bool awake, head, brushed, ear;
} strand_t;
/* Scan the brush points without fetching springs or drawing data for misses. */
typedef struct {
    vec3 p;
    float nx, nz, spine, head;
    uint16_t index;
    bool on_head;
} middle_t;
typedef struct { float bend2; int index; } candidate_t;
typedef struct { int16_t xy[8]; uint16_t colour[3]; } path_t;
typedef struct { path_t path[KIDS]; uint16_t alpha[3]; } tuft_t;
_Static_assert(2 * sizeof(tuft_t) % 64 == 0, "Split the prepared coat on a cache line");
typedef struct {
    _Alignas(64) int awake;
    int candidates, touched, ntufts;
    int16_t box[4];
} part_t;
struct hair {
    int count, split, nawake, ntufts, touched;
    int16_t box[4];         /* of the prepared paths, sixteenths of a pixel */
    uint32_t seed;
    strand_t *strand;
    guide_t *guide;
    candidate_t *heap;
    tuft_t *tufts;
    void (*both)(void (*fn)(void *, int), void *);
    part_t *part;
    uint16_t *centre, *awake;  /* the two lists grow outwards from a cache line boundary */
    int16_t (*front)[2];    /* where each brush point is on screen, at rest and from the front */
    middle_t *middle;
    int middles, mid_split;
};

size_t hair_size(int count)
{
    if (count < 1 || count > HAIR_MAX) return 0;
    return sizeof(hair_t) + 63 + 2 * sizeof(part_t)
        + ((count + 31) & ~31) * (sizeof(strand_t) + sizeof(candidate_t) + sizeof(uint16_t))
        + count * (sizeof(guide_t) + sizeof(tuft_t) + sizeof(middle_t) + 2 * sizeof(int16_t));
}

void hair_set_both(hair_t *h, void (*both)(void (*)(void *, int), void *))
{
    h->both = both;
}

static void run(hair_t *h, void (*fn)(void *, int), void *ctx)
{
    if (h->both) h->both(fn, ctx);
    else { fn(ctx, 0); fn(ctx, 1); }
}

static float random_unit(hair_t *h)
{
    uint32_t x = h->seed;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    h->seed = x;
    return (x >> 8) * (1.f / 16777216);
}

static light_t lit(vec3 a, vec3 b)
{
    const vec3 key = {-.42f, .62f, .66f};
    vec3 t = v3_sub(b, a);
    float d = v3_dot(t, key), len2 = v3_dot(t, t);
    float s2 = len2 > 0 ? fmaxf(0, 1 - d * d / len2) : 1;
    float s4 = s2 * s2, s8 = s4 * s4;
    return (light_t){sqrtf(s2), s8 * s8 * s4 * s2};
}

/* design/model.py, limb(): the hair that grows on an ear rather than on her head. */
static bool on_ear(vec3 p)
{
    const float a = fabsf(p.x);
    if (p.y > 15.7f) return (a > 5.1f && p.y > 22.7f && p.y > 20.7f + (7.7f - a) * 1.1f) || (a > 6.7f && p.z < 1.4f);
    return a > 7.3f && p.z < .6f && p.y > 11;
}

bool hair_init(hair_t *h, void *data, size_t bytes, uint32_t seed)
{
    uint16_t count;
    if (bytes < sizeof count) return false;
    memcpy(&count, data, sizeof count);
    if (!hair_size(count) || bytes < sizeof count + count * 19 * sizeof(int16_t)) return false;
    *h = (hair_t){.count = count, .seed = seed ? seed : 1};
    /* Even malloc needn't be cache aligned. Each writable array starts on
     * a fresh line and splits on a multiple of 32 two-byte indices. */
    int padded = (count + 31) & ~31;
    h->split = (count/2 + 16) & ~31;
    h->part = (part_t *)(((uintptr_t)(h + 1) + 63) & ~(uintptr_t)63);
    h->part[0] = h->part[1] = (part_t){0};
    h->strand = (strand_t *)(h->part + 2);
    h->heap = (candidate_t *)(h->strand + padded);
    uint16_t *ids = (uint16_t *)(h->heap + padded);
    h->awake = h->centre = ids + h->split;
    h->tufts = (tuft_t *)(ids + padded);
    h->guide = (guide_t *)(h->tufts + count);
    h->middle = (middle_t *)(h->guide + count);
    h->front = (int16_t (*)[2])(h->middle + count);
    const mat3 front = cam_matrix(0, LEBU_PITCH);

    for (int i = 0; i < count; i++) {
        int16_t v[19];
        memcpy(v, (uint8_t *)data + sizeof count + i * sizeof v, sizeof v);
        guide_t *g = &h->guide[i];
        strand_t *s = &h->strand[i];
        for (int j = 0; j < 4; j++)
            g->p[j] = v3_scale(v3(v[3*j], v[3*j+1], v[3*j+2]), .01f);
        *s = (strand_t){.n = v3_scale(v3(v[12], v[13], v[14]), .001f), .kind = v[15], .head = v[1] > 1570, .ear = v[15] == 2 || on_ear(g->p[0])};
        for (int j = 0; j < 3; j++) {
            g->seg[j] = v3_len(v3_sub(g->p[j+1], g->p[j]));
            s->len += g->seg[j];
        }
        if (s->len == 0) return false;
        s->inv_len = 1 / s->len;
        if (!s->ear) {
            /* The weights in lean_carry depend only on the rest point. */
            vec3 p = g->p[1];
            float wh = ease((p.y - 15 + 1.5f) * .25f), ws = ease((p.y - 3.5f) * .125f);
            ws *= 1 - clampf((p.z - 2) * .5f, 0, 1) * clampf((9.5f - p.y) * (1.f/3), 0, 1);
            int j = h->middles++;
            if (i < h->split) h->mid_split++;
            h->middle[j] = (middle_t){p, s->n.x, s->n.z, fmaxf(ws, wh), wh, i, s->head};
            vec2 at = project(mat3_mul(&front, model_px(p)));
            h->front[j][0] = (int16_t)at.x; h->front[j][1] = (int16_t)at.y;
        }
        g->colour = v3(v[16], v[17], v[18]);
        g->light = lit(g->p[1], g->p[3]);
        for (int j = 0; j < KIDS; j++) {
            kid_t *k = &g->kids[j];
            k->offset.x = (random_unit(h) - .5f) * .8f;
            k->offset.y = (random_unit(h) - .5f) * .8f;
            k->offset.z = (random_unit(h) - .5f) * .3f;
            /* Seven parallel strands look like a ribbon. Let the tips wander, more on long hair. */
            float wander = fminf(.34f * s->len, 1.5f);
            k->fan.x = (random_unit(h) - .5f) * wander;
            k->fan.y = (random_unit(h) - .5f) * wander;
            k->fan.z = (random_unit(h) - .5f) * wander * .4f;
            k->shade = .78f + random_unit(h) * .42f;
        }
    }
    return true;
}

void hair_rest(hair_t *h)
{
    while (h->nawake) {
        strand_t *s = &h->strand[h->awake[--h->nawake]];
        s->o = s->u = v3(0, 0, 0);
        s->awake = s->brushed = false;
    }
    h->ntufts = h->touched = 0;
    h->part[0].awake = h->part[1].awake = 0;
    h->awake = h->centre;
}

static void join_lists(hair_t *h)
{
    h->awake = h->centre - h->part[0].awake;
    h->nawake = h->part[0].awake + h->part[1].awake;
}

typedef struct { vec3 body, head; } view_t;

static view_t directions(float yaw, const lean_t *lean)
{
    float u = lean->on > .5f ? lean_turn(lean) : 0;
    float b = (7*u - yaw) * RAD, a = (22*u - yaw) * RAD;
    return (view_t){v3(-fsin(b), 0, fcos(b)), v3(-fsin(a), 0, fcos(a))};
}

static bool faces(const strand_t *s, view_t view)
{
    return v3_dot(s->n, s->head ? view.head : view.body) > .12f;
}

typedef struct {
    hair_t *h;
    vec2 at, delta;
    float yaw, pitch;
    const lean_t *lean;
} brush_t;

static void stroke_part(void *ctx, int part)
{
    const brush_t *b = ctx;
    hair_t *h = b->h;
    const lean_t *lean = b->lean;
    float yaw = b->yaw, pitch = b->pitch;
    vec2 at = b->at, delta = b->delta;
    mat3 cam = cam_matrix(yaw, pitch);
    view_t view = directions(yaw, lean);
    float parting = 2.6f * fminf(1, sqrtf(delta.x*delta.x + delta.y*delta.y) / 3);
    float c = fcos(yaw*RAD), sn = fsin(yaw*RAD);
    int end = part ? h->middles : h->mid_split;
    const bool cached = lean->on > .5f && lean->pose == 1000 + lean_side(lean) + 32 * lean_height(lean);
    int n = h->part[part].awake;
    for (int j = part ? h->mid_split : 0; j < end; j++) {
        /* Leaning and turning move a strand by at most about 90 px, and the brush is 44: most can be ruled out at a glance. */
        if (abs(h->front[j][0] - (int)at.x) > 134 || abs(h->front[j][1] - (int)at.y) > 134) continue;
        const middle_t *mid = &h->middle[j];
        vec3 eye = mid->on_head ? view.head : view.body;
        if (mid->nx*eye.x + mid->nz*eye.z <= .12f) continue;
        vec3 m = mid->p;
        if (lean->on > .5f && mid->spine > 0) {
            if (!cached) m = lean_carry(lean, m);
            else {
                const vec3 base = {0, 3.5f, -1};
                vec3 full = v3_add(base, mat3_mul(&lean->spine, v3_sub(m, base)));
                m = v3_add(m, v3_scale(v3_sub(full, m), mid->spine));
                if (mid->head > 0) {
                    vec3 head = v3_add(lean->neck, mat3_mul(&lean->head, v3_sub(m, lean->neck)));
                    m = v3_add(m, v3_scale(v3_sub(head, m), mid->head));
                }
            }
        }
        vec3 p = mat3_mul(&cam, model_px(m));
        /* Test the brush radius before the perspective divide. */
        float z = 1 - p.z * (1 / LEBU_FOCAL);
        float x = (240 - at.x)*z + p.x, y = (240 - at.y)*z - p.y;
        float d2 = x*x + y*y;
        if (d2 >= 44*44*z*z) continue;
        int i = mid->index;
        strand_t *s = &h->strand[i];
        float scale = 1 / z, d = sqrtf(d2) * scale;
        float w = fmaxf(0, 1 - d * (1.f/44));
        w = sqrtf(w * sqrtf(w));     /* close to the prototype's w^0.7, and powf is slow here */
        float gain = (16 / LEBU_Q) * fminf(1.6f, .5f + s->len * .35f) * w;
        float spread = parting * w * scale / (d + 6);
        float fx = delta.x * gain + x * spread, fy = -delta.y * gain - y * spread, fz = 1.2f * w;
        if (m.y < 15.8f && fy > 0) fy *= .3f;
        s->u = v3_add(s->u, v3(c*fx + sn*fz, fy, c*fz - sn*fx));
        s->brushed = true;
        if (!s->awake) {
            s->awake = true;
            h->centre[part ? n : -1-n] = i;
            n++;
        }
    }
    h->part[part].awake = n;
}

void hair_stroke(hair_t *h, vec2 at, vec2 delta, float yaw, float pitch, const lean_t *lean)
{
    brush_t brush = {h, at, delta, yaw, pitch, lean};
    run(h, stroke_part, &brush);
    join_lists(h);
}

typedef struct {
    hair_t *h;
    float dt;
    view_t view;
    bool prepare;
} springs_t;

static void step_part(void *ctx, int part)
{
    const springs_t *job = ctx;
    hair_t *h = job->h;
    part_t *out = &h->part[part];
    candidate_t *heap = h->heap + (part ? h->split : 0);
    int active = 0, n = 0, j = 0;
    /* Match the two old ticks above 36 ms, keeping the spring in registers
     * for both. A single 50 ms Euler step damps the rebound too quickly. */
    int steps = job->dt > .036f ? 2 : job->dt > 0;
    float dt = steps == 2 ? job->dt * .5f : job->dt;
    float drag = 1 - 6.5f*dt;
    for (; j < out->awake; j++) {
        int i = h->centre[part ? j : -1-j];
        strand_t *s = &h->strand[i];
        vec3 o = s->o, u = s->u;
        float spring = (s->len > 3 ? 46 : 95) * dt;
        float limit = s->len * .95f, quiet = s->len * .01f;
        for (int k = 0; k < steps; k++) {
            u = v3_sub(v3_scale(u, drag), v3_scale(o, spring));
            o = v3_add(o, v3_scale(u, dt));
            float m2 = v3_dot(o, o), d = v3_dot(o, s->n);
            if (d < 0) o = v3_sub(o, v3_scale(s->n, .8f*d));
            if (m2 > limit*limit) o = v3_scale(o, limit / sqrtf(m2));
            if ((!s->brushed || k) && m2 < quiet*quiet && v3_dot(u, u) < 46*quiet*quiet) {
                s->awake = false;
                o = u = v3(0, 0, 0);
                break;
            }
        }
        if (steps) {
            s->o = o;
            s->u = u;
            s->brushed = false;
        }
        if (!s->awake) continue;
        if (active != j) h->centre[part ? active : -1-active] = i;
        active++;
        if (job->prepare) {
            float b2 = v3_dot(o, o) * s->inv_len * s->inv_len;
            if (b2 >= .09f*.09f && faces(s, job->view)) heap[n++] = (candidate_t){b2, i};
        }
    }
    out->touched = j;
    out->awake = active;
    out->candidates = n;
}

void hair_step(hair_t *h, float dt)
{
    h->touched = 0;
    if (!h->nawake) return;
    springs_t job = {.h = h, .dt = dt};
    run(h, step_part, &job);
    join_lists(h);
    h->touched = h->part[0].touched + h->part[1].touched;
}

/* One Newton step gives a reciprocal square root within 0.2%. */
static float inv_sqrt(float x)
{
    uint32_t bits;
    memcpy(&bits, &x, sizeof bits);
    bits = 0x5f3759dfu - (bits >> 1);
    float y;
    memcpy(&y, &bits, sizeof y);
    return y * (1.5f - .5f*x*y*y);
}

static void bend(const guide_t *g, vec3 offset, vec3 q[4])
{
    static const float weight[] = {.214798f, .566855f, 1}; /* (i/3)^1.4 */
    q[0] = g->p[0];
    for (int i = 0; i < 3; i++) {
        vec3 t = v3_sub(v3_add(g->p[i+1], v3_scale(offset, weight[i])), q[i]);
        float d2 = v3_dot(t, t);
        vec3 step = d2 > 0 ? v3_scale(t, g->seg[i] * inv_sqrt(d2)) : v3_sub(g->p[i+1], g->p[i]);
        q[i+1] = v3_add(q[i], step);
    }
}

/* A max heap lets us stop as soon as enough unoccluded tufts fit. */
static void sift(candidate_t *heap, int i, int n)
{
    candidate_t top = heap[i];
    for (int child = 2*i + 1; child < n; child = 2*i + 1) {
        if (child+1 < n && heap[child+1].bend2 > heap[child].bend2) child++;
        if (top.bend2 >= heap[child].bend2) break;
        heap[i] = heap[child];
        i = child;
    }
    heap[i] = top;
}

typedef struct {
    hair_t *h;
    const lean_t *lean;
    mat3 cam;
    vec2 chin;
    int count, split, take;
} coat_t;

static bool tuft(const coat_t *coat, candidate_t top, tuft_t *out, int16_t box[4])
{
    const hair_t *h = coat->h;
    const lean_t *lean = coat->lean;
    const mat3 cam = coat->cam;
    vec2 chin = coat->chin;
    const guide_t *g = &h->guide[top.index];
    const strand_t *s = &h->strand[top.index];
    vec3 q[4];
    bend(g, s->o, q);
    if (lean->on > .5f) {
        vec3 root = v3_sub(lean_carry(lean, g->p[0]), g->p[0]);
        vec3 tip = v3_sub(lean_carry(lean, g->p[3]), g->p[3]);
        vec3 step = v3_scale(v3_sub(tip, root), 1.f/3);
        for (int i = 0; i < 4; i++) q[i] = v3_add(q[i], v3_add(root, v3_scale(step, i)));
    }

    vec3 p[4];
    float scale[4];
    for (int i = 0; i < 4; i++) {
        p[i] = mat3_mul(&cam, model_px(q[i]));
        scale[i] = LEBU_FOCAL / (LEBU_FOCAL - p[i].z);
        if (g->p[0].y < 15.8f && 240 - p[i].y * scale[i] < chin.y &&
            fabsf(240 + p[i].x * scale[i] - chin.x) < 58) return false;
    }

    light_t light = lit(q[1], q[3]);
    bool pale = g->colour.x > 120;
    float gain = 1 + (light.diffuse - g->light.diffuse) * (pale ? .3f : .75f);
    gain = clampf(gain, pale ? .93f : .8f, 1.4f) * (1 + .12f * v3_dot(s->o, s->n) * s->inv_len);
    float spec = (light.specular - g->light.specular) * (s->kind == 1 ? 26 : 58);
    /* The highlight takes the hair's own tint: white light on orange rim-lit hair turns it pink. */
    float most = fmaxf(g->colour.x, fmaxf(g->colour.y, g->colour.z)) + 1;
    vec3 shine = v3_scale(v3_add(v3(.2f, .19f, .18f), v3_scale(g->colour, .8f / most)), spec);
    /* The short coat on her head is fine and close: a hint of movement, not separate strands. */
    const float fine = ease((s->len - .7f) * (1 / 2.3f));
    float opacity = top.bend2 >= .39f*.39f ? 1 : ease((sqrtf(top.bend2) - .09f) * (1.f/.3f));
    float alpha = (32 * 256) * opacity * (pale ? .16f + .84f * fine : .34f + .66f * fine);
    for (int i = 0; i < 3; i++) out->alpha[i] = (uint16_t)(alpha * (.62f - .1f*i) + .5f);
    for (int j = 0; j < KIDS; j++) {
        const kid_t *kid = &g->kids[j];
        path_t *path = &out->path[j];
        vec3 offset = v3_scale(mat3_mul(&cam, kid->offset), LEBU_Q), fan = v3_scale(mat3_mul(&cam, kid->fan), LEBU_Q);
        static const float stray[4] = {0, .15f, .5f, 1};
        float m = gain * (pale ? .5f + kid->shade * .5f : kid->shade);
        for (int i = 0; i < 4; i++) {
            vec3 d = v3_add(v3_scale(offset, 1 - i*.14f), v3_scale(fan, stray[i]));
            /* First-order perspective across the tuft, in sixteenths of a pixel. */
            float k = scale[i] * (1 + d.z * scale[i] * (1 / LEBU_FOCAL));
            int16_t x = (int16_t)((240 + (p[i].x + d.x)*k) * 16 + .5f);
            int16_t y = (int16_t)((240 - (p[i].y + d.y)*k) * 16 + .5f);
            path->xy[2*i] = x;
            path->xy[2*i+1] = y;
            if (x < box[0]) box[0] = x;
            if (y < box[1]) box[1] = y;
            if (x > box[2]) box[2] = x;
            if (y > box[3]) box[3] = y;
        }
        for (int i = 0; i < 3; i++) {
            float e = m * (pale ? .97f + i*.03f : .74f + i*.16f);
            path->colour[i] = rgb565(g->colour.x * e + shine.x, g->colour.y * e + shine.y, g->colour.z * e + shine.z);
        }
    }
    return true;
}

static void paths_part(void *ctx, int part)
{
    const coat_t *coat = ctx;
    hair_t *h = coat->h;
    part_t *out = &h->part[part];
    int first = part ? coat->split : 0, end = part ? coat->take : coat->split;
    tuft_t *tufts = h->tufts + first;
    out->box[0] = out->box[1] = INT16_MAX;
    out->box[2] = out->box[3] = INT16_MIN;
    int n = 0;
    for (int i = first; i < end; i++) {
        candidate_t top = h->heap[coat->count-1-i];
        if (tuft(coat, top, tufts+n, out->box)) n++;
    }
    out->ntufts = n;
}

static candidate_t pop(candidate_t *heap, int *n)
{
    candidate_t top = heap[0];
    heap[0] = heap[--*n];
    if (*n) sift(heap, 0, *n);
    return top;
}

int hair_frame(hair_t *h, float dt, float yaw, float pitch, const lean_t *lean, int max_lines)
{
    h->touched = h->ntufts = 0;
    if (!h->nawake) return 0;
    springs_t job = {h, dt, directions(yaw, lean), max_lines >= LINES};
    run(h, step_part, &job);
    join_lists(h);
    h->touched = h->part[0].touched + h->part[1].touched;

    int left = h->part[0].candidates, right = h->part[1].candidates;
    int n = left + right;
    if (!n) return 0;
    /* A single ranking across both halves. Store the winners in the space
     * vacated by the heap, strongest last, so scheduling cannot affect blends. */
    memmove(h->heap + left, h->heap + h->split, right * sizeof(candidate_t));
    for (int i = n/2 - 1; i >= 0; i--) sift(h->heap, i, n);
    int take = n < max_lines/LINES ? n : max_lines/LINES;
    mat3 cam = cam_matrix(yaw, pitch);
    vec3 chin3 = lean_carry(lean, v3(0, 14.4f, 6.5f));
    vec2 chin = project(mat3_mul(&cam, model_px(chin3)));
    int split = (take/2 + 1) & ~1;     /* two whole tufts end on a cache line */
    coat_t coat = {h, lean, cam, chin, n, split, take};
    for (int i = 0; i < take; i++) {
        candidate_t top = pop(h->heap, &n);
        h->heap[n] = top;
    }
    run(h, paths_part, &coat);
    const part_t *a = &h->part[0], *b = &h->part[1];
    for (int i = 0; i < 4; i++) {
        bool first = i < 2 ? a->box[i] < b->box[i] : a->box[i] > b->box[i];
        h->box[i] = first ? a->box[i] : b->box[i];
    }
    /* Hidden bib tufts leave gaps. Close them and use the next best visible
     * tufts to fill the same line budget. */
    if (a->ntufts < split)
        memmove(h->tufts + a->ntufts, h->tufts + split, b->ntufts * sizeof(tuft_t));
    h->ntufts = a->ntufts + b->ntufts;
    while (n && h->ntufts < take) {
        if (tuft(&coat, pop(h->heap, &n), h->tufts + h->ntufts, h->box)) h->ntufts++;
    }
    return h->ntufts * LINES;
}

int hair_prepare(hair_t *h, float yaw, float pitch, const lean_t *lean, int max_lines)
{
    return hair_frame(h, 0, yaw, pitch, lean, max_lines);
}

bool hair_bounds(const hair_t *h, int box[4])
{
    for (int i = 0; i < 4; i++) box[i] = h->box[i] >> 4;
    return h->ntufts > 0;
}

/* Same soft edges as ras_blend_line. Advance in 16.16 so clipping to a band
 * skips exactly the same steps as drawing from the start of the line. */
static void draw_segment(const surf_t *s, vec2 a, vec2 b, float width, uint16_t colour, uint32_t alpha)
{
    if (!alpha || (a.y < s->y0 - 3 && b.y < s->y0 - 3) || (a.y > s->y1 + 3 && b.y > s->y1 + 3)) return;
    bool steep = fabsf(b.y - a.y) > fabsf(b.x - a.x);
    if (steep) { a = (vec2){a.y, a.x}; b = (vec2){b.y, b.x}; }
    if (a.x > b.x) { vec2 tmp = a; a = b; b = tmp; }
    if (b.x - a.x < .001f) return;
    float slope = (b.y - a.y) / (b.x - a.x);
    int start = (int)floorf(a.x + .5f), end = (int)floorf(b.x + .5f);
    if (end <= start) end = start + 1;
    int lo = steep ? s->y0 : 0, hi = steep ? s->y1 : s->w;
    if (start >= hi || end <= lo) return;
    float r2 = 1 + slope*slope;
    int step = (int)(slope * 65536), radius = (int)(width * 32768 * r2 * inv_sqrt(r2));
    int mid = (int)((a.y + (start + .5f - a.x) * slope) * 65536);
    if (start < lo) { mid += (lo - start) * step; start = lo; }
    if (end > hi) end = hi;
    for (int i = start; i < end; i++, mid += step) {
        int left = mid - radius, right = mid + radius;
        for (int j = left >> 16; j <= (right >> 16); j++) {
            int x = steep ? j : i, y = steep ? i : j;
            if (x < 0 || x >= s->w || y < s->y0 || y >= s->y1) continue;
            int l = j * 65536, r = l + 65536;
            int coverage = (right < r ? right : r) - (left > l ? left : l);
            uint16_t *pixel = &s->px[y * s->w + x];
            *pixel = mix565(*pixel, colour, (coverage * alpha + (1u << 23)) >> 24);
        }
    }
}

void hair_draw(const surf_t *s, const hair_t *h, vec2 origin, vec2 shear, vec2 scale)
{
    for (int t = 0; t < h->ntufts; t++) for (int j = 0; j < KIDS; j++) {
        const path_t *path = &h->tufts[t].path[j];
        vec2 p[4];
        for (int i = 0; i < 4; i++) {
            float x = path->xy[2*i] * (1.f/16) - origin.x;
            float height = origin.y - path->xy[2*i+1] * (1.f/16);
            p[i].x = origin.x + scale.x * x + shear.x * height;
            p[i].y = origin.y - scale.y * height + shear.y * x;
        }
        for (int i = 0; i < 3; i++)
            draw_segment(s, p[i], p[i+1], 1.4f - i*.3f, path->colour[i], h->tufts[t].alpha[i]);
    }
}
