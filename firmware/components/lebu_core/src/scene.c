/* What Lebu does at the glass and at the edge of it: her moods, watching your finger, the visit and the lick, hanging on. The
 * parts decide for themselves (mood.h, visit.h, hang.h, wet.h); this says when they may, and keeps them out of each other's way. */
#include <stdio.h>
#include <string.h>
#include "lebu_private.h"

#define TOO_STEEP 25.f          /* to come to the glass */
#define FRONT_AT 11.7f          /* seconds alone: she turns to the front, to droop at 12 (mood.c) */
#define WATCH_AFTER .12f
#define WATCH_ON .35f           /* and goes on looking for this long */
#define GAZE_ON 1.2f            /* and at you, once you are straight in front again */
#define OFFER_Y 66              /* a finger held still above this calls her */
#define OFFER_S .6f
#define GIVE_UP_S 7.f
#define WET_ENOUGH .02f         /* of the last lick: less than this is not worth wiping */
#define WET_STILL .25f          /* and with less than this only what is under the finger counts, or she could not be stroked */
#define TONGUE_LAG .1f
#define SLEEP_NOSE (vec2){292, 392}     /* where the puff spreads beyond her white tail */

static const char *const NEAR_NAME[NEAR_CLIPS] = {"near/come", "near/sniff", "near/lick", "near/look", "near/back"};
static const char *const HANG_NAME[HANG_CLIPS] = {"hang/skid", "hang/peek", "hang/dangle", "hang/climb"};
static const char *const MOOD_NAME[MOOD_COUNT] = {"", "clip/alert", "clip/unsure", "clip/worried", "clip/droop"};

static void name_(char out[24], const char *group, int n) { snprintf(out, 24, "%s/%d", group, n); }
static void want(lebu_t *l, const char *group, int n, int frames)
{
    char s[24];
    if (n < 0 || n >= frames) return;
    name_(s, group, n);
    sprites_want(l->sprites, s);
}

/* ---- beginnings and ends ---- */
bool scene_init(lebu_t *l, void *(*get)(size_t, bool))
{
    l->wet = get(wet_size(), false);
    void *ring = get(WET_RING_BYTES, true);
    if (!l->wet || !ring) return false;
    wet_init(l->wet, l->rng, ring);
    return true;
}
void scene_end(lebu_t *l)
{
    l->skid_wait = 0;
    l->visit.on = false;
    hang_drop(&l->hang);
    l->edge_at = 0;
    l->gazing = false; l->gaze_t = 0;
    l->calling = l->going = l->watching = l->hung = l->wary = false;
    l->then = M_NONE;
    l->watch_a = l->linger = 0;
    l->tongue_in = l->tongue_out = 0;
    l->laid.press = 0;
    const mooder_t m = l->mood;
    mood_init(&l->mood, m.frames, m.fps);
}
/* All of these groups, or it never happens. */
static bool clips(lebu_t *l, const char *const *names, int n, int *frames, float *fps)
{
    pak_grid_t g;
    for (int i = 0; i < n; i++) {
        if (!pak_grid(&l->pak, names[i], &g)) return false;
        frames[i] = g.frames; *fps = (float)g.fps;
    }
    return true;
}
void scene_pack(lebu_t *l)
{
    int near[NEAR_CLIPS] = {0}, hang[HANG_CLIPS] = {0}, mood[MOOD_COUNT] = {0};
    float fps = 20;
    pak_grid_t g;
    if ((l->has_near = clips(l, NEAR_NAME, NEAR_CLIPS, near, &fps))) visit_init(&l->visit, near, fps);
    if ((l->has_hang = clips(l, HANG_NAME, HANG_CLIPS, hang, &fps))) hang_init(&l->hang, hang, fps);
    for (int m = 1; m < MOOD_COUNT; m++) if (pak_grid(&l->pak, MOOD_NAME[m], &g)) { mood[m] = g.frames; fps = (float)g.fps; }
    mood_init(&l->mood, mood, fps);
    l->watch_x = l->watch_y = 0;
    if (pak_grid(&l->pak, "watch", &g)) { l->watch_x = g.sides / 2; l->watch_y = g.heights / 2; }
    scene_end(l);
}

