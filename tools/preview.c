/* Plays the app's real C code on a computer with real pictures. Built and run by tools/preview.sh.
 * stdin: lines "TIME COMMAND ARGS", in time order (seconds):
 *   shake S [SECS]: a hand shaking her to and fro for that long, or .5 | tilt X Y | jolt X Y | touch X Y | drag X Y SECS | up | voice | short | long | dark | near | move N | state N | shot NAME | end
 *   hand FILE.csv SECS: from now on a real recording moves the device, from SECS into it | handoff
 *   visit | roll DEGREES SECS: the device turns evenly to that slope, positive when things fall to the right
 *   turn DEGREES SECS: it turns away to the left or right, like a page, so that you are that far to the right of the screen
 * Writes RGB565 frames to stdout at 60 per second, NAME.565 for each shot, sounds.txt for tools/hear.sh, and hand.txt, a line a frame for tools/film.py:
 * slope in degrees | the hand's push along the screen's x and y, in g | finger down, x, y | her state, as in lebu.h | turned away, in degrees */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lebu.h"
#include "mixer.h"
#include "motion.h"
#include "vec.h"
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#include "third_party/stb_image.h"

static bool decode(void *ctx, const pak_item_t *it, uint16_t *rgb, uint8_t *alpha)
{
    (void)ctx;
    int w, h, n;
    uint8_t *c = stbi_load_from_memory(it->rgb, (int)it->rgb_n, &w, &h, &n, 3);
    if (!c || w != it->w || h != it->h) { fprintf(stderr, "bad picture\n"); exit(1); }
    for (int i = 0; i < w * h; i++) rgb[i] = rgb565(c[i * 3], c[i * 3 + 1], c[i * 3 + 2]);
    stbi_image_free(c);
    uint8_t *a = stbi_load_from_memory(it->alpha, (int)it->alpha_n, &w, &h, &n, 1);
    if (!a || w != it->w || h != it->h) { fprintf(stderr, "bad alpha picture\n"); exit(1); }
    memcpy(alpha, a, (size_t)w * h);
    stbi_image_free(a);
    return true;
}
int main(int argc, char **argv)
{
    if (argc < 3) return 2;
    FILE *f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 1; }
    fseek(f, 0, SEEK_END); size_t n = (size_t)ftell(f); rewind(f);
    uint8_t *pak = aligned_alloc(64, (n + 63) & ~63ul);
    if (!pak || fread(pak, 1, n, f) != n) return 1;
    fclose(f);
    lebu_cfg_t cfg = {.cache_bytes = 14 << 20, .seed = argc > 3 ? (uint32_t)atoi(argv[3]) : 7, .jpeg = decode};
    lebu_t *l = lebu_create(&cfg, pak, n);
    if (!l) { fprintf(stderr, "lebu_create failed\n"); return 1; }
    static uint16_t fb[3][480 * 480], shown[480 * 480];
    lebu_input_t in = {.motion = {.gravity = {0, -1, 0}, .still = true}};
    float shake_from = -1, shake_to = -1, shake_g = 0;
    char line[256] = "", cmd[32];
    char path[512];
    snprintf(path, sizeof path, "%s/hand.txt", argv[2]);
    FILE *rolls = fopen(path, "w");
    if (!rolls) { perror(path); return 1; }
    snprintf(path, sizeof path, "%s/sounds.txt", argv[2]);
    FILE *sounds = fopen(path, "w"), *hand = NULL;
    if (!sounds) { perror(path); return 1; }
    motion_t felt;
    int fed = 0;            /* 100 samples a second against 60 frames */
    float slope = 0, turn = 0, target = 0, shown_at = 0;
    int turning = 0;
    float away = 0, aside = 0, away_to = 0;
    int leaving = 0;
    int missing = 0, late = 0, latest = 0;
    float t = 0, at = -1, a = 0, b = 0, c = 0, dx = 0, dy = 0, until = -1;
    int state = -1;
    for (int k = 0;; k++, t = k / 60.f) {
        lebu_input_t now = in;
        for (;;) {
            if (at < 0) { if (!fgets(line, sizeof line, stdin)) goto done; if (sscanf(line, "%f", &at) != 1) { at = -1; continue; } }
            if (at > t) break;
            char name[64] = ""; a = b = c = 0; float skip;
            sscanf(line, "%f %31s", &skip, cmd); sscanf(line, "%f %31s %f %f %f", &skip, cmd, &a, &b, &c); sscanf(line, "%f %31s %63s", &skip, cmd, name);
            at = -1;
            if (!strcmp(cmd, "shake")) { now.motion.shake = a; shake_from = t; shake_to = t + (b > 0 ? b : .5f); shake_g = 1 + 2 * a; }
            else if (!strcmp(cmd, "tilt")) in.motion.tilt = now.motion.tilt = (vec2){a, b};
            else if (!strcmp(cmd, "jolt")) in.motion.jolt = now.motion.jolt = (vec3){a, b, 0};
            else if (!strcmp(cmd, "pour")) { in.motion.gravity = now.motion.gravity = (vec3){a, b, c}; }
            else if (!strcmp(cmd, "touch")) { in.touch = now.touch = (touch_t){true, a, b}; until = -1; }
            else if (!strcmp(cmd, "drag")) { dx = (a - in.touch.x) / (c * 60); dy = (b - in.touch.y) / (c * 60); until = t + c; }
            else if (!strcmp(cmd, "up")) { in.touch.down = now.touch.down = false; until = -1; }
            else if (!strcmp(cmd, "voice")) now.voice = true;
            else if (!strcmp(cmd, "short")) now.ai_short = true;
            else if (!strcmp(cmd, "long")) now.ai_long = true;
            else if (!strcmp(cmd, "near")) now.presence = true;
            else if (!strcmp(cmd, "dark")) in.dark = now.dark = a;
            else if (!strcmp(cmd, "move")) lebu_play(l, (move_t)a);
            else if (!strcmp(cmd, "state")) lebu_jump(l, (lebu_state_t)a);
            else if (!strcmp(cmd, "shot")) { char p[512]; snprintf(p, sizeof p, "%s/%s.565", argv[2], name); FILE *o = fopen(p, "wb"); fwrite(shown, 2, 480 * 480, o); fclose(o); }
            else if (!strcmp(cmd, "visit")) lebu_visit(l);
            else if (!strcmp(cmd, "hand")) {
                float from = 0, first = -1;
                char row[128];
                sscanf(line, "%f %31s %63s %f", &skip, cmd, name, &from);
                if (!(hand = fopen(name, "r"))) { perror(name); return 1; }
                motion_init(&felt);
                fed = 0;
                while (first < from - .011f && fgets(row, sizeof row, hand)) sscanf(row, "%f", &first);
            }
            else if (!strcmp(cmd, "handoff")) { if (hand) fclose(hand); hand = NULL; in.motion = now.motion = (motion_out_t){.gravity = {0, -1, 0}, .still = true}; }
            else if (!strcmp(cmd, "roll")) {
                turning = (int)lroundf(fmaxf(1, b * 60));
                target = a;
                turn = (target - slope) / turning;
            }
            else if (!strcmp(cmd, "turn")) {
                leaving = (int)lroundf(fmaxf(1, b * 60));
                away_to = a;
                aside = (away_to - away) / leaving;
                in.motion.tracked = now.motion.tracked = true;
            }
            else if (!strcmp(cmd, "end")) goto done;
        }
        if (hand) {
            float skip;
            vec3 g, w;
            fed += 100;
            for (; fed >= 60; fed -= 60)
                if (fscanf(hand, "%f,%f,%f,%f,%f,%f,%f", &skip, &g.x, &g.y, &g.z, &w.x, &w.y, &w.z) == 7) motion_feed(&felt, g, w, .01f);
            now.motion = motion_read(&felt);
        }
        if (until > t) { in.touch.x += dx; in.touch.y += dy; now.touch = in.touch; }
        if (turning > 0) {
            slope = --turning ? slope + turn : target;
            in.motion.gravity = now.motion.gravity = v3(sinf(slope * RAD), -cosf(slope * RAD), 0);
            in.motion.tilt.x = now.motion.tilt.x = clampf(slope / MOTION_FULL_TILT_DEG, -1, 1);
        }
        if (leaving > 0) {
            away = --leaving ? away + aside : away_to;
            in.motion.you.x = now.motion.you.x = away;
        }
        if (!hand && t < shake_to) {            /* five strokes a second */
            const int stroke = (int)((t - shake_from) * 5 + .001f), before = (int)((t - shake_from) * 5 + .001f - 5 / 60.f);
            const vec3 push = v3(stroke & 1 ? -shake_g : shake_g, stroke & 2 ? -.6f * shake_g : .6f * shake_g, 0);
            now.motion.shaking = true;
            now.motion.jolt = v3_scale(push, .5f);
            if (stroke != before || t <= shake_from) now.motion.swing = push;
            if (stroke != before && !(stroke % 3)) now.motion.shake = fmaxf(now.motion.shake, .5f);
        }
        if (!hand) now.motion.still = turning <= 0 && !now.motion.shaking && !now.motion.jolt.x && !now.motion.jolt.y;
        lebu_tick(l, &now, 1 / 60.f);
        lebu_event_t e;
        while (lebu_event(l, &e)) fprintf(sounds, "%.4f event %s %.3f\n", t, e.id == EV_THUMP ? "thump" : mixer_names[e.id] ? mixer_names[e.id] + 4 : "claw", e.strength);
        lebu_grain_t grains[GRAINS];
        for (int g = 0, m = lebu_grains(l, grains); g < m; g++) fprintf(sounds, "%.4f grain %.3f %.3f %d\n", t, grains[g].strength, grains[g].across, grains[g].lcd);
        fprintf(sounds, "%.4f rub %.3f\n", t, lebu_rubbing(l));
        lebu_info_t i = lebu_info(l);
        shown_at += i.slope - shown_at - 360 * roundf((i.slope - shown_at) / 360);      /* past upside down it goes on, not back */
        fprintf(rolls, "%.2f %.3f %.3f %d %.0f %.0f %d %.1f\n", shown_at, now.motion.jolt.x, now.motion.jolt.y, now.touch.down, now.touch.x, now.touch.y, (int)i.state, now.motion.tracked && !hand ? away : 0);
        late = i.missing > missing ? late + 1 : 0;      /* one tick after another with the picture that was due not there */
        missing = i.missing;
        if (late > latest) latest = late;
        if ((int)i.state != state) { state = i.state; fprintf(stderr, "%6.2f s  state %d, %s\n", t, state, (const char *[]){"in the LCD", "shaken loose", "blocks", "furry"}[state]); }
        box_t box = lebu_draw(l, fb[k % 3]);
#ifdef AFTER_DRAW       /* tools/take_apart.c looks at how the frame was made */
        AFTER_DRAW(l, k, argv[2]);
#endif
        /* Copy only what the app says has changed, as the panel does: a wrong box shows up as leftovers. */
        for (int y = box.y0; y < box.y1; y++) memcpy(shown + y * 480 + box.x0, fb[k % 3] + y * 480 + box.x0, (size_t)(box.x1 - box.x0) * 2);
        fwrite(shown, 2, 480 * 480, stdout);
    }
done:
    fclose(rolls); fclose(sounds);
    fprintf(stderr, "%6.2f s  end. Pictures of her that came late: %d, by %d ms at most. A few are normal\n", t, lebu_info(l).missing, latest * 1000 / 60);
    return 0;
}
