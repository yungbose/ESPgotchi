#include "mixer.h"
#include <math.h>
#include <string.h>

const char *const mixer_names[MIX_SOUNDS] = {
    [EV_CLICK] = "snd/click0", [EV_BARK] = "snd/bark", [EV_SNEEZE] = "snd/sneeze",
    [EV_SQUEAK] = "snd/squeak", [EV_POP] = "snd/pop", [EV_CRUNCH] = "snd/crunch",
    [EV_PAD] = "snd/pad", [EV_BURST] = "snd/burst", [EV_KNOCK] = "snd/knock",
    [EV_HEAP] = "snd/heap", [EV_UP] = "snd/up", [EV_HOP] = "snd/hop",
    [EV_LAST] = "snd/last", [EV_SLURP] = "snd/slurp",
    [MIX_CLICK1] = "snd/click1", "snd/click2", "snd/click3",
    [MIX_BEAD] = "snd/bead0a", "snd/bead0b", "snd/bead0c", "snd/bead1a", "snd/bead1b", "snd/bead1c",
    "snd/bead2a", "snd/bead2b", "snd/bead2c", "snd/bead3a", "snd/bead3b", "snd/bead3c",
    "snd/bead4a", "snd/bead4b", "snd/bead4c", "snd/bead5a", "snd/bead5b", "snd/bead5c",
    "snd/bead6a", "snd/bead6b", "snd/bead6c", "snd/bead7a", "snd/bead7b", "snd/bead7c",
    [MIX_NOTE] = "snd/note0", "snd/note1", "snd/note2", "snd/note3", "snd/note4",
    "snd/note5", "snd/note6", "snd/note7", "snd/note8", "snd/note9",
    [MIX_BEEP] = "snd/beep0", "snd/beep1", "snd/beep2", "snd/beep3", "snd/beep4",
    [MIX_RUB] = "snd/rub0", "snd/rub1", "snd/rub2", "snd/rub3", "snd/rub4", "snd/rub5"
};

enum { VOICES = 28, FADE = 32, JOIN = 240, FRAME = 160 };
typedef struct { const int16_t *pcm; int n; } sample_t;
typedef struct {
    sample_t sound;
    float pos, step, gain, attack, end_scale;
    bool dry;
} voice_t;

static struct {
    sample_t samples[MIX_SOUNDS];
    voice_t voices[VOICES]; /* oldest first */
    int count, clicks, click_wait, hop_wait, fading;
    float dry_fade[FADE], wet_fade[FADE];
    uint32_t rng;
    int bead, recent[3], note_wait, beep_wait;
    float credit;
    voice_t rub;
    int recording, news, join, release;
    float speed, level, change, overlap[JOIN];
    bool slowed, have_rubs;
    struct {
        float early[256], a[211], b[263], low_a, low_b;
        int write, i, j, left;
    } room;
} m;

void mixer_reset(void)
{
    memset(&m, 0, sizeof m);
    m.rng = 0x75bca19u;
    m.bead = m.recording = -1;
    for (int i = 0; i < 3; i++) m.recent[i] = -1;
    m.credit = 5;
}

void mixer_set(int slot, const int16_t *pcm, int n)
{
    if (!pcm || n <= 0) return;
    m.samples[slot] = (sample_t){pcm, n};
    if (slot >= MIX_RUB) m.have_rubs = true;
}

static float random01(void)
{
    uint32_t x = m.rng;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    m.rng = x;
    return (x >> 8) * (1.f / 16777216.f);
}

static int different(int n, int last)
{
    int i = (int)(random01() * (n - (last >= 0)));
    return i + (last >= 0 && i >= last);
}

static inline float read_sample(voice_t *v)
{
    int k = (int)v->pos;
    float a = v->sound.pcm[k], b = k + 1 < v->sound.n ? v->sound.pcm[k + 1] : 0;
    float value = a + (b - a) * (v->pos - k);
    v->pos += v->step;
    return value;
}