void lebu_shelf(lebu_t *l, const lebu_shelf_t *s) { l->shelf = s ? *s : (lebu_shelf_t){0}; l->cue = M_NONE; }
void lebu_visit(lebu_t *l)
{
    if (!l->has_near || l->state != LEBU_FREE || l->closing || l->calling || scene_on(l)) return;
    l->calling = true; l->going = false; l->call_t = 0; l->then = M_NONE;
}

static bool ready(const lebu_t *l)
{
    const lebu_shelf_t *s = &l->shelf;
    return !s->ready || (s->ready(s->ctx, NEAR_NAME[NEAR_COME]) && s->ready(s->ctx, NEAR_NAME[NEAR_SNIFF]));
}

/* ---- the finger ---- */
static bool wet_under(const wet_t *w, vec2 at)
{
    for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) if (wet_at(w, (vec2){at.x + 35 * (float)x, at.y + 35 * (float)y}) > .05f) return true;
    return false;
}
touch_t scene_finger(lebu_t *l, touch_t t, float dt)
{
    /* A finger is up once it has been gone for a few hundredths of a second, as in gesture.c. */
    const bool fresh = t.down && l->finger_t <= 0;
    l->finger_up = t.down ? 0 : l->finger_up + dt;
    if (l->finger_up > .04f) { l->finger_t = 0; l->wiping = l->offered = l->on_glass = false; }
    l->touched_ago += dt;
    if (t.down) {
        l->finger = (vec2){t.x, t.y};
        l->finger_t += dt;
        if (!l->demo.on) l->touched_ago = 0;
        if (scene_on(l)) l->on_glass = true;
        if (fresh && l->sneeze_mist && wet_misty(l->wet, l->finger)) l->wiping = true;
        const float left = wet_left(l->wet);
        int b[4];
        if (!l->wiping && (fresh || l->visit.on) && left > WET_ENOUGH && (left > WET_STILL || wet_under(l->wet, l->finger)) && wet_shape(l->wet, b))
            l->wiping = t.x >= b[0] && t.x < b[2] && t.y >= b[1] && t.y < b[3];
    }
    if (l->wiping || l->on_glass) { l->still = 0; t.down = false; }
    return t;
}
/* Wherever it goes, smoothly, with no overshoot, at any step (critically damped, 6 Hz). */
static void follow(float *x, float *v, float to, float dt)
{
    const float w = 37.7f, k = w * dt, fall = 1 / (1 + k + .48f * k * k + .235f * k * k * k);
    const float e = *x - to, d = (*v + w * e) * dt;
    *v = (*v - w * d) * fall;
    *x = to + (e + d) * fall;
}
/* The device turned away from you: her body stays, her eyes go to where you are and her head comes after. In glances, as a dog
 * does it: she holds one until you are clearly somewhere else. The pictures look 12, 26 and 42 degrees round. */
static float glance(float held, float to) { return fabsf(to - held) > .65f ? roundf(to) : held; }
static void step_gaze(lebu_t *l, const motion_out_t *m, bool may, float dt)
{
    /* Her eyes go further than the angle asks: it has to be seen. Back in the middle she keeps looking for a moment, so that
     * turning to and fro is one long look and not a dozen. */
    const float x = fabsf(m->you.x);
    const float round = x < 7 ? x / 7 : x < 14 ? 1 + (x - 7) / 7 : 2 + (x - 14) / 9;
    /* To the sides only. Hands sink as they play, and she would be looking at the ceiling. */
    l->gaze.x = glance(l->gaze.x, copysignf(fminf(round, 3), m->you.x));
    may = may && m->tracked && l->watch_x && fabsf(l->rolled) < .35f;
    l->gaze_t = !may ? 0 : l->gaze.x ? GAZE_ON : l->gaze_t - dt;
    l->gazing = l->gaze_t > 0;
}
static void step_watch(lebu_t *l, bool may, float dt)
{
    const bool beside = l->gest.down && !hand_on_her(l) && !l->gest.pushing;
    if (may && l->watch_x && l->finger_up <= 0 && l->finger_t >= WATCH_AFTER && (l->wiping || beside)) { l->linger = WATCH_ON; l->still = 0; }
    else l->linger = may ? l->linger - dt : 0;
    const bool finger = l->linger > 0;
    l->watching = finger || l->gazing;
    if (l->watching && !l->mood.now && l->face >= 1 && l->ears_on <= 0) {
        if (l->watch_a <= 0) { l->look = l->look_v = (vec2){0, 0}; l->look_x = l->look_y = 0; }
        l->watch_a = fminf(1, l->watch_a + dt * 10);
    } else l->watch_a = fmaxf(0, l->watch_a - dt * 10);
    if (l->watch_a <= 0) return;
    if (finger) l->at_finger = true;
    else if (l->gazing) l->at_finger = false;
    const vec2 to = l->at_finger ? (vec2){(l->finger.x - 240) / 75, (225 - l->finger.y) / 110} : l->gaze;
    follow(&l->look.x, &l->look_v.x, clampf(to.x, (float)-l->watch_x, (float)l->watch_x), dt);
    follow(&l->look.y, &l->look_v.y, clampf(to.y, (float)-l->watch_y, (float)l->watch_y), dt);
    if (fabsf(l->look.x - l->look_x) > .6f) l->look_x = (int)lroundf(l->look.x);
    if (fabsf(l->look.y - l->look_y) > .6f) l->look_y = (int)lroundf(l->look.y);
}

