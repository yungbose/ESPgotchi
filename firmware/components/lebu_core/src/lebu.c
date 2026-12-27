/* Lebu's states and how the layers are put together. Timings are the prototype's (design/prototype/app.js, step and draw). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lebu_private.h"

#define STRIP 24
#define FACES_MAX 6000
#define HAIR_LINES 3600
#define TURN 24.f           /* degrees of yaw at full tilt */
#define NOD 8.f             /* degrees of pitch at full tilt */
#define SLEEP_AFTER 30.f
#define WAKE_DEG 30.f       /* tipped this far, for a third of a second, wakes her. Larger = sleeps deeper */
#define WAKE_G 1.f          /* and so does a jolt this hard */
/* Both ways out of the LCD leave room for the rising burst sound. */
#define RATTLE_S 1.7f
#define RATTLE_MIN_S 1.2f   /* another shake after this breaks her out early */
#define EAR_X 5.1f          /* where an ear joins her head, in model units (design/model.py) */
#define EAR_Y 22.7f

typedef struct { const char *name; int frames; gesture_place_t from, to; bool loops; } clip_t;
static const clip_t CLIP[M_COUNT] = {
    [M_TILT] = {"tilt", 18, GP_SIT, GP_SIT, 0}, [M_EARL] = {"earl", 6, GP_SIT, GP_SIT, 0}, [M_EARR] = {"earr", 6, GP_SIT, GP_SIT, 0},
    [M_SNEEZE] = {"sneeze", 18, GP_SIT, GP_SIT, 0}, [M_TREAT] = {"treat", 16, GP_SIT, GP_SIT, 0}, [M_GLANCE] = {"glance", 12, GP_SIT, GP_SIT, 0},
    [M_PAW] = {"paw", 24, GP_SIT, GP_SIT, 0}, [M_SPIN] = {"spin", 32, GP_SIT, GP_SIT, 0}, [M_LIE] = {"lie", 18, GP_SIT, GP_LIE, 0},
    [M_FLOP] = {"flop", 26, GP_SIT, GP_BACK, 0}, [M_RUB] = {"rub", 12, GP_BACK, GP_BACK, 1}, [M_CURL] = {"curl", 32, GP_SIT, GP_CURL, 0},
    [M_SHAKE] = {"shake", 22, GP_SIT, GP_SIT, 0},
};
_Static_assert(sizeof CLIP / sizeof *CLIP == M_SHAKE + 1, "a clip for every move");
static const char *HOLD[] = {[GP_PIXEL] = "", [GP_SIT] = "", [GP_LIE] = "lie", [GP_BACK] = "back", [GP_CURL] = "curl"};
static const move_t INTO[] = {[GP_PIXEL] = M_NONE, [GP_SIT] = M_NONE, [GP_LIE] = M_LIE, [GP_BACK] = M_FLOP, [GP_CURL] = M_CURL};

float l_rnd(lebu_t *l) { uint32_t x = l->rng; x ^= x << 13; x ^= x >> 17; x ^= x << 5; l->rng = x; return (x >> 8) * (1.f / 16777216.f); }
void l_emit(lebu_t *l, event_id_t id, float s)
{
    l->ev[l->ev_in++ % EVENTS] = (lebu_event_t){id, clampf(s, 0, 1)};
    if (l->ev_in - l->ev_out > EVENTS) l->ev_out = l->ev_in - EVENTS;
}
bool lebu_event(lebu_t *l, lebu_event_t *out) { if (l->ev_out == l->ev_in) return false; *out = l->ev[l->ev_out++ % EVENTS]; return true; }

int lebu_grains(const lebu_t *l, lebu_grain_t out[GRAINS])
{
    const grain_hits_t *h = l->grains;
    if (!h) return 0;
    for (int i = 0; i < h->n; i++) {
        out[i] = (lebu_grain_t){fminf(1,h->hit[i].speed/900),clampf(h->hit[i].x/240,-1,1),h == &l->rattle->grains};
    }
    return h->n;
}

float lebu_rubbing(const lebu_t *l) { return l->rubbing; }

/* ---- states ---- */
static void go(lebu_t *l, lebu_state_t s)
{
    l->state = s; l->T = 0; l->still = 0; l->push = 0; l->pushing = l->closing = l->holding = false;
    l->move = l->want = M_NONE; l->stand = false; l->face = 0; l->place = s == LEBU_PIXEL ? GP_PIXEL : GP_SIT;
    gesture_init(&l->gest);
    l->pour = l->rest_time = l->shake_time = l->knock_wait = 0;
    l->burst = 0; l->bursting = false;
    scene_end(l);
    if (s == LEBU_SPILL) { l->greet = MOOD_UNSURE; l->act = ACT_NONE; rattle_start(l->rattle, l->rng, l->force); }
    if (s == LEBU_FREE) {
        l->lean = (lean_t){.since = 9, .sides = l->side_max, .heights = l->height_max};
        l->rv = 0; l->next_idle = 4; l->next_blink = 2; l->blink = 0; l->love = 0; l->pose_mix = 0;
        l->body.now[0] = l->body.old[0] = 0; l->body.fade = 1;
        hair_rest(l->hair);
        l->hair_dt = 0;
        l->brush_delta = (vec2){0};
        l->out_t = 0; l->visit_in = fmaxf(l->visit_in, 25); l->dusk = false;
    }
    if (s == LEBU_PIXEL) { l->act = ACT_NONE; l->nfl = 0; }
}
static void home(lebu_t *l) { go(l, LEBU_PIXEL); l->pop = 1; l->joy = 1; l_emit(l, EV_POP, 1); }

void l_play(lebu_t *l, move_t m, bool back)
{
    l->move_fps = l->clip[m].fps;
    l->move = m; l->back = back; l->move_t_ = 0; l->want = M_NONE;
    if (m == M_LIE || m == M_FLOP || m == M_CURL) l->joy = fmaxf(l->joy, .3f);
}
bool l_settled(const lebu_t *l) { return l->state == LEBU_FREE && l->rv >= 1 && !l->closing && l->push <= 0 && !scene_on(l); }
/* Do this next. A move already playing finishes first; the latest request wins. */
void l_ask(lebu_t *l, move_t m) { l->want = m; l->stand = false; l->still = 0; }

/* Decides what plays once she is free to choose, after any move has ended. */
static void next_move(lebu_t *l)
{
    if (l->move) return;
    if (l->stand) { l->stand = false; if (l->place != GP_SIT) l_play(l, INTO[l->place], true); return; }
    if (!l->want) return;
    const clip_t *c = &CLIP[l->want];
    /* She faces front first, and her ears hang still: they are part of the picture the move draws over. No mood shows either. */
    if (c->from == l->place) { if (l->face >= 1 && l->ears_on <= 0 && head_free(l)) l_play(l, l->want, false); }
    else if (l->place != GP_SIT) { if (l->face >= 1) { move_t keep = l->want; l_play(l, INTO[l->place], true); l->want = keep; } }
    else l->want = M_NONE;
}
static void step_move(lebu_t *l, float dt)
{
    next_move(l);
    if (!l->move) return;
    const clip_t *c = &CLIP[l->move];
    /* Sound cues stay on their original 20 Hz timeline at every picture rate. */
    int before = (int)(l->move_t_ * 20);
    l->move_t_ += dt;
    int f = (int)(l->move_t_ * 20);
    if (!l->back && before != f) {
        if (l->move == M_SNEEZE && f == 9) {
            l_emit(l, EV_SNEEZE, 1);
            l->sneeze_mist = true;
            wet_breathe(l->wet, (vec2){240, 268}, 88, 1);
        }
        if (l->move == M_TREAT && f == 7) l_emit(l, EV_CRUNCH, 1);
        if (l->move == M_SPIN && f == 28) l_emit(l, EV_BARK, .8f);
    }
    int frames = l->clip[l->move].frames;
    if ((int)(l->move_t_ * l->move_fps) < frames) return;
    if (c->loops && l->still < .5f) { l->move_t_ -= (float)frames / l->move_fps; return; }
    l->place = l->back ? c->from : c->to;
    l->move = M_NONE;
    if (l->wary) { l->wary = false; mood_say(&l->mood, MOOD_UNSURE, 1); }      /* down from the edge, and shaken dry of it */
    if (l->move == M_NONE && l->want == M_NONE && l->place == GP_SIT) l->next_idle = 5 + l_rnd(l) * 5;
    next_move(l);
}

