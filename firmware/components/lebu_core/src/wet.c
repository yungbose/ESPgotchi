/* Layers of cells (spit, its last trace, breath, smudges), each drying by itself, and a few heavy drips that are soft balls melting
 * into one field. Every frame they become one surface, h, and the drawing bends and lights the picture by its slope. */
#include "wet.h"
#include <string.h>

enum { N = WET_N, C = WET_CELL, M = WET_N + 3, R = WET_REACH, RING = 2 * WET_REACH + 1, STRANDS = 8, BLOBS = 10, SEGMENTS = 20, BAND = 12, LANES = 32 };
/* What a cell remembers. Swiped: 0 never, FRESH in the stroke the finger is still making, ONCE by one before it.
 * LAST: part of the last lick. PASSED: the tongue has gone right over it. The four bits above: how much was there before
 * that lick, in sixteens. */
enum { FRESH = 1, ONCE = 2, SWIPED = 3, LAST = 4, PASSED = 8 };
#define FINGER 28.f
#define WIPE_S .12f
#define SKIN 576            /* the surface is where the field, 1024 to a whole, passes this: a lone ball of radius r then shows a radius of r */
#define OUT (-500)          /* the surface where there is nothing: well below the glass, so that edges are steep */
#define SMALLEST 8.f       /* a drip never looks smaller than this: it goes flat instead */
#define SMALLEST_GOB 12.5f /* these land by themselves, away from the film, where a small one is a bead */
#define GONE_S 1.f          /* and takes this long about it */

/* A cell loses rate * (its value + more) a second, at most `top`. Rows are settled a few a tick; until then the loss is worked out as
 * they are read. */
typedef struct {
    uint8_t c[N * N];
    uint8_t start[N], end[N];          /* [start, end) on each row, end zero when dry */
    float seen[N], t, rate, more, top;
    int x0, y0, x1, y1;                 /* cells in use, inclusive; none if x1 < x0 */
    int nx0, ny0, nx1, ny1, row;        /* the same, as this round of settling finds them */
} layer_t;
typedef struct { int g, d, top; } loss_t;       /* of a row since it was settled: value * g - d, or value - top if that is more, in 65536ths */
/* A strand hangs from a, bends through m and ends in a heavy head h. */
typedef struct { vec2 a, m, mv, h, hv; float r0, r, neck, wait, recoil; int seed; bool on; } strand_t;
typedef struct {
    vec2 p, v;
    float r, age, flat, fly;
    int seed;
    enum { DRIP, SLAP, GOB, NOSE, SWALLOWED, WIPED } kind;      /* GOB: a drip that was flung */
} blob_t;
static bool on_glass(const blob_t *b) { return b->fly <= 0 && b->kind <= GOB; }

typedef struct { int16_t lo, hi; } span_t;       /* inclusive */
typedef struct { int16_t x0, y0, x1, y1; float x, y, inv, aspect; int full; } ball_t;

struct wet {
    layer_t spit, trace, fog, paw;
    uint8_t mark[N * N];
    uint8_t fixed[N * N / 4];           /* two swipe bits per cell for trace and paw, which never sag */
    int16_t h[M * M];                   /* the surface at the corners of the cells, from one before the screen to one after */
    int16_t from[M], to[M];             /* of each row of it, the part that is above the glass */
    span_t used[M];                     /* corners written last time this row was filled */
    ball_t balls[STRANDS * (SEGMENTS + 2) + BLOBS * 5];    /* a head and up to four lobes */
    int nballs, by0, by1;
    strand_t s[STRANDS];
    blob_t b[BLOBS];
    int nb;
    vec2 nose;
    bool close;
    uint32_t rng;
    vec2 sag;                           /* how far the spit has slid */
    float light;                        /* how far the light has moved with the tilt */
    /* the lick */
    float way, since;
    vec2 heading;
    int now, laid, seed, visible;       /* number of film cells still above the glass */
    bool licking, due, broad;
    /* the finger */
    vec2 last, v;
    float wiping, rubbing;
    bool touching;
    wet_said_t said;
    int gx0, gy0, gx1, gy1;             /* corners filled in this frame, inclusive; none if gx1 < gx0 */
    span_t source[480 / BAND];         /* columns the refraction can sample in each band */
    span_t cover[480], fade[480];      /* the tongue and the outside of its soft edge */
    uint8_t opacity[480];
    int top, bottom;
    uint16_t (*ring)[RING][480];
};

