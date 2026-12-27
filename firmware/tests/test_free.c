#include "lebu.h"
#include "lcd.h"
#include "host_jpeg.h"
#include "test.h"
#include "../components/lebu_core/src/lebu_private.h"
#include <sys/wait.h>
#include <unistd.h>

#define TESTS \
    RUN(split_ticks_advance_hair_once_per_draw); \
    RUN(settles_without_a_jump_before_the_fur); \
    RUN(reveal_takes_1_4s); \
    RUN(shake_in_free_reverses_then_launches); \
    RUN(push_released_early_springs_back); \
    RUN(push_past_half_ends_in_pixel); \
    RUN(last_push_frame_equals_pixel_frame); \
    RUN(sleep_after_30s_and_wakes); \
    RUN(voice_tilts_her_head); \
    RUN(every_move_plays_and_ends_where_it_should); \
    RUN(touch_waits_for_the_move_to_end); \
    RUN(sit_swipe_waits_for_lie_to_end); \
    RUN(shake_interrupts_any_move); \
    RUN(moves_wait_for_the_ears_to_hang_still); \
    RUN(presence_wakes_her_for_good); \
    RUN(belly_rub_flops_then_kicks_then_returns); \
    RUN(late_pictures_never_blank_her); \
    RUN(a_late_move_picture_holds_the_last_one); \
    RUN(a_treat_is_one_clean_crunch); \
    RUN(shake_at_any_moment_recovers);

static const int frames[] = {0,18,6,6,18,16,12,24,32,18,26,12,32};      /* as far as M_CURL: this pack has no M_SHAKE */
static const lebu_input_t still = {.motion.gravity.y = -1, .motion.still = true};
static const lebu_input_t shake = {.motion = {.gravity.y = -1, .shake = 1, .shaking = true, .swing = {2,1,0}}};
static const lebu_input_t hold = {.motion.gravity.y = -1, .touch = {true, 240, 370}};
static const lebu_input_t call = {.motion.gravity.y = -1, .voice = true};
static const struct { const char *name; int ticks; lebu_input_t in; } wake[] = {
    {"tap", 5, {.motion.gravity.y = -1, .touch = {true, 240, 370}}},
    {"voice", 1, {.motion.gravity.y = -1, .voice = true}},
    {"a real tip", 30, {.motion = {.gravity = {.67f, -.74f, 0}, .tilt.x = 1}}},
};

static uint8_t *pack;
static size_t bytes, used;
static _Alignas(64) uint8_t arena[4 << 20];
static uint16_t screen[480*480];
static lebu_t *pet;
static lebu_info_t info;
static int decoded;

static void *alloc_test(size_t n, bool fast)
{
    (void)fast;
    size_t at = used;
    used += (n + 63) & ~(size_t)63;
    if (used > sizeof arena) abort();
    return arena + at;
}

/* Body, lean, full clips and holds are 48x64. Tag only these, never eyes or tails. */
static bool tag_body(void *ctx, const pak_item_t *it, uint16_t *rgb, uint8_t *a)
{
    fake_jpeg(ctx, it, rgb, a);
    if (it->w == 48 && it->h == 64)
        for (int p = 0; p < it->w*it->h; p++) rgb[p] = 0xf81f;
    if (it->flags & PAK_HEAD_ONLY)
        for (int p = 0; p < it->w*it->h; p++) rgb[p] = 0x07ff;
    return true;
}

static void reset(bool threaded)
{
    used = decoded = 0;
    lebu_cfg_t cfg = {.cache_bytes = 256 * 1024, .seed = 37, .alloc = alloc_test,
                      .jpeg = tag_body, .jpeg_ctx = &decoded, .threaded = threaded};
    pet = lebu_create(&cfg, pack, bytes);
    if (!pet) abort();
    info = lebu_info(pet);
}

static void step(lebu_input_t in, float dt)
{
    lebu_tick(pet, &in, dt);
    info = lebu_info(pet);
}

static void ticks(int n, lebu_input_t in)
{
    while (n--) step(in, 1.f/60);
}

static void furry(void)
{
    reset(false);
    lebu_jump(pet, LEBU_FREE);
    ticks(1, still);
    CHECK(info.state == LEBU_FREE && info.reveal == 1);
}

static int dispatches;
static void reverse_halves(void (*fn)(void *, int), void *ctx)
{
    dispatches++;
    fn(ctx, 1);
    fn(ctx, 0);
}

