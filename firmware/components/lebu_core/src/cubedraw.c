/* Many small cubes, drawn back to front. Corners and light are worked out once per rotation, not per cube. */
#include "../include/cubes.h"
#include <string.h>

#define BUCKETS 512
#define Z_NEAR 420.f
#define NONE 0xFFFF
typedef struct { int16_t p[8]; uint16_t colour, next; } face_t;
struct cubelist { int n, max; int16_t box[4]; uint16_t head[BUCKETS]; face_t f[]; };

/* faces in the order +x -x +y -y +z -z */
/* corner bits: 1 = +x, 2 = +y, 4 = +z */
static const uint8_t FC[6][4] = {{1,3,7,5},{0,4,6,2},{2,6,7,3},{0,1,5,4},{4,5,7,6},{0,2,3,1}};

size_t cubelist_size(int max) { return sizeof(cubelist_t) + (size_t)max * sizeof(face_t); }
cubelist_t *cubelist_init(void *mem, int max) { cubelist_t *l = mem; l->max = max < NONE ? max : NONE - 1; cubelist_begin(l); return l; }
void cubelist_begin(cubelist_t *l)
{
    l->n = 0;
    l->box[0] = l->box[1] = INT16_MAX; l->box[2] = l->box[3] = INT16_MIN;
    memset(l->head, 0xFF, sizeof l->head);
}

/* Everything about a turned cube follows from where its three axes point: opposite corners and faces mirror each other. */
void cube_rot(cube_rot_t *r, const mat3 *m, float half)
{
    const vec3 n[3] = {v3(m->m[0], m->m[3], m->m[6]), v3(m->m[1], m->m[4], m->m[7]), v3(m->m[2], m->m[5], m->m[8])};
    const vec3 x = v3_scale(n[0], half), y = v3_scale(n[1], half), z = v3_scale(n[2], half);
    const vec3 a = v3_add(y, z), b = v3_sub(z, y);
    r->corner[7] = v3_add(a, x); r->corner[6] = v3_sub(a, x); r->corner[5] = v3_add(b, x); r->corner[4] = v3_sub(b, x);
    for (int i = 0; i < 4; i++) r->corner[i] = v3_scale(r->corner[7 - i], -1);
    for (int i = 0; i < 3; i++) {
        const float k = -n[i].x * .35f + n[i].y * .55f + n[i].z * .72f, w = n[i].x * .9f + n[i].y * .25f - n[i].z * .1f, c = -n[i].x * .9f - n[i].z * .1f;
        r->n[2 * i] = n[i]; r->n[2 * i + 1] = v3_scale(n[i], -1);
        r->key[2 * i] = k > 0 ? k : 0; r->key[2 * i + 1] = k < 0 ? -k : 0;
        r->rim[2 * i] = w > 0 ? w : 0; r->rim[2 * i + 1] = w < 0 ? -w : 0;
        r->cool[2 * i] = c > 0 ? c : 0; r->cool[2 * i + 1] = c < 0 ? -c : 0;
    }
}

