/* What lebu.c and scene.c share: all of her, and a few verbs. scene.c holds what came with the glass: her moods, watching a
 * finger, the visit, hanging on, and the wet. */
#pragma once
#include <stdatomic.h>
#include <string.h>
#include "../include/lebu.h"
#include "../include/demo.h"
#include "../include/hair.h"
#include "../include/hang.h"
#include "../include/lcd.h"
#include "../include/ragdoll.h"
#include "../include/rattle.h"
#include "../include/shade.h"
#include "../include/spin.h"
#include "../include/visit.h"

#define FLOATERS 8
#define EVENTS 16
#define TONGUES 16          /* a tenth of a second of them, even at 100 steps a second */
#define TIPPED 50.f         /* degrees, as in hang.c */

/* A picture on screen and the one it is fading out of. */
typedef struct { char now[24], old[24]; float fade; } layer_t;
typedef struct { float x, y, t, s; } floater_t;

struct lebu {
    lebu_cfg_t cfg;
    pak_t core, pak;
    int yaw_step, pitch_step, pitch_max, hold_step, tail_step, side_max, height_max;
    struct { int frames, fps; bool found; } clip[M_COUNT];
    int move_fps;
    care_t care;
    lebu_state_t state;
    float T, clock, breath_offset;
    vec2 tilt;
    vec3 gravity;
    float joy, wag, pop, act_t, still;
    lcd_act_t act;
    /* furry */
    float rv, push, face, next_idle, love, blink, next_blink, pose_mix;
    bool closing, pushing, holding;
    float force, pour, rest_time, shake_time, strict, knock_wait;
    bool bursting;
    const grain_hits_t *grains;  /* only the contacts from the current tick */
    vec3 field;                 /* gravity and the hand's movement, as loose things feel them */
    vec2 jolt;
    vec3 slept;                 /* the way down as she sleeps, slowly followed */
    float roused;
    float rolled;               /* how far the device is turned like a wheel, -1..1 */
    swing_t ears;
    float ears_on;
    gesture_place_t place;
    move_t move, want;
    bool back;                  /* playing the move in reverse */
    bool stand;                 /* sit up again once the current move ends */
    float move_t_;
    int yaw_i, pitch_i;         /* degrees of yaw and index of pitch */
    float yaw, pitch;           /* what blocks and hair are drawn with */
    float aim, turn;            /* the yaw her tilt asks for, and how fast it is changing, degrees a second */
    layer_t body;
    char tail[24], overlay[24], over_now[24], blink_name[24];
    int over_kind;              /* what the overlay belongs to, so that one kind never holds another's picture */
    float over_a;
    picture_t pic_body, pic_old, pic_tail, pic_over, pic_blink;
    bool has_body, has_old, has_tail, has_over, has_blink, live_tail;
    float tail_dx, body_a;
    xform_t xf;
    int missing, hair_lines;
    float hair_dt;              /* free time since the last draw */
    vec2 brush_at, brush_delta;
    float brush_yaw, brush_pitch;
    lean_t brush_lean;
    floater_t fl[FLOATERS];
    int nfl;
    lebu_event_t ev[EVENTS];
    int ev_in, ev_out;
    /* moods, and watching a finger */
    mooder_t mood;
    mood_t greet;               /* what she feels once she has fur again */
    move_t then;                /* what follows the mood that shows */
    bool wary, dusk;            /* unsure once she has shaken herself; it was getting dark and she has said so */
    float jolt_wait;
    int watch_x, watch_y;       /* how far the pictures go each way; 0: none */
    bool watching;
    float watch_a, linger;      /* strength of the picture; seconds she still looks where the finger was */
    vec2 look, look_v;
    vec2 gaze;                  /* where you are, in pictures, when the device is turned */
    float gaze_t;
    bool gazing, at_finger;
    int look_x, look_y;
    vec2 finger;
    float finger_t, finger_up, touched_ago;
    bool wiping, offered, on_glass;  /* wiping spit or mist, has called her, or held through a visit or hang */
    /* the visit */
    bool has_near, has_hang, calling, going;
    visit_t visit;
    lebu_shelf_t shelf;
    move_t cue;                 /* the last move given first choice of the spare pages */
    float call_t, visit_in, out_t;
    near_t near_;               /* what touches the glass in the picture that is showing */
    near_paw_t paw[2];          /* where they last pressed */
    struct { wet_tongue_t at; float when; } tongue[TONGUES];
    int tongue_in, tongue_out;
    wet_tongue_t laid;          /* where spit has been laid up to */
    /* hanging on */
    hang_t hang;
    bool hung;
    float skid_wait;            /* extra seconds waiting for her first four pictures */
    float slope;                /* degrees */
    float scene_x;              /* how far a picture of hers is moved along the edge */
    spin_t dangle;
    float burst;                /* 1 as a shake turns her straight into blocks, down to 0 as the fur goes */
    int edge_at;                /* of the pictures fetched ahead while she is tipped: the next one */
    float dim;                  /* 0..1: how far the light under her has gone down */
    /* the glass */
    wet_t *wet;
    bool sneeze_mist;                       /* source of the last puff, even if she has changed pose */
    float rubbing, rub_t, breath, breath_t;     /* how misty her breath has made it; where in a sleeping breath she is */
    /* parts */
    gesturer_t gest;
    lean_t lean;
    spill_t *spill;
    rattle_t *rattle;
    ragdoll_t *rag;
    hair_t *hair;
    cubelist_t *cubes;
    sprites_t *sprites;
    demo_t demo;
    shade_t *shade;
    lcd_view_t view;
    float glow;
    /* drawing */
    uint16_t *px;
    int16_t hide[480][2];       /* where her body will be solid this frame */
    box_t exposed;              /* the part of the LCD that can still show */
    bool hiding, ticked;
    struct { uint16_t *px; box_t box; } drawn[4];
    box_t last;
    int split;
    enum { WHOLE, SEAM, STRIPS } pass;
    uint8_t fall[227];
    uint32_t part_us[2], tick_us, prep_us;
    uint16_t layer_us[8];
    uint32_t rng;
    /* changing the size of the picture cache while the loader runs */
    size_t cache_bytes;
    _Atomic bool working, hold;
};