/* ---- what she feels ---- */
bool scene_front(const lebu_t *l)
{
    return scene_on(l) || l->calling || l->watching || !head_free(l) || l->mood.next
        || (l->place == GP_SIT && l->mood.alone >= FRONT_AT && l->mood.frames[MOOD_DROOP]);
}
void scene_heard(lebu_t *l)
{
    if (l->calling) return;
    /* Under a hand she only tilts her head: her ears are busy. */
    if (!l->mood.frames[MOOD_ALERT] || hand_on_her(l)) { l_ask(l, M_TILT); return; }
    mood_say(&l->mood, MOOD_ALERT, .7f);
    l->then = M_TILT;
}
void scene_near(lebu_t *l)
{
    if (l->mood.frames[MOOD_ALERT]) mood_say(&l->mood, MOOD_ALERT, 1);
    else l_ask(l, M_TILT);
}

/* ---- to the glass ---- */
static void step_call(lebu_t *l, bool sits, bool hand, float dt)
{
    if (!l->calling) return;
    l->still = 0;
    if ((l->call_t += dt) > GIVE_UP_S) { l->calling = l->going = false; l->visit_in = 35 + 35 * l_rnd(l); return; }
    if (l->place != GP_SIT && !l->move && !l->want) l->stand = true;
    if (!sits || hand || fabsf(l->slope) > TOO_STEEP) { l->going = false; return; }
    if (!l->going && !(l->going = ready(l))) { mood_say(&l->mood, MOOD_ALERT, .3f); return; }    /* ears up while she waits */
    char first[24];
    name_(first, NEAR_NAME[NEAR_COME], 0);
    /* Her tail is at rest in the first picture, so wait for it to swing through the middle. */
    const float wag = fabsf(fsin(l->wag)) * fminf(1, l->joy * 1.5f);
    if (sprites_get(l->sprites, first) && head_free(l) && l->face >= 1 && l->ears_on <= 0 && (wag < .2f || l->call_t > GIVE_UP_S - .5f)) {
        l->calling = l->going = false;
        l->near_ = (near_t){0};
        memset(l->paw, 0, sizeof l->paw);
        visit_start(&l->visit);
    }
}
static void step_visit(lebu_t *l, float dt)
{
    visit_t *v = &l->visit;
    if (fabsf(l->slope) > TIPPED && !v->leave) visit_leave(v);
    const bool lick = v->clip == NEAR_LICK && v->frames[NEAR_LICK] >= 48;
    const float was = lick ? visit_frame(v) : 0;
    visit_step(v, wet_left(l->wet), l->wiping, dt);
    /* Half a second long: it ends as the tongue flicks off and the drops fly. */
    if (lick && was < 20 && v->clip == NEAR_LICK && visit_frame(v) >= 20) l_emit(l, EV_SLURP, 1);
    if (lick && was < 34 && v->clip == NEAR_LICK && visit_frame(v) >= 34) {
        wet_fling(l->wet, (vec2){150, 100}, (vec2){-330, -300}, 17, .30f);
        wet_fling(l->wet, (vec2){166, 84}, (vec2){-120, -560}, 20, .42f);
        wet_fling(l->wet, (vec2){212, 88}, (vec2){330, -620}, 19, .46f);
        wet_fling(l->wet, (vec2){222, 98}, (vec2){420, -430}, 16, .36f);
        pak_item_t it;
        if (pak_find(&l->pak, "near/lick/42", &it) && it.joints) {
            near_t aim;
            near_unpack(it.joints, &aim);
            /* wet_step still has this tick to spend. */
            const float fly = dt + (42 - visit_frame(v)) / v->fps;
            wet_perch(l->wet, (vec2){200, 88}, (vec2){aim.nose.x, aim.nose.y - 8}, 17, fly);
        }
    }
    if (lick && was < 48 && (v->clip != NEAR_LICK || visit_frame(v) >= 48)) wet_swallow(l->wet);
    if (l->visit.landed) l_emit(l, EV_PAD, .55f);
    if (l->visit.off) for (int i = 0; i < 2; i++) if (l->paw[i].r > 0) wet_paw(l->wet, l->paw[i].at, l->paw[i].r);
    if (l->visit.over) { l->visit_in = 35 + 35 * l_rnd(l); l->wag = 0; l->next_idle = 4; }
}