static void touched(lebu_t *l, gesture_t g, float dt)
{
    (void)dt;
    if (g.id != G_NONE) l->still = 0;
    if (l->state == LEBU_PIXEL) {
        if (g.id == G_BONE && l->act != ACT_FEED) { l->act = ACT_FEED; l->act_t = 0; }
        if (g.id == G_MOON) { l->act = l->act == ACT_SLEEP ? ACT_NONE : ACT_SLEEP; l->act_t = 0; }
        return;
    }
    if (l->state != LEBU_FREE || l->rv < 1 || l->closing || scene_on(l)) return;
    if (g.id == G_PUSH_BEGIN) { l->pushing = l->holding = true; l_emit(l, EV_SQUEAK, .6f); return; }
    if (g.id == G_PUSH_END) { l->holding = false; return; }
    if (l->pushing) return;
    if (l->place == GP_CURL && g.id != G_NONE) { if (!l->move) { l_play(l, M_CURL, true); l->joy = 1; } return; }
    switch (g.id) {
    case G_STROKE: {
        float s = sqrtf(g.delta.x * g.delta.x + g.delta.y * g.delta.y);
        l->joy = fminf(1, l->joy + s * .006f);
        if (g.at.y < 270 && fabsf(g.at.x - 240) > 55) { l->ears.v[g.at.x > 240] += (g.at.x > 240 ? -g.delta.y : g.delta.y) * .05f - g.delta.x * .03f; }
        if (l->place == GP_SIT && !l->move) {
            lean_stroke(&l->lean, g.at, g.delta);
            /* The demo can move the finger on both ticks. Brush once with
             * the full movement, in the pose the finger actually touched. */
            l->brush_delta.x += g.delta.x;
            l->brush_delta.y += g.delta.y;
            l->brush_at = g.at;
            l->brush_lean = l->lean;
            l->brush_yaw = l->yaw;
            l->brush_pitch = l->pitch;
        }
        float was = l->love;
        l->love += s;
        if ((int)(l->love / 200) > (int)(was / 200)) {
            if (l->nfl == FLOATERS) memmove(l->fl, l->fl + 1, sizeof *l->fl * --l->nfl);
            l->fl[l->nfl++] = (floater_t){g.at.x + (l_rnd(l) - .5f) * 30, g.at.y - 20, 0, 3 + l_rnd(l) * 2};
        }
        if (l->love > 1600) { l->love = 0; care_feed(&l->care); }    /* no sound: being stroked is quiet */
        if (l->place == GP_BACK && !l->move) l_play(l, M_RUB, false);
        break;
    }
    case G_BELLY: if (l->place == GP_SIT && l->move != M_FLOP) l_ask(l, M_FLOP); break;
    case G_EAR_LEFT: l_ask(l, M_EARL); break;
    case G_EAR_RIGHT: l_ask(l, M_EARR); break;
    case G_NOSE: l_ask(l, M_SNEEZE); break;
    case G_PAW_LEFT: case G_PAW_RIGHT: l_ask(l, M_PAW); break;
    case G_SPIN: l_ask(l, M_SPIN); l->joy = 1; break;
    case G_LIE: l_ask(l, M_CURL); break;
    case G_SIT: if (l->place != GP_SIT || (l->move && !l->back && CLIP[l->move].to != GP_SIT)) { l->want = M_NONE; l->stand = true; } break;
    case G_TREAT: l_ask(l, M_TREAT); l->joy = 1; care_feed(&l->care); break;
    default: break;
    }
}
static void heard(lebu_t *l)
{
    l->still = 0;
    if (l->state == LEBU_PIXEL) { if (l->act == ACT_SLEEP) l->act = ACT_NONE; l->joy = 1; }
    if (!l_settled(l)) return;
    l->joy = fmaxf(l->joy, .75f);
    if (l->place == GP_CURL && !l->move) l_play(l, M_CURL, true);
    else if (l->place == GP_SIT && !l->move) scene_heard(l);
}
static void shaken(lebu_t *l, float s)
{
    l->still = 0;
    l->force = s;
    switch (l->state) {
    case LEBU_PIXEL: go(l, LEBU_SPILL); break;
    case LEBU_SPILL:
        if (l->pour > 0 || l->bursting) break;
        if (l->T >= RATTLE_MIN_S) l->T = RATTLE_S - BURST_LEAD_S;
        else rattle_shake(l->rattle, s);
        break;
    case LEBU_BLOCKS: break;
    case LEBU_FREE:
        l->greet = MOOD_WORRIED;
        if (scene_on(l)) {                  /* from wherever she is, straight into blocks; her fur goes in a tenth of a second */
            const pose_t upright = {0};
            go(l, LEBU_BLOCKS);
            l->burst = 1;
            ragdoll_pose(l->rag, &upright);
            l_emit(l, EV_POP, .6f);
            break;
        }
        if (l->push >= .5f) { l->greet = MOOD_REST; break; }          /* already most of the way home */
        l->closing = true; l->pushing = false;
        break;
    }
}

/* ---- pictures ---- */
static const char *body_name(const lebu_t *l, char out[24], const lean_t *lean)
{
    if (scene_picture(l, out)) return out;
    if (l->move && !(l->move <= M_GLANCE)) {
        int f = (int)(l->move_t_ * l->move_fps), n = l->clip[l->move].frames;
        f = f >= n ? n - 1 : f;
        snprintf(out, 24, "clip/%s/%d", CLIP[l->move].name, l->back ? n - 1 - f : f);
    } else if (l->move || !head_free(l)) snprintf(out, 24, "body/0/0");
    else if (l->place != GP_SIT) snprintf(out, 24, "hold/%s/%d", HOLD[l->place], (int)lroundf(l->yaw / l->hold_step) * l->hold_step);
    else if (lean && lean->on > .5f) snprintf(out, 24, "lean/%d/%d", lean_side(lean), lean_height(lean));
    else snprintf(out, 24, "body/%d/%d", l->yaw_i, l->pitch_i);
    return out;
}
static bool fetch(lebu_t *l, const char *name, picture_t *out)
{
    const picture_t *p = name[0] ? sprites_get(l->sprites, name) : NULL;
    if (p) *out = *p;
    return p != NULL;
}
static bool same_kind(const char *a, const char *b) { while (*a && *a == *b && *a != '/') a++, b++; return *a == *b; }
/* How she is turned: straight ahead while a move plays or a hand is on her. */
static void step_view(lebu_t *l, float dt)
{
    const bool looks = scene_front(l);
    bool ahead = l->move || l->want || l->lean.on > 0 || looks;
    if (l->state != LEBU_FREE) ahead = false;
    /* She answers you at once if she is facing you already. */
    if (ahead && looks && !l->move && !l->want && !l->yaw_i && !l->pitch_i) l->face = 1;
    l->face = clampf(l->face + (ahead ? dt : -dt) * 4, 0, 1);
    float k = 1 - ease(l->face), yaw = -l->rolled * TURN * k, pitch = clampf(l->tilt.y, -1, 1) * k;
    float pitch_index = pitch * l->pitch_max;
    if (dt > 0) l->turn += ((yaw - l->aim) / dt - l->turn) * fminf(1, dt * 12);
    l->aim = yaw;
    if (l->state != LEBU_FREE) {
        l->yaw = yaw; l->pitch = LEBU_PITCH + NOD * pitch; l->pose_mix = 0;
        l->yaw_i = (int)lroundf(yaw / l->yaw_step) * l->yaw_step;
        l->pitch_i = (int)lroundf(pitch_index);
        return;
    }
    /* Change picture only when she is clearly past the halfway point, so a steady hand never flickers between two. */
    if (fabsf(yaw - l->yaw_i) > .625f * l->yaw_step) l->yaw_i = (int)lroundf(yaw / l->yaw_step) * l->yaw_step;
    if (fabsf(pitch_index - l->pitch_i) > .6f) l->pitch_i = (int)lroundf(pitch_index);
    /* Blocks and hair ease onto the exact view of the picture. */
    float a = fminf(1, dt * 20);
    l->yaw += (l->yaw_i - l->yaw) * a;
    l->pitch += (LEBU_PITCH + l->pitch_step * l->pitch_i - l->pitch) * a;
}
static void prefetch(lebu_t *l)
{
    char n[24];
    if (l->pushing || l->closing) return;
    if (l->state == LEBU_FREE && scene_on(l) && scene_prefetch(l)) return;
    if (l->state == LEBU_FREE && l->move) {
        for (int k = 1; k < 6; k++) {
            int f = (int)(l->move_t_ * l->move_fps) + k, m = l->clip[l->move].frames;
            if (f >= m && !CLIP[l->move].loops) {      /* nearly over: what she will be sitting or lying as, tail and all */
                const gesture_place_t to = l->back ? CLIP[l->move].from : CLIP[l->move].to;
                if (to == GP_SIT) {
                    sprites_want(l->sprites, "body/0/0");
                    snprintf(n, sizeof n, "tail/%d/0", (int)lroundf(TURN * fminf(1, l->joy * 1.5f) * fsin(l->wag) / 8) * 8);
                } else snprintf(n, sizeof n, "hold/%s/0", HOLD[to]);
                sprites_want(l->sprites, n);
                break;
            }
            if (f >= m) f -= m;
            snprintf(n, sizeof n, "clip/%s/%d", CLIP[l->move].name, l->back ? m - 1 - f : f);
            sprites_want(l->sprites, n);
        }
        return;
    }
    if (l->want) for (int k = 0; k < 6 && k < l->clip[l->want].frames; k++) { snprintf(n, sizeof n, "clip/%s/%d", CLIP[l->want].name, k); sprites_want(l->sprites, n); }
    if (l->state == LEBU_FREE && scene_prefetch(l)) return;
    if (l->state == LEBU_FREE && l->lean.on > 0) {
        /* Under a hand: where the springs will have carried her over the next eighth of a second, soonest first. Nothing else
         * may use up decoding time or memory meanwhile. */
        lean_t to = l->lean;
        int last = 9999;
        for (int k = 0; k < 6; k++) {
            lean_step(&to, true, false, .02f);
            const int side = lean_side(&to), h = lean_height(&to);
            if (side * 100 + h == last) continue;
            last = side * 100 + h;
            snprintf(n, sizeof n, "lean/%d/%d", side, h);
            sprites_want(l->sprites, n);
        }
        sprites_want(l->sprites, "body/0/0");
        snprintf(n, sizeof n, "tail/%d/0", ((int)(l->clock * 60) % 7 - 3) * 8);
        sprites_want(l->sprites, n);
        return;
    }
    if (l->state == LEBU_FREE && fabsf(l->turn) > 6) {
        /* Turning: fetch what comes next on this side, a tenth of a second ahead. */
        const bool held = l->place > GP_SIT;
        const int step = held ? l->hold_step : l->yaw_step, way = l->turn > 0 ? step : -step;
        const int from = (int)lroundf(l->aim / step) * step, count = (int)clampf(fabsf(l->turn) * .1f / step + 1, 1, 5);
        for (int k = 1, y = from + way; k <= count && y >= -24 && y <= 24; k++, y += way) {
            if (held) snprintf(n, sizeof n, "hold/%s/%d", HOLD[l->place], y);
            else snprintf(n, sizeof n, "body/%d/%d", y, l->pitch_i);
            sprites_want(l->sprites, n);
        }
    }
    if (l->place > GP_SIT) return;
    /* one body per tick, nearest first, so asking stays cheap */
    static const int8_t near[][2] = {{0, 0}, {1, 0}, {-1, 0}, {2, 0}, {-2, 0}, {0, 1}, {0, -1}, {3, 0}, {-3, 0}, {4, 0}, {-4, 0}};
    int k = (int)(l->clock * 60) % 11, y = l->yaw_i + near[k][0] * l->yaw_step, p = l->pitch_i + near[k][1];
    if (y >= -24 && y <= 24 && p >= -l->pitch_max && p <= l->pitch_max) { snprintf(n, sizeof n, "body/%d/%d", y, p); sprites_want(l->sprites, n); }
    snprintf(n, sizeof n, "tail/%d/%d", ((int)(l->clock * 60) % 7 - 3) * 8, (int)lroundf(l->yaw / l->tail_step) * l->tail_step);
    sprites_want(l->sprites, n);
}
/* A late decoder can finish several pictures between draws. Take the newest that has had its turn.
 * At a reversal, nothing beyond the picture she turned on belongs to the way back. */
