#include "mixer.h"
#include "test.h"

static void gain_pitch_and_end_of_sample(void)
{
    const int16_t wave[] = {0, 200, 400, 600};
    int16_t out[10];
    mixer_reset();
    CHECK(mixer_play(wave, 4, .5f, .5f, false));
    CHECK(mixer_play(wave, 4, 1, 2, false));
    CHECK(mixer_render(out, 3));
    CHECK(mixer_render(out + 3, 5));
    CHECK(!mixer_render(out + 8, 2));
    const int16_t want[] = {0, 450, 100, 150, 200, 250, 300, 150, 0, 0};
    CHECK(!memcmp(out, want, sizeof want));
}

static void saturates_after_summing(void)
{
    const int16_t a[] = {30000, -30000, 30000}, b[] = {0, 0, -30000};
    int16_t out[3];
    mixer_reset();
    mixer_play(a, 3, 1, 1, false);
    mixer_play(a, 3, 1, 1, false);
    mixer_play(b, 3, 1, 1, false);
    mixer_render(out, 3);
    CHECK(out[0] == 32767 && out[1] == -32768 && out[2] == 30000);
}

static void steals_oldest_of_quietest(void)
{
    const int16_t samples[] = {100, 200, 300, 400, 500, 600, 700};
    int16_t out[1];
    mixer_reset();
    for (int i = 0; i < 7; i++)
        mixer_play(samples + i, 1, i == 1 || i == 3 ? .5f : 1, 1, false);
    mixer_render(out, 1);
    CHECK(out[0] == 100 + 300 + 200 + 500 + 600 + 700);
}

static void click_limit_follows_rendered_samples(void)
{
    const int16_t tap = 1;
    int16_t out[1];
    mixer_reset();
    for (int i = 0; i < 32000; i++) {
        CHECK(mixer_play(&tap, 1, 1, 1, true) == (i % 640 == 0));
        CHECK(mixer_play(&tap, 1, 1, 1, false));
        mixer_render(out, 1);
        CHECK(out[0] == 1 + (i % 640 == 0));
    }
}

static void untouched_sounds_are_untouched(void)
{
    int16_t wave[4][160], out[160];
    for (int j = 0; j < 4; j++)
        for (int i = 0; i < 160; i++) wave[j][i] = (int16_t)((i * 7919 + j * 3701) % 65536 - 32768);
    const int order[] = {0, 2, 1, 3};
    for (int id = EV_CLICK; id <= EV_CRUNCH; id++) {
        if (id == EV_THUMP) continue;
        mixer_reset();
        mixer_set(id, wave[0], 160);
        for (int j = 1; j < 4; j++) mixer_set(MIX_CLICK1 + j - 1, wave[j], 160);
        for (int j = 0; j < 4; j++) {
            float strength = 1.f - .13f * j, gain = strength;
            if (id == EV_CLICK) gain *= .48f;
            mixer_event((lebu_event_t){id, strength});
            CHECK(mixer_render(out, 160));
            for (int i = 0; i < 160; i++) {
                float a = wave[id == EV_CLICK ? order[j] : 0][i];
                CHECK(out[i] == (int16_t)(gain * a));
            }
            for (int f = 0; f < 3; f++) {
                CHECK(!mixer_render(out, 160));
                for (int i = 0; i < 160; i++) CHECK(!out[i]);
            }
        }
    }
}

static void never_over_full_scale(void)
{
    int16_t wave[160], out[160];
    for (int sign = -1; sign <= 1; sign += 2) {
        mixer_reset();
        for (int i = 0; i < 160; i++) wave[i] = sign * 32767;
        mixer_set(EV_HEAP, wave, 160);
        for (int i = 0; i < 28; i++) mixer_event((lebu_event_t){EV_HEAP, 1});
        CHECK(mixer_render(out, 160));
        for (int i = 32; i < 128; i++) CHECK(sign * out[i] > 30000 && sign * out[i] < 32767);
        mixer_reset();
        mixer_set(EV_HEAP, wave, 160);
        mixer_event((lebu_event_t){EV_HEAP, .75f});
        mixer_render(out, 160);
        CHECK(sign * out[40] > 16384 && sign * out[40] < 24575);
    }
}

