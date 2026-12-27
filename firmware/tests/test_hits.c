#include "test.h"
#include "host_jpeg.h"
#include "../components/lebu_core/src/lebu_private.h"
#include "hits.h"

enum { N = 480 * 480 };
static uint16_t frame[3][N], previous[N];
static _Alignas(64) uint8_t arena[4 << 20];
static size_t used, bytes;
static uint8_t *pack;
static const lebu_input_t idle = {.motion.gravity.y = -1};

static void *reserve(size_t n, bool fast)
{
    (void)fast;
    size_t start = used;
    used += (n + 63) & ~(size_t)63;
    if (used > sizeof arena) abort();
    return arena + start;
}

static lebu_t *start(void)
{
    used = 0;
    lebu_cfg_t cfg = {.cache_bytes = 512 << 10, .seed = 123, .jpeg = fake_jpeg, .alloc = reserve};
    lebu_t *l = lebu_create(&cfg, pack, bytes);
    if (!l) abort();
    lebu_jump(l, LEBU_BLOCKS);
    return l;
}

/* Keep shaking through assembly. Nothing is queued by the first swing. */
static void tick(lebu_t *l, int k)
{
    lebu_input_t in = idle;
    in.motion.shaking = k < 132;
    if (in.motion.shaking && !(k%24)) in.motion.swing = v3(k%48 ? -3 : 3,k%96 ? 1 : -1,0);
    lebu_tick(l,&in,1.f/60);
}

static void no_glow_while_she_bounces(void)
{
    lebu_t *l = start();
    int knocks = 0;
    for (int k = 0; k < 420; k++) {
        tick(l,k);
        if (ragdoll_settled(l->rag) > 0) break;
        lebu_event_t event;
        while (lebu_event(l, &event)) knocks += event.id == EV_KNOCK;
        lebu_draw(l, frame[0]);
        CHECK(l->glow == 0);
    }
    CHECK(knocks >= 3);
}

static void the_pool_returns_when_she_stands(void)
{
    lebu_t *l = start();
    int fading = 0;
    float last = 0;
    for (int k = 0; k < 420 && l->state == LEBU_BLOCKS; k++) {
        tick(l,k);
        float still = ragdoll_settled(l->rag);
        if (still <= 0) continue;
        lebu_draw(l, frame[0]);
        CHECK(l->glow > last && l->glow <= .2f);
        if (fading == 6) NEAR(l->glow, .052f, .001f);   /* a third of the way through the fade */
        last = l->glow;
        fading++;
    }
    CHECK(fading >= 20 && l->state == LEBU_FREE);
    NEAR(last, .2f, .001f);
    lebu_tick(l, &idle, 1.f/60);
    lebu_draw(l, frame[0]);
    NEAR(l->glow, .2f, .001f);
}

static void the_changed_box_covers_it(void)
{
    lebu_t *l = start();
    int knocks = 0, edges = 0;
    bool shrank = false;
    memset(previous, 0, sizeof previous);
    for (int k = 0; k < 420 && l->state == LEBU_BLOCKS; k++) {
        tick(l,k);
        lebu_event_t e;
        while (lebu_event(l, &e)) knocks += e.id == EV_KNOCK;
        uint16_t *px = frame[k % 3];
        box_t b = lebu_draw(l, px);
        for (int y = b.y0; y < b.y1; y++)
            memcpy(previous + y*480 + b.x0, px + y*480 + b.x0, (b.x1 - b.x0) * sizeof *px);
        CHECK(!memcmp(previous, px, sizeof previous));
        if (ragdoll_hits(l->rag)->chips) {
            if (!edges) CHECK(b.x0 == 0 || b.y0 == 0 || b.x1 == 480 || b.y1 == 480);
            edges++;
        } else if (edges && b.x0 > 0 && b.x1 < 480 && b.y0 > 0 && b.y1 < 480) shrank = true;
    }
    CHECK(knocks >= 3);
    CHECK(edges > 0 && shrank);
}

int main(void)
{
    pack = slurp(TEST_DATA "/states.pak", &bytes);
    RUN(no_glow_while_she_bounces);
    RUN(the_pool_returns_when_she_stands);
    RUN(the_changed_box_covers_it);
    free(pack);
    DONE();
}