static void split_ticks_advance_hair_once_per_draw(void)
{
    used = decoded = 0;
    lebu_cfg_t cfg = {.cache_bytes = 256 * 1024, .seed = 37, .alloc = alloc_test,
                      .jpeg = tag_body, .jpeg_ctx = &decoded, .both = reverse_halves};
    pet = lebu_create(&cfg, pack, bytes);
    CHECK(pet);
    lebu_jump(pet, LEBU_FREE);
    lebu_input_t in = still;
    in.touch = (touch_t){true, 200, 170};
    step(in, .025f);
    lebu_draw(pet, screen);
    in.touch.x = 240;
    step(in, .025f);
    dispatches = 0;
    step(in, .025f);
    CHECK(!dispatches);
    NEAR(pet->hair_dt, .05f, .00001f);
    lebu_draw(pet, screen);
    CHECK(pet->hair_dt == 0 && lebu_info(pet).hair_lines > 0);
    CHECK(dispatches >= 3);    /* springs, paths, then the two bands */
    static uint16_t first[480*480];
    memcpy(first, screen, sizeof first);
    lebu_draw(pet, screen);
    CHECK(!memcmp(first, screen, sizeof first));
    /* The demo can supply a different finger position on each catch-up tick. */
    dispatches = 0;
    in.touch.x = 245;
    step(in, .025f);
    in.touch.x = 255;
    step(in, .025f);
    CHECK(!dispatches);
    lebu_draw(pet, screen);
    CHECK(dispatches == 4);    /* one brush search, springs, paths, bands */
    ticks(180, still);
    lebu_draw(pet, screen);
    CHECK(!lebu_info(pet).hair_lines);
}

static void settles_without_a_jump_before_the_fur(void)
{
    reset(false);
    ticks(1, shake);
    for (int f = 0; f < 420 && info.state == LEBU_SPILL; f++) ticks(1, still);
    CHECK(info.state == LEBU_BLOCKS);
    /* The last thing she does before turning to fur is stand still, exactly where the fur will be. */
    enum { TAIL = 24 };
    static uint16_t before[TAIL][480*480];
    int f = 0;
    for (; info.state == LEBU_BLOCKS && f < 420; f++) {
        ticks(1, still);
        memset(before[f % TAIL], 0, sizeof *before);
        lebu_draw(pet, before[f % TAIL]);
    }
    CHECK(info.state == LEBU_FREE && f > TAIL);
    /* No step on the way to standing still may be bigger than the one before it, the final one onto the exact pose included. */
    int moved[8];
    for (int k = 0; k < 8; k++) {
        const uint16_t *a = before[(f + TAIL - 3 - k) % TAIL], *b = before[(f + TAIL - 2 - k) % TAIL];
        moved[k] = 0;
        for (int p = 0; p < 480*480; p++) moved[k] += abs((a[p] >> 5 & 63) - (b[p] >> 5 & 63)) > 12;
    }
    printf("changing pixels, last eight frames: %d %d %d %d %d %d %d %d\n", moved[7], moved[6], moved[5], moved[4], moved[3], moved[2], moved[1], moved[0]);
    CHECK(moved[0] < 4500);
}

static void reveal_takes_1_4s(void)
{
    reset(false);
    ticks(1, shake);
    for (int f = 0; f < 800 && info.state != LEBU_FREE; f++) ticks(1, still);
    CHECK(info.state == LEBU_FREE && info.reveal <= .02f);
    int f = 0;
    while (info.reveal < 1 && f < 100) {
        float before = info.reveal;
        ticks(1, still);
        CHECK(info.reveal > before && info.reveal <= 1);
        f++;
    }
    NEAR(f/60.f, 1.4f, .05f);
}

static void shake_in_free_reverses_then_launches(void)
{
    furry();
    for (int f = 0; f < 30; f++) {
        float r = info.reveal;
        ticks(1, shake);
        if (info.state == LEBU_BLOCKS) {
            NEAR((f+1)/60.f, .3f, .05f);
            break;
        }
        CHECK(info.reveal < r);
    }
    CHECK(info.state == LEBU_BLOCKS);
    bool impact = false;
    for (int f = 0; f < 150; f++) {
        ticks(1, f < 15 ? shake : still);
        lebu_event_t e;
        while (lebu_event(pet, &e)) impact |= e.id == EV_KNOCK && e.strength > 0;
    }
    CHECK(impact);
}

static void push_released_early_springs_back(void)
{
    furry();
    ticks(17, hold);
    CHECK(info.push == 0);
    ticks(20, hold);
    CHECK(info.push > 0 && info.push < .5f);
    ticks(25, still);
    CHECK(info.push == 0 && info.state == LEBU_FREE && info.reveal == 1);
}

