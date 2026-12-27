#include "../components/lebu_device/phase.h"
#include "test.h"

static void phase_means_survive_a_long_soak(void)
{
    phase_t total = {0};
    const phase_t frame = {.n = 1, .us = 33333, .draw = 21000, .tick = 5000};
    for (int i = 0; i < 1000000; i++) phase_add(&total, &frame);
    CHECK(total.n == 1000000);
    CHECK(total.us / total.n == 33333);
    CHECK(total.draw / total.n == 21000);
    CHECK(total.tick / total.n == 5000);
}

int main(void)
{
    RUN(phase_means_survive_a_long_soak);
    DONE();
}
