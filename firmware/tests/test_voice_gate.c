#include "voice_gate.h"
#include "test.h"

enum { FRAME = 160 };
static const int16_t zero[FRAME];
static const float tau = 6.2831853f;
static uint32_t seed = 1;

static float noise(void)
{
    seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
    return (int32_t)seed * (1.f / 2147483648.f);
}

/* A glottal pulse train exciting two damped resonances. */
static int speak(voice_gate_t *gate, float pitch, float level, int frames, bool muted)
{
    float phase = 0, a = 0, b = 0, c = 0, d = 0;
    float f1 = 1.94f * cosf(tau * 610 / 16000), f2 = 1.92f * cosf(tau * 1530 / 16000);
    int heard = 0;
    for (int i = 0; i < frames; i++) {
        int16_t pcm[FRAME];
        for (int j = 0; j < FRAME; j++) {
            float t = (i * FRAME + j) / 16000.f;
            phase += pitch * (1 + .025f * sinf(tau * 3 * t)) / 16000;
            float pulse = phase >= 1;
            phase -= pulse;
            float x = pulse + f1 * a - .97f * .97f * b;
            float y = pulse + f2 * c - .96f * .96f * d;
            b = a; a = x; d = c; c = y;
            float envelope = .6f - .4f * cosf(tau * 4 * t);
            pcm[j] = (int16_t)(level * envelope * (x + y) + 22 * noise());
        }
        if (voice_gate_feed(gate, pcm, muted)) {
            CHECK(!heard);
            heard = i + 1;
        }
    }
    return heard;
}

static void speech_once_within_250_ms(void)
{
    const float pitches[] = {95, 133, 215, 310, 385};
    const float levels[] = {300, 1200, 3800};
    for (int i = 0; i < 5; i++)
        for (int j = 0; j < 3; j++) {
            voice_gate_t gate = {0};
            int first = speak(&gate, pitches[i], levels[j], 200, false);
            CHECK(first >= 12 && first <= 25);
        }
}

static void needs_700_ms_of_quiet(void)
{
    voice_gate_t gate = {0};
    CHECK(speak(&gate, 160, 800, 50, false));
    for (int i = 0; i < 69; i++) CHECK(!voice_gate_feed(&gate, zero, false));
    CHECK(!speak(&gate, 220, 3800, 60, false));
    for (int i = 0; i < 70; i++) CHECK(!voice_gate_feed(&gate, zero, false));
    CHECK(speak(&gate, 200, 800, 25, false));
}

static void speech_over_a_fan(void)
{
    voice_gate_t gate = {0};
    float fan = 0, a = 0, b = 0;
    int heard = 0;
    for (int i = 0; i < 600; i++) {
        int16_t pcm[FRAME];
        for (int j = 0; j < FRAME; j++) {
            float t = (i * FRAME + j) / 16000.f;
            fan = .9f * fan + 100 * noise();
            float motor = 650 * sinf(tau * 137 * t);
            bool speaking = (i >= 300 && i < 400) || i >= 500;
            float call = speaking ? (1 + .65f * sinf(tau * 4 * t)) * 900 : 0;
            float x = ((i * FRAME + j) % 80 == 0) + 1.86f * a - .94f * .94f * b;
            b = a; a = x;
            pcm[j] = (int16_t)(fan + motor + call * x);
        }
        if (voice_gate_feed(&gate, pcm, false)) {
            int elapsed = i + 1 - (300 + heard * 200);
            CHECK(elapsed >= 12 && elapsed <= 25);
            heard++;
        }
    }
    CHECK(heard == 2);
}

static void self_mute_and_tail(void)
{
    voice_gate_t gate = {0};
    CHECK(!speak(&gate, 170, 800, 11, false));
    CHECK(!speak(&gate, 170, 800, 50, true));
    CHECK(!speak(&gate, 170, 800, 40, false));
    int heard = speak(&gate, 170, 800, 25, false);
    CHECK(heard >= 12 && heard <= 25);
}

static void background_and_claps(void)
{
    voice_gate_t gate = {0};
    float fan = 0;
    for (int i = 0; i < 1000; i++) {
        int16_t pcm[FRAME];
        for (int j = 0; j < FRAME; j++) {
            float t = (i * FRAME + j) / 16000.f;
            fan = .87f * fan + 100 * noise();
            float clap = i % 100 < 6 ? 20000 * expf(-.7f * (i % 100)) * noise() : 0;
            pcm[j] = i < 100 ? 0 : i < 300 ? 2500 * noise() : i < 500 ? fan :
                     i < 700 ? fan + 2300 * sinf(tau * 120 * t) + 800 * sinf(tau * 240 * t) :
                     i < 900 ? 2400 * sinf(tau * 327 * t) : clap;
        }
        bool heard = voice_gate_feed(&gate, pcm, false);
        if (heard) printf("Unexpected trigger at %d ms\n", i * 10);
        CHECK(!heard);
    }
    CHECK(speak(&gate, 180, 800, 25, false));
}

static void sounds_and_block_clatter(void)
{
    const char *names[] = {"click0", "click1", "click2", "click3", "knock", "bark",
                           "sneeze", "squeak", "pop", "crunch"};
    const int ms[] = {0, 0, 0, 0, 260, 225, 211, 220, 90, 455};
    voice_gate_t gate = {0};
    int16_t clicks[4][640] = {0};
    size_t total = 0;
    for (int i = 0; i < 10; i++) {
        char path[512];
        snprintf(path, sizeof path, "%s/../../sounds/%s.wav", TEST_DATA, names[i]);
        size_t n;
        uint8_t *wav = slurp(path, &n);
        total += n;
        CHECK(n >= 44 && !memcmp(wav, "RIFF", 4) && !memcmp(wav + 8, "WAVE", 4));
        CHECK(!memcmp(wav + 20, "\1\0\1\0\x80\x3e\0\0", 8));
        CHECK(wav[34] == 16 && !memcmp(wav + 36, "data", 4));
        int samples = ((int)n - 44) / 2, peak = 0;
        const int16_t *pcm = (const int16_t *)(wav + 44);
        if (i < 4) {
            CHECK(samples >= 320 && samples <= 640);
            if (samples <= 640) memcpy(clicks[i], pcm, n - 44);
        } else CHECK(abs(samples - 16 * ms[i]) <= 16);
        for (int j = 0; j < samples; j++)
            if (abs(pcm[j]) > peak) peak = abs(pcm[j]);
        NEAR(peak, 23197, 1);
        for (int j = 0; j < samples; j += FRAME) {
            int16_t frame[FRAME] = {0};
            int count = samples - j < FRAME ? samples - j : FRAME;
            memcpy(frame, pcm + j, count * sizeof *pcm);
            CHECK(!voice_gate_feed(&gate, frame, true));
        }
        for (int j = 0; j < 50; j++) CHECK(!voice_gate_feed(&gate, zero, false));
        free(wav);
    }
    CHECK(total < 600000);
    for (int j = 0; j < 800; j++)
        CHECK(!voice_gate_feed(&gate, clicks[j / 4 % 4] + j % 4 * FRAME, false));
}

int main(void)
{
    RUN(speech_once_within_250_ms);
    RUN(needs_700_ms_of_quiet);
    RUN(self_mute_and_tail);
    RUN(background_and_claps);
    RUN(speech_over_a_fan);
    RUN(sounds_and_block_clatter);
    DONE();
}
