#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    float hp1, hp2, lp1, lp2;
    float history[169], floor, last, previous, low, high;
    int voiced, quiet, mute;
    bool latched;
} voice_gate_t;

/* Zero-initialise once. Each call consumes 10 ms of mono PCM at 16 kHz. */
bool voice_gate_feed(voice_gate_t *g, const int16_t pcm[160], bool playing);
