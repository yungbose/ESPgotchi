/* The whole of Lebu behind a few calls. Plain C: the device and the simulator run exactly this. */
#pragma once
#include "care.h"
#include "gesture.h"
#include "mood.h"
#include "motion.h"
#include "sprites.h"

typedef enum { LEBU_PIXEL, LEBU_SPILL, LEBU_BLOCKS, LEBU_FREE } lebu_state_t;
typedef enum { M_NONE, M_TILT, M_EARL, M_EARR, M_SNEEZE, M_TREAT, M_GLANCE, M_PAW, M_SPIN, M_LIE, M_FLOP, M_RUB, M_CURL, M_SHAKE, M_COUNT } move_t;

typedef struct {
    motion_out_t motion;
    touch_t touch;
    bool ai_short, ai_long;   /* true for one tick */
    bool voice;               /* true for one tick per utterance */
    float dark;               /* seconds the room has been dark (interaction module), else 0 */
    bool presence;            /* someone is near (interaction module, camera): true for one tick */
    bool pad_left, pad_right; /* interaction module: treat, paw */
} lebu_input_t;

/* Things to hear and feel. strength 0..1. */
typedef enum { EV_NONE, EV_CLICK, EV_THUMP, EV_BARK, EV_SNEEZE, EV_SQUEAK, EV_POP, EV_CRUNCH,
    EV_CLAW, EV_GRAB,           /* felt, never heard: a claw slips; her paws catch the edge */
    EV_PAD,                     /* her paws land on the glass */
    EV_BURST,                   /* sent BURST_LEAD_S before she comes out of the LCD */
    EV_KNOCK,                   /* limp, she hits an edge */
    EV_HEAP, EV_UP, EV_HOP, EV_LAST,    /* flops; her fur comes; the last block hops; and lands */
    EV_SLURP, EV_COUNT } event_id_t;
#define BURST_LEAD_S .42f
/* One block hitting something: across the screen -1..1. lcd: still inside the LCD, where they beep. */
typedef struct { float strength, across; bool lcd; } lebu_grain_t;
typedef struct { event_id_t id; float strength; } lebu_event_t;

typedef struct {
    size_t cache_bytes;                 /* decoded pictures */
    uint32_t seed;
    jpeg_fn jpeg; void *jpeg_ctx;
    void *(*alloc)(size_t bytes, bool fast);   /* fast: small and used all the time. NULL means malloc. Called only in lebu_create */
    /* Runs fn(ctx, 0) and fn(ctx, 1), on two cores if there are two. NULL means one after the other. */
    void (*both)(void (*fn)(void *ctx, int part), void *ctx);
    uint32_t (*now_us)(void);           /* lets the two halves of the screen share the work evenly; may be NULL */
    bool threaded;                      /* another task calls lebu_work(); otherwise the tick does it */
} lebu_cfg_t;

typedef struct lebu lebu_t;
lebu_t *lebu_create(const lebu_cfg_t *cfg, const uint8_t *pak, size_t n);
void lebu_tick(lebu_t *l, const lebu_input_t *in, float dt);
/* Draws a complete frame and says which part of the screen differs from the frame drawn before it. */
typedef struct { int16_t x0, y0, x1, y1; } box_t;
box_t lebu_draw(lebu_t *l, uint16_t *px);
bool lebu_work(lebu_t *l);              /* decode one picture; false when idle */
lebu_state_t lebu_state(const lebu_t *l);
bool lebu_event(lebu_t *l, lebu_event_t *out);
#define GRAINS 4
int lebu_grains(const lebu_t *l, lebu_grain_t out[GRAINS]);  /* the hardest new hits of the last tick, hardest first */
float lebu_rubbing(const lebu_t *l);    /* 0, or .1..1: how fast a finger is moving over wet glass in the last tick */
care_t *lebu_care(lebu_t *l);
const pak_t *lebu_pak(const lebu_t *l);

typedef struct {
    lebu_state_t state; float t, reveal, push; move_t move; int frame; gesture_place_t place;
    bool busy;                  /* a move is playing or about to, or she is at the glass, on her way there, or hanging */
    bool demo, closing; int hair_lines, faces, missing;
    uint32_t us[5];             /* ticks for this frame, prepare (and the wet glass), top half, bottom half, split row */
    uint16_t layer[8];          /* top half, us: clear, lcd, glow, tail, body, face, hair, cubes */
    int scene, clip;            /* 0 none, 1 visit, 2 hang; near_clip_t or HANG_CLIP_..., as it is */
    bool wet; mood_t mood;      /* anything on the glass; what her ears are saying, MOOD_REST when nothing */
    float hang_x, hang_angle;
    float slope;                /* how far the device is tipped, degrees, positive when things fall to the right; 0 lying flat */
} lebu_info_t;
lebu_info_t lebu_info(const lebu_t *l);
/* For tests and screenshots: start a move, or jump to a state, at once. */
void lebu_play(lebu_t *l, move_t m);
void lebu_jump(lebu_t *l, lebu_state_t s);
void lebu_visit(lebu_t *l);             /* come to the glass, as soon as she can */

/* Whoever keeps the artwork file in memory (keep.h). Without one everything counts as ready. */
typedef struct { void (*rank)(void *ctx, const char *group, int rank); bool (*ready)(void *ctx, const char *group); void *ctx; } lebu_shelf_t;
void lebu_shelf(lebu_t *l, const lebu_shelf_t *s);
/* Use only this much of the memory for decoded pictures from the next tick on. False if it is more than there is, or too
 * little to show her with. */
bool lebu_cache(lebu_t *l, size_t bytes);
