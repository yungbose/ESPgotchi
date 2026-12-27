#include <math.h>
#include <string.h>
#include "mood.h"

#define ALONE_S 12.f
#define WAIT_S 1.5f     /* how long a request is kept while her head is busy */
#define WARY_S 1.2f     /* unsure, after being worried */

/* Times fps, on the way in and on the way out. */
static const float IN[MOOD_COUNT] = {0, 1.5f, 1, 1, .3f}, OUT[MOOD_COUNT] = {0, .8f, 1, 1, 2.5f};

void mood_init(mooder_t *m, const int frames[MOOD_COUNT], float fps)
{
    *m = (mooder_t){.fps = fps};
    memcpy(m->frames, frames, sizeof m->frames);
}

void mood_say(mooder_t *m, mood_t which, float hold)
{
    if (!m->frames[which]) return;
    m->alone = 0;
    if (which == MOOD_DROOP && ((m->now && m->now != which) || (m->next && m->next != which))) return;
    /* Even a repeat must wait until this tick tells us whether her head is free. */
    m->next_hold = which == m->next ? fmaxf(m->next_hold, hold) : hold;
    m->next = which;
    m->wait = 0;
}

void mood_noticed(mooder_t *m)
{
    m->alone = 0;
    if (m->now == MOOD_DROOP) { m->hold = 0; m->rising = false; }
    if (m->next == MOOD_DROOP) m->next = MOOD_REST;
}

/* What was waiting, if anything, starts from rest. */
static void begin(mooder_t *m)
{
    m->now = m->next;
    m->next = MOOD_REST;
    m->hold = m->now ? m->next_hold : 0;
    m->at = 0;
    m->shut = false;
    m->rising = m->now != MOOD_REST;
}

void mood_step(mooder_t *m, bool may, float dt)
{
    if (may) {
        m->wait = 0;
        m->alone += dt;
        if (m->alone > ALONE_S && !m->now && !m->next) mood_say(m, MOOD_DROOP, 1e9f);
        if (!m->now) begin(m);
        else if (!m->shut && m->next == m->now) {
            m->hold = fmaxf(m->hold, m->next_hold);
            m->next = MOOD_REST;
            m->rising = true;
        }
    } else {
        m->shut = true;
        m->wait += dt;
        if (m->wait > WAIT_S) m->next = MOOD_REST;
    }
    if (!m->now) return;
    if (!m->shut && !m->next && (m->rising || m->hold > 0)) {
        const float top = (float)(m->frames[m->now] - 1);
        if (m->at < top) m->at = fminf(m->at + dt * m->fps * IN[m->now], top);
        else m->hold = fmaxf(0, m->hold - dt);
        m->rising = m->at < top;
        return;
    }
    const float speed = m->shut ? 4 : m->next ? fmaxf(OUT[m->now], 1.6f) : OUT[m->now];
    m->at -= dt * m->fps * speed;
    if (m->at > .001f) return;
    const bool wary = m->now == MOOD_WORRIED && !m->shut && !m->next && m->frames[MOOD_UNSURE];
    m->now = MOOD_REST;
    m->at = 0;
    if (wary) { m->next = MOOD_UNSURE; m->next_hold = WARY_S; }
    if (may) begin(m);
}

bool mood_showing(const mooder_t *m, int *frame)
{
    if (!m->now) return false;
    const int last = m->frames[m->now] - 1, f = (int)(m->at + .001f);
    *frame = f < last ? f : last;
    return true;
}