static void push_past_half_ends_in_pixel(void)
{
    furry();
    ticks(55, hold);
    CHECK(info.push > .5f && info.push < 1);
    ticks(30, still);
    CHECK(info.state == LEBU_PIXEL && info.place == GP_PIXEL);
}

static void last_push_frame_equals_pixel_frame(void)
{
    static uint16_t last[480*480], empty[480*480], ref[480*480];
    furry();
    float push = 0;
    for (int f = 0; f < 90 && info.state == LEBU_FREE; f++) {
        if (info.push > .9f) {
            push = info.push;
            lebu_draw(pet, last);
        }
        ticks(1, hold);
    }
    CHECK(push > .95f && info.state == LEBU_PIXEL);
    lebu_draw(pet, screen);
    /* Use an empty LCD and the arrival pose to locate shadows, independently
       of either frame under test. The first pixel frame blinks. */
    lcd_draw(&(surf_t){empty,480,480,0,480}, &(lcd_view_t){0});
    lcd_draw(&(surf_t){ref,480,480,0,480}, &(lcd_view_t){.pet=true, .hearts=lebu_care(pet)->hearts, .pop=1, .joy=1, .t=info.t});
    int ink = 0, background = 0, bad = 0;
    for (int y = 84; y < 396; y++) for (int x = 84; x < 396; x++) {
        int p = y*480+x;
        if (y >= 98 && y < 130 && (x < 242 || x >= 296)) continue;
        if (y >= 202 && y < 234 && ((x >= 184 && x < 216) || (x >= 264 && x < 296))) continue;
        if (x >= 312 && y >= 290 && y < 330) continue;
        float gloss = (x-84 + 1.25f*(y-84))/(312*2.05f);
        if (gloss >= .295f && gloss <= .505f) continue;
        if (ref[p] == rgb565(36,42,28)) ink++;
        else if (ref[p] == empty[p] && empty[p]) background++;
        else continue;
        int a = last[p], b = screen[p];
        if (abs((a>>11)-(b>>11)) > 2 || abs(((a>>5)&63)-((b>>5)&63)) > 2 ||
            abs((a&31)-(b&31)) > 2) {
            if (!bad) printf("push (%d,%d) %04x vs pixel %04x\n", x,y,a,b);
            bad++;
        }
    }
    printf("push comparison: %d ink, %d background, %d mismatches\n", ink, background, bad);
    CHECK(ink > 10000 && background > 20000);
    CHECK(bad == 0);
}

static void play(move_t m)
{
    furry();
    if (m == M_RUB) {
        lebu_play(pet, M_FLOP);
        for (int f = 0; f < 110 && info.place != GP_BACK; f++) ticks(1, still);
        CHECK(info.place == GP_BACK);
    }
    lebu_play(pet, m);
    info = lebu_info(pet);
    /* Allow the quarter-second turn to face front before clip frame zero. */
    for (int f = 0; f < 18 && info.move != m; f++) ticks(1, still);
    CHECK(info.move == m && info.frame == 0);
}

static void every_move_plays_and_ends_where_it_should(void)
{
    for (move_t m = M_TILT; m <= M_CURL; m++) {
        play(m);
        int f = 0, last = -1;
        while (info.move == m && f < 180) {
            CHECK(info.frame == last || info.frame == last+1);
            last = info.frame;
            ticks(1, still);
            f++;
        }
        gesture_place_t end = m == M_LIE ? GP_LIE : m == M_FLOP || m == M_RUB ? GP_BACK :
                              m == M_CURL ? GP_CURL : GP_SIT;
        if (last != frames[m]-1 || info.place != end)
            printf("move %d last frame %d, ended at %d\n", m, last, info.place);
        CHECK(last == frames[m]-1);
        NEAR(f, frames[m]*3, 2);
        CHECK(info.move == M_NONE && info.place == end);
    }
}

static void touch_waits_for_the_move_to_end(void)
{
    play(M_SPIN);
    lebu_input_t tap = still;
    tap.touch = (touch_t){true,240,240};
    ticks(4, tap);
    ticks(8, still);
    tap.touch = (touch_t){true,270,455};
    ticks(4, tap);
    int last = -1;
    for (int f = 16; f < 110; f++) {
        CHECK(info.move != M_SNEEZE);
        if (info.move != M_SPIN) break;
        last = info.frame;
        ticks(1, still);
    }
    CHECK(last == frames[M_SPIN]-1);
    for (int f = 0; f < 10 && info.move == M_NONE; f++) ticks(1, still);
    CHECK(info.move == M_PAW);
    ticks(80, still);
    CHECK(info.move == M_NONE);
}

