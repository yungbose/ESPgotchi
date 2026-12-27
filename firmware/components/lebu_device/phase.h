#pragma once
#include <stdint.h>

typedef struct { uint32_t n, worst, slow, late; uint64_t us, draw, tick; } phase_t;

static inline void phase_add(phase_t *a, const phase_t *add)
{
    a->n += add->n; a->us += add->us; a->slow += add->slow;
    if (add->worst > a->worst) a->worst = add->worst;
    a->draw += add->draw; a->tick += add->tick; a->late += add->late;
}