/* A 500-unit step inside each recording, with much larger non-zero ends. */
static void no_clicks(void)
{
    int16_t wave[1200], out[160];
    for (int i = 0; i < 1200; i++) wave[i] = 6000 + (i == 800 ? 500 : 0);
    mixer_reset();
    mixer_set(EV_UP, wave, 1200);
    static const int16_t zero[1200];
    mixer_set(EV_PAD, zero, 1200);
    for (int i = 0; i < 6; i++) mixer_set(MIX_RUB + i, wave, 1200);
    int last = 0;
    for (int f = 0; f < 24; f++) {
        if (f == 0) mixer_event((lebu_event_t){EV_UP, 1});
        if (f == 2) {
            for (int i = 0; i < 27; i++) mixer_event((lebu_event_t){EV_PAD, 1});
            mixer_event((lebu_event_t){EV_PAD, 1});
        }
        if (f >= 6) mixer_rub(f < 18 ? 1 : 0);
        mixer_render(out, 160);
        if (f == 0 || f == 9 || f == 14) CHECK(out[100] > 4500);
        for (int i = 0; i < 160; i++) {
            CHECK(abs(out[i] - last) <= 500);
            last = out[i];
        }
    }
}

static void quietest_now_and_held(void)
{
    int16_t wave[3200], zero[3200] = {0}, out[160];
    for (int i = 0; i < 3200; i++) wave[i] = 5000;
    mixer_reset();
    mixer_set(EV_UP, wave, 1600);
    mixer_set(EV_PAD, zero, 3200);
    mixer_event((lebu_event_t){EV_UP, 1});
    for (int i = 0; i < 9; i++) mixer_render(out, 160);
    for (int i = 0; i < 27; i++) mixer_event((lebu_event_t){EV_PAD, .2f});
    mixer_render(out, 16);
    CHECK(out[15] > 5000); /* All 28 still fit. */
    mixer_event((lebu_event_t){EV_PAD, 1});
    mixer_render(out, 64);
    CHECK(out[0] > 5000 && out[40] < 4000);
    for (int i = 1; i < 64; i++) CHECK(abs(out[i] - out[i - 1]) < 200);

    mixer_reset();
    mixer_set(EV_PAD, zero, 3200);
    for (int i = 0; i < 6; i++) mixer_set(MIX_RUB + i, wave, 3200);
    for (int f = 0; f < 6; f++) {
        mixer_rub(.1f);
        for (int i = 0; i < 28; i++) mixer_event((lebu_event_t){EV_PAD, 1});
        mixer_render(out, 160);
    }
    CHECK(out[100] > 900);
}

static void silence_is_silence(void)
{
    int16_t wave[128] = {0}, out[160];
    wave[40] = 10000;
    mixer_reset();
    mixer_set(EV_LAST, wave, 128);
    mixer_event((lebu_event_t){EV_LAST, 1});
    CHECK(mixer_render(out, 160));
    CHECK(out[40] == 10000);
    NEAR(out[99], 2200, 1);
    NEAR(out[138], 1500, 1);
    CHECK(mixer_render(out, 160));
    NEAR(out[37], 1000, 1);
    for (int f = 2; f < 60; f++) mixer_render(out, 160);
    CHECK(!mixer_render(out, 160));
    for (int i = 0; i < 160; i++) CHECK(out[i] == 0);
    mixer_event((lebu_event_t){EV_THUMP, 1});
    mixer_event((lebu_event_t){EV_HOP, 1}); /* absent */
    CHECK(!mixer_render(out, 160));
}

