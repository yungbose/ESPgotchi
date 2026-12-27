#include "care.h"
#include "test.h"

static void one_heart_per_ten_awake_minutes(void)
{
    care_t c;
    care_init(&c);
    CHECK(c.hearts == 2 && !c.dirty);
    for (int i = 0; i < 36000 - 1; i++) care_tick(&c, 1.f / 60, true);
    CHECK(c.hearts == 2 && !c.dirty);
    care_tick(&c, 1.f / 60, true);
    CHECK(c.hearts == 1 && c.dirty);
    care_tick(&c, 1800, true);
    CHECK(c.hearts == 0);
}

static void sleep_pauses_the_clock(void)
{
    care_t c;
    care_init(&c);
    care_tick(&c, 350, true);
    care_tick(&c, 1200, false);
    CHECK(c.hearts == 2 && c.awake_s == 350);
    care_tick(&c, 250, true);
    CHECK(c.hearts == 1);
}

static void feeding_adds_one_up_to_three(void)
{
    care_t c;
    care_init(&c);
    care_tick(&c, 1200, true);
    CHECK(c.hearts == 0);
    for (int i = 1; i <= 3; i++) {
        c.dirty = false;
        care_feed(&c);
        CHECK(c.hearts == i && c.dirty);
    }
    care_feed(&c);
    CHECK(c.hearts == 3);
}

static void bad_save(const uint8_t *bytes, size_t n)
{
    care_t c = {.hearts = 3, .awake_s = 234, .dirty = true};
    CHECK(!care_unpack(&c, bytes, n));
    CHECK(c.hearts == 2 && c.awake_s == 0 && !c.dirty);
}

static void invalid_storage_loads_defaults(void)
{
    care_t c;
    care_init(&c);
    care_feed(&c);
    uint8_t bytes[CARE_BYTES];
    care_pack(&c, bytes);
    bad_save(NULL, 0);
    bad_save(bytes, 15);
    /* Version 2, three hearts, zero seconds, valid Adler-32. */
    const uint8_t newer[16] = {2,0,0,0, 3,0,0,0, 0,0,0,0, 6,0,60,0};
    bad_save(newer, sizeof newer);
    for (size_t i = 0; i < sizeof bytes; i++) {
        bytes[i] ^= 1;
        bad_save(bytes, sizeof bytes);
        bytes[i] ^= 1;
    }
    memset(bytes, 0, sizeof bytes);
    bad_save(bytes, sizeof bytes);
}

static void save_then_load(void)
{
    care_t c, loaded;
    uint8_t bytes[CARE_BYTES];
    care_init(&c);
    care_tick(&c, 733.25f, true);
    care_pack(&c, bytes);
    CHECK(care_unpack(&loaded, bytes, sizeof bytes));
    CHECK(loaded.hearts == 1 && loaded.awake_s == 133.25f && !loaded.dirty);
    care_tick(&loaded, 466.75f, true);
    CHECK(loaded.hearts == 0);
}

int main(void)
{
    RUN(one_heart_per_ten_awake_minutes);
    RUN(sleep_pauses_the_clock);
    RUN(feeding_adds_one_up_to_three);
    RUN(invalid_storage_loads_defaults);
    RUN(save_then_load);
    DONE();
}