static bool fetch_frame(lebu_t *l, char name[24], picture_t *out, float *contact)
{
    const visit_t *v = &l->visit;
    int first = 0, step = 1;
    if (v->on) {
        const int at = (int)visit_frame(v);
        if (v->leave && (v->clip == NEAR_SNIFF || (v->clip == NEAR_COME && v->t * v->fps < .78f * v->frames[NEAR_COME])
                         || (v->clip == NEAR_LICK && at < v->repeat_from))) step = -1;
        else if (v->clip == NEAR_LOOK || (v->clip == NEAR_BACK && wet_active(l->wet))) step = 2;
        else if (v->clip == NEAR_LICK && v->again) first = v->repeat_from;
    } else if (l->hang.state) {
        if (l->hang.state == HANG_SLIP || (l->hang.state == HANG_CLIMB && l->hang.back)) step = -1;
        else if (l->hang.state == HANG_CLIMB) first = (int)l->hang.from;
    } else if (l->move && !strncmp(name, "clip/", 5)) {
        if (l->back) { step = -1; first = l->clip[l->move].frames - 1; }
    } else return fetch(l, name, out);

    const size_t prefix = (size_t)(strrchr(name, '/') + 1 - name);
    if (step < 0 && !first) {
        /* Slipping from the skid, she starts at the middle of the climb: any picture from there down will do. */
        first = !strncmp(name, l->body.now, prefix) ? atoi(l->body.now + prefix)
            : l->hang.state == HANG_SLIP ? (int)l->hang.frames[HANG_CLIP_CLIMB] * 11 / 20 : atoi(name + prefix);
    }
    const int due = atoi(name + prefix);
    const picture_t *p = sprites_frame(l->sprites, name, first, step);
    if (!p) return false;
    const int shown = atoi(name + prefix);
    if (shown != due) {
        l->missing++;
        if (v->on && strcmp(name, l->body.now)) *contact = shown / v->fps;
    }
    *out = *p;
    return true;
}

static void step_pictures(lebu_t *l, float dt, float *contact)
{
    char want[24], tail[24];
    l->has_body = l->has_old = l->has_tail = l->has_over = l->has_blink = l->live_tail = false;
    if (l->state == LEBU_BLOCKS && l->burst > 0) l->has_body = fetch(l, l->body.now, &l->pic_body);
    if (l->state != LEBU_FREE) return;
    if (scene_on(l)) {
        l->scene_x = l->hang.x;
        /* The middle of the wall as lcd_draw will show it with this tick's tilt: seven pixels inside the opening, whose
         * own edge never moves. Only the wall's inner side does, and tilted far enough there is just the edge. */
        const float grip = ease(l->hang.grip);
        float x = 240 + l->hang.x;
        float y = mixf(HANG_EDGE_Y, LCD_ORIGIN + LCD_SIZE - fmaxf(1, 3.5f - 4.5f * l->tilt.y), grip);
        /* Limit the travel of the rim, independently of which paw holds it. */
        const float previous = l->dangle.x + l->dangle.px - HANG_GRIP_X;
        const float dx = x - previous, dy = y - l->dangle.y, d2 = dx * dx + dy * dy;
        if ((l->hang.state == HANG_DANGLE || l->hang.state == HANG_PEEK) && d2 > 24 * 24) {
            const float step = 24 / sqrtf(d2);
            x = previous + dx * step;
            y = l->dangle.y + dy * step;
        }
        /* Shear the body below the grip row for the first ten degrees.
         * Beyond that, pivot on the paw that lifts the other into the green. */
        const float angle = l->hang.angle;
        const float off = angle - (angle < 0 ? -180 : 180) * RAD;
        const float lean = clampf(off, -10 * RAD, 10 * RAD) * grip;
        const float paw = fabsf(off) <= 10 * RAD ? 0 : (off < 0 ? -45 : 45) * grip;
        l->dangle = (spin_t){HANG_GRIP_X + paw, HANG_GRIP_Y, x - paw, y, angle - lean, fsin(lean) / fcos(lean)};
    }
    body_name(l, want, &l->lean);
    layer_t *b = &l->body;
    /* Swing clear of the edge before cutting back to the peeking face. */
    if (l->hang.state == HANG_PEEK && l->hang.grip > .5f && is_dangle(b->now))
        memcpy(want, b->now, sizeof want);
    if (strcmp(want, b->now)) {
        if (fetch_frame(l, want, &l->pic_body, contact)) {
            l->has_body = true;
            /* Turning in small steps needs no fade; anything else melts across in a tenth of a second. */
            bool turn = !strncmp(want, "body/", 5) && !strncmp(b->now, "body/", 5) && !strcmp(strrchr(want, '/'), strrchr(b->now, '/'));
            /* Lean and move pictures follow each other closely; fading them would show two of her. */
            const bool scene = is_scene(want) || is_scene(b->now);
            bool same = scene ? scene_joined(want, b->now) : strncmp(want, "body/", 5) && same_kind(want, b->now);
            if (scene && same && strncmp(want, b->now, 7)) b->fade = 1;
            if (b->now[0] && !turn && !same) { memcpy(b->old, b->now, sizeof b->old); b->fade = !scene && same_kind(want, b->now) ? .5f : 0; }
            memcpy(b->now, want, sizeof b->now);
        } else l->missing++;
    }
    b->fade = fminf(1, b->fade + dt * (is_scene(b->now) ? 10 : 9));
    if (!l->has_body) l->has_body = fetch(l, b->now, &l->pic_body);
    l->has_old = b->fade < 1 && fetch(l, b->old, &l->pic_old);
    l->live_tail = l->has_body && l->pic_body.it.flags & PAK_LIVE_TAIL;
    if (l->live_tail) {
        float amp = fminf(1, l->joy * 1.5f), a = TURN * amp * fsin(l->wag);
        int yaw = (int)lroundf(l->yaw / l->tail_step) * l->tail_step;
        snprintf(tail, sizeof tail, "tail/%d/%d", (int)lroundf(a / 8) * 8, yaw);
        l->has_tail = fetch(l, tail, &l->pic_tail);
        if (l->has_tail) memcpy(l->tail, tail, sizeof tail);
        else if (strcmp(l->tail, tail)) l->has_tail = fetch(l, l->tail, &l->pic_tail);
        /* The tail is rendered at fewer angles than her body: slide it the rest of the way. */
        float r0 = yaw * RAD, r1 = l->yaw * RAD;
        l->tail_dx = LEBU_Q * .93f * (9 * (fcos(r1) - fcos(r0)) + 5.4f * (fsin(r1) - fsin(r0)));
    }
    int kind = 0;
    if (l->move && l->move <= M_GLANCE) {
        int f = (int)(l->move_t_ * l->move_fps);
        snprintf(l->overlay, sizeof l->overlay, "clip/%s/%d", CLIP[l->move].name, f < l->clip[l->move].frames ? f : l->clip[l->move].frames - 1);
        kind = (int)l->move; l->over_a = 1;
    } else if (!l->move && l->place == GP_SIT && !scene_on(l)) kind = scene_overlay(l, l->overlay, &l->over_a);
    if (kind != l->over_kind || (kind && kind <= M_GLANCE && l->move_t_ <= 0)) l->over_now[0] = 0;
    l->over_kind = kind;
    if (kind) {
        if (fetch_frame(l, l->overlay, &l->pic_over, contact)) { memcpy(l->over_now, l->overlay, sizeof l->over_now); l->has_over = true; }
        else { l->missing++; l->has_over = fetch(l, l->over_now, &l->pic_over); }    /* late: hold the last one, or she would snap back to rest */
    }
    if (l->blink > 0 && !l->move && !kind && !scene_on(l) && l->lean.on <= 0 && l->pitch_i == 0 && l->place == GP_SIT) {
        snprintf(l->blink_name, sizeof l->blink_name, "blink/%d/%d", l->yaw_i, l->blink > .05f && l->blink < .13f);
        l->has_blink = fetch(l, l->blink_name, &l->pic_blink) && !strcmp(b->now, want);
    }
}

