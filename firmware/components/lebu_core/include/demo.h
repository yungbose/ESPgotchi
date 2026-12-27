/* The scripted run: recorded motion and touches that visit every state and every signature move. */
#pragma once
#include "lebu.h"
typedef struct {
    bool on;
    float t, wait;
    int step;
    bool soon;                  /* she is about to be called to the glass, so her close-ups are wanted */
} demo_t;
void demo_start(demo_t *d);
/* Replaces *in with the script's input. info is what she is doing now, so the script can wait for her. */
void demo_step(demo_t *d, lebu_input_t *in, const lebu_info_t *info, float dt);