static inline float play_sample(voice_t *v)
{
    float gain = v->gain;
    if (!v->dry) {
        if (v->attack < 1) { gain *= v->attack; v->attack += 1.f / FADE; }
        float end = (v->sound.n - v->pos) * v->end_scale;
        if (end < 1) gain *= end;
    }
    return gain * read_sample(v);
}

/* Finish just the next 2 ms now. Several steals in one tick share the same fade buffer. */
static void steal(bool dry_only)
{
    int quiet = -1;
    float best = 0;
    for (int i = 0; i < m.count; i++) {
        voice_t *v = &m.voices[i];
        if (dry_only && !v->dry) continue;
        float remaining = v->gain * (1 - v->pos / v->sound.n);
        if (quiet < 0 || remaining < best) { best = remaining; quiet = i; }
    }
    voice_t *v = &m.voices[quiet];
    float *fade = v->dry ? m.dry_fade : m.wet_fade;
    if (v->pos > 0) {
        m.fading = FADE;
        for (int i = 0; i < FADE && v->pos < v->sound.n; i++)
            fade[i] += play_sample(v) * (1 - i * (1.f / FADE));
    }
    memmove(v, v + 1, (--m.count - quiet) * sizeof *v);
}

static void start(sample_t sound, float gain, float step, bool dry)
{
    if (!sound.pcm || sound.n <= 0 || gain <= 0) return;
    if (m.count + (m.speed > 0) == VOICES) steal(false);
    m.voices[m.count++] = (voice_t){.sound = sound, .step = step, .gain = gain,
                                    .dry = dry, .end_scale = 1.f / (step * FADE)};
}

bool mixer_play(const int16_t *pcm, int n, float gain, float step, bool click)
{
    if (!pcm || n <= 0 || gain <= 0 || step <= 0 || (click && m.click_wait)) return false;
    if (click) m.click_wait = 640;
    /* Preserve the original six-voice dry mix within the shared pool. */
    int dry = 0;
    for (int i = 0; i < m.count; i++) dry += m.voices[i].dry;
    if (dry == 6) steal(true);
    start((sample_t){pcm, n}, gain, step, true);
    return true;
}

void mixer_event(lebu_event_t e)
{
    static const int clicks[] = {EV_CLICK, MIX_CLICK1 + 1, MIX_CLICK1, MIX_CLICK1 + 2};
    bool click = e.id == EV_CLICK;
    int slot = click ? clicks[m.clicks] : (int)e.id;
    sample_t s = m.samples[slot];
    if (e.id <= EV_CRUNCH) {
        if (e.id == EV_THUMP) return;
        if (click && !m.click_wait && e.strength > 0) m.clicks = (m.clicks + 1) % 4;
        mixer_play(s.pcm, s.n, click ? .48f * e.strength : e.strength, 1, click);
        return;
    }
    float step = 1;
    if (e.id == EV_KNOCK) step = 1.1f - .2f * e.strength;
    if (e.id == EV_HOP) {
        if (m.hop_wait) step = 1.26f;
        m.hop_wait = m.hop_wait ? 0 : 8000; /* hops are .2 s apart; a shake can cancel the second */
    }
    start(s, e.strength, step, false);
}

static int note_index(float across)
{
    /* Three uniforms give a bell with a standard deviation of 2.3 steps. */
    int i;
    do {
        float offset = 4.6f * (random01() + random01() + random01() - 1.5f);
        i = (int)clampf(5 + 4.5f * across + offset, 0, 9);
    } while (i == m.recent[0] || i == m.recent[1] || i == m.recent[2]);
    m.recent[2] = m.recent[1]; m.recent[1] = m.recent[0]; m.recent[0] = i;
    return i;
}