static void step_free(lebu_t *l, const lebu_input_t *in, float dt)
{
    /* A hand that stops moving but stays on her still holds the lean. */
    bool held = in->touch.down && l->gest.moved && hand_on_her(l);
    const bool busy = l->move || l->want || l->closing || l->pushing || scene_on(l) || !head_free(l);
    l->hair_dt += dt;
    lean_step(&l->lean, held, busy, dt);
    l->rv = l->closing ? l->rv - dt * 3.4f : fminf(1, l->rv + dt * .72f);
    if (l->closing && l->rv <= 0) {
        l->state = LEBU_BLOCKS; l->closing = false; l->T = 0; l->move = l->want = M_NONE; l->place = GP_SIT;
        if (in->motion.shaking) ragdoll_hand(l->rag,true,in->motion.swing);
        else ragdoll_pose(l->rag,&(pose_t){0});
        scene_end(l);
        return;
    }
    scene_step(l, in, dt);
    if (scene_on(l)) { l->still = 0; return; }
    if (l->blink > 0) l->blink = l->blink + dt > .18f ? 0 : l->blink + dt;
    if (l->pushing) {
        float was = l->push;
        if (l->holding || l->push > .5f) l->push += dt * (l->push > .5f ? 1.5f : .95f);
        else { l->push -= dt * 4; if (l->push <= 0) { l->push = 0; l->pushing = false; l->joy = fmaxf(l->joy, .5f); } }
        if (was <= .5f && l->push > .5f) l_emit(l, EV_CLICK, 1);
        if (l->push >= 1) { home(l); return; }
        return;
    }
    if (l->closing) return;
    step_move(l, dt);
    l->still += dt;
    if (!l_settled(l) || l->move || l->want) return;
    if (l->place == GP_CURL || l->calling || l->then || l->gazing || slipping(l)) return;
    if (l->place == GP_BACK && l->still > 4) l_play(l, M_FLOP, true);
    else if (l->still > SLEEP_AFTER || in->dark > 2) { if (l->place == GP_SIT) l_ask(l, M_CURL); else if (l->place != GP_CURL) l_play(l, INTO[l->place], true); }
    else if (l->place == GP_SIT && l->lean.on <= 0 && !l->mood.now && !l->watching && (l->next_idle -= dt) < 0) {
        float r = l_rnd(l), still = l->still;
        l->next_idle = 6 + l_rnd(l) * 6;
        if (r < .3f) l_ask(l, M_TILT);
        else if (r < .55f) l_ask(l, M_GLANCE);
        else if (r < .7f) l_ask(l, l_rnd(l) < .5f ? M_EARL : M_EARR);
        else l->joy = fmaxf(l->joy, .7f);
        l->still = still;                       /* fidgeting does not keep her awake */
    }
    if (!l->blink && (l->next_blink -= dt) < 0) { l->next_blink = 1.8f + l_rnd(l) * 3.5f; l->blink = .001f; }
}

static void step_pixel(lebu_t *l, const lebu_input_t *in, float dt)
{
    if (!l->act) return;
    if (l->act == ACT_FEED && l->act_t < 1.1f && l->act_t + dt >= 1.1f) l_emit(l, EV_CRUNCH, .6f);
    l->act_t += dt;
    if (l->act == ACT_FEED && l->act_t > 2.4f) { l->act = ACT_NONE; care_feed(&l->care); l->joy = 1; }
    if (l->act == ACT_SLEEP && in->presence) l->act = ACT_NONE;
}

static int advance_hair(lebu_t *l, int lines)
{
    hair_set_both(l->hair, l->cfg.both);
    if (l->brush_delta.x || l->brush_delta.y) {
        hair_stroke(l->hair, l->brush_at, l->brush_delta, l->brush_yaw, l->brush_pitch, &l->brush_lean);
        l->brush_delta = (vec2){0};
    }
    float dt = l->hair_dt;
    l->hair_dt = 0;
    return hair_frame(l->hair, dt, l->yaw, l->pitch, &l->lean, lines);
}

void lebu_tick(lebu_t *l, const lebu_input_t *real, float dt)
{
    lebu_input_t in = *real;
    uint32_t t0 = l->cfg.now_us ? l->cfg.now_us() : 0;
    if (sprites_failed(l->sprites)) lebu_use_file(l, NULL);
    if (l->hold && !l->working) { sprites_set_pack(l->sprites, l->cache_bytes, &l->pak); l->hold = false; }
    sprites_begin(l->sprites);
    if (in.ai_long && !l->demo.on) { demo_start(&l->demo); in.ai_long = false; }
    /* A touch, a shake or a button ends the demo. Tilting and talking do not: whoever films it holds the device and talks. */
    else if (l->demo.on && (in.touch.down || in.ai_short || in.ai_long || in.pad_left || in.pad_right || in.motion.shake > 0)) {
        l->demo.on = false;
        in = (lebu_input_t){.motion.gravity = in.motion.gravity, .motion.tilt = in.motion.tilt};
    }
    if (l->demo.on) { lebu_info_t info = lebu_info(l); demo_step(&l->demo, &in, &info, dt); }

    l->T += dt; l->clock += dt;
    /* Keep recent timestamps positive (gestures use negative sentinels). 77 seconds is a whole
     * number of all three prefetch cycles. The two breathing rates share a period of 2 pi / .8. */
    const float shift = 77.f;
    if (l->clock >= 2 * shift) {
        l->clock -= shift;
        l->breath_offset = fmodf(l->breath_offset + shift, 6.2831853f / .8f);
        gesturer_t *g = &l->gest;
        if (g->down) {
            g->t0 -= shift;
            if (g->up_at >= 0) g->up_at -= shift;
            if (g->still_since >= 0) g->still_since -= shift;
        }
        if (g->last_tap >= 0) g->last_tap -= shift;
        if (g->tail_tap >= 0) g->tail_tap -= shift;
        for (int i = l->tongue_out; i < l->tongue_in; i++) l->tongue[i % TONGUES].when -= shift;
    }
    vec2 before = l->tilt;
    float a = fminf(1, dt * 14), f60 = dt * 60;
    l->tilt.x += (clampf(in.motion.tilt.x, -1, 1) - l->tilt.x) * a;
    l->tilt.y += (clampf(in.motion.tilt.y, -1, 1) - l->tilt.y) * a;
    /* Turned like a wheel she turns to the low side. Turned to the left or right only her head moves: see step_watch. */
    l->rolled += (clampf(in.motion.tracked ? in.motion.roll : in.motion.tilt.x, -1, 1) - l->rolled) * a;
    l->gravity = in.motion.gravity;
    /* Held nearly flat, almost no gravity points along the screen. Small slopes count for more, so things always pour. */
    const vec3 g = in.motion.gravity, j = in.motion.jolt;
    const float slope = sqrtf(g.x * g.x + g.y * g.y), more = 1 / sqrtf(clampf(slope, .06f, 1));
    l->field = v3(clampf(g.x * more + j.x * 2.4f, -4, 4), clampf(g.y * more + j.y * 2.4f, -4, 4), clampf(g.z * .5f + j.z * 1.5f, -3, 3));
    l->slope = slope < .45f ? 0 : atan2f(g.x, -g.y) / RAD;       /* flat, as hang.c has it */
    l->jolt = (vec2){clampf(j.x, -2, 2), clampf(j.y, -2, 2)};
    l->grains = NULL;
    bool moving = fabsf(l->tilt.x - before.x) + fabsf(l->tilt.y - before.y) > .9f * dt;
    if (moving) l->still = 0;
    l->pop *= 1 - .105f * f60;
    l->joy = fmaxf(0, l->joy - dt * .42f);
    l->wag += dt * (9 + l->joy * 11);
    if (l->wag > 6283) l->wag -= 6283.185f;
    int k = 0;
    for (int i = 0; i < l->nfl; i++) if ((l->fl[i].t += dt) < 1.6f) l->fl[k++] = l->fl[i];
    l->nfl = k;
    care_tick(&l->care, dt, l->act != ACT_SLEEP && l->place != GP_CURL);

    const touch_t finger = in.touch;
    in.touch = scene_finger(l, finger, dt);
    if (finger.down || moving || in.voice || in.presence || in.ai_short || in.pad_left || in.pad_right) mood_noticed(&l->mood);
    gesture_t gesture = gesture_feed(&l->gest, in.touch, l->place, moving || (l->state == LEBU_FREE && !l_settled(l) && !l->pushing), l->clock);
    if (l->gest.down && !hand_on_her(l)) {
        l->gest.still_since = -1;
        if (gesture.id == G_STROKE || gesture.id == G_BELLY) gesture.id = G_NONE;
    }
    /* A frame can contain two ticks. If drawing was skipped entirely, settle
     * the previous frame before applying another finger impulse. */
    if (l->hair_dt + dt > .05f) advance_hair(l, 0);
    touched(l, gesture, dt);
    if (in.voice) heard(l);
    if (in.presence && l_settled(l)) { l->joy = 1; l->still = 0; if (l->place == GP_CURL && !l->move) l_play(l, M_CURL, true); else if (l->place == GP_SIT) scene_near(l); }
    if (l_settled(l) && in.pad_left) { l_ask(l, M_TREAT); l->joy = 1; care_feed(&l->care); }
    if (l_settled(l) && in.pad_right) l_ask(l, M_PAW);
    if (l->place == GP_CURL && !l->move) {
        /* She sleeps through a hand that fidgets, and through being turned slowly. A real tip or a jolt wakes her. */
        const float turned = v3_dot(l->slept, l->gravity);
        l->roused = turned < fcos(WAKE_DEG * RAD) ? l->roused + dt : 0;
        l->slept = v3_add(l->slept, v3_scale(v3_sub(l->gravity, l->slept), fminf(1, dt / 3)));
        const bool jolted = v3_dot(j, j) > WAKE_G * WAKE_G;
        if (l_settled(l) && (l->roused > .3f || jolted || in.touch.down)) { l_play(l, M_CURL, true); l->still = 0; }
    } else { l->slept = l->gravity; l->roused = 0; }
    if (in.motion.shake > 0) shaken(l, in.motion.shake);
    /* Sloshing her blocks about hard can pass for a loose sort of shaking. Only the strict sort, sent again every half
     * second while it lasts, may gather her: she never forms because of a tilt. */
    l->strict = in.motion.shake > 0 ? .65f : l->strict - dt;
    if (in.ai_short) {
        if (l->state == LEBU_FREE && l->rv >= 1 && !l->closing && !scene_on(l)) { l->pushing = true; l->push = fmaxf(l->push, .51f); l_emit(l, EV_CLICK, 1); }
        else if (l->state != LEBU_PIXEL) home(l);
    }

    step_view(l, dt);
    const bool looks = scene_front(l);
    l->ears_on = clampf(l->ears_on + (l->move || l->want || looks || l->state != LEBU_FREE || l->place != GP_SIT ? -dt : dt) * 8, 0, 1);
    if (looks && !l->move && !l->want && fabsf(l->ears.a[0]) + fabsf(l->ears.a[1]) < .02f) l->ears_on = 0;     /* hanging still to the eye */
    l->dim = clampf(l->dim + (l->state == LEBU_FREE && scene_on(l) ? dt : -dt) * 3, 0, 1);
    l->burst = fmaxf(0, l->burst - dt * 10);
    swing_step(&l->ears, (vec2){(l->tilt.x - before.x) / dt, (l->tilt.y - before.y) / dt}, l->tilt, l->jolt, dt);
    switch (l->state) {
    case LEBU_PIXEL: step_pixel(l, &in, dt); break;
    case LEBU_SPILL: {
        if (l->pour <= 0) {
            rattle_step(l->rattle, l->field, dt);
            l->grains = &l->rattle->grains;
            if (!l->bursting && l->T >= RATTLE_S-BURST_LEAD_S) {
                l_emit(l,EV_BURST,1);
                l->bursting = true;
            }
            if (l->T < RATTLE_S-1e-6f) break;
            rattle_burst(l->rattle, l->spill, l->rng);
            wet_clear(l->wet);
        }
        l->pour += dt;
        l->rest_time = clampf(l->rest_time + (in.motion.still ? dt : -2*dt),0,1.5f);
        if (l->pour > 3.5f+1e-5f && in.motion.shaking && l->strict > 0) l->shake_time += dt;
        else l->shake_time = 0;
        vec3 field = l->field;
        if (in.motion.shaking) {
            spill_swing(l->spill,in.motion.swing);
            /* The swing supplies the impulse. Keep just a little of the movement between peaks. */
            field = v3_add(g,v3_scale(j,.35f));
        }
        spill_step(l->spill, field, dt);
        l->grains = &l->spill->grains;
        if (l->shake_time >= 1-1e-5f ||
            (l->pour >= 3-1e-5f && l->rest_time >= 1.5f-1e-5f && spill_speed(l->spill) < 60)) {
            l->state = LEBU_BLOCKS; l->T = 0;
            ragdoll_assemble(l->rag, l->spill);
            ragdoll_last(l->rag);
            ragdoll_hand(l->rag,in.motion.shaking,in.motion.swing);
        }
        break;
    }
    case LEBU_BLOCKS: {
        if (l->burst > 0) break;
        ragdoll_hand(l->rag,in.motion.shaking,in.motion.swing);
        event_id_t beat = ragdoll_step(l->rag,l->gravity,dt);
        if (beat) l_emit(l,beat,1);
        l->knock_wait -= dt;
        if (ragdoll_impact(l->rag) > 0) {
            float hit = ragdoll_contacts(l->rag, l->yaw, l->pitch);
            if (hit > 0 && l->knock_wait <= 0) { l_emit(l, EV_KNOCK, hit); l->knock_wait = .09f; }
        }
        if (ragdoll_ready(l->rag)) {
            char n[24];
            snprintf(n, sizeof n, "body/%d/%d", l->yaw_i, l->pitch_i);
            if (sprites_get(l->sprites, n)) { float y = l->yaw, p = l->pitch; go(l, LEBU_FREE); l->yaw = y; l->pitch = p; memcpy(l->body.now, n, sizeof n); l_emit(l, EV_UP, 1); }
        }
        break;
    }
    case LEBU_FREE: step_free(l, &in, dt); break;
    }
    const float due = l->visit.t;
    float contact = due;
    step_pictures(l, dt, &contact);
    /* Interpolate from the picture actually shown. Keep the clock for queuing the next ones. */
    l->visit.t = contact;
    scene_glass(l, finger, dt);
    l->visit.t = due;
    prefetch(l);
    if (!l->cfg.threaded) while (sprites_work(l->sprites)) { }
    if (l->cfg.now_us) {
        /* A long frame is followed by two ticks before the next draw. Account for both. */
        if (!l->ticked) l->tick_us = 0;
        l->tick_us += l->cfg.now_us() - t0;
        l->ticked = true;
    }
}

