/* Three hearts. No penalties. */
#pragma once
#include <stddef.h>
#include "raster.h"
#define CARE_HEARTS_MAX 3
#define CARE_FALL_S 600.f
typedef struct {
    int hearts;
    float awake_s;
    bool dirty;                 /* worth saving */
    float remainder_s;          /* rounding lost when adding a frame */
} care_t;
void care_init(care_t *c);                  /* 2 hearts */
void care_tick(care_t *c, float dt, bool awake);
void care_feed(care_t *c);                  /* a treat, or a good long stroke */
/* 16 bytes with a version and checksum. care_unpack returns false and leaves the defaults if anything is wrong. */
#define CARE_BYTES 16
void care_pack(const care_t *c, uint8_t out[CARE_BYTES]);
bool care_unpack(care_t *c, const uint8_t *in, size_t n);