void cubelist_add(cubelist_t *l, const cube_rot_t *r, vec3 c, float scale, uint8_t hide, rgb_t col, float light, float x)
{
    if (c.z > LEBU_FOCAL * .8f) return;
    const float k = LEBU_FOCAL / (LEBU_FOCAL - c.z), kk = k / LEBU_FOCAL, ks = k * scale, reach = 18.f * ks;
    const float sx = 240 + c.x * k, sy = 240 - c.y * k;
    if (sx < -reach || sx > 480 + reach || sy < -reach || sy > 480 + reach) return;
    int d = (int)((c.z + Z_NEAR) * (BUCKETS / (2 * Z_NEAR)));
    d = d < 0 ? 0 : d >= BUCKETS ? BUCKETS - 1 : d;
    for (int i = 0; i < 6; i++) {
        /* seen when it faces the eye, which sits at (0, 0, FOCAL) */
        vec3 n = r->n[i];
        if (hide >> i & 1 || n.z * (LEBU_FOCAL - c.z) - n.x * c.x - n.y * c.y <= 0 || l->n >= l->max) continue;
        face_t *f = &l->f[l->n];
        for (int j = 0; j < 4; j++) {
            vec3 o = r->corner[FC[i][j]];
            float q = ks * (1 + o.z * scale * kk);      /* perspective across the cube, to first order */
            /* the centre's own shift with depth */
            float e = o.z * scale * kk;
            int X = (int)((sx + (sx - 240) * e + o.x * q) * 16 + 8192.5f) - 8192, Y = (int)((sy + (sy - 240) * e - o.y * q) * 16 + 8192.5f) - 8192;
            f->p[j * 2] = (int16_t)X; f->p[j * 2 + 1] = (int16_t)Y;
            if (X < l->box[0]) l->box[0] = (int16_t)X;
            if (X > l->box[2]) l->box[2] = (int16_t)X;
            if (Y < l->box[1]) l->box[1] = (int16_t)Y;
            if (Y > l->box[3]) l->box[3] = (int16_t)Y;
        }
        float K = r->key[i], b = (.35f + K * .8f) * light, W = r->rim[i] * x, C = r->cool[i] * x;
        f->colour = rgb565((int)(col.r * b + W * 96 + K * 10 * x), (int)(col.g * b + W * 42 + C * 26 + K * 10 * x), (int)(col.b * b + W * 14 + C * 74 + K * 13 * x));
        f->next = l->head[d];
        l->head[d] = (uint16_t)l->n++;
    }
}

int cubelist_count(const cubelist_t *l) { return l->n; }
void cubelist_scale(cubelist_t *l, float ox, float oy, float k, float dx)
{
    if (!l->n || (k == 1 && dx == 0)) return;
    const int K = (int)(k * 4096), ax = (int)((ox * (1 - k) + dx) * 16 * 4096), ay = (int)(oy * (1 - k) * 16 * 4096);
    for (int i = 0; i < l->n; i++) for (int j = 0; j < 8; j += 2) {
        l->f[i].p[j] = (int16_t)((l->f[i].p[j] * K + ax) >> 12);
        l->f[i].p[j + 1] = (int16_t)((l->f[i].p[j + 1] * K + ay) >> 12);
    }
    for (int j = 0; j < 4; j++) l->box[j] = (int16_t)((l->box[j] * K + (j & 1 ? ay : ax)) >> 12);
}

bool cubelist_bounds(const cubelist_t *l, int b[4])
{
    if (!l->n) return false;
    b[0] = (l->box[0] >> 4) - 1; b[1] = (l->box[1] >> 4) - 1; b[2] = (l->box[2] >> 4) + 2; b[3] = (l->box[3] >> 4) + 2;
    for (int i = 0; i < 4; i++) b[i] = b[i] < 0 ? 0 : b[i] > 480 ? 480 : b[i];
    return b[2] > b[0] && b[3] > b[1];
}

#include "../include/shade.h"
/* Lives here because only this file knows a face. Each is about one step of the shadow wide. */
void shade_cubes(shade_t *s, const cubelist_t *l)
{
    for (int i = 0; i < l->n; i++) {
        const int16_t *p = l->f[i].p;
        const int x = (p[0] + p[2] + p[4] + p[6]) >> 9, y = (p[1] + p[3] + p[5] + p[7]) >> 9;    /* sixteenths, four corners, eight pixels */
        if (x < 0 || y < 0 || x >= SHADE_HALF || y >= SHADE_HALF) continue;
        s->h[y * SHADE_HALF + x] = 255;
        if (x < s->x0) s->x0 = x;
        if (y < s->y0) s->y0 = y;
        if (x + 1 > s->x1) s->x1 = x + 1;
        if (y + 1 > s->y1) s->y1 = y + 1;
    }
}

void cubelist_draw(const surf_t *s, const cubelist_t *l)
{
    for (int d = 0; d < BUCKETS; d++) for (uint16_t i = l->head[d]; i != NONE; i = l->f[i].next) ras_quad16(s, l->f[i].p, l->f[i].colour);
}