/* ---- drawing ---- */
static const uint8_t HEART[11][2] = {{1,0},{3,0},{0,1},{1,1},{2,1},{3,1},{4,1},{1,2},{2,2},{3,2},{2,3}};
static const uint8_t BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

/* Warm light on the floor under her. Dithered, because RGB565 bands badly this dark. fall: brightness by distance squared / 128. */
static void draw_pool(const surf_t *s, float alpha, const uint8_t fall[227], const int16_t (*hide)[2])
{
    const int A = (int)(alpha * 256), mid = 240;
    if (A <= 0) return;
    for (int y = s->y0 > 306 ? s->y0 : 306; y < s->y1; y++) {
        const int dy = (y - 476) * (y - 476);
        const uint8_t *b = BAYER[y & 3];
        uint16_t *d = s->px + y * s->w;
        int x0 = mid - 170, x1 = mid + 170;
        for (int side = 0; side < (hide ? 2 : 1); side++) {
            const int start = side && hide[y][1] > x0 ? hide[y][1] : x0;
            const int end = !side && hide && hide[y][0] < x1 ? hide[y][0] : x1;
            for (int x = start; x < end; x++) {
                const int r2 = (x - mid) * (x - mid) + dy;
                if (r2 >= 28900) continue;
                const int a = (fall[r2 >> 7] * A) >> 8, t = b[x & 3];
                const uint16_t c = d[x];
                int R = 238 * a, G = 122 * a, B = 34 * a;
                if (c) { const int k = 256 - a; R += (c >> 11) * 8 * k; G += (c >> 5 & 63) * 4 * k; B += (c & 31) * 8 * k; }
                d[x] = (uint16_t)(((R >> 8) + (t >> 1)) >> 3 << 11 | ((G >> 8) + (t >> 2)) >> 2 << 5 | ((B >> 8) + (t >> 1)) >> 3);
            }
        }
    }
}
static void draw_floaters(const surf_t *s, const lebu_t *l)
{
    for (int i = 0; i < l->nfl; i++) {
        const floater_t *f = &l->fl[i];
        uint32_t a = (uint32_t)(clampf(1 - fmaxf(0, f->t - 1) / .6f, 0, 1) * 32);
        int n = (int)(f->s + .5f);
        for (int k = 0; k < 11; k++) for (int pass = 0; pass < 2; pass++) {
            int X = (int)(f->x + HEART[k][0] * n) + (pass ? 0 : 2), Y = (int)(f->y + HEART[k][1] * n - f->t * 60) + (pass ? 0 : 2);
            for (int y = Y; y < Y + n; y++) if (y >= s->y0 && y < s->y1) for (int x = X; x < X + n; x++) if (x >= 0 && x < 480) {
                uint16_t *d = s->px + y * 480 + x;
                *d = mix565(*d, pass ? 0xFED6 : 0, pass ? a : a / 2);
            }
        }
    }
}
static xform_t where(const lebu_t *l, const char *name)
{
    if (!is_scene(name)) return l->xf;
    xform_t t = XFORM_NONE;
    t.dx = name[0] == 'h' ? l->scene_x : 0;
    return t;
}
/* Times each layer of the top half, for lebu.info. */
#define LAYER(i) do { if (l->cfg.now_us && !part) { uint32_t n_ = l->cfg.now_us(); l->layer_us[i] += (uint16_t)(n_ - mark); mark = n_; } } while (0)
/* A picture of her: over the edge it is moved along with her paws, or hangs from them turned to any angle. */
static void draw_her(const surf_t *s, const lebu_t *l, const picture_t *p, const char *name, float alpha, const int16_t skip[4])
{
    if (is_dangle(name)) spin_draw(s, p, &l->dangle, alpha);
    else { const xform_t t = where(l, name); sprite_draw(s, p, &t, alpha, skip, NULL); }
}
static void clear_run(uint16_t *row, int left, int right, const int16_t *hide)
{
    if (!hide || hide[0] >= right || hide[1] <= left) memset(row + left, 0, (size_t)(right - left) * 2);
    else {
        if (left < hide[0]) memset(row + left, 0, (size_t)(hide[0] - left) * 2);
        if (right > hide[1]) memset(row + hide[1], 0, (size_t)(right - hide[1]) * 2);
    }
}
static void draw_part(void *ctx, int part)
{
    lebu_t *l = ctx;
    uint32_t t0 = l->cfg.now_us ? l->cfg.now_us() : 0, mark = t0;
    if (!part && l->pass != STRIPS) memset(l->layer_us, 0, sizeof l->layer_us);
    surf_t s = {l->px, 480, 480, part ? l->split : 0, part ? 480 : l->split};
    if (l->pass == SEAM) {
        wet_fill(l->wet, part);
        if (part) s.y1 = l->split + WET_REACH;
        else s.y0 = l->split - WET_REACH;
        mark = l->cfg.now_us ? l->cfg.now_us() : 0;
    }
    const box_t *old = &l->drawn[3].box;
    const int16_t (*hide)[2] = l->hiding ? (const int16_t (*)[2])l->hide : NULL;
    const bool fur = l->body_a > 0;
    const pak_item_t *o = &l->pic_over.it;
    const int16_t skip[4] = {o->x, o->y, (int16_t)(o->x + o->w), (int16_t)(o->y + o->h)};
    const bool whole = !l->has_over || l->over_a < 1;       /* a picture of her head melting in needs the head under it */
    xform_t tail = l->xf;
    tail.dx += l->tail_dx; tail.ears = NULL;
    /* Work outwards from the seam on wet frames. Once the next strip is in
     * the cache the previous one has everything it can possibly refract. */
    const bool stream = l->pass == STRIPS;
    const int rows = stream ? WET_REACH : STRIP;
    int edge = l->split;
    for (int offset = stream ? rows : 0; offset < s.y1 - s.y0; offset += rows) {
        surf_t b = s;
        if (stream && !part) {
            b.y1 = s.y1 - offset;
            b.y0 = b.y1 > rows ? b.y1 - rows : 0;
        } else {
            b.y0 = s.y0 + offset;
            b.y1 = b.y0 + rows < s.y1 ? b.y0 + rows : s.y1;
        }
        /* Rub out what this buffer showed last time, except under the LCD and solid fur. */
        for (int y = old->y0 > b.y0 ? old->y0 : b.y0; y < old->y1 && y < b.y1; y++) {
            uint16_t *d = l->px + y * 480;
            const int16_t *covered = hide ? hide[y] : NULL;
            if (y < LCD_ORIGIN + 26 || y >= LCD_ORIGIN + LCD_SIZE - 26 || l->state == LEBU_PIXEL) clear_run(d, old->x0, old->x1, covered);
            else {
                if (old->x0 < LCD_ORIGIN) clear_run(d, old->x0, LCD_ORIGIN, covered);
                if (old->x1 > LCD_ORIGIN + LCD_SIZE) clear_run(d, LCD_ORIGIN + LCD_SIZE, old->x1, covered);
            }
        }
        LAYER(0);
        surf_t lcd = b;
        if (lcd.y0 < l->exposed.y0) lcd.y0 = l->exposed.y0;
        if (lcd.y1 > l->exposed.y1) lcd.y1 = l->exposed.y1;
        if (lcd.y0 < lcd.y1) lcd_draw(&lcd, &l->view);
        LAYER(1);
        if (l->glow > 0) draw_pool(&b, l->glow, l->fall, hide);
        LAYER(2);
        if (!fur) continue;
        if (l->has_tail && l->live_tail) sprite_draw(&b, &l->pic_tail, &tail, l->body_a, NULL, hide);
        LAYER(3);
        if (l->has_old) draw_her(&b, l, &l->pic_old, l->body.old, l->body_a, NULL);
        if (l->has_body) draw_her(&b, l, &l->pic_body, l->body.now, l->body_a * (l->has_old ? l->body.fade : 1), whole ? NULL : skip);
        LAYER(4);
        if (l->has_over) sprite_draw(&b, &l->pic_over, &l->xf, l->body_a * l->over_a, NULL, NULL);
        if (l->has_blink) sprite_draw(&b, &l->pic_blink, &l->xf, l->body_a, NULL, NULL);
        LAYER(5);
        if (stream) {
            wet_draw(l->wet, l->px, part ? edge : b.y1, part ? b.y0 : edge, l->split, part);
            edge = part ? b.y0 : b.y1;
            if (!part && l->cfg.now_us) mark = l->cfg.now_us();
        }
    }
    if (stream) wet_draw(l->wet, l->px, part ? edge : 0, part ? 480 : edge, l->split, part);
    if (fur && l->hair_lines) hair_draw(&s, l->hair, (vec2){240, 446}, (vec2){l->xf.shear, 0}, (vec2){l->xf.sx, l->xf.sy});
    LAYER(6);
    if (cubelist_count(l->cubes)) cubelist_draw(&s, l->cubes);
    LAYER(7);
    draw_floaters(&s, l);
    if (l->cfg.now_us) l->part_us[part] = l->cfg.now_us() - t0;
}