/* ---- small things ---- */
static float rnd(wet_t *w) { uint32_t x = w->rng; x ^= x << 13; x ^= x >> 17; x ^= x << 5; w->rng = x; return (x >> 8) * (1.f / 16777216.f); }
static int hash(int x, int y) { uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u; h = (h ^ h >> 13) * 1274126177u; return (h ^ h >> 16) & 255; }
/* Smooth noise, 0..255; 256 to a step. */
static int noise(int x, int y)
{
    const int i = x >> 8, j = y >> 8;
    int u = x & 255, v = y & 255;
    u = u * u * (768 - 2 * u) >> 16; v = v * v * (768 - 2 * v) >> 16;
    const int a = (hash(i, j) << 8) + (hash(i + 1, j) - hash(i, j)) * u, b = (hash(i, j + 1) << 8) + (hash(i + 1, j + 1) - hash(i, j + 1)) * u;
    return (a + ((b - a) >> 8) * v) >> 8;
}
static float len2(vec2 a) { return sqrtf(a.x * a.x + a.y * a.y); }
static vec2 lerp2(vec2 a, vec2 b, float t) { return (vec2){mixf(a.x, b.x, t), mixf(a.y, b.y, t)}; }
static inline int least(int a, int b) { return a < b ? a : b; }
static inline int most(int a, int b) { return a > b ? a : b; }
static inline int size(int a) { return a < 0 ? -a : a; }
static inline int within(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

/* ---- layers ---- */
static bool any(const layer_t *l) { return l->x1 >= l->x0; }
static void empty(layer_t *l)
{
    l->x0 = l->y0 = l->nx0 = l->ny0 = N; l->x1 = l->y1 = l->nx1 = l->ny1 = -1;
    l->row = 0; l->t = 0;
    memset(l->start, N, sizeof l->start);
}
static loss_t loss(const layer_t *l, int y)
{
    /* A row outside the drying pass can have been idle for minutes. */
    if (!l->end[y]) return (loss_t){65536, 0, 0};
    const float k = l->rate * (l->t - l->seen[y]);
    return (loss_t){(int)(65536 * (1 - k)), (int)(65536 * k * l->more), (int)(65536 * l->top * (l->t - l->seen[y]))};
}
/* In 65536ths; below 0 it is dry. */
static inline int after(int c, loss_t o) { const int v = c * o.g - o.d, w = (c << 16) - o.top; return v > w ? v : w; }
static inline int get(int c, loss_t o) { const int v = after(c, o); return v > 0 ? v >> 16 : 0; }
static void put(layer_t *l, int x, int y, int v, loss_t o)
{
    if (v > 0) {
        v += (least(v * (65536 - o.g) + o.d, o.top) + 32768) >> 16;
        if (!l->end[y]) l->seen[y] = l->t;
        if (x < l->start[y]) l->start[y] = (uint8_t)x;
        if (x >= l->end[y]) l->end[y] = (uint8_t)(x + 1);
        if (x < l->x0) l->x0 = x;
        if (x > l->x1) l->x1 = x;
        if (y < l->y0) l->y0 = y;
        if (y > l->y1) l->y1 = y;
        if (x < l->nx0) l->nx0 = x;
        if (x > l->nx1) l->nx1 = x;
        if (y < l->ny0) l->ny0 = y;
        if (y > l->ny1) l->ny1 = y;
    }
    l->c[y * N + x] = (uint8_t)least(v, 255);
}
/* At ten steps height() emerges above the glass. Thinner neighbours
 * still shape the rim until the last visible cell dries. */
#define VISIBLE 10
static void put_spit(wet_t *w, int x, int y, int v, loss_t o)
{
    const int i = y * N + x, was = w->spit.c[i];
    put(&w->spit, x, y, v, o);
    w->visible += (w->spit.c[i] >= VISIBLE) - (was >= VISIBLE);
    if (w->mark[i] & LAST) w->now += w->spit.c[i] - was;
}
static void dry(layer_t *l, float dt, wet_t *lick)
{
    if (!any(l)) return;
    l->t += dt;
    if (l->row < l->y0) l->row = l->y0;
    for (int n = (l->y1 - l->y0) / 10 + 1; n--; l->row++) {
        const int y = l->row;
        if (y > l->y1) {                /* all of it seen to: this is how far it still reaches */
            l->x0 = l->nx0; l->y0 = l->ny0; l->x1 = l->nx1; l->y1 = l->ny1;
            l->nx0 = l->ny0 = N; l->nx1 = l->ny1 = -1;
            if (any(l)) l->row = l->y0; else empty(l);
            return;
        }
        if (!l->end[y]) continue;
        int first = l->start[y], end = l->end[y] - 1;
        /* Let a loss build up before rounding it. A fresh row must not hold up older ones. */
        if (l->t - l->seen[y] >= .18f) {
            const loss_t o = loss(l, y);
            l->seen[y] = l->t;
            uint8_t *c = &l->c[y * N];
            for (int x = first; x <= end; x++) {
                if (!c[x]) continue;
                const int v = after(c[x], o) + 32768, left = v > 0 ? v >> 16 : 0;
                if (lick) {
                    if (c[x] >= VISIBLE && left < VISIBLE) lick->visible--;
                    if (lick->mark[y * N + x] & LAST) lick->now -= c[x] - left;
                }
                c[x] = (uint8_t)left;
            }
            while (first <= end && !c[first]) first++;
            while (end >= first && !c[end]) end--;
            if (first > end) { l->start[y] = N; l->end[y] = 0; continue; }
            l->start[y] = (uint8_t)first; l->end[y] = (uint8_t)(end + 1);
        }
        l->nx0 = least(l->nx0, first); l->nx1 = most(l->nx1, end); l->ny0 = least(l->ny0, y); l->ny1 = most(l->ny1, y);
    }
}

size_t wet_size(void) { return sizeof(wet_t); }
void wet_init(wet_t *w, uint32_t seed, void *ring)
{
    memset(w, 0, sizeof *w);
    w->ring = ring; w->rng = seed * 2654435761u | 1;
    w->gx1 = -1;
    for (int i = 0; i < M * M; i++) w->h[i] = OUT;
    empty(&w->spit); empty(&w->trace); empty(&w->fog); empty(&w->paw);
    w->spit.rate = .22f; w->spit.more = 38; w->spit.top = 29;
    w->trace.rate = .20f; w->trace.more = 330; w->trace.top = 1000;
    /* A full breath is 240 steps. Lose 80 a second, including at the thin edges. */
    w->fog.rate = .2f; w->fog.more = 400; w->fog.top = 80;
    w->paw.rate = .16f; w->paw.more = 48; w->paw.top = 1000;
}
void wet_clear(wet_t *w) { wet_init(w, w->rng, w->ring); }
static bool drips(const wet_t *w) { for (int i = 0; i < STRANDS; i++) if (w->s[i].on) return true; return w->nb > 0; }
bool wet_active(const wet_t *w) { return any(&w->spit) || any(&w->trace) || any(&w->fog) || any(&w->paw) || drips(w); }
wet_said_t wet_said(wet_t *w) { const wet_said_t s = w->said; w->said = (wet_said_t){0}; return s; }
float wet_left(const wet_t *w) { return w->laid > 0 ? clampf((float)w->now / w->laid, 0, 1) : 0; }

bool wet_misty(const wet_t *w, vec2 at)
{
    const layer_t *l = &w->fog;
    if (!any(l) || at.x < 0 || at.x >= 480 || at.y < 0 || at.y >= 480) return false;
    /* As in mist(), before dithering: 240 steps give 20/32 white, so 96 give 8/32. */
    const int x = (int)at.x / C, y = (int)at.y / C, right = least(x + 1, N - 1), below = least(y + 1, N - 1);
    const int fx = (int)at.x - x * C, fy = (int)at.y - y * C;
    const loss_t a = loss(l, y), b = loss(l, below);
    const int top = get(l->c[y * N + x], a) * (C - fx) + get(l->c[y * N + right], a) * fx;
    const int bottom = get(l->c[below * N + x], b) * (C - fx) + get(l->c[below * N + right], b) * fx;
    return top * (C - fy) + bottom * fy >= 96 * C * C;
}

static int spit_at(const wet_t *w, vec2 p)
{
    const int x = (int)((p.x - w->sag.x) * (1.f / C) + 100.5f) - 100, y = (int)((p.y - w->sag.y) * (1.f / C) + 100.5f) - 100;
    return x < 0 || y < 0 || x >= N || y >= N ? 0 : get(w->spit.c[y * N + x], loss(&w->spit, y));
}
static float on_head(vec2 at, vec2 h, float r) { const float x = at.x - h.x, y = at.y - h.y; return 1 - (x * x + y * y) / (r * r * 1.4f); }
float wet_at(const wet_t *w, vec2 at)
{
    float much = spit_at(w, at) * (1.f / 255);
    for (int i = 0; i < STRANDS; i++) if (w->s[i].on && w->s[i].wait <= 0 && !w->s[i].recoil) much = fmaxf(much, on_head(at, w->s[i].h, w->s[i].r));
    for (int i = 0; i < w->nb; i++) if (on_glass(&w->b[i])) much = fmaxf(much, on_head(at, w->b[i].p, w->b[i].r));
    return much;
}

/* ---- what she leaves ---- */
/* The rough middle of her tongue leaves streaks: across it, at this distance along its way. */
static void streaks(const wet_t *w, float way, uint8_t out[LANES * 2])
{
    const int a = (int)(way * 5.0f) + w->seed, b = (int)(way * 7.6f) + w->seed;
    for (int i = 0; i < LANES * 2; i++) out[i] = (uint8_t)((noise(i * 80, a) * 148 + noise(i * 116 + 9000, b) * 108) >> 8);
}
/* Two crossing ripples, with shorter ones to break up their outlines.
 * A turn in 1 unit, parabolic either side of zero. */
static float ripple(float t)
{
    const float x = t - (int)(t + (t < 0 ? -.5f : .5f));
    return x * (8 - 16 * fabsf(x));
}
static float film(float x, float y, float phase)
{
    /* x across, y along. The combined slope across is at most .111 per pixel. */
    const float level = ripple(x * .0100f + y * .0038f + phase)
                      + ripple(x * .008f - y * .005f)
               + .55f * ripple(x * .0168f + y * .0022f - phase)
               + .45f * ripple(x * .0048f - y * .007f + phase);
    return clampf((level + 1.12f) * .47f, 0, 1);
}

void wet_lick(wet_t *w, const wet_tongue_t *from, const wet_tongue_t *to)
{
    if (from->press <= 0 && to->press <= 0) return;
    if (!w->licking) {
        if (!any(&w->spit)) w->sag = (vec2){0, 0};
        for (int i = 0; i < N * N; i++) w->mark[i] &= SWIPED;
        w->licking = true; w->due = w->broad = false; w->way = 0; w->now = 0; w->seed = (int)(rnd(w) * 65536);
    }
    if (!w->broad && fmaxf(from->half, to->half) >= 60) {
        w->broad = true;
        w->heading = (vec2){fcos(from->dir), fsin(from->dir)};
    }
    w->since = 0;
    if (from->at.x == to->at.x && from->at.y == to->at.y && from->press < to->press) from = to;
    const float dx = to->at.x - from->at.x, dy = to->at.y - from->at.y, l2 = dx * dx + dy * dy, len = sqrtf(l2), il2 = l2 > 0 ? 1 / l2 : 0;
    const float ux = fcos(to->dir), uy = fsin(to->dir), ih0 = 1 / from->half, ih1 = 1 / to->half, id = 1 / to->deep, far = fmaxf(fmaxf(from->half, to->half), to->deep);
    /* Steer the streaks over 40 px of travel. The footprint itself still
     * follows the direction measured in each picture. */
    const vec2 heading = w->heading;
    if (w->broad) w->heading = lerp2(heading, (vec2){ux, uy}, len / (40 + len));
    const float start = w->way, phase = w->seed * (1.f / 65536);
    uint8_t line[2][LANES * 2];
    streaks(w, w->way, line[0]); streaks(w, w->way + len, line[1]);
    const float rag[2][2] = {{noise((int)(w->way * 11), 11 << 8) * (.50f / 255), noise((int)((w->way + len) * 11), 11 << 8) * (.50f / 255)},      /* its edges */
                             {noise((int)(w->way * 11), 27 << 8) * (.50f / 255), noise((int)((w->way + len) * 11), 27 << 8) * (.50f / 255)}};
    const float wettest = 1 - .24f * fminf(1, w->way * (1.f / 280));
    w->way += len;
    const float ax = from->at.x - w->sag.x, ay = from->at.y - w->sag.y;
    const int x0 = most(0, (int)((fminf(ax, ax + dx) - far) / C)), x1 = least(N - 1, (int)((fmaxf(ax, ax + dx) + far) / C));
    const int y0 = most(0, (int)((fminf(ay, ay + dy) - far) / C)), y1 = least(N - 1, (int)((fmaxf(ay, ay + dy) + far) / C));
    for (int y = y0; y <= y1; y++) {
        const loss_t o = loss(&w->spit, y);
        /* During the first splat the tongue barely travels, so its usual
         * distance-based noise gives two straight sides. Vary them down the
         * glass instead, keeping the same outline through overlapping passes. */
        const float chest = w->broad ? ease((y * C - 310) * (1.f / 75)) : 0;
        float inset[2] = {0};
        if (chest > 0) {
            inset[0] = 12 + 9 * ripple(y * .039f + phase) + 4 * ripple(y * .068f);
            inset[1] = 12 + 9 * ripple(y * .047f - phase) + 4 * ripple(y * .062f);
        }
        for (int x = x0; x <= x1; x++) {
            const float px = x * C - ax, py = y * C - ay, t = clampf((px * dx + py * dy) * il2, 0, 1), qx = px - t * dx, qy = py - t * dy;
            const float q = qy * ux - qx * uy, u = q * mixf(ih0, ih1, t), v = (qx * ux + qy * uy) * id;
            if (u * u >= 1 || v * v >= 1) continue;
            float across = q, cover = 1;
            if (w->broad) {
                const vec2 d = lerp2(heading, w->heading, t);
                across = qy * d.x - qx * d.y;
                cover = film(across, start + t * len + qx * d.x + qy * d.y, phase);
            }
            const float at = clampf(across * .46f + LANES, 0, LANES * 2 - 1.01f);
            const int lane = (int)at;
            const float st = mixf(mixf(line[0][lane], line[0][lane + 1], at - lane), mixf(line[1][lane], line[1][lane + 1], at - lane), t) * (1.f / 255), press = mixf(from->press, to->press, t);
            const float side = 1 - u * u * (1 + mixf(rag[u > 0][0], rag[u > 0][1], t)), end = 1 - v * v - .7f * u * u;
            float edge = clampf(side * 3.2f, 0, 1);
            if (chest > 0) {
                const float room = mixf(from->half, to->half, t) - fabsf(q) - inset[u > 0];
                edge = mixf(edge, ease(room * (1.f / 24)), chest);
                /* Fade before the last cell row, where a clipped streak would
                 * otherwise leave a row of bright, equally long ends. */
                if (y * C > 420) {
                    const float bottom = 463 + 9 * ripple(x * .033f + phase) + 5 * ripple(x * .072f);
                    edge *= ease((bottom - y * C) * (1.f / 24));
                }
            }
            const float a = edge * clampf(end * (v > 0 ? 1.6f : 3.2f), 0, 1) * (.30f + .35f * st + .80f * st * st) * wettest * press;
            const int f = (int)(a * 250 * cover), i = y * N + x;
            const bool beside = t > 0 && t < 1 && to->press >= from->press, first = beside && !(w->mark[i] & PASSED);
            if (f <= 0) {
                if (!w->broad || a <= 0) continue;
                if (w->fog.end[y]) w->fog.c[i] = 0;
                if (!first || !(w->mark[i] & LAST)) continue;
            }
            const int was = get(w->spit.c[i], o);
            if (!(w->mark[i] & LAST)) { w->mark[i] = (uint8_t)(LAST | (was >> 4) << 4); w->now += w->spit.c[i]; }
            const int full = least(255, (w->mark[i] & 0xF0) + f);
            w->mark[i] = (uint8_t)((w->mark[i] & ~SWIPED) | (beside ? PASSED : 0));
            if (w->trace.end[y]) w->trace.c[i] = 0;
            if (w->fog.end[y]) w->fog.c[i] = 0;
            /* The middle replaces what the tip laid ahead. In the splat she
             * presses twice, so keep the thicker layer as she reverses. */
            if (full > was) put_spit(w, x, y, full, o);
            else if (first && chest < 1) put_spit(w, x, y, (int)mixf(full, was, chest), o);
        }
    }
    w->laid = w->now;
    if (to->press <= 0) { w->licking = false; w->due = true; }
}
/* Keep the faint last trace of a drip separate: it has its own colour and dries faster. */
static void cloud(wet_t *w, vec2 at, float r, float amount, bool trace)
{
    layer_t *l = trace ? &w->trace : &w->fog;
    const float ir = 1 / r;
    const int x0 = most(0, (int)((at.x - r) / C)), x1 = least(N - 1, (int)((at.x + r) / C)), y0 = most(0, (int)((at.y - r) / C)), y1 = least(N - 1, (int)((at.y + r) / C));
    for (int y = y0; y <= y1; y++) {
        const loss_t o = loss(l, y);
        const float dy = (y * C - at.y) * ir;
        for (int x = x0; x <= x1; x++) {
            const float dx = (x * C - at.x) * ir, d = dx * dx + dy * dy;
            if (d >= 1) continue;
            const int n = noise(x * 28, y * 28);
            float f;
            if (trace) f = fminf(200, (1 - d - n * (.35f / 255) * d) * 330);
            else {
                const float edge = 1 - d * (.91f + n * (.30f / 255));
                f = ease(edge * 1.16f) * (230 + noise(x * 81, y * 81) * (10.f / 255));
            }
            const int v = (int)(f * amount);
            const int i = y * N + x;
            if (v <= get(l->c[i], o)) continue;
            if (trace) w->fixed[i >> 2] &= (uint8_t)~(SWIPED << (2 * (i & 3)));
            put(l, x, y, v, o);
        }
    }
}
void wet_breathe(wet_t *w, vec2 at, float r, float amount)
{
    cloud(w, at, r, amount, false);
}
static void pad(wet_t *w, vec2 at, float rx, float ry, float faint, float full)
{
    const float ix = 1 / rx, iy = 1 / ry;
    const int x0 = most(0, (int)((at.x - rx) / C)), x1 = least(N - 1, (int)((at.x + rx) / C)), y0 = most(0, (int)((at.y - ry) / C)), y1 = least(N - 1, (int)((at.y + ry) / C));
    for (int y = y0; y <= y1; y++) {
        const loss_t o = loss(&w->paw, y);
        const float dy = (y * C - at.y) * iy;
        for (int x = x0; x <= x1; x++) {
            const float dx = (x * C - at.x) * ix, d = dx * dx + dy * dy;
            if (d >= 1) continue;
            const float patch = ease(noise(x * 96, y * 96) * (1.f / 180));
            const int f = (int)(ease((1 - d) * .75f) * mixf(faint, full, patch));
            const int i = y * N + x;
            w->fixed[i >> 2] &= (uint8_t)~(SWIPED << (2 * (i & 3)));
            if (f > get(w->paw.c[y * N + x], o)) put(&w->paw, x, y, f, o);
        }
    }
}
void wet_paw(wet_t *w, vec2 at, float r)
{
    /* 57 * ease(.75) gives 48 steps, at most 3/32 white even after dithering. */
    pad(w, (vec2){at.x, at.y + .37f * r}, .72f * r, .50f * r, 4, 57);
    /* Even a thin patch should leave some of a small toe. */
    for (int side = -1; side <= 1; side += 2) {
        pad(w, (vec2){at.x + side * .23f * r, at.y - .59f * r}, .21f * r, .34f * r, 28, side < 0 ? 48 : 54);
        pad(w, (vec2){at.x + side * .69f * r, at.y - .33f * r}, .20f * r, .30f * r, 24, side < 0 ? 45 : 40);
    }
}

/* ---- strands and drips ---- */
static blob_t *blob(wet_t *w, vec2 p, vec2 v, float r, float age)
{
    if (w->nb == BLOBS) {       /* the smallest on the glass gives way first */
        int k = 0;
        for (int i = 1; i < w->nb; i++)
            if (on_glass(&w->b[i]) && (!on_glass(&w->b[k]) || w->b[i].r < w->b[k].r)) k = i;
        w->b[k] = w->b[--w->nb];
    }
    blob_t *b = &w->b[w->nb++];
    *b = (blob_t){.p = p, .v = v, .r = fmaxf(r, SMALLEST), .age = age, .seed = (int)(rnd(w) * 65536)};
    return b;
}

#define FALL 2600.f
void wet_fling(wet_t *w, vec2 from, vec2 v, float r, float fly)
{
    const float speed = .92f + .16f * rnd(w);
    blob_t *b = blob(w, from, (vec2){v.x * speed, v.y * speed}, fmaxf(11, r * (.94f + .12f * rnd(w))), 0);
    b->kind = SLAP;
    b->fly = fly;
}
void wet_perch(wet_t *w, vec2 from, vec2 to, float r, float fly)
{
    const vec2 v = {(to.x - from.x) / fly, (to.y - from.y) / fly - .5f * FALL * fly};
    blob_t *b = blob(w, from, v, fmaxf(11, r * (.94f + .12f * rnd(w))), 0);
    b->kind = NOSE;
    b->fly = fly;
    wet_nose(w, to);
}
void wet_nose(wet_t *w, vec2 at) { w->nose = at; w->close = true; }
void wet_swallow(wet_t *w)
{
    for (int i = 0; i < w->nb; i++) {
        blob_t *b = &w->b[i];
        if (b->kind != NOSE) continue;
        if (b->fly > 0) { *b = w->b[--w->nb]; i--; }
        else { b->kind = SWALLOWED; b->age = 0; }
    }
}
/* Measure the room to run along the pull, including when it points at a corner. */
static void sprout(wet_t *w, vec2 g, float gl)
{
    enum { BIN = 6, BINS = 684 / BIN };      /* a little wider than the diagonal */
    static const float SIZE[] = {18, 15, 13}, WAIT[] = {.10f, .45f, .90f};
    const vec2 d = {g.x / gl, g.y / gl};
    const float ix = d.x ? 1 / d.x : 0, iy = d.y ? 1 / d.y : 0;
    struct lane { int16_t low, thick; int depth, worth; float room, side; } lanes[BINS] = {0};
    for (int y = w->spit.y0; y <= w->spit.y1; y++) {
        const loss_t o = loss(&w->spit, y);
        const float py = y * C + w->sag.y, ry = iy ? ((iy > 0 ? 480 : 0) - py) * iy : 1000;
        if (py < 0 || py >= 480) continue;
        for (int x = w->spit.start[y]; x < w->spit.end[y]; x++) {
            const int i = y * N + x, v = get(w->spit.c[i], o);
            if (!(w->mark[i] & LAST) || v < 62) continue;
            const float px = x * C + w->sag.x;
            if (px < 0 || px >= 480) continue;
            const float room = fminf(ry, ix ? ((ix > 0 ? 480 : 0) - px) * ix : 1000);
            const float side = (py - 240) * d.x - (px - 240) * d.y;
            struct lane *l = &lanes[(int)(side * (1.f / BIN) + BINS / 2)];
            if (!l->low || room < l->room) { l->room = room; l->low = i + 1; }
            if (room >= 200 && room <= 400 && v > l->depth) { l->depth = v; l->thick = i + 1; }
        }
    }
    for (int k = 0; k < BINS; k++) {
        struct lane *l = &lanes[k];
        if (l->room < 190) l->low = l->thick;
        if (!l->low) { l->depth = 0; continue; }
        const int i = l->low - 1;
        l->side = (i / N * C + w->sag.y - 240) * d.x - (i % N * C + w->sag.x - 240) * d.y;
        l->depth = get(w->spit.c[i], loss(&w->spit, i / N));
        /* Project the eyes (150,190) and (330,190) across the pull too. */
        if (fabsf(l->side + 50 * d.x - 90 * d.y) >= 45 && fabsf(l->side + 50 * d.x + 90 * d.y) >= 45)
            l->depth += 1000;
        /* From her nose (250,250) it looks like a cold: only if there is nowhere else. */
        l->worth = l->depth + (fabsf(l->side - 10 * d.x + 10 * d.y) < 32 ? 0 : 10000);
    }
    /* Try each middle lane with its best neighbours. Picking the thickest
     * first can waste the only space for a third drip on a narrow lick. */
    int best[3] = {-1, -1, -1}, score = 0;
    for (int k = 0; k < BINS; k++) if (lanes[k].depth) {
        int side[2] = {-1, -1}, total = lanes[k].worth;
        for (int j = 0; j < BINS; j++) {
            if (!lanes[j].depth || fabsf(lanes[j].side - lanes[k].side) < 60) continue;
            int *pick = &side[j > k];
            if (*pick < 0 || lanes[j].worth > lanes[*pick].worth) *pick = j;
        }
        for (int j = 0; j < 2; j++) if (side[j] >= 0 && (lanes[side[j]].worth >= 10000 || lanes[k].worth < 10000)) total += lanes[side[j]].worth; else side[j] = -1;
        if (total > score) { score = total; best[0] = k; best[1] = side[0]; best[2] = side[1]; }
    }
    for (int n = 0, slot = 0; n < 3; n++) {
        int k = -1;
        for (int j = 0; j < 3; j++) if (best[j] >= 0 && (k < 0 || lanes[best[j]].worth > lanes[best[k]].worth)) k = j;
        while (slot < STRANDS && w->s[slot].on) slot++;
        if (k < 0 || slot == STRANDS) break;
        const int i = lanes[best[k]].low - 1;
        best[k] = -1;
        const vec2 a = {i % N * C + w->sag.x, i / N * C + w->sag.y};
        const float r = SIZE[n];
        w->s[slot] = (strand_t){.a = a, .m = a, .h = a, .r0 = r, .r = r * .22f, .neck = r * .30f,
                               .wait = WAIT[n], .seed = (int)(rnd(w) * 65536), .on = true};
    }
}
/* What it weighs against what holds it: how fast a drip of radius r wants to go, meandering a little. */
static void run(vec2 *p, vec2 *v, vec2 g, float gl, float want, float drag, int seed, float r, float dt)
{
    const float wob = (noise(seed, (int)((p->x + p->y) * 5.6f)) - 128) * (.25f / 128), a = fminf(1, dt * drag);
    const vec2 u = gl > .05f ? (vec2){g.x / gl, g.y / gl} : (vec2){0, 0};
    v->x += ((u.x - u.y * wob) * want - v->x) * a; v->y += ((u.y + u.x * wob) * want - v->y) * a;
    p->x += v->x * dt; p->y += v->y * dt;
    const float e = r * .33f, x = clampf(p->x, e, 480 - e), y = clampf(p->y, e, 480 - e);     /* the glass ends here: it gathers at the edge */
    if (x != p->x) v->x = 0;
    if (y != p->y) v->y = 0;
    p->x = x; p->y = y;
}
#define FLOW 70.f           /* px/s per g from the long lick, even for the lightest of the three heads */
#define SHRINK .0105f       /* a drip dries by its surface: this times the radius squared, a second */
static void hang(wet_t *w, vec2 g, float dt)
{
    const float gl = fminf(len2(g), 2.4f);
    for (int i = 0; i < STRANDS; i++) {
        strand_t *s = &w->s[i];
        if (!s->on || (s->wait -= dt) > 0) continue;
        if (s->recoil > 0) {        /* it has let go: what is left springs back and is swallowed */
            const float k = fminf(1, dt * 4);
            s->h = lerp2(s->h, s->a, k); s->m = lerp2(s->m, s->a, k);
            if ((s->recoil -= dt) <= 0) s->on = false;
            continue;
        }
        s->r0 -= s->r0 * s->r0 * SHRINK * dt;
        s->r += (s->r0 - s->r) * fminf(1, dt * 1.5f);
        /* Heavy heads go faster, held back less and less as the strand thins. */
        run(&s->h, &s->hv, g, gl, fmaxf(0, (FLOW + s->r * s->r * .33f) * gl - s->neck * 2.1f - 5), 2.6f, s->seed, s->r, dt);
        const vec2 d = {s->h.x - s->a.x, s->h.y - s->a.y};
        const float L = len2(d);
        /* the middle swings after the ends, like something soft */
        const vec2 to = {s->a.x + d.x * .5f + g.x * L * .10f, s->a.y + d.y * .5f + g.y * L * .05f};
        s->mv.x += ((to.x - s->m.x) * 55 - s->mv.x * 6.5f) * dt; s->mv.y += ((to.y - s->m.y) * 55 - s->mv.y * 6.5f) * dt;
        s->m.x += s->mv.x * dt; s->m.y += s->mv.y * dt;
        /* the same spit over a longer way */
        s->neck += (s->r0 * .47f * sqrtf(52 / (52 + L)) - s->neck) * fminf(1, dt * 4);
        const bool thin = L > 40 && s->neck < 3 + (s->seed & 255) * (.5f / 255);
        if (thin || s->r0 < SMALLEST + .8f) {
            blob(w, s->h, s->hv, s->r, .25f);
            w->said.snap |= thin;
            s->r = 3; s->recoil = .85f;
        }
    }
    for (int i = 0; i < w->nb; i++) {
        blob_t *b = &w->b[i];
        float left = dt;
        if (b->fly > 0) {
            /* The arc is in picture space even when the glass is tipped. Spend only the remainder on the glass. */
            const float t = fminf(dt, b->fly);
            b->p.x += b->v.x * t;
            b->p.y += (b->v.y + .5f * FALL * t) * t;
            b->v.y += FALL * t;
            b->fly -= t;
            if (b->fly > .00001f) continue;
            b->fly = 0;
            left -= t;
            b->v.x *= .2f; b->v.y *= .2f;
        }
        b->age += left;
        if (b->kind == SWALLOWED || b->kind == WIPED) {
            if (b->age >= (b->kind == WIPED ? WIPE_S : .1f)) w->b[i--] = w->b[--w->nb];
            else if (b->kind == SWALLOWED && w->close) b->p = w->nose;
            continue;
        }
        if (b->kind == NOSE) {
            if (w->close) { b->p = w->nose; b->v = (vec2){0, 0}; continue; }
            b->kind = GOB;
            b->age = 1;
        }
        if (b->kind == SLAP && b->age >= .37f) b->kind = GOB;
        b->r -= b->r * b->r * SHRINK * left;
        const float least_r = b->kind == GOB ? SMALLEST_GOB : SMALLEST;
        if (b->r < least_r) {
            b->r = least_r;
            const float was = b->flat;
            b->flat += left / GONE_S;
            /* As the lens flattens, diffuse its last trace like a patch of breath.
             * Drying a mound of film here would leave a tiny, sharply lit rim. */
            if (was < .8f && b->flat >= .8f) cloud(w, b->p, 23, .32f, true);
        }
        const float pull = b->r * b->r * .34f + (b->kind == DRIP ? FLOW : 0);
        run(&b->p, &b->v, g, gl, b->flat > 0 ? 0 : fmaxf(0, pull * gl - 14), 3 + len2(b->v) * .009f, b->seed, b->r, left);
        if (b->flat >= 1) { w->b[i--] = w->b[--w->nb]; continue; }
        for (int j = 0; j < i; j++) {
            blob_t *o = &w->b[j];
            if (!on_glass(o)) continue;
            const float dx = o->p.x - b->p.x, dy = o->p.y - b->p.y, s = (o->r + b->r) * .55f;
            if (dx * dx + dy * dy > s * s) continue;
            const float p = b->r * b->r, q = o->r * o->r;
            o->p = lerp2(o->p, b->p, p / (p + q)); o->r = fminf(20, sqrtf(p + q)); o->flat = 0;
            w->b[i--] = w->b[--w->nb];
            break;
        }
    }
}

/* ---- a finger ---- */
#define BOX(r) const int x0 = most(0, (int)((fminf(a.x, b.x) - (r)) / C)), x1 = least(N - 1, (int)((fmaxf(a.x, b.x) + (r)) / C)), y0 = most(0, (int)((fminf(a.y, b.y) - (r)) / C)), y1 = least(N - 1, (int)((fmaxf(a.y, b.y) + (r)) / C))
/* Breath stays on the glass even as the film slides. Push up each lip
 * along the straight part only, so successive dabs do not heap it up. */
static void clear_line(layer_t *fog, vec2 a, vec2 b, float len)
{
    const float MIST_R = 25.f;
    const float dx = b.x - a.x, dy = b.y - a.y, il2 = 1 / (len * len);
    BOX(MIST_R + 8);
    for (int y = most(y0, fog->y0); y <= least(y1, fog->y1); y++) {
        const loss_t o = loss(fog, y);
        const float py = y * C - a.y;
        for (int x = most(x0, fog->start[y]); x <= x1 && x < fog->end[y]; x++) {
            const int i = y * N + x;
            if (!fog->c[i]) continue;
            const float px = x * C - a.x, t = (px * dx + py * dy) * il2, tc = clampf(t, 0, 1);
            const float qx = px - tc * dx, qy = py - tc * dy, d2 = qx * qx + qy * qy;
            if (d2 < MIST_R * MIST_R) fog->c[i] = 0;
            else if (t >= 0 && t < 1 && d2 < (MIST_R + 8) * (MIST_R + 8)) {
                const float u = (d2 - (MIST_R + 4) * (MIST_R + 4)) * (1.f / (8 * MIST_R + 48));
                const int v = get(fog->c[i], o);
                put(fog, x, y, least(240, v + (int)((1 - u * u) * v * .20f)), o);
            }
        }
    }
}
/* Squared distance to the whole stroke between ticks, round ends included. */
static inline float distance2(float x, float y, vec2 u, float len)
{
    const float t = clampf(x * u.x + y * u.y, 0, len);
    x -= t * u.x; y -= t * u.y;
    return x * x + y * y;
}
static bool wipe(wet_t *w, vec2 a, vec2 b, vec2 u, float len, bool fixed)
{
    /* A cell can still be fresh up to 60 px from the start. Lift (len zero)
     * or move that far away and a return will count as the second pass. */
    BOX(63);
    int wiped = 0;
    bool film = false;
    for (int y = y0; y <= y1; y++) {
        const int start = fixed ? least(w->trace.start[y], w->paw.start[y]) : w->spit.start[y];
        const int end = fixed ? most(w->trace.end[y], w->paw.end[y]) : w->spit.end[y];
        if (start > x1 || end <= x0) continue;
        const loss_t o = loss(&w->spit, y), ot = loss(&w->trace, y), op = loss(&w->paw, y);
        const float py = y * C - a.y;
        for (int x = most(start, x0); x < end && x <= x1; x++) {
            const int i = y * N + x;
            if (!(fixed ? w->trace.c[i] | w->paw.c[i] : w->spit.c[i])) continue;
            const int shift = fixed ? 2 * (i & 3) : 0;
            uint8_t *mark = fixed ? &w->fixed[i >> 2] : &w->mark[i];
            const int s = (*mark >> shift) & SWIPED;
            const float qx = x * C - b.x, qy = y * C - b.y;
            const bool away = len == 0 || qx * qx + qy * qy >= 60 * 60;
            if (s == FRESH && away) *mark ^= SWIPED << shift;
            if (s == FRESH || len == 0) continue;
            const float px = x * C - a.x;
            if (distance2(px, py, u, len) > FINGER * FINGER) continue;
            /* Fine streaks follow the finger. Never carry film into a dry cell. */
            const int lane = (int)((py * u.x - px * u.y + FINGER) * .4f);
            const int keep = s == ONCE ? 0 : 40 + hash(lane, w->seed) * 25 / 256;
            if (fixed) {
                if (w->paw.c[i]) put(&w->paw, x, y, get(w->paw.c[i], op) * keep >> 8, op);
                if (w->trace.c[i]) put(&w->trace, x, y, get(w->trace.c[i], ot) * keep >> 8, ot);
            } else {
                const int v = get(w->spit.c[i], o);
                /* On the second pass the centre is already clean. Check the
                 * leading edge too, but never the path behind a lifted finger. */
                if (v && qx*qx + qy*qy <= FINGER*FINGER) film = true;
                wiped += s == ONCE && v > 4;
                put_spit(w, x, y, (v * keep + 128) >> 8, o);
            }
            if (!s) *mark |= (away ? ONCE : FRESH) << shift;
        }
    }
    if (wiped > 3) {
        if (w->wiping <= 0) { w->said.squeak = true; w->said.strength = clampf(len2(w->v) * .001f, .08f, 1); }
        w->wiping = .5f;
    }
    return film;
}
static void finger(wet_t *w, vec2 b, float dt, bool down)
{
    const vec2 a = w->touching ? w->last : b;
    const float dx = b.x - a.x, dy = b.y - a.y, len = sqrtf(dx * dx + dy * dy);
    bool film = down && len > 0 && spit_at(w,b) > 0;
    w->v = lerp2(w->v, (vec2){dx / dt, dy / dt}, w->touching ? fminf(1, dt * 24) : 1);
    w->wiping = w->touching ? w->wiping - dt : 0;
    w->touching = down;
    w->last = b;
    const bool moved = !down || len > 0;     /* held still it only stops what runs into it */
    const vec2 u = down && len > 0 ? (vec2){dx / len, dy / len} : (vec2){0, 0};
    const vec2 p = {a.x - w->sag.x, a.y - w->sag.y}, q = {b.x - w->sag.x, b.y - w->sag.y};
    if (moved && any(&w->spit)) film |= wipe(w, p, q, u, len, false);
    if (film) w->rubbing = clampf(len / (dt*1000), .1f, 1);
    if (moved && (any(&w->trace) || any(&w->paw))) wipe(w, a, b, u, len, true);
    if (!down) return;
    if (len > .3f && any(&w->fog)) clear_line(&w->fog, a, b, len);
    for (int i = 0; i < w->nb; i++) {
        blob_t *o = &w->b[i];
        if (on_glass(o) && distance2(o->p.x - a.x, o->p.y - a.y, u, len) <= (FINGER + o->r) * (FINGER + o->r)) {
            o->kind = WIPED; o->age = 0;
        }
    }
    for (int i = 0; i < STRANDS; i++) {
        strand_t *s = &w->s[i];
        if (!s->on) continue;
        const float reach = FINGER + s->r;
        const bool head = distance2(s->h.x - a.x, s->h.y - a.y, u, len) <= reach * reach;
        if (s->wait > 0) { if (head) s->on = false; continue; }
        /* Split the same quadratic curve we draw. Only the original head can run on. */
        const float rim = FINGER + s->neck;
        vec2 last_m = s->a, last_h = s->a;
        for (int k = 0; k <= SEGMENTS; k++) {
            const float t = k * (1.f / SEGMENTS);
            const vec2 m = lerp2(s->a, s->m, t), h = lerp2(m, lerp2(s->m, s->h, t), t);
            if (distance2(h.x - a.x, h.y - a.y, u, len) > rim * rim && !(head && k == SEGMENTS)) {
                last_m = m; last_h = h;
                continue;
            }
            if (!head && !s->recoil) blob(w, s->h, s->hv, s->r, .25f);
            if (k == 0) s->on = false;
            else {
                s->m = last_m; s->h = last_h; s->r = 3;
                s->recoil = WIPE_S;
            }
            break;
        }
    }
}

/* The film creeps with the pull and stops; it does not creep back when the pull goes. */
static float creep(float sag, float to, float dt) { return sag * to < 0 || fabsf(to) > fabsf(sag) ? sag + (to - sag) * fminf(1, dt * .4f) : sag; }
float wet_rubbing(const wet_t *w) { return w->rubbing; }

void wet_step(wet_t *w, vec2 g, bool down, vec2 at, float dt)
{
    const float gl = len2(g);
    if (w->licking && (w->since += dt) >= .1f) { w->licking = false; w->due = true; }
    if (w->due) {
        if (!any(&w->spit)) w->due = false;
        else if (gl > .2f) { w->due = false; sprout(w, g, gl); }
    }
    if (any(&w->spit) && !w->licking) {
        const vec2 was = w->sag;
        w->sag = (vec2){creep(was.x, clampf(g.x, -1.2f, 1.2f) * 13, dt), creep(was.y, clampf(g.y, -1.2f, 1.2f) * 13, dt)};
        for (int i = 0; i < STRANDS; i++) { w->s[i].a.x += w->sag.x - was.x; w->s[i].a.y += w->sag.y - was.y; }
    }
    w->rubbing = 0;
    if (down || w->touching) finger(w, down ? at : w->last, dt, down);
    /* the light moves with the tilt, but not with the trembling of a device lying flat */
    const float tilt = clampf(g.x, -1, 1), light = fabsf(tilt) < .06f ? 0 : tilt * 420;
    w->light += (light - w->light) * fminf(1, dt * 5);
    hang(w, g, dt);
    w->close = false;
    const bool wet = any(&w->spit) || drips(w);
    layer_t *l = &w->spit;
    dry(l, dt, w);
    if (any(l) && !w->visible && !w->licking) {
        for (int j = l->y0; j <= l->y1; j++) if (l->end[j]) {
            memset(l->c + j * N + l->start[j], 0, l->end[j] - l->start[j]);
            l->end[j] = 0;
        }
        w->now = 0;
        empty(l);
    }
    dry(&w->trace, dt, NULL);
    dry(&w->fog, dt, NULL);
    if (!wet && !any(&w->trace)) dry(&w->paw, dt, NULL);
    if (w->touching && !wet_active(w)) w->touching = false;  /* no more ticks to see it lift */
}

/* ---- its surface ---- */
/* Lay out the strands once. Both halves read the same list. */
static void ball(wet_t *w, float x, float y, float r, float strong, float aspect)
{
    const float D = r * 2, H = aspect == 1 ? D : D / aspect;
    const int x0 = most(-1, (int)((x - D) * (1.f / C) + 100) - 99), x1 = least(N + 1, (int)((x + D) * (1.f / C) + 100) - 100);
    const int y0 = most(-1, (int)((y - H) * (1.f / C) + 100) - 99), y1 = least(N + 1, (int)((y + H) * (1.f / C) + 100) - 100);
    if (x0 > x1 || y0 > y1) return;
    w->gx0 = least(w->gx0, x0); w->gx1 = most(w->gx1, x1);
    w->by0 = least(w->by0, y0); w->by1 = most(w->by1, y1);
    w->balls[w->nballs++] = (ball_t){x0, y0, x1, y1, x, y, 1 / (D * D), aspect, (int)(strong * 32768)};
}
static void soft(wet_t *w)
{
    for (int i = 0; i < STRANDS; i++) {
        const strand_t *s = &w->s[i];
        if (!s->on || s->wait > 0) continue;
        const float dx = s->h.x - s->a.x, dy = s->h.y - s->a.y, L = sqrtf(dx * dx + dy * dy), left = s->recoil > 0 ? fminf(1, s->recoil * 5) : 1;
        const int n = (int)clampf(L / (s->neck * 1.05f + 1), 2, SEGMENTS);
        const float gap = 1.f / n;
        for (int k = 0; k <= n; k++) {
            const float t = k * gap, q = 1 - t;
            const float bx = q * q * s->a.x + 2 * q * t * s->m.x + t * t * s->h.x, by = q * q * s->a.y + 2 * q * t * s->m.y + t * t * s->h.y;
            /* wide where it leaves, thin on the way, swelling again above the head */
            const float root = q * q * q * s->r0 * .30f * fminf(1, L * .04f), end = t * t * t * t * t * s->r * .62f, r = fmaxf(s->neck, 2.7f) + root + end;
            ball(w, bx, by, r, (k == n ? .35f : fminf(.8f, 1.05f * (L * gap) / (r * .95f) + .16f)) * fminf(1, .25f + L * .05f) * left, 1);
        }
        /* A small returning tip only shows where it joins the strand. */
        ball(w, s->h.x, s->h.y, s->r, s->r < 5 ? left * .5f : left, 1);
    }
    for (int i = 0; i < w->nb; i++) {
        const blob_t *b = &w->b[i];
        if (b->kind == WIPED) {
            ball(w, b->p.x, b->p.y, b->r * (1 + 2 * b->flat), (1 - .4375f * b->flat) * (1 - b->age / WIPE_S), 1);
            continue;
        }
        if (b->fly <= 0 && (b->kind == NOSE || b->kind == SWALLOWED)) {
            const float t = b->age, left = b->kind == SWALLOWED ? 1 - t * 10 : 1;
            const float aspect = 1.12f + (b->kind == NOSE && t < .262f ? .42f * expf(-20 * t) * fcos(72 * t) : 0);
            ball(w, b->p.x, b->p.y, b->r * sqrtf(aspect) * (.5f + .5f * left), .5625f + .4375f * left, aspect);
            continue;
        }
        if (b->fly <= 0 && b->kind == SLAP) {
            const float spread = ease(b->age < .12f ? b->age / .12f : (.37f - b->age) * 4);
            /* Lowering the field draws the rim in a little. Allow for that as it spreads. */
            const float r = b->r * (1 + .51f * spread);
            ball(w, b->p.x, b->p.y, r, 1 - .12f * spread, 1);
            /* Uneven fingers, a long one now and then: evenly spread they make a square. */
            const int n = 4;
            for (int j = 0; j < n; j++) {
                const float angle = b->seed * (6.2831853f / 65536) + j * (6.2831853f / 5) + hash(j, b->seed) * (1.1f / 255);
                const float lobe = .20f + hash(b->seed, j) * (.16f / 255);
                const float reach = r * (.80f + hash(b->seed, j + 4) * (.55f / 255));
                ball(w, b->p.x + reach * fcos(angle), b->p.y + reach * fsin(angle), r * lobe, .42f * spread, 1);
            }
            continue;
        }
        const bool flying = b->fly > 0;
        const float sp = len2(b->v), tail = flying ? fminf(1.15f, sp * .005f) : fminf(1.5f, sp * .016f);
        /* going flat: weaker and wider, so that as much of it shows */
        const float strong = 1 - .4375f * b->flat, r = b->flat > 0 ? b->r * (1 + 2 * b->flat) : b->r * (flying ? 1 : fminf(1, .5f + b->age * 3));
        ball(w, b->p.x, b->p.y, r, strong, 1);
        if (tail > .15f) for (int k = 1; k < 3; k++) {
            const float back = b->r * tail * (k == 1 ? 1 : 1.7f) / sp;
            const float width = flying ? (k == 1 ? .62f : .45f) : (k == 1 ? .55f : .30f);
            ball(w, b->p.x - b->v.x * back, b->p.y - b->v.y * back, b->r * width, flying ? .65f : .5f, 1);
        }
    }
}
static void around(int box[4], int x0, int y0, int x1, int y1)
{
    box[0] = least(box[0], within(x0 * C, 0, 480)); box[1] = least(box[1], within(y0 * C, 0, 480));
    box[2] = most(box[2], within(x1 * C, 0, 480)); box[3] = most(box[3], within(y1 * C, 0, 480));
}
bool wet_shape(wet_t *w, int box[4])
{
    w->gx0 = w->gy0 = M; w->gx1 = w->gy1 = -2;
    if (!wet_active(w)) return false;
    const layer_t *l = &w->spit;
    if (any(l)) {
        const int x = (int)(w->sag.x * (1.f / C) + 100) - 100, y = (int)(w->sag.y * (1.f / C) + 100) - 100;
        w->gx0 = l->x0 + x; w->gy0 = l->y0 + y; w->gx1 = l->x1 + x + 1; w->gy1 = l->y1 + y + 1;
    }
    w->nballs = 0; w->by0 = M; w->by1 = -2;
    soft(w);
    w->gy0 = least(w->gy0, w->by0); w->gy1 = most(w->gy1, w->by1);
    box[0] = box[1] = 480; box[2] = box[3] = 0;
    if (w->gx1 >= w->gx0) {     /* as far as the shadow falls, and the corners the last of those cells need */
        w->gx0 = most(w->gx0 - 2, -1); w->gy0 = most(w->gy0 - 2, -1); w->gx1 = least(w->gx1 + 5, N + 1); w->gy1 = least(w->gy1 + 6, N + 1);
        around(box, w->gx0, w->gy0, w->gx1, w->gy1);
    }
    if (any(&w->trace)) around(box, w->trace.x0 - 1, w->trace.y0 - 1, w->trace.x1 + 1, w->trace.y1 + 1);
    if (any(&w->fog)) around(box, w->fog.x0 - 1, w->fog.y0 - 1, w->fog.x1 + 1, w->fog.y1 + 1);
    if (any(&w->paw)) around(box, w->paw.x0 - 1, w->paw.y0 - 1, w->paw.x1 + 1, w->paw.y1 + 1);
    if (box[2] > box[0] && box[3] > box[1]) return true;
    memset(box, 0, 4 * sizeof *box);        /* a drip hanging off the screen, say */
    return false;
}
static inline int between(int a, loss_t oa, int b, loss_t ob, int v)
{
    a = after(a, oa); b = after(b, ob);
    return ((a > 0 ? (a >> 8) * (256 - v) : 0) + (b > 0 ? (b >> 8) * v : 0)) >> 8;
}
/* One row of the soft field, in local memory. Across a ball, 1 - distance² / D²
 * is a parabola. Walk it with two additions, keeping extra bits for the differences. */
static span_t field_row(const wet_t *w, int y, int field[M])
{
    span_t span = {M, -2};
    for (int k = 0; k < w->nballs; k++) {
        const ball_t *b = &w->balls[k];
        if (y < b->y0 || y > b->y1) continue;
        if (span.lo > span.hi) memset(field, 0, M * sizeof *field);   /* skip the gap between flying gobs and hanging drips */
        span.lo = least(span.lo, b->x0); span.hi = most(span.hi, b->x1);
        const float dx = b->x0 * C - b->x, dy = (y * C - b->y) * b->aspect, scale = b->inv * 4194304;
        int q = (int)(4194304 - (dx * dx + dy * dy) * scale);
        int delta = (int)(-(2 * dx + C) * C * scale);
        const int second = (int)(2 * C * C * scale + .5f);
        for (int x = b->x0; x <= b->x1; x++, q += delta, delta -= second) {
            if (q <= 0) continue;
            const int a = q >> 7;
            field[x + 1] += ((a * a >> 15) * b->full) >> 20;
        }
    }
    return span;
}

static inline int height(int s, int f)
{
    int wet = s * 6 >> 8;
    if (wet < 64) wet -= (64 - wet) * -OUT >> 6;     /* the last of it sinks into the glass */
    if (!f) return wet & ~1;
    const int t = f + least(307, s * 3 >> 8) - SKIN;  /* the film feeds the strands */
    if (t <= 0) return most(5 * t, wet) & ~1;
    const int q = t * 1024 / (t + 635);
    return (most(wet, 0) + ((3100 - (wet >> 1)) * q >> 10)) | 1;
}

/* Half of the rows each. The only writes outside the stack are to these rows. */
void wet_fill(wet_t *w, int part)
{
    if (w->gx1 < w->gx0) return;
    const int half = (w->gy0 + w->gy1) >> 1, from = part ? half + 1 : w->gy0, to = part ? w->gy1 : half;
    const layer_t *l = &w->spit;
    const int sx = (int)floorf(-w->sag.x * (256.f / C)), sy = (int)floorf(-w->sag.y * (256.f / C));
    const int u = sx & 255, dx = sx >> 8, v = sy & 255;
    for (int y = from; y <= to; y++) {
        int field[M];
        const span_t balls = y >= w->by0 && y <= w->by1 ? field_row(w, y, field) : (span_t){M, -2};
        const int iy = y + (sy >> 8), ya = within(iy, 0, N - 1), yb = within(iy + 1, 0, N - 1);
        int fx0 = M, fx1 = -2;
        if (iy + 1 >= l->y0 && iy <= l->y1) {
            fx0 = most(-1, least(l->start[ya], l->start[yb]) - dx - 1);
            fx1 = least(N + 1, most(l->end[ya], l->end[yb]) - dx - 1);
            if (fx1 < fx0) { fx0 = M; fx1 = -2; }
        }
        int16_t *h = &w->h[(y + 1) * M + 1];
        const int x0 = least(fx0, balls.lo), x1 = most(fx1, balls.hi);
        /* Erase only the old ends. Neighbouring rows may still need them for slopes. */
        const span_t old = w->used[y + 1];
        for (int x = old.lo; x <= old.hi && x < x0; x++) h[x] = OUT;
        for (int x = old.hi; x >= old.lo && x > x1 && x >= x0; x--) h[x] = OUT;
        w->used[y + 1] = (span_t){x0, x1};
        int first = N + 9, last = -9;
        if (x0 <= x1) {
            const uint8_t *a = &l->c[ya * N], *b = &l->c[yb * N];
            const loss_t oa = loss(l, ya), ob = loss(l, yb);
            /* Upright, away from the drips, the film only moves down. */
            if (!u && balls.lo > balls.hi && x0 + dx >= 0 && x1 + dx < N) {
                for (int x = x0; x <= x1; x++) {
                    const int i = x + dx;
                    if (!(a[i] | b[i])) { h[x] = OUT; continue; }
                    const int z = height(between(a[i], oa, b[i], ob, v), 0);
                    if (z > 0) { if (first > x) first = x; last = x; }
                    h[x] = (int16_t)z;
                }
                w->from[y + 1] = (int16_t)first; w->to[y + 1] = (int16_t)last;
                continue;
            }
            int was = 0;
            if (fx0 <= fx1) {
                const int ix = within(fx0 + dx, 0, N - 1);
                was = between(a[ix], oa, b[ix], ob, v);
            }
            for (int x = x0; x <= x1; x++) {
                int s = 0;
                if (x >= fx0 && x <= fx1) {
                    const int ix = within(x + dx + 1, 0, N - 1);
                    const int now = (a[ix] | b[ix]) ? between(a[ix], oa, b[ix], ob, v) : 0;
                    s = (was * (256 - u) + now * u) >> 8;
                    was = now;
                }
                const int z = height(s, x >= balls.lo && x <= balls.hi ? field[x + 1] : 0);
                if (z > 0) { if (first > x) first = x; last = x; }
                h[x] = (int16_t)z;
            }
        }
        w->from[y + 1] = (int16_t)first; w->to[y + 1] = (int16_t)last;
    }
}
static inline void copy_row(const wet_t *w, const uint16_t *px, int y, int part)
{
    const span_t s = w->source[y / BAND];
    if (s.lo <= s.hi) memcpy(w->ring[part][y % RING] + s.lo, px + y * 480 + s.lo, (size_t)(s.hi - s.lo + 1) * 2);
}

void wet_seam(wet_t *w, const uint16_t *px, int split)
{
    const layer_t *fog = &w->fog;
    const int reach = w->gx1 < w->gx0 ? 1 : R;
    if (w->gx1 < w->gx0 && !any(fog) && w->top >= w->bottom) return;
    /* Only the film and drips refract. A wet corner influences the cell on
     * either side, bending the blue channel by at most 18 + 5 pixels. */
    for (int y = 0; y < 480; y += BAND) {
        const int a = most(w->gy0, most(0, y - R) / C), b = least(w->gy1, (y + BAND - 1 + R) / C + 1);
        int lo = M, hi = -2;
        for (int j = a; j <= b; j++) {
            lo = least(lo, w->from[j + 1]);
            hi = most(hi, w->to[j + 1]);
        }
        lo = (lo - 1) * C - 23; hi = (hi + 1) * C - 1 + 23;
        /* The frost samples one pixel either side, including across the seam. */
        for (int j = most(fog->y0, most(y - 1, 0) / C); j <= least(fog->y1, (y + BAND) / C + 1); j++) {
            if (!fog->end[j]) continue;
            lo = least(lo, (fog->start[j] - 1) * C - 1);
            hi = most(hi, fog->end[j] * C);
        }
        /* The ring already holds the clean picture under all film, its shadow
         * and the frost. A tongue over older marks needs those pixels too. */
        if (any(&w->trace) || any(&w->paw)) {
            for (int r = most(y, w->top); r < least(y + BAND, w->bottom); r++) {
                lo = least(lo, w->fade[r].lo);
                hi = most(hi, w->fade[r].hi);
            }
        }
        w->source[y / BAND] = (span_t){most(0, lo), least(479, hi)};
    }
    /* Both halves start at the seam and walk away from it, so the rows
     * across the split can go straight into their final ring slots. */
    if (split == 0 || split == 480) return;
    for (int y = most(split - reach, 0); y < least(split + reach, 480); y++) copy_row(w, px, y, y < split);
}

/* ---- how it looks ---- */
static inline int window(int gx, int gy)
{
    const int in = 200 - ((size(gx) + size(gy)) * 3 >> 2);
    return in <= 0 ? 0 : in > 128 ? 32 : in >> 2;
}
/* Red to violet, 32 steps. */
static const uint16_t RAINBOW[32] = {0xF8A3, 0xF923, 0xFA02, 0xFB00, 0xFC20, 0xFD20, 0xFE20, 0xFF00, 0xF7C0, 0xCFE0, 0xA7E1, 0x77E4, 0x47E8, 0x27EC, 0x07F0, 0x07F5,
    0x07FA, 0x07BF, 0x06FF, 0x061F, 0x053F, 0x043F, 0x135F, 0x229F, 0x3A1F, 0x515F, 0x68DF, 0x80BF, 0x98BF, 0xB0BF, 0xC09E, 0xC89A};
/* Between two rows of cells or corners, times C. */
#define ACROSS(p, q) ((p) * (C - fy) + (q) * fy)
/* Separate the RGB565 channels so four samples can be added without carries. */
static inline uint32_t channels(uint32_t c) { return (c | c << 16) & 0x07E0F81F; }
static void mist(const layer_t *l, uint16_t *row, int y, const uint16_t **near, uint16_t colour)
{
    const int j = y / C, fy = y - j * C, k = least(j + 1, N - 1);
    if (!any(l) || j < l->y0 - 1 || j > l->y1) return;
    const uint8_t *a = &l->c[j * N], *b = &l->c[k * N];
    const loss_t oa = loss(l, j), ob = loss(l, k);
    const int x0 = most(least(l->start[j], l->start[k]) - 1, 0), end = most(l->end[j], l->end[k]);
    if (x0 >= end) return;
    const uint16_t *above = near ? near[y ? -1 : 0] : NULL;
    const uint16_t *below = near ? near[y < 479 ? 1 : 0] : NULL;
    int was = ACROSS(get(a[x0], oa), get(b[x0], ob));
    for (int i = x0; i < end; i++) {
        const int n = least(i + 1, N - 1), now = a[n] | b[n] ? ACROSS(get(a[n], oa), get(b[n], ob)) : 0;
        if (was + now > 12) for (int x = 0; x < C; x++) {
            const int X = i * C + x, m = was * (C - x) + now * x;
            const int dither = (X * 5 + y * 7 + (X >> 2) * 3) & 15;
            if (!near) {
                const int alpha = ((m * 57 >> 9) + dither) >> 4;
                if (alpha) row[X] = mix565(row[X], colour, (uint32_t)alpha);
                continue;
            }
            /* m is nine times the cell value. 240 steps give 20/32 white. */
            const int alpha = (m * 38 + (dither << 8)) >> 12;
            if (!alpha) continue;
            uint16_t c = near[0][X];
            if (m > 9 * 80) {
                const uint32_t sum = channels(c) + channels(near[0][most(0, X - 1)]) +
                    channels(above[X]) + channels(below[least(479, X + 1)]);
                const uint32_t avg = ((sum + 0x00401002) >> 2) & 0x07E0F81F;
                c = (uint16_t)(avg | avg >> 16);
            }
            row[X] = mix565(c, colour, (uint32_t)alpha);
        }
        was = now;
    }
}
/* One pixel of a drip: clearer than the film, for all its depth. deep: 0 film, 32 a drip. */
static uint32_t drop(uint32_t c, int gx, int gy, int steep, int deep, int light, int u, int v)
{
    const int sum = gx + gy;
    if (sum > 420) c = mix565((uint16_t)c, 0x2124, (uint32_t)(least((sum - 420) >> 6, 6) * deep >> 5));      /* turned to the light, it shows the dark room */
    if (sum < -200)     /* and lets it out again at the far side, spread into its colours */
        c = mix565((uint16_t)c, mix565(0xFFFD, RAINBOW[least((-sum - 200) * 3 >> 7, 31)], 14), (uint32_t)(least((-sum - 200) >> 5, 15) * deep * 26 >> 10));
    if (steep > 1050) c = mix565((uint16_t)c, 0xF7BE, (uint32_t)(least((steep - 1050) >> 6, 6) * deep >> 5));
    /* the screen's red, green and blue, several times their size */
    static const uint8_t ROUND[5][4] = {{0, 10, 10, 0}, {12, 30, 30, 12}, {18, 32, 32, 18}, {12, 30, 30, 12}, {0, 10, 10, 0}};
    const int stripe = (u >> 2) % 3, lamp = ROUND[v % 5][u & 3], cr = c >> 11, cg = c >> 6 & 31, cb = c & 31;
    const int one = least(((stripe == 0 ? cr : stripe == 1 ? cg : cb) * 5 / 4 + 13) * lamp >> 5, 31), dim = one >> 3;
    c = mix565((uint16_t)c, (uint16_t)(stripe == 0 ? one << 11 | dim << 6 | dim : stripe == 1 ? dim << 11 | one << 6 | dim : dim << 11 | (one >> 2) << 6 | one), (uint32_t)(15 * deep >> 5));
    const int glint = window(gx - 270 - (light >> 1), gy - 360);
    if (glint) c = mix565((uint16_t)c, glint < 20 ? mix565(0xFFFF, RAINBOW[31 - glint * 31 / 20], 14) : 0xFFFF, (uint32_t)(glint * deep * 30 >> 10));
    return c;
}
/* Horizontal chords of two concentric ellipses. Compute these once for the
 * displayed pose, keeping the six-pixel fade entirely outside the contact. */
void wet_press(wet_t *w, wet_tongue_t t)
{
    w->top = w->bottom = 0;
    if (t.press <= 0 || t.half <= 0 || t.deep <= 0) return;
    const float c = fcos(t.dir), s = fsin(t.dir), norm = 1 / (c * c + s * s);
    for (int edge = 1; edge >= 0; edge--) {
        const float a = t.deep + 6 * edge, b = t.half + 6 * edge;
        const float yy = (a * a * s * s + b * b * c * c) * norm;
        const float shear = (a * a - b * b) * c * s * norm / yy, scale = a * b / yy;
        const float radius = sqrtf(yy);
        if (edge) {
            w->top = most(0, (int)floorf(t.at.y - radius) + 1);
            w->bottom = least(480, (int)ceilf(t.at.y + radius));
        }
        for (int y = w->top; y < w->bottom; y++) {
            const float dy = y - t.at.y, mid = t.at.x + shear * dy;
            const float r = scale * sqrtf(fmaxf(0, yy - dy * dy));
            span_t *span = edge ? w->fade : w->cover;
            span[y] = (span_t){(int)ceilf(mid - r - .001f), (int)floorf(mid + r + .001f)};
            if (!edge) w->opacity[y] = (uint8_t)clampf(32.5f + (radius - fabsf(dy)) * (32.f / 6), 0, 32);
        }
    }
}

static inline int cloudy(int z, int band)
{
    const int gloss = most(0, 150 - size((band & 1023) - 150)) >> 4;
    return 2 + least(z >> 7, 6) + ((gloss * least(z, 700)) >> 10);
}

static void film_row(const wet_t *w, uint16_t *out, int y, const uint16_t **near, int cx0, int cx1)
{
    const int light = (int)w->light, shine = y * 5 + light * 2 + 4096;
    const int j = y / C, fy = y - j * C, up3 = j - 3 >= w->gy0 ? j - 3 : -9;
    /* Wet cells and the shadow two across, three down. */
    int first = least(w->from[j + 1], w->from[j + 2]) - 1, last = most(w->to[j + 1], w->to[j + 2]);
    if (up3 > -9) {
        first = least(first, least(w->from[j - 2], w->from[j - 1]) + 1);
        last = most(last, most(w->to[j - 2], w->to[j - 1]) + 2);
    }
    first = most(first, cx0); last = least(last, cx1);
    if (first > last) return;
    const int min_y = most(-R, -y), max_y = least(R, 479 - y);
    const int16_t *h0 = &w->h[(j + 1) * M + 1], *h1 = h0 + M, *h2 = h1 + M, *hm = h0 - M, *hs = up3 > -9 ? h0 - 3 * M : NULL;
    uint16_t *d = out + first * C;
    #define SHADE(i) (hs && (i) - 2 >= w->gx0 ? ACROSS(most(hs[(i) - 2], 0), most(hs[(i) - 2 + M], 0)) : 0)      /* how thick it is up towards the light */
    int z0 = ACROSS(h0[first], h1[first]), z1 = ACROSS(h0[first + 1], h1[first + 1]);
    int gx0 = z1 - ACROSS(h0[first - 1], h1[first - 1]), gy0 = ACROSS(h1[first] - hm[first], h2[first] - h0[first]), s0 = SHADE(first);
    int flags = (h0[first] & 1) + (h1[first] & 1);
    for (int i = first; i <= last; i++, d += C) {
        const int z2 = ACROSS(h0[i + 2], h1[i + 2]), gx1 = z2 - z0;
        const int gy1 = ACROSS(h1[i + 1] - hm[i + 1], h2[i + 1] - h0[i + 1]), s1 = SHADE(i + 1);
        const int dark = least((s0 + s1) >> 11, 4), next_flags = (h0[i + 1] & 1) + (h1[i + 1] & 1), drip = flags + next_flags;
        /* The broad film shares its cloudiness over three pixels. Keep about
         * 85% of the white (31/36), with the full sheen on each streak. */
        const int X0 = i * C, zmid = most(0, (z0 + z1) * 171 >> 10);   /* mean of two heights, each scaled by 3 */
        const int white = w->broad ? 31 * cloudy(zmid, (X0 + 1) * 4 + shine) + 12 : 0;
        const int l = gx0 * 5 + gy0 * 6, r = gx1 * 5 + gy1 * 6;
        if (z0 <= 0 && z1 <= 0) { if (dark) for (int k = 0; k < C; k++) d[k] = mix565(d[k], 0, (uint32_t)dark); }
        else if (w->broad && !drip && least(z0, z1) >= 150 * C && least(l, r) >= -112 * 8 * C &&
                 most(size(gx0) + size(gy0), size(gx1) + size(gy1)) < 480 * C) {
            /* Between streaks, the picture shows straight through. */
            for (int k = 0; k < C; k++) {
                const int lit = (l * (C - k) + r * k) * 57 >> 12;
                const int up = white + within((lit - 16) >> 4, 0, 9) * 36;
                d[k] = mix565(near[0][X0 + k], 0xE75D, (uint32_t)(up >> 5));
            }
        } else for (int k = 0; k < C; k++) {
            const int z = ((z0 * (C - k) + z1 * k) * 57) >> 9;
            if (z < 8) { if (dark) d[k] = mix565(d[k], 0, (uint32_t)dark); continue; }
            const int gx = ((gx0 * (C - k) + gx1 * k) * 57) >> 9, gy = ((gy0 * (C - k) + gy1 * k) * 57) >> 9, X = i * C + k;
            const int steep = size(gx) + size(gy), deep = drip && z > 520 ? least((z - 520) >> 4, 32) * drip >> 2 : 0;
            const int bend = 9 + (deep >> 3), ox = within(gx * bend >> 9, -18, 18), oy = gy * bend >> 9;
            const uint16_t *from = near[within(oy, min_y, max_y)];
            const int sample = X + ox;
            uint32_t c = from[within(sample, 0, 479)];
            if (steep > 60 && (ox >> 2)) {       /* red bends least and blue most */
                const int e = ox >> 2;
                c = (from[within(sample - e, 0, 479)] & 0xF800) | (c & 0x07E0) | (from[within(sample + e, 0, 479)] & 0x001F);
            }
            const int lit = (gx * 5 + gy * 6) >> 3, sheen = within((lit - 16) >> 4, 0, 9);
            int up;
            if (white && !deep) up = (white + sheen * 36) >> 5;
            else {
                up = cloudy(z, X * 4 + shine) + sheen;
                if (deep) up += (4 - up) * deep >> 5;
                up = up * 36 >> 5;
            }
            if (lit <= -112) c = mix565((uint16_t)c, 0x18E3, (uint32_t)least((-lit - 80) >> 5, 5));
            c = mix565((uint16_t)c, 0xE75D, (uint32_t)least(up, 22));
            if (deep) c = drop(c, gx, gy, steep, deep, light, X + ox + 960, y + within(oy, -R, R) + 960);
            else if (lit < -120) c = mix565((uint16_t)c, RAINBOW[least((-lit - 120) >> 4, 31)], (uint32_t)(least((-lit - 120) >> 3, 13) * 14 >> 5));
            d[k] = z < 150 ? mix565(d[k], (uint16_t)c, (uint32_t)(z * 32 / 150)) : (uint16_t)c;
        }
        gx0 = gx1; gy0 = gy1; z0 = z1; z1 = z2; s0 = s1; flags = next_flags;
    }
}

void wet_draw(wet_t *w, uint16_t *px, int y0, int y1, int split, int part)
{
    const int a = (w->gy0 + 1) * C, b = (w->gy1 - 1) * C;
    const int reach = w->gx1 < w->gx0 ? 1 : R;
    const int cx0 = most(w->gx0 + 1, 0), cx1 = least(w->gx1 - 2, N - 1);
    /* Save the source before even a faint paw or trace can touch it. */
    int first = least(a, (w->fog.y0 - 1) * C) - reach, end = most(b, (w->fog.y1 + 1) * C) + reach;
    if (w->top < w->bottom) { first = least(first, w->top); end = most(end, w->bottom); }
    const int marks = (least(w->paw.y0, w->trace.y0) - 1) * C, marks_end = (most(w->paw.y1, w->trace.y1) + 1) * C;
    if ((y1 <= first || y0 >= end) && (y1 <= marks || y0 >= marks_end)) return;
    const int lo = part ? split : 0, hi = part ? 480 : split;
    const int dir = part ? 1 : -1, start = part ? most(first, lo) : least(end, hi) - 1;
    /* Two copies of the pointers make every window contiguous, even at wrap. */
    const uint16_t *rows[2 * RING];
    for (int i = 0; i < RING; i++) rows[i] = rows[i + RING] = w->ring[part][i];
    for (int y = part ? y0 : y1 - 1; y >= y0 && y < y1; y += dir) {
        uint16_t *out = px + y * 480;
        const uint16_t **near = rows + (y + RING - R) % RING + R;
        const bool refract = y >= first && y < end;
        if (refract) {
            if (y == start) {
                for (int r = most(start - reach, lo); r <= least(start + reach, hi - 1); r++) copy_row(w, px, r, part);
            } else {
                const int next = y + dir * reach;
                if (next >= lo && next < hi) copy_row(w, px, next, part);
            }
        }
        if (refract) mist(&w->fog, out, y, near, 0xC69A);
        if (y >= marks && y < marks_end) {
            mist(&w->trace, out, y, NULL, 0xBE18);
            mist(&w->paw, out, y, NULL, 0xC69A);
        }
        if (y < w->top || y >= w->bottom) {
            if (y >= a && y < b) film_row(w, out, y, near, cx0, cx1);
            continue;
        }
        const span_t body = w->cover[y], edge = w->fade[y], saved = w->source[y / BAND];
        const int left = most(saved.lo, edge.lo), right = least(saved.hi, edge.hi) + 1;
        const uint16_t *clean = near[0];
        const int l = within(body.lo, left, right), r = within(body.hi + 1, l, right);
        const int opacity = w->opacity[y];
        if (y >= a && y < b) {
            if (opacity == 32 && r - l >= 2 * C) {
                film_row(w, out, y, near, cx0, least(cx1, (l + C - 1) / C - 1));
                film_row(w, out, y, near, most(cx0, r / C), cx1);
            } else film_row(w, out, y, near, cx0, cx1);
        }
        if (left >= right) continue;
        if (opacity == 32) memcpy(out + l, clean + l, (size_t)(r - l) * 2);
        else for (int x = l; x < r; x++) out[x] = mix565(out[x], clean[x], (uint32_t)opacity);
        const int up = (opacity << 8) / most(1, body.lo - edge.lo), down = (opacity << 8) / most(1, edge.hi - body.hi);
        for (int x = left; x < l; x++) out[x] = mix565(out[x], clean[x], (uint32_t)((x - edge.lo) * up >> 8));
        for (int x = r; x < right; x++) out[x] = mix565(out[x], clean[x], (uint32_t)((edge.hi - x) * down >> 8));
    }
}