/* ---- over the edge ---- */
static void step_hang(lebu_t *l, const lebu_input_t *in, bool may, float dt)
{
    const bool was = l->hang.state;
    if (!was && may && (slipping(l) || l->hang.ready > 0)) {
        /* Run the normal slope timer while the loader catches up. Only hold
         * the step that would actually start the slide. */
        hang_t next = l->hang;
        hang_step(&next, in->motion.gravity, in->motion.jolt, true, dt);
        bool decoded = true;
        for (int i = 0; i < 4 && i < next.frames[HANG_CLIP_SKID]; i++) {
            char name[24];
            name_(name, HANG_NAME[HANG_CLIP_SKID], i);
            if (!sprites_get(l->sprites, name)) decoded = false;
        }
        if (next.state == HANG_SKID && !decoded && l->skid_wait + dt <= .20001f) {
            l->skid_wait += dt;
            return;
        }
        l->hang = next;
    } else hang_step(&l->hang, in->motion.gravity, in->motion.jolt, may, dt);
    l->skid_wait = 0;
    if (l->hang.state && !was) { l->hung = l->calling = l->going = false; l->then = M_NONE; }
    if (l->hang.caught) l_emit(l, EV_GRAB, .7f);
    if (l->hang.state == HANG_DANGLE && l->hang.t > 1) l->hung = true;     /* swung past it in a slosh is not hanging */
    if (l->hang.scrabble > 0) l_emit(l, EV_CLAW, .2f + .15f * l->hang.scrabble);
    if (!l->hang.up) return;
    l->wag = 0;
    /* She shakes herself if she really hung there. After a corner she only looks at you, and only once the hand is still:
     * anything she does here keeps her from going with the next tilt. */
    if (!in->motion.still) return;
    if (l->hung && l->clip[M_SHAKE].found) { l_play(l, M_SHAKE, false); l->wary = true; }
    else mood_say(&l->mood, MOOD_UNSURE, 1);
}

