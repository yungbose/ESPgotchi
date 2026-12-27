/* Tip the device and she slides over the edge. On her side she peeks over the glass.
 * Upside down she grips the LCD frame and swings with gravity. */
#pragma once
#include "vec.h"

typedef enum { HANG_NONE, HANG_SKID, HANG_SLIP, HANG_PEEK, HANG_DANGLE, HANG_CLIMB } hang_state_t;
enum { HANG_CLIP_SKID, HANG_CLIP_PEEK, HANG_CLIP_DANGLE, HANG_CLIP_CLIMB, HANG_CLIPS };     /* hang/skid, peek, dangle, climb */
#define HANG_GRIP_X 240     /* in a dangle picture, where her paws hold on; her body hangs down the picture from here */
#define HANG_GRIP_Y 48
#define HANG_EDGE_Y 474     /* the edge of the glass while she peeks */
#define HANG_REACH_S (26.f / 60)   /* time to turn and reach the LCD frame */
#define HANG_RELEASE_S .22f

typedef struct {
    hang_state_t state;
    float t;                /* seconds in this state */
    float x, vx;            /* how far along the edge she has slid from the middle, pixels */
    float angle, spin;      /* of her body when she dangles: radians, 0 hangs down the screen, positive towards the right of the screen (anticlockwise) */
    float kick;             /* 0..1: how hard she is kicking */
    float ready;            /* seconds the slope has been steep enough */
    bool caught, up;        /* true for one step: her paws took hold; she is back on her feet */
    float scrabble;         /* above 0 for one step: a claw slipping, 0..1 */
    float frames[HANG_CLIPS], fps;
    /* private */
    float grip;             /* progress from the glass (0) to the LCD frame (1) */
    float at;               /* the picture of the clip showing, and how far to the next */
    float base;             /* peeking: where she sways about; climbing: the x she set off from */
    float from, rate;       /* climbing: the first picture and pictures a second */
    float level;            /* seconds the slope has been gentle enough to stop or climb */
    float was_down, was_across;     /* the slope a step ago */
    float wait, claw;       /* until she may start again; until the next claw slips */
    uint32_t seed;
    bool back;              /* climbing down again */
} hang_t;

void hang_init(hang_t *h, const int frames[HANG_CLIPS], float fps);
/* gravity: a unit vector on the screen's axes, +y up, (0,-1,0) when upright. jolt: the hand's movement in g.
 * may: she is sitting with nothing else to do, so she may start. Once started she carries on whatever it says. */
void hang_step(hang_t *h, vec3 gravity, vec3 jolt, bool may, float dt);
void hang_drop(hang_t *h);                          /* a shake: let go at once */
int hang_clip(const hang_t *h);                     /* which clip shows, or -1 */
int hang_frame(const hang_t *h);
