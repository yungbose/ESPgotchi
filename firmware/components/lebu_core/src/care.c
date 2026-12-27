#include "care.h"
#include <string.h>

void care_init(care_t *c)
{
    *c = (care_t){.hearts = 2};
}

void care_tick(care_t *c, float dt, bool awake)
{
    if (!awake || !c->hearts) return;

    /* Keep sub-frame precision over 36,000 frames, even with -ffast-math. */
    float step = dt + c->remainder_s;
    volatile float total = c->awake_s + step;
    volatile float added = total - c->awake_s;
    c->remainder_s = step - added;
    c->awake_s = total;
    while (c->hearts && c->awake_s >= CARE_FALL_S) {
        c->awake_s -= CARE_FALL_S;
        c->hearts--;
        c->dirty = true;
    }
    if (!c->hearts) c->awake_s = c->remainder_s = 0;
}

void care_feed(care_t *c)
{
    if (c->hearts < CARE_HEARTS_MAX) {
        c->hearts++;
        c->dirty = true;
    }
}

/* Adler-32 over the first 12 bytes. Neither sum can reach 65521. */
static uint32_t checksum(const uint8_t *data)
{
    uint32_t a = 1, b = 0;
    for (int i = 0; i < 12; i++) {
        a += data[i];
        b += a;
    }
    return b << 16 | a;
}

void care_pack(const care_t *c, uint8_t out[CARE_BYTES])
{
    /* Four little-endian words on both targets. */
    uint32_t words[4] = {1, (uint32_t)c->hearts};
    memcpy(&words[2], &c->awake_s, sizeof(float));
    words[3] = checksum((const uint8_t *)words);
    memcpy(out, words, sizeof words);
}

bool care_unpack(care_t *c, const uint8_t *in, size_t n)
{
    care_init(c);
    if (n != CARE_BYTES) return false;
    uint32_t words[4];
    memcpy(words, in, sizeof words);
    if (words[0] != 1 || words[1] > CARE_HEARTS_MAX || words[3] != checksum(in)) return false;

    /* Compare positive float encodings to reject negatives, NaNs and infinities under -ffast-math. */
    float limit = CARE_FALL_S;
    uint32_t limit_bits;
    memcpy(&limit_bits, &limit, sizeof limit);
    if (words[2] >= limit_bits) return false;
    c->hearts = (int)words[1];
    memcpy(&c->awake_s, &words[2], sizeof(float));
    return true;
}