void scene_step(lebu_t *l, const lebu_input_t *in, float dt)
{
    const bool slips = slipping(l);
    if (slips && l->want == M_CURL) l->want = M_NONE;
    /* Whatever she was idly doing, the floor going from under her comes first. */
    if (slips && l_settled(l) && (l->move == M_SHAKE || l->move == M_TILT || l->move == M_GLANCE || l->move == M_EARL || l->move == M_EARR)) {
        l->move = l->want = M_NONE;
        l->wary = false;
    }
    const bool sits = l_settled(l) && !l->pushing && l->place == GP_SIT && !l->move && !l->want;
    const bool hand = hand_on_her(l) || l->lean.on > 0 || l->lean.since < .18f, free = sits && !hand;

    l->out_t += dt; l->visit_in -= dt; l->jolt_wait -= dt;
    const hang_state_t before = l->hang.state;
    if (l->visit.on) step_visit(l, dt);
    else if (l->has_hang) {
        if (slips && l_settled(l) && l->place != GP_SIT && !l->move && !l->want) l->stand = true;
        step_hang(l, in, free && head_free(l), dt);
    }
    /* Start a fresh batch on entering either pose or after levelling, even if another move had the cache. */
    const hang_state_t now = l->hang.state;
    if ((now == HANG_NONE || now == HANG_PEEK) && (now != before || fabsf(l->slope) < 20)) l->edge_at = 0;
    const bool scene = scene_on(l) || l->move;
    const bool fond = l->has_near && l->touched_ago < 40 && !l->demo.on;
    if (!scene) {
        if (!l->offered && free && l->finger_t >= OFFER_S && l->gest.down && !l->gest.moved && l->gest.start.y < OFFER_Y) { l->offered = true; lebu_visit(l); }
        else if (free && fond && l->visit_in <= 0 && l->out_t > 25 && l->still > 2 && l->finger_t <= 0 && fabsf(l->slope) < TOO_STEEP) lebu_visit(l);
        step_call(l, sits, hand, dt);
    }
    const bool visiting = l->visit.on || l->going;
    const bool may_look = free && !scene && !slips && !l->calling && !l->visit.on;
    step_gaze(l, &in->motion, may_look, dt);
    step_watch(l, may_look, dt);

    if (l->rv >= 1 && l->greet) { mood_say(&l->mood, l->greet, 1.6f); l->greet = MOOD_REST; }
    if (free && !scene) {
        const vec3 j = in->motion.jolt;
        if (v3_dot(j, j) > 1.1f * 1.1f && l->jolt_wait <= 0 && l->mood.now != MOOD_WORRIED && l->mood.next != MOOD_WORRIED) { mood_say(&l->mood, MOOD_UNSURE, .8f); l->jolt_wait = 3; }
        const bool dark = !slips && in->dark > .3f;
        if (dark && !l->dusk) mood_say(&l->mood, MOOD_DROOP, 1e9f);
        l->dusk = dark;
    }
    /* Facing you takes a moment, so being alone is only counted up to where she turns. */
    const bool front = l->face >= 1 && l->ears_on <= 0, quiet = !l->mood.now && !l->mood.next && l->mood.alone < FRONT_AT;
    mood_step(&l->mood, free && !scene && !visiting && !slips && !l->watching && l->watch_a <= 0 && (front || quiet), dt);
    if (l->then && !l->mood.now && !l->mood.next) { const move_t m = l->then; l->then = M_NONE; if (sits && !scene && !l->calling) l_ask(l, m); }

    /* Keep the last choice until the opposite cue, even after the finger lifts. */
    if (l->shelf.rank) {
        const bool belly = (l->place == GP_SIT && l->gest.down && l->gest.was_belly)
            || l->move == M_FLOP || l->want == M_FLOP || l->move == M_RUB;
        const bool sleepy = in->dark > 0 || l->mood.now == MOOD_DROOP || l->move == M_CURL || l->want == M_CURL;
        const move_t cue = belly ? M_FLOP : sleepy ? M_CURL : M_NONE;
        if (cue && cue != l->cue) {
            l->cue = cue;
            l->shelf.rank(l->shelf.ctx, "clip/curl", cue == M_CURL ? 0 : 3);
        }
    }
}

/* ---- pictures ---- */
static int stride(const lebu_t *l, near_clip_t clip)
{
    return clip == NEAR_LOOK || (clip == NEAR_BACK && wet_active(l->wet)) ? 2 : 1;
}

bool scene_picture(const lebu_t *l, char out[24])
{
    if (l->visit.on) {
        const int at = (int)visit_frame(&l->visit);
        name_(out, NEAR_NAME[l->visit.clip], stride(l, l->visit.clip) == 2 ? at & ~1 : at);
    }
    else if (l->hang.state) name_(out, HANG_NAME[hang_clip(&l->hang)], hang_frame(&l->hang));
    return scene_on(l);
}
/* The skid is braced, unlike either sitting or slipping. The other joins
 * share a pose, or cut between the edge of the glass and the LCD. */
bool scene_joined(const char *a, const char *b)
{
    if (!strncmp(a, "near/come/", 10) || !strncmp(b, "near/back/", 10)) return true;
    if (!strncmp(a, "near/", 5) && !strncmp(b, "near/", 5)) return true;
    if (!strncmp(b, "near/come/", 10) && !strncmp(a, "body/", 5)) return true;
    if (!strncmp(a, "hang/skid/", 10) || !strncmp(b, "hang/skid/", 10)) return !strncmp(a, b, 7);
    return !strncmp(b, "hang/climb/", 11) || (!strncmp(a, "hang/", 5) && !strncmp(b, "hang/", 5));
}
int scene_overlay(const lebu_t *l, char out[24], float *alpha)
{
    int f;
    *alpha = 1;
    if (mood_showing(&l->mood, &f)) { name_(out, MOOD_NAME[l->mood.now], f); return M_COUNT + (int)l->mood.now; }
    if (l->watch_a <= 0) return 0;
    snprintf(out, 24, "watch/%d/%d", l->look_x, l->look_y);
    *alpha = l->watch_a;
    return M_COUNT + MOOD_COUNT;
}