/* Encode a sample's identity in the position of a pulse, before the first reflection. */
static void beads_never_repeat(void)
{
    /* Leave the full +/-6% pitch range between neighbouring markers. */
    const int mark[] = {11, 14, 18, 22, 27, 33, 41, 51};
    int16_t bead[8][100] = {{0}}, out[160];
    mixer_reset();
    for (int i = 0; i < 8; i++) {
        bead[i][mark[i]] = 30000;
        mixer_set(MIX_BEAD + 3*i + 2, bead[i], 100);
    }
    int last = -1, seen = 0, played = 0;
    for (int j = 0; j < 200; j++) {
        mixer_grain(1, 0, false);
        mixer_render(out, 160);
        int peak = 0;
        for (int i = 1; i < 60; i++) if (out[i] > out[peak]) peak = i;
        if (out[peak] < 300) continue;
        int id = 0;
        while (id < 7 && 2*peak > mark[id] + mark[id+1]) id++;
        CHECK(abs(peak - mark[id]) <= 4);
        CHECK(id >= 0 && id < 8 && id != last);
        if (id >= 0 && id < 8) seen |= 1 << id;
        last = id;
        played++;
    }
    CHECK(played > 150 && seen == 255);
}

static float pour(float across)
{
    int16_t notes[10][100] = {{0}}, out[160];
    mixer_reset();
    for (int i = 0; i < 10; i++) {
        notes[i][32+i] = 30000;
        mixer_set(MIX_NOTE + i, notes[i], 100);
    }
    int recent[3] = {-1,-1,-1}, last = -1, n = 0, sum = 0, squares = 0, indices = 0;
    for (int f = 0; f < 400; f++) {
        for (int j = 0; j < 3; j++) mixer_grain(1, across, false);
        mixer_render(out, 160);
        for (int i = 0; i < 10; i++) if (out[32+i] > 5000) {
            for (int k = 0; k < 3; k++) CHECK(recent[k] != i);
            recent[n % 3] = i;
            if (last >= 0) {
                int gap = (f - last) * 10;
                CHECK(gap >= 34 && gap <= 110);
                sum += gap;
                squares += gap * gap;
            }
            last = f;
            indices += i;
            n++;
        }
    }
    CHECK(n >= 36);
    if (n < 2) return 0;
    float mean = (float)sum / (n - 1);
    CHECK(sqrtf((float)squares / (n - 1) - mean * mean) >= mean / 3);
    return (float)indices / n;
}

static void no_machine_gun(void) { NEAR(pour(0), 4.5, 1); }
static void notes_follow_the_tilt(void) { CHECK(pour(1) - pour(-1) > 3); }

static void rub_then_stop(bool news)
{
    int16_t wave[900], out[160];
    for (int i = 0; i < 900; i++) wave[i] = 6000;
    mixer_reset();
    for (int i = 0; i < 6; i++) mixer_set(MIX_RUB + i, wave, 900);
    for (int f = 0; f < 30; f++) {
        if (f < 15 || news) mixer_rub(f < 15 ? .8f : 0);
        bool playing = mixer_render(out, 160);
        if (f > 1 && f < 15) CHECK(playing && out[100] > 2500);
        if (f >= (news ? 19 : 24)) {
            CHECK(!playing);
            for (int i = 0; i < 160; i++) CHECK(!out[i]);
        }
    }
}

static void rubbing_stops_with_the_finger(void) { rub_then_stop(true); }
static void no_news_stops_the_rub(void) { rub_then_stop(false); }

static void the_lcd_beeps(void)
{
    int16_t beep[100] = {0}, wrong[100] = {0}, out[160];
    beep[36] = 30000;
    wrong[36] = -30000;
    mixer_reset();
    for (int i = 0; i < 5; i++) mixer_set(MIX_BEEP + i, beep, 100);
    for (int i = 0; i < 24; i++) mixer_set(MIX_BEAD + i, wrong, 100);
    for (int i = 0; i < 10; i++) mixer_set(MIX_NOTE + i, wrong, 100);
    int last = -1, count = 0;
    for (int f = 0; f < 200; f++) {
        mixer_grain(1, 1, true);
        mixer_render(out, 160);
        CHECK(out[36] >= 0 && out[36] < 6000);
        if (out[36] < 1000) continue;
        if (last >= 0) CHECK(f - last >= 7 && f - last <= 13);
        last = f;
        count++;
    }
    CHECK(count >= 15);
}

