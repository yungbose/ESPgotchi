#include "gesture.h"

static float length2(float x, float y) { return x * x + y * y; }

/* Name each area by its reaction. Plain fur only responds to strokes and holds. */
static gesture_id_t zone_at(float x, float y, gesture_place_t place)
{
    if (place == GP_PIXEL) {
        if (y < 72 || y > 136 || x < 275 || x > 403) return G_NONE;
        return x < 339 ? G_BONE : G_MOON;
    }
    if (place != GP_SIT) {
        if (length2(x - 240, 2 * (y - 390)) >= 190 * 190) return G_NONE;
        return place == GP_BACK ? G_BELLY : G_STROKE;
    }

    float side = fabsf(x - 240);
    /* The inner edge slopes from the tip at (335,75) to (285,150), mirrored on her right. */
    if (side >= 45 && side <= 150 && y >= 75 && y <= 205 && (side - 45) * 1.5f >= 150 - y)
        return x > 240 ? G_EAR_LEFT : G_EAR_RIGHT;
    if (length2(x - 240, y - 240) <= 24 * 24) return G_NOSE;
    if (length2(x - 270, y - 455) <= 30 * 30) return G_PAW_LEFT;
    if (length2(x - 211, y - 455) <= 30 * 30) return G_PAW_RIGHT;
    if (x >= 325 && x <= 400 && y >= 245 && y <= 400) return G_SPIN;
    if (side <= 45 && y >= 290 && y <= 400) return G_BELLY;
    if (length2((x - 240) * (1.f / 118), (y - 285) * (1.f / 185)) < 1) return G_STROKE;
    return G_NONE;
}

bool gesture_on_her(float x, float y, gesture_place_t place)
{
    return place != GP_PIXEL && zone_at(x, y, place) != G_NONE;
}

void gesture_init(gesturer_t *g)
{
    *g = (gesturer_t){.last_tap = -2, .tail_tap = -2};
}

static bool second_touch(float *previous, float t, float window)
{
    bool pair = t <= *previous + window;
    *previous = pair ? -2 : t;
    return pair;
}

static gesture_id_t released(gesturer_t *g, gesture_place_t place)
{
    if (g->pushing) return G_PUSH_END;
    float dx = g->last.x - g->start.x, dy = g->last.y - g->start.y;
    float t = g->up_at;
    bool brief = t < g->t0 + .28f;
    bool tap = brief && !g->moved && length2(dx, dy) < 9 * 9;
    if (g->pixel != (place == GP_PIXEL)) return G_NONE;
    if (g->pixel) return tap ? g->zone : G_NONE;

    /* A quick swipe down beside her, from the top to the bottom of the screen if you like. Her tail is in the way on one side. */
    const bool beside = (g->start.x < 130 && g->last.x < 130) || (g->start.x > 330 && g->last.x > 330);
    if (beside && g->moved && dy >= 70 && dy > 2 * fabsf(dx) && t < g->t0 + .6f) return G_LIE;
    if (!g->on_her) {
        if (fabsf(dy) >= 70 && fabsf(dy) > fabsf(dx) && t < g->t0 + .6f)
            return dy > 0 ? G_LIE : G_SIT;
        if (tap && second_touch(&g->last_tap, t, .4f)) return G_TREAT;
    } else if (brief && g->touched_tail) {
        if (second_touch(&g->tail_tap, t, 1)) return G_SPIN;
    } else if (tap && g->zone != G_STROKE && g->zone != G_BELLY) {
        return g->zone;
    }
    return G_NONE;
}

gesture_t gesture_feed(gesturer_t *g, touch_t touch, gesture_place_t place, bool moving, float t)
{
    gesture_t out = {0};
    if (g->down) {
        if (moving) g->still_since = -1;
        /* Date the release from the first missing sample, even if confirmed on the next press. */
        if (!touch.down && g->up_at < 0) g->up_at = t;
        if (g->up_at >= 0 && t > g->up_at + .04f) {
            out.id = released(g, place);
            out.at = g->last;
            g->down = g->pushing = false;
        }
    }
    if (!touch.down) return out;

    vec2 at = {touch.x, touch.y};
    gesture_id_t zone = zone_at(at.x, at.y, place);
    bool on = place != GP_PIXEL && zone != G_NONE;
    if (!g->down) {
        *g = (gesturer_t){
            .down = true, .on_her = on, .start = at, .last = at, .zone = zone,
            .t0 = t, .up_at = -1, .still_since = on && !moving ? t : -1,
            .last_tap = g->last_tap, .tail_tap = g->tail_tap, .pixel = place == GP_PIXEL,
            .touched_tail = zone == G_SPIN, .was_belly = zone == G_BELLY
        };
        return out;
    }
    g->up_at = -1;
    out.at = at;
    out.delta = (vec2){at.x - g->last.x, at.y - g->last.y};
    g->last = at;
    if (length2(at.x - g->start.x, at.y - g->start.y) > 9 * 9) g->moved = true;
    if (g->pushing || g->pixel || place == GP_PIXEL) return out;

    g->on_her |= on;
    g->touched_tail |= zone == G_SPIN;
    float step2 = length2(out.delta.x, out.delta.y);
    /* Measure distance, not time. Sample long steps too, in case a quick swipe crosses her between ticks.
     * Once more than a third is on her, it stays a stroke even if the finger slides off. */
    if (g->zone == G_NONE && step2 > 0 && 3 * g->fur_px <= g->path_px) {
        const float step = sqrtf(step2);
        const int n = (int)(step / 6) + 1;
        const float part = 1.f / n;
        int hits = 0;
        for (int i = 0; i < n; i++) {
            const float f = (i + .5f) * part;
            hits += gesture_on_her(at.x - f * out.delta.x, at.y - f * out.delta.y, place);
        }
        g->on_her |= hits > 0;
        g->path_px += step;
        g->fur_px += step * part * hits;
    }
    if (zone == G_BELLY && g->was_belly && step2 > 0) g->belly_px += sqrtf(step2);
    g->was_belly = zone == G_BELLY;

    if (g->moved) {
        if (g->on_her && step2 > 0) {
            out.id = G_STROKE;
            if (g->belly_px > 260) {
                g->belly_px -= 260;
                out.id = G_BELLY;
            }
        }
    } else if (!on || moving) {
        g->still_since = -1;
    } else if (g->still_since < 0) {
        g->still_since = t;
    } else if (t >= g->still_since + .3f) {
        g->pushing = true;
        out.id = G_PUSH_BEGIN;
    }
    return out;
}