/* lebu.c */
uint8_t *lebu_reserve_art(lebu_t *l, size_t bytes);
float l_rnd(lebu_t *l);
void l_emit(lebu_t *l, event_id_t id, float s);
void l_ask(lebu_t *l, move_t m);
void l_play(lebu_t *l, move_t m, bool back);
bool l_settled(const lebu_t *l);        /* furry, and nothing has hold of her: not a push, a shake, the glass or the edge */
box_t l_grow(box_t a, int x0, int y0, int x1, int y1);

/* scene.c */
static inline bool scene_on(const lebu_t *l) { return l->visit.on || l->hang.state != HANG_NONE; }
static inline bool slipping(const lebu_t *l) { return l->has_hang && fabsf(l->slope) > TIPPED; }
/* Even a brush she only watches counts as contact when deciding about a swipe on release. */
static inline bool hand_on_her(const lebu_t *l)
{
    const gesturer_t *g = &l->gest;
    return g->down && g->on_her && (!l->watch_x || l->place != GP_SIT || g->zone != G_NONE || 3 * g->fur_px > g->path_px);
}
static inline bool head_free(const lebu_t *l) { return !l->mood.now && l->watch_a <= 0; }     /* no picture of her head shows */
static inline bool is_dangle(const char *name) { return !memcmp(name, "hang/dangle", 11); }
static inline bool is_scene(const char *name) { return !memcmp(name, "near/", 5) || !memcmp(name, "hang/", 5); }
bool scene_init(lebu_t *l, void *(*get)(size_t, bool));
void scene_pack(lebu_t *l);             /* there is new artwork */
void scene_end(lebu_t *l);              /* whatever she was up to is over, at once */
bool scene_front(const lebu_t *l);      /* she has to face you for this, with her ears hanging still */
touch_t scene_finger(lebu_t *l, touch_t touch, float dt);       /* returns what is left of the touch for her to feel */
void scene_heard(lebu_t *l);
void scene_near(lebu_t *l);             /* someone has come by */
void scene_step(lebu_t *l, const lebu_input_t *in, float dt);   /* every tick in her fur */
bool scene_picture(const lebu_t *l, char out[24]);              /* her whole picture, if she is at the glass or hanging */
bool scene_joined(const char *a, const char *b);                /* one of these pictures may follow the other without melting */
int scene_overlay(const lebu_t *l, char out[24], float *alpha); /* a picture of her head for a mood or a finger: its kind, or 0 */
void scene_glass(lebu_t *l, touch_t finger, float dt);          /* after the pictures are chosen: what touches the glass, and the wet */
bool scene_prefetch(lebu_t *l);         /* true: nothing else may be fetched now */
bool scene_wet(lebu_t *l, box_t *box);  /* while a frame is prepared: is there anything wet to draw */
void scene_draw_wet(lebu_t *l);         /* over everything else */
