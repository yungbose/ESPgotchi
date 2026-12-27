/* What her ears are saying. Each mood is a short clip of her head from rest to the mood, held on its last picture and
 * played backwards to come out of it. */
#pragma once
#include "raster.h"

typedef enum { MOOD_REST, MOOD_ALERT, MOOD_UNSURE, MOOD_WORRIED, MOOD_DROOP, MOOD_COUNT } mood_t;   /* clip/alert, unsure, worried, droop */
typedef struct {
    mood_t now, next;       /* what shows, and what comes after it has gone */
    float at;               /* pictures into the clip */
    float hold, next_hold;  /* seconds still to hold it */
    float alone;            /* seconds since anything happened */
    int frames[MOOD_COUNT]; float fps;
    float wait;             /* seconds what comes next has waited for her head */
    bool shut;              /* what shows was dismissed because her head was wanted */
    bool rising;            /* still on the way in, even for a hold of zero */
} mooder_t;
void mood_init(mooder_t *m, const int frames[MOOD_COUNT], float fps);
void mood_say(mooder_t *m, mood_t which, float hold);
void mood_noticed(mooder_t *m);         /* something happened: she is not alone */
void mood_step(mooder_t *m, bool may, float dt);        /* may: her head is free. If not, she comes out of it fast */
bool mood_showing(const mooder_t *m, int *frame);       /* false at rest */