box_t l_grow(box_t a, int x0, int y0, int x1, int y1)
{
    if (x0 < a.x0) a.x0 = (int16_t)(x0 < 0 ? 0 : x0);
    if (y0 < a.y0) a.y0 = (int16_t)(y0 < 0 ? 0 : y0);
    if (x1 > a.x1) a.x1 = (int16_t)(x1 > 480 ? 480 : x1);
    if (y1 > a.y1) a.y1 = (int16_t)(y1 > 480 ? 480 : y1);
    return a;
}
static box_t grow_pic(box_t b, const picture_t *p, const xform_t *t)
{
    const pak_item_t *i = &p->it;
    const float top = t->oy + (i->y - t->oy) * t->sy + t->dy, bottom = t->oy + (i->y + i->h - t->oy) * t->sy + t->dy;
    const float left = t->ox + (i->x - t->ox) * t->sx + t->dx, right = t->ox + (i->x + i->w - t->ox) * t->sx + t->dx;
    const float s0 = -t->shear * (i->y - t->oy), s1 = -t->shear * (i->y + i->h - t->oy);
    const int room = t->ears ? SWING_ROOM : 0;
    return l_grow(b, (int)(left + fminf(s0, s1)) - 2 - room, (int)top - 2 - room, (int)(right + fmaxf(s0, s1)) + 3 + room, (int)bottom + 3);
}

static box_t grow_her(box_t b, const lebu_t *l, const picture_t *p, const char *name)
{
    int s[4];
    if (is_dangle(name)) return spin_bounds(p, &l->dangle, s) ? l_grow(b, s[0], s[1], s[2], s[3]) : b;
    const xform_t t = where(l, name);
    return grow_pic(b, p, &t);
}
static void shade_her(lebu_t *l, const picture_t *p, const char *name, float alpha, const int16_t skip[4])
{
    if (is_dangle(name)) spin_shade(l->shade, p, &l->dangle, alpha);
    else { const xform_t t = where(l, name); shade_picture(l->shade, p, &t, alpha, skip); }
}

/* Inverse-map small squares, keeping the longest solid run in each band. A pixel of room
 * on every side covers the rounding in spin_draw and the sampling of the outline. */
static void dangle_solid(lebu_t *l, const picture_t *p)
{
    enum { SIDE = 16 };
    const spin_t *t = &l->dangle;
    const spin_axes_t a = spin_axes(t);
    const float ru = (fabsf(a.vy) + fabsf(a.vx)) * (SIDE / 2) + 1;
    const float rv = (fabsf(a.c) + fabsf(a.s)) * (SIDE / 2) + 1;
    for (int y = 0; y < 480; y += SIDE) {
        const float dy = y + SIDE / 2 - t->y, dx = SIDE / 2 - t->x;
        float u = t->px - p->it.x + dx * a.vy - dy * a.vx, v = t->py - p->it.y + dx * a.s + dy * a.c;
        int run = 0, best = 0, end = 0;
        for (int x = 0; x < 480; x += SIDE, u += SIDE * a.vy, v += SIDE * a.s) {
            bool solid = u >= ru && u + ru < p->it.w && v >= rv && v + rv < p->it.h;
            for (int j = (int)(v - rv); solid && j <= (int)(v + rv); j++)
                solid = p->solid[j][0] <= (int)(u - ru) && p->solid[j][1] > (int)(u + ru);
            run = solid ? run + SIDE : 0;
            if (run > best) { best = run; end = x + SIDE; }
        }
        for (int j = y; j < y + SIDE; j++) {
            l->hide[j][0] = (int16_t)(end - best);
            l->hide[j][1] = (int16_t)end;
        }
    }
}

static box_t exposed_lcd(const int16_t hide[480][2])
{
    enum { L = LCD_ORIGIN, R = L + LCD_SIZE };
    box_t b = {R, R, L, L};
    for (int y = L; y < R; y++) {
        if (hide[y][0] <= L && hide[y][1] >= R) continue;
        const int left = hide[y][0] > L || hide[y][1] <= L ? L : hide[y][1];
        const int right = hide[y][1] < R || hide[y][0] >= R ? R : hide[y][0];
        b = l_grow(b, left, y, right, y + 1);
    }
    return b;
}

/* At the glass a single unturned picture casts the whole shadow. Only sample behind
 * exposed LCD pixels, allowing for the shadow's offset in lcd_draw and the blur. */