static void missing_samples_leave_the_others_working(void)
{
    int16_t tap[] = {1000}, out[640];
    mixer_reset();
    mixer_set(MIX_CLICK1 + 1, tap, 1);
    mixer_event((lebu_event_t){EV_CLICK, 1}); /* click0 absent */
    CHECK(!mixer_render(out, 640));
    mixer_event((lebu_event_t){EV_CLICK, 1});
    CHECK(mixer_render(out, 640) && out[0] == 480);
    mixer_rub(1);
    CHECK(!mixer_render(out, 160)); /* no recording to suppress the microphone for */
}

static void hops_and_knocks(void)
{
    int16_t wave[240] = {0}, out[3200];
    wave[126] = 10000;
    mixer_reset();
    mixer_set(EV_HOP, wave, 240);
    mixer_event((lebu_event_t){EV_HOP, 1});
    mixer_render(out, 3200);
    CHECK(out[126] == 10000);
    mixer_event((lebu_event_t){EV_HOP, 1});
    mixer_render(out, 3200);
    NEAR(out[100], 10000, 2);
    mixer_set(EV_KNOCK, wave, 240);
    mixer_event((lebu_event_t){EV_KNOCK, .5f});
    mixer_render(out, 3200);
    NEAR(out[126], 5000, 2);
    mixer_event((lebu_event_t){EV_KNOCK, 1});
    mixer_render(out, 3200);
    NEAR(out[140], 10000, 3);
}

static void dense_pour(void)
{
    int16_t wave[120] = {0}, out[160];
    for (int i = 40; i < 80; i++) wave[i] = 2000;
    mixer_reset();
    for (int i = 0; i < 8; i++) mixer_set(MIX_BEAD + 3*i + 2, wave, 120);
    /* Calibrate the area of a single hit, including its reflections, then
     * compare 4 seconds at 400 requests/s with 4 seconds at 100/s. */
    long total[2] = {0};
    for (int k = 0; k < 2; k++) {
        for (int f = 0; f < 420; f++) {
            if (f < 400)
                for (int i = 0; i < (k ? 4 : 1); i++) mixer_grain(1, 0, false);
            mixer_render(out, 160);
            for (int i = 0; i < 160; i++) total[k] += out[i];
        }
    }
    CHECK(total[0] > 0);
    NEAR(100.f * total[1] / total[0], 130, 10);
}

static void fresh_rub_each_time(void)
{
    int16_t rub[6][2000] = {{0}}, out[800];
    mixer_reset();
    for (int i = 0; i < 6; i++) {
        for (int j = 0; j < 4; j++) rub[i][300 + 10*i + j] = 12000;
        mixer_set(MIX_RUB + i, rub[i], 2000);
    }
    int last = -1;
    for (int f = 0; f < 32; f++) {
        mixer_rub(1);
        mixer_render(out, 400);
        int i = 0;
        while (i < 400 && out[i] < 10000) i++;
        int index = (int)((i * 1.12f - 300 + 5) / 10);
        CHECK(index >= 0 && index < 6 && index != last);
        last = index;
        mixer_rub(0);
        mixer_render(out, 800);
    }
}

int main(void)
{
    RUN(gain_pitch_and_end_of_sample);
    RUN(saturates_after_summing);
    RUN(steals_oldest_of_quietest);
    RUN(click_limit_follows_rendered_samples);
    RUN(untouched_sounds_are_untouched);
    RUN(never_over_full_scale);
    RUN(no_clicks);
    RUN(quietest_now_and_held);
    RUN(silence_is_silence);
    RUN(beads_never_repeat);
    RUN(no_machine_gun);
    RUN(notes_follow_the_tilt);
    RUN(rubbing_stops_with_the_finger);
    RUN(no_news_stops_the_rub);
    RUN(the_lcd_beeps);
    RUN(missing_samples_leave_the_others_working);
    RUN(hops_and_knocks);
    RUN(dense_pour);
    RUN(fresh_rub_each_time);
    DONE();
}