static void sit_swipe_waits_for_lie_to_end(void)
{
    play(M_LIE);
    lebu_input_t swipe = still;
    for (int f = 0; f < 12; f++) {
        swipe.touch = (touch_t){true, 36, 340-12*f};
        ticks(1, swipe);
    }
    ticks(10, still);
    CHECK(info.move == M_LIE);
    ticks(130, still);
    CHECK(info.place == GP_SIT && info.move == M_NONE);
}

static void shake_interrupts_any_move(void)
{
    for (move_t m = M_TILT; m <= M_CURL; m++) {
        play(m);
        ticks(frames[m]*3/2, still);
        CHECK(info.move == m);
        ticks(1, shake);
        ticks(20, still);
        CHECK(info.state == LEBU_BLOCKS && info.move == M_NONE);
    }
}

static void sleep_after_30s_and_wakes(void)
{
    for (size_t j = 0; j < sizeof wake / sizeof *wake; j++) {
        furry();
        int f = 1;
        while (info.move != M_CURL && f < 33*60) { ticks(1, still); f++; }
        CHECK(f >= 30*60-1 && f <= 30*60+18);
        ticks(120, still);
        CHECK(info.place == GP_CURL && info.move == M_NONE);
        ticks(wake[j].ticks, wake[j].in);
        ticks(120, still);
        CHECK(info.place == GP_SIT);
    }
}

static void voice_tilts_her_head(void)
{
    furry();
    ticks(1, call);
    ticks(21, still);
    CHECK(info.move == M_TILT && info.frame > 0);
}

/* Stroking turns her to face front, so a move could start at once, over ears still swinging. */
static void moves_wait_for_the_ears_to_hang_still(void)
{
    furry();
    ticks(20, still);
    lebu_input_t in = still;
    for (int f = 0; f < 40; f++) { in.touch = (touch_t){true, 240 + 40*sinf(f*.4f), 200}; ticks(1, in); }
    ticks(3, still);
    lebu_play(pet, M_TILT);
    int f = 0;
    for (; f < 18 && info.move != M_TILT; f++) ticks(1, still);
    CHECK(info.move == M_TILT && f >= 6);
}

static void presence_wakes_her_for_good(void)
{
    furry();
    ticks(65*60, still);
    CHECK(info.place == GP_CURL && info.move == M_NONE);
    lebu_input_t near = still;
    near.presence = true;
    ticks(1, near);
    ticks(20*60, still);
    CHECK(info.place == GP_SIT);
}

static void belly_rub_flops_then_kicks_then_returns(void)
{
    furry();
    bool flop = false, back = false, kick = false;
    for (int f = 0; f < 240; f++) {
        lebu_input_t rub = hold;
        rub.touch.y = 348 + 42*sinf(f*.24f);
        ticks(1, rub);
        flop |= info.move == M_FLOP;
        back |= flop && info.place == GP_BACK;
        kick |= back && info.move == M_RUB && info.frame > 0;
        if (kick) break;
    }
    CHECK(flop && back);
    CHECK(kick);
    ticks(6*60, still);
    CHECK(info.place == GP_SIT && info.move == M_NONE);
}

static void late_pictures_never_blank_her(void)
{
    reset(true);
    int shown = 0, last_decode = -6;
    for (int f = 0; f < 2050; f++) {
        lebu_input_t in = f ? still : shake;
        if (f >= 1100) {
            in.motion.tilt = (vec2){sinf(f*.095f), cosf(f*.049f)};
            if (f == 1185) in.voice = true;
            if (f == 1320) lebu_play(pet, M_SPIN);
            if (f == 1550) lebu_play(pet, M_LIE);
            if (f > 1750 && f < 1850) in.touch = (touch_t){true, 240+90*sinf(f*.1f), 375};
        }
        int before = decoded;
        step(in, .01f);
        CHECK(decoded == before);
        if (f-last_decode >= 6 && lebu_work(pet)) last_decode = f;
        CHECK(decoded-before <= 1);
        if (info.state != LEBU_FREE || info.reveal < 1) continue;
        memset(screen, 0, sizeof screen);
        lebu_draw(pet, screen);
        bool body = false;
        for (int p = 0; p < 480*480; p++) if (screen[p] == 0xf81f) { body = true; break; }
        if (!body && !t_here) printf("no body at %.2f s, move %d frame %d\n", f*.01, info.move, info.frame);
        CHECK(body);
        shown++;
    }
    printf("shown %d, decoded %d\n", shown, decoded);
    CHECK(shown > 800 && decoded > 10 && decoded <= 342);     /* at most one every six ticks */
}