static void near_shadow(lebu_t *l)
{
    enum { STEP = 480 / SHADE_HALF, PAD = 3 };  /* two passes and one neighbour in shade_soften */
    shade_t *s = l->shade;
    const picture_t *p = &l->pic_body;
    const pak_item_t *i = &p->it;
    const int x = (int)roundf(30 - l->tilt.x * 24), y = (int)roundf(14 + l->tilt.y * 14);
    s->x0 = (l->exposed.x0 - x) / STEP;
    s->x1 = (l->exposed.x1 - x + STEP - 1) / STEP;
    s->y0 = (l->exposed.y0 - y) / STEP;
    s->y1 = (l->exposed.y1 - y + STEP - 1) / STEP;
    /* Pack edges lie on multiples of 16, so these centres match shade_picture exactly. */
    const int x0 = i->x / STEP, x1 = (i->x + i->w) / STEP;
    const int start = s->x0 - PAD > x0 ? s->x0 - PAD : x0;
    const int end = s->x1 + PAD < x1 ? s->x1 + PAD : x1;
    for (int row = s->y0 - PAD; row < s->y1 + PAD; row++) {
        const int r = row * STEP + STEP / 2 - i->y;
        if (r < 0 || r >= i->h) continue;
        const uint8_t *a = p->alpha + r * i->w;
        for (int col = start; col < end; col++) s->h[row * SHADE_HALF + col] = a[col * STEP + STEP / 2 - i->x];
    }
}
/* From the very pictures and blocks about to be drawn, so it moves when she does. */
static void cast_shadow(lebu_t *l)
{
    shade_begin(l->shade);
    if (l->hiding && l->visit.on && !l->has_old && !memcmp(l->body.now, "near/", 5)) near_shadow(l);
    else if (l->body_a > 0) {
        const pak_item_t *o = &l->pic_over.it;
        const int16_t skip[4] = {o->x, o->y, (int16_t)(o->x + o->w), (int16_t)(o->y + o->h)};
        /* As draw_part has it: the old picture stays whole while the new one comes in over it. */
        if (l->has_old) shade_her(l, &l->pic_old, l->body.old, l->body_a, NULL);
        if (l->has_body) shade_her(l, &l->pic_body, l->body.now, l->body_a * (l->has_old ? l->body.fade : 1), l->has_over && l->over_a >= 1 ? skip : NULL);
        if (l->has_over) shade_picture(l->shade, &l->pic_over, &l->xf, l->body_a * l->over_a, NULL);
        xform_t t = l->xf;
        t.dx += l->tail_dx;
        if (l->has_tail && l->live_tail) shade_picture(l->shade, &l->pic_tail, &t, l->body_a, NULL);
    }
    shade_cubes(l->shade, l->cubes);
    shade_soften(l->shade);
}
box_t lebu_draw(lebu_t *l, uint16_t *px)
{
    lcd_view_t v = {.tilt = l->tilt, .pet = l->state == LEBU_PIXEL, .asleep = l->act == ACT_SLEEP, .pop = l->pop, .joy = l->joy, .t = l->T,
                    .hearts = l->care.hearts, .act = l->act, .act_t = l->act_t, .shadow_a = l->shade->a};
    box_t box = {LCD_ORIGIN, LCD_ORIGIN, LCD_ORIGIN + LCD_SIZE, LCD_ORIGIN + LCD_SIZE};
    l->exposed = box;
    l->ticked = false;
    uint32_t t0 = l->cfg.now_us ? l->cfg.now_us() : 0;
    l->px = px;
    l->xf = XFORM_NONE; l->body_a = 0; l->hair_lines = 0; l->glow = 0;
    cubelist_begin(l->cubes);
    if (l->state == LEBU_SPILL) {
        v.shadow = ease(l->pour * 3);
        if (l->pour > 0) spill_add(l->cubes, l->spill);
        else rattle_add(l->cubes, l->rattle, (vec2){3 - l->tilt.x * 10, 4 + l->tilt.y * 10});
    }
    if (l->state == LEBU_BLOCKS) {
        ragdoll_info_t r = ragdoll_info(l->rag);
        v.shadow = 1 - r.fly * .4f;
        l->glow = .2f * ease(ragdoll_settled(l->rag) / RAGDOLL_STILL_S);
        l->body_a = l->has_body ? l->burst : 0;
        ragdoll_add(l->cubes, l->rag, l->yaw, l->pitch, 0, 0, (vec2){0, 0});
    }
    if (l->state == LEBU_FREE) {
        const float p = l->push, cover = ease(p / .32f), r = fminf(l->rv, 1 - cover);
        const float jig = p > 0 && p < .4f ? fsin(l->T * 70) * p * 5 : 0, z = 1 - .13f * ease(p / .35f) * (1 - ease((p - .55f) / .35f));
        v.ghost = p * .45f; v.shadow = 1 - ease((p - .4f) / .5f);      /* the ghost: where the push is taking her */
        l->glow = .2f * (1 - p) * (1 - ease(l->dim) * .667f);
        /* between rendered lean poses a small live shear and squash keeps the movement continuous; breathing keeps her alive */
        const float on = ease(l->lean.on), breath = r >= 1 && !l->move ? .0035f * fsin((l->clock + l->breath_offset) * (l->place == GP_CURL ? 1.6f : 2.4f)) : 0;
        const float fx = on * (l->lean.x - (float)lean_side(&l->lean) / l->side_max) * .17f, fy = on * (l->lean.y - (float)lean_height(&l->lean) / l->height_max) * .035f - l->lean.squash + breath;
        l->xf = (xform_t){240, 446, 1 - (fy - breath) * .5f, 1 + fy, fx, 0, 0, NULL};   /* breathing only lifts her: widening costs time */
        if (z != 1 || jig != 0) {   /* the push shrinks everything about (240, 250) */
            l->xf.sx *= z; l->xf.sy *= z; l->xf.dx = jig; l->xf.dy = (446 - 250) * (z - 1);
        }
        if (l->ears_on > 0 && l->place == GP_SIT && l->move <= M_GLANCE && !scene_on(l)) {
            const mat3 cam = cam_matrix(l->yaw, l->pitch);
            swing_place(&l->ears, project(mat3_mul(&cam, model_px(lean_carry(&l->lean, v3(EAR_X, EAR_Y, 0))))),
                        project(mat3_mul(&cam, model_px(lean_carry(&l->lean, v3(-EAR_X, EAR_Y, 0))))), ease(l->ears_on));
            if (l->ears.on) l->xf.ears = &l->ears;
        }
        l->body_a = r > 0 ? fminf(1, r / .16f) : 0;
        bool show_hair = l->rv >= 1 && !l->move && l->place == GP_SIT && p <= 0 && !scene_on(l);
        l->hair_lines = advance_hair(l, show_hair ? HAIR_LINES : 0);
        if (l->body_a > 0) {
            if (l->has_over) box = grow_pic(box, &l->pic_over, &l->xf);
            if (l->has_tail && l->live_tail) { xform_t t = l->xf; t.dx += l->tail_dx; t.ears = NULL; box = grow_pic(box, &l->pic_tail, &t); }
            int hb[4];
            if (l->hair_lines && hair_bounds(l->hair, hb)) {
                const xform_t *t = &l->xf;
                float sway = fabsf(t->shear) * 400 + 3, wide = fabsf(t->sx - 1) * 240, tall = fabsf(t->sy - 1) * 446;
                box = l_grow(box, (int)(hb[0] - sway - wide), (int)(hb[1] - tall) - 3, (int)(hb[2] + sway + wide), (int)(hb[3] + tall) + 3);
            }
        }
        if (r < 1) {
            pose_t pose = {0};
            const picture_t *from = l->has_over ? &l->pic_over : l->has_body && !is_scene(l->body.now) ? &l->pic_body : NULL;
            if (from && from->it.joints) pose_unpack(from->it.joints, &pose);
            ragdoll_pose(l->rag, &pose);
            ragdoll_add(l->cubes, l->rag, l->yaw, l->pitch, r, p, (vec2){-l->tilt.x * 9, l->tilt.y * 9});
            cubelist_scale(l->cubes, 240, 250, z, jig);
        }
    }
    if (l->body_a > 0 && l->has_body) box = grow_her(box, l, &l->pic_body, l->body.now);
    if (l->body_a > 0 && l->has_old) box = grow_her(box, l, &l->pic_old, l->body.old);
    if (l->glow > 0) box = l_grow(box, 70, 306, 410, 480);
    int cb[4];
    if (cubelist_bounds(l->cubes, cb)) box = l_grow(box, cb[0], cb[1], cb[2], cb[3]);
    for (int i = 0; i < l->nfl; i++) box = l_grow(box, (int)l->fl[i].x - 2, (int)(l->fl[i].y - l->fl[i].t * 60) - 2, (int)l->fl[i].x + 32, (int)(l->fl[i].y - l->fl[i].t * 60) + 28);
    /* Only a body drawn whole and solid hides what is behind it. While one picture melts into the next, that is the old one. */
    const char *solid = l->has_old ? l->body.old : l->body.now;
    const picture_t *p = l->has_old ? &l->pic_old : &l->pic_body;
    l->hiding = l->state == LEBU_FREE && l->body_a >= 1 && (l->has_old || (l->has_body && (!l->has_over || l->over_a < 1))) && p->solid;
    if (l->hiding) {
        if (is_dangle(solid)) dangle_solid(l, p);
        else { const xform_t t = where(l, solid); sprite_solid(p, &t, l->hide); }
        v.hide = (const int16_t (*)[2])l->hide;
        if (is_scene(solid)) {
            l->exposed = exposed_lcd(v.hide);
            if (l->exposed.y1 <= l->exposed.y0) v.shadow = 0;
        }
    }
    if (v.shadow > 0) cast_shadow(l);
    l->view = v;
    const bool wet = scene_wet(l, &box);

    int k = 0;
    while (k < 2 && l->drawn[k].px != px) k++;
    for (int i = 0; i < 3; i++) if (l->drawn[i].px == px) k = i;
    if (l->drawn[k].px != px) { for (k = 0; k < 2 && l->drawn[k].px; k++) { } l->drawn[k].px = px; l->drawn[k].box = (box_t){0, 0, 480, 480}; }
    l->drawn[3].box = l->drawn[k].box;       /* what draw_part rubs out */
    l->drawn[k].box = box;
    /* Hair, cubes and floating hearts need the whole half before the glass goes on. */
    const bool stream = wet && l->body_a > 0 && !l->hair_lines && !cubelist_count(l->cubes) && !l->nfl;
    l->pass = WHOLE;
    if (stream) {
        l->pass = SEAM;
        if (l->cfg.both) l->cfg.both(draw_part, l); else { draw_part(l, 0); draw_part(l, 1); }
        wet_seam(l->wet, l->px, l->split);
        l->pass = STRIPS;
    }
    if (l->cfg.now_us) l->prep_us = l->cfg.now_us() - t0;
    if (l->cfg.both) l->cfg.both(draw_part, l); else { draw_part(l, 0); draw_part(l, 1); }
    if (l->cfg.now_us) {
        const int d = ((int)l->part_us[1] - (int)l->part_us[0]) / 200, limit = stream ? 32 : 12;
        l->split += d < -limit ? -limit : d > limit ? limit : d;
        l->split = l->split < 100 ? 100 : l->split > 400 ? 400 : l->split;
    }
    if (wet && !stream) {
        t0 = l->cfg.now_us ? l->cfg.now_us() : 0;
        scene_draw_wet(l);
        if (l->cfg.now_us) l->prep_us += l->cfg.now_us() - t0;
    }
    box_t changed = l_grow(box, l->last.x0, l->last.y0, l->last.x1, l->last.y1);
    l->last = box;
    return changed;
}

