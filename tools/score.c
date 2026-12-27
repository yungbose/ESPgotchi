/* Which block makes which sound. Her loose blocks are shaken, tipped to each side, turned over and back, by the app's own physics (spill.c), and
 * every hit goes through the app's own mixer (mixer.c), as on the device. Built and run by tools/score.sh. Nothing in firmware/ is changed for it.
 * usage: score SOUNDS_DIR OUT_DIR. It writes:
 *   colours.txt  red, green and blue of each block
 *   blocks.f32   for every tick, 60 a second: x, y, z and size of each block, in pixels from the middle of the screen, +y up
 *   turns.txt    for every tick: how far the device has turned, in degrees clockwise, and how far the hand has shaken it, -1 to 1
 *   score.txt    for every hit the physics reports: seconds | block | played or not | bead 0..7, its gain | note 0..9 or -1, its gain
 *   sound.wav    what the speaker is sent */
#include "../firmware/components/lebu_core/src/mixer.c"
#include <stdio.h>
#include "cubes.h"

enum { TICKS = 570, HITS = TICKS * GRAINS };
static FILE *score;
static int block[HITS], heard;
static void listen(double t, float strength, float across, bool lcd)
{
    const float before = m.credit;
    const int waited = m.note_wait;
    mixer_grain(strength, across, lcd);
    const bool played = m.credit != before, note = played && !waited && m.note_wait;
    const voice_t *v = &m.voices[m.count - 1 - note];       /* the bead starts first, then the note */
    fprintf(score, "%.4f %d %d %d %.4f %d %.4f\n", t, block[heard++], played, played ? m.bead : -1, played ? v->gain : 0, note ? m.recent[0] : -1, note ? v[1].gain : 0);
}
#define mixer_grain(strength, across, lcd) listen(t, strength, across, lcd)
#define main hear_main
#include "hear.c"
#undef main

static float ease_(float a) { a = a < 0 ? 0 : a > 1 ? 1 : a; return a * a * (3 - 2 * a); }
static FILE *create(const char *dir, const char *name)
{
    char p[1024];
    snprintf(p, sizeof p, "%s/%s", dir, name);
    FILE *f = fopen(p, "wb");
    if (!f) { perror(p); exit(1); }
    return f;
}
int main(int argc, char **argv)
{
    static spill_t s;
    if (argc != 3) return 2;
    FILE *colours = create(argv[2], "colours.txt"), *blocks = create(argv[2], "blocks.f32"), *turns = create(argv[2], "turns.txt"), *sounds = create(argv[2], "sounds.txt");
    spill_start(&s, 77);
    for (int i = 0; i < s.n; i++) { const rgb_t c = spill_colour(&s.c[i]); fprintf(colours, "%d %d %d\n", c.r, c.g, c.b); }
    for (int k = 0, n = 0; k < TICKS; k++) {
        const float t = k / 60.f, shaken = t < 1.5f ? sinf(t * 22.6f) : 0;
        /* right, left, on over the top, and back */
        const float turn = 1.25f * ease_((t - 2) / .45f) - 2.55f * ease_((t - 3.7f) / .6f) - 1.75f * ease_((t - 5.3f) / .7f) + 3.05f * ease_((t - 6.7f) / .7f);
        if (k == 0 || k == 27 || k == 54 || k == 80) spill_shake(&s, .55f);
        spill_step(&s, v3(sinf(turn) + 1.8f * shaken, -cosf(turn) + .9f * shaken, 0), 1 / 60.f);
        s.hits = 0;
        fprintf(turns, "%.3f %.4f\n", turn * 180 / 3.14159265f, shaken * fminf(1, (1.5f - t) * 4));
        for (int i = 0; i < s.n; i++) fwrite((float[]){s.c[i].p.x, s.c[i].p.y, s.c[i].p.z, s.c[i].size}, 4, 4, blocks);
        for (int i = 0; i < s.grains.n; i++) {              /* as lebu_grains() hands them over */
            block[n++] = s.grains.hit[i].block;
            fprintf(sounds, "%.4f grain %.3f %.3f 0\n", t, fminf(1, s.grains.hit[i].speed / 900), fmaxf(-1, fminf(1, s.grains.hit[i].x / 240)));
        }
    }
    fclose(colours); fclose(blocks); fclose(turns); fclose(sounds);
    score = create(argv[2], "score.txt");
    char events[1024], wav[1024];
    snprintf(events, sizeof events, "%s/sounds.txt", argv[2]);
    snprintf(wav, sizeof wav, "%s/sound.wav", argv[2]);
    return hear_main(4, (char *[]){"hear", argv[1], events, wav}) || fclose(score);
}