/* A head move is a patch over her resting picture. Without the patch she would snap back to rest for a moment. */
static void a_late_move_picture_holds_the_last_one(void)
{
    static uint16_t seen[480*480];
    reset(true);        /* a treat, because a sneeze mists the colours counted here */
    lebu_jump(pet, LEBU_FREE);
    for (int f = 0; f < 60; f++) { ticks(1, still); while (lebu_work(pet)) { } }
    lebu_play(pet, M_TREAT);
    for (int f = 0; f < 60 && !(info.move == M_TREAT && info.frame == 6); f++) { ticks(1, still); if (info.frame < 5) while (lebu_work(pet)) { } }
    CHECK(info.move == M_TREAT && info.frame == 6);
    /* Nothing more is decoded. Prefetched pictures run out, then the last one has to stay. */
    int late = info.missing, patches = 0, n = 0;
    for (int f = 0; f < 20 && info.move == M_TREAT; f++) {
        ticks(1, still);
        memset(seen, 0, sizeof seen);
        lebu_draw(pet, seen);
        int c = 0;
        for (int p = 0; p < 480*480; p++) c += seen[p] == 0x07ff;
        patches += c > 0; n++;
    }
    CHECK(info.missing > late);
    CHECK(n == 20 && patches == n);
}

static void a_treat_is_one_clean_crunch(void)
{
    play(M_TREAT);
    lebu_event_t e;
    int crunch = 0, other = 0;
    while (info.move == M_TREAT) {
        ticks(1, still);
        while (lebu_event(pet, &e)) if (e.id == EV_CRUNCH) crunch++; else other++;
    }
    CHECK(crunch == 1 && other == 0);
}

static void recover(void)
{
    for (int f = 0; f < 280; f++) {
        step(f ? still : shake, .05f);
        CHECK(isfinite(info.t) && isfinite(info.reveal) && isfinite(info.push));
        memset(screen, 0, sizeof screen);
        lebu_draw(pet, screen);
        int p = 0;
        while (p < 480*480 && !screen[p]) p++;
        CHECK(p < 480*480);
        if (info.state == LEBU_PIXEL ||
            (info.state == LEBU_FREE && info.reveal == 1 && info.push == 0)) return;
    }
    CHECK(false);
}

enum { WORKERS = 6 };

static void sweep(int worker)
{
    /* Independently replay each prefix so a previous interruption cannot
       change the state in which the next shake is delivered. */
    enum { SPILL, TUMBLE, PUSH };
    for (int j = SPILL; j <= PUSH; j++) {
        int delay;
        for (delay = worker; delay < 280; delay += WORKERS) {
            if (j == SPILL) {
                reset(false);
                step(shake, .05f);
            } else furry();
            for (int f = 0; f < delay; f++)
                step(j == PUSH ? hold : j == TUMBLE && f == 0 ? shake : still, .05f);
            if (delay && (info.state == LEBU_PIXEL ||
                (j != PUSH && info.state == LEBU_FREE && info.reveal == 1))) break;
            recover();
        }
        /* The quiet opening now reaches fur by 2.6 s, then reveals it over 1.4 s. */
        CHECK(delay < 280 && delay > (j == SPILL ? 60 : j == TUMBLE ? 35 : 20));
    }
    for (move_t m = M_TILT; m <= M_CURL; m++) {
        for (int delay = worker; delay < frames[m]; delay += WORKERS) {
            play(m);
            for (int f = 0; f < delay; f++) step(still, .05f);
            CHECK(info.move == m);
            recover();
        }
    }
}

static void shake_at_any_moment_recovers(void)
{
    /* Each replay owns its pet, arena and framebuffer. Split the 50 ms offsets
       across processes to draw every recovery frame within the time budget. */
    pid_t children[WORKERS];
    fflush(stdout);
    for (int j = 0; j < WORKERS; j++) {
        children[j] = fork();
        if (children[j] == 0) {
            t_here = 0;
            sweep(j);
            fflush(stdout);
            _exit(t_here != 0);
        }
        CHECK(children[j] > 0);
    }
    for (int j = 0; j < WORKERS; j++) if (children[j] > 0) {
        int status;
        CHECK(waitpid(children[j], &status, 0) == children[j] && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    }
}

int main(void)
{
    pack = slurp(TEST_DATA "/states.pak", &bytes);
    TESTS
    free(pack);
    DONE();
}
