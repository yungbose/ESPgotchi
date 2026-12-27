/* What a touch means. One value per row of the reaction table in the spec (section 3.5). */
#pragma once
#include "vec.h"
typedef struct { bool down; float x, y; } touch_t;
typedef enum {
    G_NONE, G_STROKE, G_EAR_LEFT, G_EAR_RIGHT, G_NOSE, G_PAW_LEFT, G_PAW_RIGHT, G_BELLY, G_SPIN, G_LIE, G_SIT, G_TREAT,
    G_PUSH_BEGIN, G_PUSH_END,  /* finger held still on her; finger lifted again */
    G_BONE, G_MOON             /* icons, while she is in the LCD */
} gesture_id_t;
typedef struct { gesture_id_t id; vec2 at, delta; } gesture_t;
typedef enum { GP_PIXEL, GP_SIT, GP_LIE, GP_BACK, GP_CURL } gesture_place_t;  /* what is on screen to be touched */
typedef struct {
    bool down, moved, on_her, pushing, long_stroke_done;
    vec2 start, last, tap_at;
    float t0, still_since, last_tap, tail_tap, belly_px;
    int zone;
    float up_at;
    bool pixel, touched_tail, was_belly;
    float path_px, fur_px;  /* for a finger that began beside her, until it becomes a stroke */
} gesturer_t;
void gesture_init(gesturer_t *g);
/* Call every tick. moving: the device itself is being moved, so a resting finger is not a push. t in seconds. */
gesture_t gesture_feed(gesturer_t *g, touch_t touch, gesture_place_t place, bool moving, float t);
bool gesture_on_her(float x, float y, gesture_place_t place);