/* ---- the rest ---- */
static void *plain(size_t n, bool fast) { (void)fast; return aligned_alloc(64, (n + 63) & ~(size_t)63); }
static void picture_grids(lebu_t *l)
{
    pak_grid_t g;
    /* Early stills packs have no moves or held poses yet. */
    l->yaw_step = 2; l->pitch_step = 8;
    if (pak_grid(&l->pak, "body", &g)) { l->yaw_step = g.yaw_step; l->pitch_step = g.pitch_step; }
    l->pitch_max = (int)NOD / l->pitch_step;
    l->side_max = 4; l->height_max = 1;
    if (pak_grid(&l->pak, "lean", &g)) { l->side_max = g.sides / 2; l->height_max = g.heights / 2; }
    l->lean.sides = l->side_max; l->lean.heights = l->height_max; l->lean.pose = 0;
    l->hold_step = pak_grid(&l->pak, "hold", &g) ? g.yaw_step : 6;
    l->tail_step = pak_grid(&l->pak, "tail", &g) ? g.yaw_step : 6;
    for (int m = 1; m < M_COUNT; m++) {
        char group[24];
        snprintf(group, sizeof group, "clip/%s", CLIP[m].name);
        bool found = pak_grid(&l->pak, group, &g);
        l->clip[m].frames = found ? g.frames : CLIP[m].frames;
        l->clip[m].fps = found ? g.fps : 20;
        l->clip[m].found = found;
    }
    scene_pack(l);
    l->move_fps = l->move ? l->clip[l->move].fps : 20;
}

bool lebu_use_file(lebu_t *l, const pak_t *file)
{
    pak_open_best(&l->pak, &l->core, file);
    if (!sprites_set_pack(l->sprites, l->cache_bytes, &l->pak)) {
        l->pak = l->core;
        return false;
    }
    picture_grids(l);
    if (l->move == M_SHAKE && !l->clip[M_SHAKE].found) l->move = M_NONE;
    if (l->want == M_SHAKE && !l->clip[M_SHAKE].found) l->want = M_NONE;
    l->burst = 0;
    l->yaw_i = (int)lroundf(l->yaw / l->yaw_step) * l->yaw_step;
    l->pitch_i = (int)lroundf((l->pitch - LEBU_PITCH) / l->pitch_step);
    l->body = (layer_t){.fade = 1};
    l->tail[0] = 0;
    return l->pak.read != NULL;
}

lebu_t *lebu_create(const lebu_cfg_t *cfg, const uint8_t *pak, size_t n)
{
    void *(*get)(size_t, bool) = cfg->alloc ? cfg->alloc : plain;
    lebu_t *l = get(sizeof *l, true);
    if (!l) return NULL;
    memset(l, 0, sizeof *l);
    l->cfg = *cfg; l->cache_bytes = cfg->cache_bytes; l->touched_ago = 1e3f; l->rng = cfg->seed ? cfg->seed : 1; l->split = 260; l->gravity = v3(0, -1, 0);
    l->last = (box_t){0, 0, 480, 480};
    care_init(&l->care);
    for (int i = 0; i < 227; i++) l->fall[i] = (uint8_t)clampf((170 - sqrtf(i * 128 + 64.f)) * (256 / 166.f), 0, 255);
    pak_item_t hair, blocks;
    if (!pak_open(&l->pak, pak, n) || !pak_find(&l->pak, "hair", &hair) || !pak_find(&l->pak, "blocks", &blocks)) return NULL;
    if (!scene_init(l, get)) return NULL;    /* reserve the wet rows before the other fast allocations */
    l->shade = get(sizeof *l->shade, true);
    l->core = l->pak;
    picture_grids(l);
    void *cm = get(cubelist_size(FACES_MAX), false), *sm = get(sprites_size(cfg->cache_bytes), false);
    l->spill = get(sizeof *l->spill, false);
    l->rattle = get(sizeof *l->rattle, true);
    l->rag = get(ragdoll_size(), false);
    l->hair = get(hair_size(hair.rgb[0] | hair.rgb[1] << 8), false);
    if (!cm || !sm || !l->shade || !l->spill || !l->rattle || !l->rag || !l->hair) return NULL;
    l->cubes = cubelist_init(cm, FACES_MAX);
    l->sprites = sprites_init(sm, cfg->cache_bytes, &l->pak, cfg->jpeg, cfg->jpeg_ctx);
    if (!ragdoll_init(l->rag, (void *)(uintptr_t)blocks.rgb, blocks.rgb_n, l->rng) || !hair_init(l->hair, (void *)(uintptr_t)hair.rgb, hair.rgb_n, l->rng)) return NULL;
    go(l, LEBU_PIXEL);
    return l;
}
/* Called only at start-up, before the loader or the first tick. Keep
 * the reserved tail out of later cache size changes and pack switches. */
uint8_t *lebu_reserve_art(lebu_t *l, size_t bytes)
{
    if (l->cache_bytes <= (8u << 20) + bytes) return NULL;
    const size_t left = l->cache_bytes - bytes;
    if (!sprites_set_pack(l->sprites, left, &l->pak)) return NULL;
    l->cfg.cache_bytes = l->cache_bytes = left;
    return (uint8_t *)l->sprites + sprites_size(left);
}

/* The tick only changes the cache while no picture is being decoded into it. */
bool lebu_work(lebu_t *l)
{
    l->working = true;
    const bool more = !l->hold && sprites_work(l->sprites);
    l->working = false;
    return more;
}
bool lebu_cache(lebu_t *l, size_t bytes)
{
    enum { PAGE = 32768, ROOM = 4 };       /* sprites_set_pack() asks for as many, but only of a file */
    const size_t picture = (l->pak.picture_bytes + PAGE - 1) / PAGE, scratch = (l->pak.scratch_bytes + PAGE - 1) / PAGE;
    if (bytes > l->cfg.cache_bytes || bytes / PAGE < ROOM * picture + scratch) return false;
    l->cache_bytes = bytes;
    l->hold = true;
    return true;
}
lebu_state_t lebu_state(const lebu_t *l) { return l->state; }
care_t *lebu_care(lebu_t *l) { return &l->care; }
const pak_t *lebu_pak(const lebu_t *l) { return &l->pak; }
lebu_info_t lebu_info(const lebu_t *l)
{
    lebu_info_t i = {
        .state = l->state, .t = l->T, .reveal = l->state == LEBU_FREE ? l->rv : 0, .push = l->push, .move = l->move, .frame = (int)(l->move_t_ * l->move_fps),
        .place = l->place, .busy = l->move || l->want || l->then || l->calling || scene_on(l), .demo = l->demo.on, .closing = l->closing,
        .hair_lines = l->hair_lines, .faces = cubelist_count(l->cubes), .missing = l->missing,
        .us = {l->tick_us, l->prep_us, l->part_us[0], l->part_us[1], (uint32_t)l->split},
        .scene = l->visit.on ? 1 : l->hang.state ? 2 : 0, .clip = l->visit.on ? (int)l->visit.clip : l->hang.state ? hang_clip(&l->hang) : 0,
        .wet = wet_active(l->wet), .mood = l->mood.now, .hang_x = l->hang.x, .hang_angle = l->hang.angle, .slope = l->slope,
    };
    memcpy(i.layer, l->layer_us, sizeof i.layer);
    return i;
}
void lebu_play(lebu_t *l, move_t m) { if (l_settled(l) && m > M_NONE && m < M_COUNT && (m != M_SHAKE || l->clip[m].found)) l_ask(l, m); }
void lebu_jump(lebu_t *l, lebu_state_t s)
{
    if (s == LEBU_BLOCKS) { spill_start(l->spill, l->rng); go(l, s); ragdoll_assemble(l->rag, l->spill); l->greet = MOOD_UNSURE; return; }
    if (s == LEBU_FREE) { pose_t p = {0}; ragdoll_pose(l->rag, &p); go(l, s); l->rv = 1; l->greet = MOOD_REST; return; }
    go(l, s);
}
