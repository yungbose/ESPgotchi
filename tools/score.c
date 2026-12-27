/* Which block makes which sound, from the app's own code: tools/score.sh builds this twice and runs it.
 * With HEARD defined it is tools/hear.c, and writes down what the mixer picks for every hit of a block, a line for each "grain" in sounds.txt:
 *   seconds | played or not | bead 0..7, its gain | note 0..9 or -1, its gain
 * Without it, it is tools/preview.c, reads those lines back, and writes a 480 x 480 picture for every frame, 8 bits deep: the blocks that are sounding, drawn
 * again by themselves, brightest at the moment they play and gone after FADE_S. Nothing in firmware/ is changed for either. */
#include <stdio.h>
#ifdef HEARD
#include "../firmware/components/lebu_core/src/mixer.c"
static FILE *score;
static void listen(double t, float strength, float across, bool lcd)
{
    const float before = m.credit;
    const int waited = m.note_wait;
    mixer_grain(strength, across, lcd);
    const bool played = !lcd && m.credit != before, note = played && !waited && m.note_wait;
    const voice_t *v = &m.voices[m.count - 1 - note];       /* the bead starts first, then the note */
    fprintf(score, "%.4f %d %d %.4f %d %.4f\n", t, played, played ? m.bead : -1, played ? v->gain : 0, note ? m.recent[0] : -1, note ? v[1].gain : 0);
}
#define mixer_grain(strength, across, lcd) listen(t, strength, across, lcd)
#define main hear_main
#include "hear.c"
#undef main
int main(int argc, char **argv)     /* SOUNDS_DIR EVENTS OUT.wav SCORE */
{
    if (argc != 5 || !(score = fopen(argv[4], "w"))) return 2;
    return hear_main(4, argv) || fclose(score);
}
#else
#include "../firmware/components/lebu_core/src/lebu.c"
#define FADE_S .3f
enum { RINGING = 64 };
static struct { int block, k; bool note; } ring[RINGING];
static int rung;
static void flash(lebu_t *l, int k, const char *dir)
{
    static FILE *score, *out;
    static uint16_t px[480 * 480];
    static uint8_t map[480 * 480];
    static void *mem;
    char p[512];
    if (!out) {
        snprintf(p, sizeof p, "%s/score.txt", dir); score = fopen(p, "r");
        snprintf(p, sizeof p, "%s/flash.gray", dir); out = fopen(p, "wb");
        if (!score || !out) { perror(p); exit(1); }
        mem = aligned_alloc(64, (cubelist_size(64) + 63) & ~63ul);
    }
    /* The same script and the same seed give the same hits, in the same order. */
    for (int i = 0; l->grains && i < l->grains->n; i++) {
        float t, bead, loud; int played, b, note;
        if (fscanf(score, "%f %d %d %f %d %f", &t, &played, &b, &bead, &note, &loud) != 6 || fabsf(t - k / 60.f) > .001f) { fprintf(stderr, "score: the two runs differ\n"); exit(1); }
        if (!played || l->grains != &l->spill->grains) continue;
        ring[rung % RINGING].block = l->grains->hit[i].block; ring[rung % RINGING].k = k; ring[rung++ % RINGING].note = note >= 0;
    }
    memset(map, 0, sizeof map);
    for (int i = rung > RINGING ? rung - RINGING : 0; i < rung; i++) {
        const float left = 1 - (k - ring[i % RINGING].k) / (60 * FADE_S);
        if (left <= 0 || l->state != LEBU_SPILL || ring[i % RINGING].block >= l->spill->n) continue;
        const cube_t *c = &l->spill->c[ring[i % RINGING].block];
        const mat3 turn = mat3_euler(c->r);
        cube_rot_t r;
        cubelist_t *one = cubelist_init(mem, 64);
        cubelist_begin(one);
        cube_rot(&r, &turn, c->size * .5f);
        cubelist_add(one, &r, c->p, 1, 0, (rgb_t){235, 235, 235}, 1.25f, 0);
        memset(px, 0, sizeof px);
        cubelist_draw(&(surf_t){px, 480, 480, 0, 480}, one);
        const float bright = left * left * (ring[i % RINGING].note ? 1 : .45f);
        for (int j = 0; j < 480 * 480; j++) {
            const uint8_t v = (uint8_t)((px[j] >> 5 & 63) * 4 * bright);
            if (v > map[j]) map[j] = v;
        }
    }
    fwrite(map, 1, sizeof map, out);
}
#define AFTER_DRAW(l, k, dir) flash(l, k, dir)
#include "preview.c"
#endif
