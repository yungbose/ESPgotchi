#include "hits.h"
#include "vec.h"
#include <string.h>

void hits_step(hits_t *h, float dt)
{
    int n = 0;
    for (int i = 0; i < h->chips; i++) {
        chip_t *c = &h->chip[i];
        c->age += dt;
        if (c->age < .7f - 1e-6f) h->chip[n++] = *c;
    }
    h->chips = n;
}

static float sample01(uint32_t *s)
{
    *s ^= *s << 13; *s ^= *s >> 17; *s ^= *s << 5;
    return (*s >> 8) * (1.f / 16777216);
}

void hits_start(hits_t *h, int x, int y, float speed, const hit_point_t *p, int n, uint32_t seed)
{
    /* Where the silhouette meets the wall, including a paw or ear leading the way. */
    int best = INT32_MAX, at = 0;
    for (int i = 0; i < n; i++) {
        int along = x ? p[i].y : p[i].x;
        if (along < 0 || along >= 480*4) continue;
        int d = (p[i].x - 240*4)*x - (p[i].y - 240*4)*y - 240*4;
        if (d < 0) d = -d;
        if (d < best) { best = d; at = along / 4; }
    }
    float strength = clampf((speed - 140) * (1.f/640), 0, 1);
    int count = 5 + (int)(9 * strength + .5f);
    int cx = x ? 240 + 240*x : at, cy = y ? 240 - 240*y : at;
    /* Keep only the closest few. Most blocks fail the first comparison. */
    int distance[14], block[14] = {0};
    for (int i = 0; i < count; i++) distance[i] = INT32_MAX;
    for (int i = 0; i < n; i++) {
        int dx = p[i].x - cx*4, dy = p[i].y - cy*4;
        int d = dx*dx + dy*dy;
        if (d >= distance[count-1]) continue;
        int j = count-1;
        while (j && d < distance[j-1]) {
            distance[j] = distance[j-1];
            block[j] = block[j-1];
            j--;
        }
        distance[j] = d;
        block[j] = i;
    }
    if (h->chips + count > 28) {
        int drop = h->chips + count - 28;
        h->chips -= drop;
        memmove(h->chip, h->chip+drop, h->chips * sizeof(chip_t));
    }
    /* Narrow the fan at a corner so it opens into the picture. */
    float extent = 100 + 100*strength;
    float lo = fmaxf(-1, (5-at)/extent), hi = fminf(1, (475-at)/extent);
    float step = (hi-lo)/count;
    for (int i = 0; i < count; i++) {
        float spread = lo + (i + sample01(&seed)) * step;
        float reach = extent * (.55f + sample01(&seed)*.45f);
        float side = spread * reach;
        float away = reach * (1 - .45f*spread*spread);
        chip_t *c = &h->chip[h->chips++];
        c->from = (vec2){cx-240,240-cy};
        c->travel = (vec2){x ? -x*away : side, y ? -y*away : -side};
        c->age = 0;
        float size = sample01(&seed);
        c->scale = 1.15f - .45f*size*size;
        c->turn = (i & 1 ? -1 : 1) * (3 + 6*sample01(&seed));
        c->block = block[i];
    }
}