/* What she may need the moment she slides or swings, a few pictures a tick. edge_at: how far it has got; 0 until tipped. */
static void prefetch_edge(lebu_t *l)
{
    hang_t *h = &l->hang;
    const bool peek = h->state == HANG_PEEK;
    const float slope = fabsf(l->slope);
    if (l->edge_at == 0 && slope <= (peek ? 80 : 28)) return;
    const int skids = (int)h->frames[HANG_CLIP_SKID], climbs = (int)h->frames[HANG_CLIP_CLIMB];
    const int end = peek ? 6 : skids + 8;
    int at = l->edge_at < end ? l->edge_at : 0;
    for (int k = 0; k < 3 && at < end; k++, at++) {
        if (peek) want(l, HANG_NAME[HANG_CLIP_DANGLE], at, (int)h->frames[HANG_CLIP_DANGLE]);
        else if (at < skids) want(l, HANG_NAME[HANG_CLIP_SKID], at, skids);
        else if (at < skids + 4) want(l, HANG_NAME[HANG_CLIP_CLIMB], climbs * 11 / 20 - (at - skids), climbs);
        else want(l, HANG_NAME[HANG_CLIP_PEEK], at - skids - 4, (int)h->frames[HANG_CLIP_PEEK]);
    }
    l->edge_at = at;
}

