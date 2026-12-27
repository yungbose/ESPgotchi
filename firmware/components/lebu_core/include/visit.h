/* Her trip to the glass: she trots up, paws on the glass, sniffs, licks, looks at you, and trots back. This decides which
 * picture shows and what touches the glass; the pictures themselves say where (near_t). */
#pragma once
#include "wet.h"

typedef enum { NEAR_COME, NEAR_SNIFF, NEAR_LICK, NEAR_LOOK, NEAR_BACK, NEAR_CLIPS } near_clip_t;    /* near/come and so on */

/* What touches the glass in one close-up picture. It travels in the 30 numbers that hold a pose in other pictures, because
 * a close-up never turns into blocks. Pixels, then radians * 1000 and 0..1 as 0..1000:
 *  0 tongue x, 1 y, 2 half width, 3 half depth, 4 dir, 5 press | 6 paw on the screen's left x, 7 y, 8 r, 9 press | 10..13 the other paw
 *  14 breath x, 15 y, 16 r, 17 amount | 18 nose x, 19 y | the rest 0 */
typedef struct { vec2 at; float r, press; } near_paw_t;
typedef struct { wet_tongue_t tongue; near_paw_t paw[2]; vec2 breath, nose; float breath_r, breath_amount; } near_t;
void near_unpack(const int16_t *in, near_t *out);
near_t near_mix(const near_t *a, const near_t *b, float t);     /* a pressure of 0 at either end holds the other end's place */

typedef struct {
    bool on;
    near_clip_t clip;
    float t;                /* seconds into the clip */
    int licks, again;       /* licks left including this one; times she has come back for more */
    float dwell;            /* seconds she has been looking at you */
    bool leave;
    bool landed, off, over; /* true for one step: paws hit the glass; they let go; she is back where she sat */
    int frames[NEAR_CLIPS]; float fps;
    float unwiped;          /* seconds since a finger was wiping */
    bool full;              /* this look has seen the glass still well covered */
    /* private */
    uint8_t repeat_from;    /* after wiping, skip the wind-up if the artwork has one */
} visit_t;
void visit_init(visit_t *v, const int frames[NEAR_CLIPS], float fps);
void visit_start(visit_t *v);
void visit_leave(visit_t *v);       /* she backs out of the wind-up or finishes the current stroke */
/* left: wet_left(). wiping: a finger is on the glass. */
void visit_step(visit_t *v, float left, bool wiping, float dt);
float visit_frame(const visit_t *v);    /* with its fraction, so what touches the glass moves between pictures */