void mixer_grain(float strength, float across, bool lcd)
{
    if (strength <= 0) return;
    if (lcd) {
        if (m.beep_wait) return;
        start(m.samples[MIX_BEEP + (int)(5 * random01())], .14f * strength, 1, false);
        m.beep_wait = 1120 + (int)(961 * random01());
        return;
    }
    bool note = strength >= .16f && !m.note_wait;      /* the hardest hit going, however gentle the pour */
    /* A small burst allowance, replenished at 130/s. The game sends the hardest first. */
    if (!note && random01() >= (.45f + strength) * clampf(m.credit * .5f, 0, 1)) return;
    m.credit -= 1;
    m.bead = different(8, m.bead);
    int layer = strength < .35f ? 0 : strength < .7f ? 1 : 2;
    float gain = .11f * powf(.12f + strength, 1.3f);
    float db = (random01() - .5f) * .6907755f; /* log gain for +/-3 dB */
    float jitter = 1 + db * (1 + db * (.5f + db / 6));
    start(m.samples[MIX_BEAD + 3*m.bead + layer], gain * jitter, .94f + .12f * random01(), false);
    if (note) {
        start(m.samples[MIX_NOTE + note_index(across)], .28f * powf(.15f + strength, 1.1f), 1, false);
        /* Favour both ends of 34..110 ms, even when ticks quantise the gaps. */
        float x = 2 * random01() - 1;
        float t = 1 - fabsf(x);
        int spread = (int)(608 * (1 - t*t*t));
        m.note_wait = 1152 + (x < 0 ? -spread : spread);
    }
}

/* Save the outgoing side of the join, including any unfinished crossfade.
 * The held voice itself never enters the list of candidates for stealing. */
static void change_rub(float speed)
{
    voice_t *v = &m.rub;
    for (int i = 0; i < JOIN; i++) {
        float old = i < m.join ? m.overlap[JOIN - m.join + i] : 0;
        if (v->pos < v->sound.n) {
            float in = i < m.join ? (JOIN - m.join + i) * (1.f / JOIN) : 1;
            old += read_sample(v) * v->gain * in;
        }
        m.overlap[i] = old * (1 - i * (1.f / JOIN));
    }
    m.join = JOIN;
    *v = (voice_t){0};
    if (speed > 0) {
        m.recording = different(6, m.recording);
        v->sound = m.samples[MIX_RUB + m.recording];
        v->step = .9f + .22f * speed;
        v->gain = m.level;
    }
}

void mixer_rub(float speed)
{
    if (!m.have_rubs) return;
    m.news = speed > 0 ? 960 : 0;
    if (speed == m.speed) return;
    if (speed == 0) {
        change_rub(0);
        m.release = 640;
        m.slowed = false;
    } else {
        m.level = powf(speed, .6f);
        /* The input has no direction. A reversal between ticks shows up as a dip. */
        if (m.speed > .45f && speed <= .2f) m.slowed = true;
        if (!m.speed || (m.slowed && speed > .35f)) {
            if (m.count == VOICES) steal(false);
            change_rub(speed);
            m.slowed = false;
        }
        m.release = 0;
        m.rub.step = .9f + .22f * speed;
        m.change = (m.level - m.rub.gain) * (1.f / FRAME);
    }
    m.speed = speed;
}

static float rubbing(void)
{
    voice_t *v = &m.rub;
    if (m.speed && !m.join && v->pos + JOIN * v->step >= v->sound.n)
        change_rub(m.speed);
    float value = 0;
    if (v->pos < v->sound.n) {
        value = read_sample(v) * v->gain;
        if (v->gain != m.level) {
            v->gain += m.change;
            if ((m.change > 0 && v->gain > m.level) || (m.change < 0 && v->gain < m.level))
                v->gain = m.level;
        }
    }
    if (m.join) {
        int i = JOIN - m.join--;
        value = m.overlap[i] + value * (i * (1.f / JOIN));
    }
    return value;
}