bool scene_prefetch(lebu_t *l)
{
    const visit_t *v = &l->visit;
    const hang_t *h = &l->hang;
    char s[24];
    if (v->on) {
        const int n = v->frames[v->clip], at = (int)visit_frame(v);
        const int back = stride(l, NEAR_BACK);
        if (v->clip == NEAR_LOOK) {
            /* Let the visit decide the join, including a wipe that keeps her here another round. */
            visit_t next = *v;
            const float left = n / v->fps - v->t;
            visit_step(&next, wet_left(l->wet), l->wiping, left + .00001f);
            const bool going = v->leave || (left <= .4001f && next.clip == NEAR_BACK);
            for (int f = (at & ~1) + 2; f < n; f += 2) want(l, NEAR_NAME[NEAR_LOOK], f, n);
            if (going) {
                for (int k = 0; k < 5; k++) want(l, NEAR_NAME[NEAR_BACK], k * back, v->frames[NEAR_BACK]);
            } else if (v->licks) {
                for (int k = 0; k < 5; k++) want(l, NEAR_NAME[NEAR_LICK], v->repeat_from + k, v->frames[NEAR_LICK]);
            } else {
                /* Keep the whole loop, in playing order, until the last fraction of a second. */
                for (int f = 0; f <= at; f += 2) want(l, NEAR_NAME[NEAR_LOOK], f, n);
            }
            return true;
        }
        const bool reverse = v->leave && (v->clip == NEAR_SNIFF || (v->clip == NEAR_COME && v->t * v->fps < .78f * n)
                                          || (v->clip == NEAR_LICK && at < v->repeat_from));
        const int step = stride(l, v->clip);
        for (int k = 1; k < 6; k++) {
            const int f = reverse ? at - k : (at & -step) + k * step;
            const int past = reverse ? -1 - f : f - n;
            if (past < 0) { want(l, NEAR_NAME[v->clip], f, n); continue; }
            if (v->clip == NEAR_BACK || (reverse && v->clip == NEAR_COME)) {
                sprites_want(l->sprites, "body/0/0"); sprites_want(l->sprites, "tail/0/0"); break;
            }
            if (v->leave) want(l, NEAR_NAME[NEAR_BACK], past * back, v->frames[NEAR_BACK]);
            else want(l, NEAR_NAME[v->clip + 1], past * stride(l, v->clip + 1), v->frames[v->clip + 1]);
        }
        return true;
    }
    if (h->state) {
        const int c = hang_clip(h), n = (int)h->frames[c], at = hang_frame(h), climbs = (int)h->frames[HANG_CLIP_CLIMB];
        const float steep = fabsf(l->slope);
        const bool loops = c != HANG_CLIP_CLIMB, down = h->state == HANG_SLIP || h->back;
        for (int k = 1; k < 6 && (!loops || k < n); k++) want(l, HANG_NAME[c], loops ? (at + k) % n : down ? at - k : at + k, n);
        for (int k = 0; k < 3; k++) {
            if (h->state == HANG_SKID) {        /* she slips from the middle of the climb, or saves herself with its last third */
                want(l, HANG_NAME[HANG_CLIP_CLIMB], climbs * 11 / 20 - 2 * k, climbs);
                want(l, HANG_NAME[HANG_CLIP_CLIMB], climbs - climbs / 3 + k, climbs);
            }
            if (down || c == HANG_CLIP_DANGLE) want(l, HANG_NAME[HANG_CLIP_PEEK], k, (int)h->frames[HANG_CLIP_PEEK]);
            if (c == HANG_CLIP_PEEK && steep <= 40) want(l, HANG_NAME[HANG_CLIP_CLIMB], k, climbs);
            if (h->state == HANG_CLIMB && at + 6 > n) want(l, "clip/shake", k, l->clip[M_SHAKE].found ? 3 : 0);
        }
        if (c == HANG_CLIP_PEEK) prefetch_edge(l);
        if (h->state == HANG_CLIMB) { sprites_want(l->sprites, "body/0/0"); sprites_want(l->sprites, "tail/0/0"); }
        return true;
    }
    if (l->going) {    /* step_call already asked for frame zero */
        for (int k = 1; k < 6; k++) want(l, NEAR_NAME[NEAR_COME], k, l->visit.frames[NEAR_COME]);
        return true;
    }
    /* A jolt can make her unsure just as she tips. Keep fetching through
     * the mood and give the decoder a break from predicting more turns. */
    if (l->has_hang && (l->place == GP_SIT || l->stand) && !l->calling && !l->move && !l->want
        && !l->pushing && l->finger_t <= 0 && l->lean.on <= 0 && l->lean.since >= .18f) {
        prefetch_edge(l);
        if (l->edge_at) return true;
    }
    int f = 0;
    const mooder_t *m = &l->mood;
    if (mood_showing(m, &f) || m->next) {
        const mood_t show = m->now ? m->now : m->next;
        for (int k = 1; k < 5; k++) { want(l, MOOD_NAME[show], f + k, m->frames[show]); want(l, MOOD_NAME[show], f - k, m->frames[show]); }
        return false;
    }
    /* Her ears must be up the moment you speak. */
    want(l, MOOD_NAME[MOOD_ALERT], (int)(l->clock * 60) % 3, m->frames[MOOD_ALERT]);
    if (l->watch_x && (l->watching || (l->finger_t > 0 && l->gest.down && !hand_on_her(l)))) {
        static const int8_t beside[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (int k = 0; k < 5; k++) {
            const int x = l->look_x + (k < 4 ? beside[k][0] : 0), y = l->look_y + (k < 4 ? beside[k][1] : 0);
            if (x < -l->watch_x || x > l->watch_x || y < -l->watch_y || y > l->watch_y) continue;
            snprintf(s, sizeof s, "watch/%d/%d", x, y);
            sprites_want(l->sprites, s);
        }
        return l->watching;
    }
    return false;
}

/* ---- the glass ---- */
/* Spit appears where the tongue has just been, not in front of it, so its places wait a tenth of a second. */
static void lay(lebu_t *l, wet_tongue_t to)
{
    /* Off the glass the tongue has no place of its own. */
    if (l->laid.press <= 0) { l->laid = to; l->laid.press = 0; }
    if (to.press <= 0) { to = l->laid; to.press = 0; }
    if (l->laid.press > 0 || to.press > 0) wet_lick(l->wet, &l->laid, &to);
    l->laid = to;
}
static void step_tongue(lebu_t *l, wet_tongue_t now)
{
    if (l->tongue_in - l->tongue_out == TONGUES) lay(l, l->tongue[l->tongue_out++ % TONGUES].at);
    l->tongue[l->tongue_in % TONGUES].at = now;
    l->tongue[l->tongue_in++ % TONGUES].when = l->clock;
    while (l->tongue_out < l->tongue_in && (now.press <= 0 || l->clock - l->tongue[l->tongue_out % TONGUES].when >= TONGUE_LAG - .001f))
        lay(l, l->tongue[l->tongue_out++ % TONGUES].at);
}
/* From the picture that is really on show. If the next is late this one stays, and so does all that it touches with. */
static void step_contact(lebu_t *l, float dt)
{
    char s[24];
    pak_item_t next;
    const bool touching = l->near_.tongue.press > 0;
    if (scene_picture(l, s) && !strcmp(s, l->body.now) && l->has_body && l->pic_body.it.joints) {
        visit_t *v = &l->visit;
        const float at = visit_frame(v);
        const int f = (int)at;
        near_unpack(l->pic_body.it.joints, &l->near_);
        const int after = f + 1;
        name_(s, NEAR_NAME[v->clip], after);
        if (at > f && after < v->frames[v->clip] && pak_find(&l->pak, s, &next) && next.joints) {
            near_t b;
            near_unpack(next.joints, &b);
            l->near_ = near_mix(&l->near_, &b, at - (float)f);
        }
    }
    const near_t *n = &l->near_;
    if (!l->visit.leave && l->visit.clip != NEAR_BACK) wet_nose(l->wet, (vec2){n->nose.x, n->nose.y - 8});
    if (!touching && n->tongue.press > 0 && l->visit.frames[NEAR_LICK] < 48) l_emit(l, EV_SLURP, 1);
    step_tongue(l, n->tongue);
    /* Build the mist over a quarter second, with at most 20% white over her nose. */
    l->breath = n->breath_amount > 0 ? fminf(1, l->breath + dt * 4) : 0;
    if (l->breath > 0) {
        l->sneeze_mist = false;
        wet_breathe(l->wet, n->breath, n->breath_r * 1.4f, fminf(.32f, n->breath_amount * .55f) * ease(l->breath));
    }
    for (int i = 0; i < 2; i++) if (n->paw[i].press > 0) l->paw[i] = n->paw[i];
}
void scene_glass(lebu_t *l, touch_t finger, float dt)
{
    if (l->visit.on) step_contact(l, dt);
    /* Asleep, her breath comes and goes by her nose. */
    if (l_settled(l) && l->place == GP_CURL && !l->move) {
        l->breath_t += dt;
        if (l->breath_t < .9f + dt) {
            const float t = fminf(1, l->breath_t / .9f);
            const vec2 at = {mixf(248, SLEEP_NOSE.x, t), mixf(412, SLEEP_NOSE.y, t)};
            l->sneeze_mist = false;
            wet_breathe(l->wet, at, 40 * t, .63f * t);
        }
        if (l->breath_t >= 3.4f) l->breath_t -= 3.4f;
    } else l->breath_t = 0;
    const float was_rubbing = l->rubbing;
    l->rubbing = 0;
    if (!wet_active(l->wet)) return;
    wet_step(l->wet, (vec2){l->field.x, -l->field.y}, finger.down, (vec2){finger.x, finger.y}, dt);
    /* A long frame is two ticks with one touch between them, and the second sees a finger that stands still. */
    const float rub = wet_rubbing(l->wet);
    l->rub_t = rub > 0 ? .04f : finger.down ? l->rub_t - dt : 0;
    l->rubbing = rub > 0 ? rub : l->rub_t > 0 ? was_rubbing : 0;
}
bool scene_wet(lebu_t *l, box_t *box)
{
    int b[4];
    if (!wet_active(l->wet) || !wet_shape(l->wet, b)) return false;
    /* The queue interpolates between contacts. Only the displayed picture covers the glass. */
    near_t shown = {0};
    if (l->has_body && !memcmp(l->body.now, "near/lick/", 10) && l->pic_body.it.joints)
        near_unpack(l->pic_body.it.joints, &shown);
    wet_press(l->wet, shown.tongue);
    *box = l_grow(*box, b[0], b[1], b[2], b[3]);
    return true;
}
static void fill(void *v, int part) { wet_fill(((lebu_t *)v)->wet, part); }
static void draw(void *v, int part)
{
    lebu_t *l = v;
    wet_draw(l->wet, l->px, part ? l->split : 0, part ? 480 : l->split, l->split, part);
}
void scene_draw_wet(lebu_t *l)
{
    if (l->cfg.both) l->cfg.both(fill, l); else { fill(l, 0); fill(l, 1); }
    wet_seam(l->wet, l->px, l->split);
    if (l->cfg.both) l->cfg.both(draw, l); else { draw(l, 0); draw(l, 1); }
}
