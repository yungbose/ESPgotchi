#include "voice_gate.h"
#include <string.h>

/* Butterworth high-pass at 200 Hz and low-pass at 3.5 kHz. Keep every
 * other sample for the pitch search, so one period spans 20 to 89 samples. */
static float band_energy(voice_gate_t *g, const int16_t *pcm)
{
    memmove(g->history, g->history + 80, 89 * sizeof(float));
    float energy = 0, raw = 0;
    for (int i = 0; i < 160; i++) {
        float x = .94598f * pcm[i], hp = x + g->hp1;
        g->hp1 = g->hp2 - 2 * x + 1.88903f * hp;
        g->hp2 = x - .89487f * hp;
        float y = .23764f * hp, lp = y + g->lp1;
        g->lp1 = g->lp2 + 2 * y + .23046f * lp;
        g->lp2 = y - .18102f * lp;
        raw += (float)pcm[i] * pcm[i];
        energy += lp * lp;
        if (i & 1) g->history[89 + i / 2] = lp;
    }
    /* Ring-down alone mustn't steal the first 10 ms of quiet. */
    return (energy < raw ? energy : raw) * (1.f / 160);
}

static bool periodic(const float *x)
{
    float energy = 0;
    for (int i = 0; i < 80; i++) energy += x[i] * x[i];
    float delayed = energy;
    for (int lag = 1; lag <= 89; lag++) {
        delayed += x[-lag] * x[-lag] - x[80 - lag] * x[80 - lag];
        if (lag < 20) continue;
        float cross = 0;
        for (int i = 0; i < 80; i++) cross += x[i] * x[i - lag];
        /* Normalise by mean power, so an isolated loud impulse fails. */
        if (2 * cross > .62f * (energy + delayed)) return true;
    }
    return false;
}

bool voice_gate_feed(voice_gate_t *g, const int16_t pcm[160], bool playing)
{
    if (playing || g->mute) {
        if (playing) {
            memset(g->history, 0, sizeof g->history);
            g->hp1 = g->hp2 = g->lp1 = g->lp2 = 0;
            g->mute = 40;
            g->quiet = g->voiced = 0;
        } else g->mute--;
        return false;
    }

    float e = band_energy(g, pcm);
    float envelope = e + g->last + g->previous;
    /* A sudden level step can join two unrelated stationary tones. */
    if (e > 4 * g->last || g->last > 4 * e) g->voiced = 0;
    g->previous = g->last;
    g->last = e;
    bool loud = e > 2500.f + 4 * g->floor;
    bool voiced = loud && periodic(g->history + 89);
    /* Learn steady pitched background too, once it has failed the
     * syllable test. Otherwise a running fan can prevent rearming. */
    if (!voiced || g->voiced == 12) g->floor += (e - g->floor) * (e > g->floor ? .015f : .3f);

    if (g->latched) {
        if (loud) g->quiet = 0;
        else if (++g->quiet >= 70) g->latched = false;
        return false;
    }
    if (!voiced) {
        g->voiced = 0;
        return false;
    }
    /* Ignore the onset, then require syllable dynamics. A steady fan
     * or mains harmonic can have an excellent pitch correlation. */
    if (g->voiced < 12) g->voiced++;
    if (g->voiced <= 3) g->low = g->high = envelope;
    if (envelope < g->low) g->low = envelope;
    if (envelope > g->high) g->high = envelope;
    if (g->voiced < 12 || g->high < 1.7f * g->low) return false;
    g->latched = true;
    g->quiet = g->voiced = 0;
    return true;
}