static float room(float input)
{
    int w = m.room.write;
    float early = .22f * m.room.early[(w + 256 - 59) & 255]
                + .15f * m.room.early[(w + 256 - 98) & 255]
                + .10f * m.room.early[(w + 256 - 157) & 255];
    m.room.early[w] = input;
    m.room.write = (w + 1) & 255;
    /* Two damped loops, each down 60 dB in about 110 ms. */
    float a = m.room.a[m.room.i], b = m.room.b[m.room.j];
    m.room.low_a += .65f * (a - m.room.low_a);
    m.room.low_b += .65f * (b - m.room.low_b);
    m.room.a[m.room.i] = input + .437f * m.room.low_a;
    m.room.b[m.room.j] = input + .356f * m.room.low_b;
    if (++m.room.i == 211) m.room.i = 0;
    if (++m.room.j == 263) m.room.j = 0;
    return input + early + .08f * (a + b);
}

static int16_t limit(float x)
{
    float over = fabsf(x) - 16384;
    if (over <= 0) return (int16_t)x;
    float soft = 32767 - (16383.f * 16383.f) / (16383 + over);
    return (int16_t)(x < 0 ? -soft : soft);
}

static int elapsed(int wait, int n) { return wait > n ? wait - n : 0; }

bool mixer_render(int16_t *out, int n)
{
    bool playing = m.count || m.speed || m.release || m.room.left || m.fading;
    m.click_wait = elapsed(m.click_wait, n);
    m.note_wait = elapsed(m.note_wait, n);
    m.beep_wait = elapsed(m.beep_wait, n);
    m.hop_wait = elapsed(m.hop_wait, n);
    m.credit = fminf(5, m.credit + n * (130.f / 16000));
    if (!playing) {
        memset(out, 0, n * sizeof *out);
        return false;
    }
    /* Work along one recording at a time to keep reads sequential in mapped flash. */
    while (n > 0) {
        int size = n > FRAME ? FRAME : n;
        float wet[FRAME] = {0}, dry[FRAME] = {0};
        int live = 0;
        for (int j = 0; j < m.count; j++) {
            voice_t *v = &m.voices[j];
            float *mix = v->dry ? dry : wet;
            for (int i = 0; i < size && v->pos < v->sound.n; i++)
                mix[i] += play_sample(v);
            if (v->pos < v->sound.n) {
                if (live != j) m.voices[live] = *v;
                live++;
            }
        }
        m.count = live;
        for (int i = 0; i < size; i++) {
            if (i < m.fading) {
                wet[i] += m.wet_fade[i];
                dry[i] += m.dry_fade[i];
            }
            if (wet[i]) m.release = 0; /* leave the room up for other sounds */
            float input = wet[i];
            if (m.speed || m.join) input += rubbing();
            if (m.speed && --m.news == 0) mixer_rub(0);
            if (input) m.room.left = 3200;
            float sum = dry[i];
            if (m.room.left) {
                float value = room(input);
                if (m.release && m.release < 400) value *= m.release * (1.f / 400);
                /* The sounds that stay as they are go round the limiter too. */
                out[i] = (int16_t)clampf(limit(value) + sum, -32768, 32767);
                if (!--m.room.left) memset(&m.room, 0, sizeof m.room);
            } else {
                out[i] = (int16_t)clampf(sum, -32768, 32767);
            }
            if (m.release && !--m.release) memset(&m.room, 0, sizeof m.room);
        }
        if (m.fading) {
            int used = size < m.fading ? size : m.fading;
            m.fading -= used;
            memmove(m.wet_fade, m.wet_fade + used, m.fading * sizeof(float));
            memmove(m.dry_fade, m.dry_fade + used, m.fading * sizeof(float));
            memset(m.wet_fade + m.fading, 0, used * sizeof(float));
            memset(m.dry_fade + m.fading, 0, used * sizeof(float));
        }
        n -= size;
        out += size;
    }
    return playing;
}
