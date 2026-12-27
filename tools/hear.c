/* Replay ticks in time order (seconds), on the next 10 ms audio boundary.
 * 0.00 event BURST 1
 * 0.42 grain .9 -.7 0
 * 1.50 rub .6
 * As on the device, refresh a moving finger at least every 60 ms. */
#include "mixer.h"
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static _Noreturn void fail(const char *what)
{
    fprintf(stderr, "hear: %s\n", what);
    exit(1);
}

/* Little-endian Mac. Skip metadata before and after the format chunk. */
static void load(const char *dir, int slot)
{
    char path[4096], header[12];
    if (snprintf(path, sizeof path, "%s/%s.wav", dir, mixer_names[slot] + 4) >= (int)sizeof path)
        fail("path too long");
    FILE *f = fopen(path, "rb");
    if (!f && errno == ENOENT) return;
    if (!f || fread(header, 1, 12, f) != 12 || memcmp(header, "RIFF", 4) || memcmp(header + 8, "WAVE", 4))
        fail(path);
    bool pcm = false;
    for (;;) {
        uint32_t size;
        if (fread(header, 1, 4, f) != 4 || fread(&size, 4, 1, f) != 1) fail(path);
        if (!memcmp(header, "fmt ", 4)) {
            uint16_t fmt[8];
            if (size < 16 || fread(fmt, 2, 8, f) != 8 || fmt[0] != 1 || fmt[1] != 1 ||
                fmt[2] != 16000 || fmt[3] || fmt[7] != 16) fail(path);
            size -= 16;
            pcm = true;
        } else if (!memcmp(header, "data", 4)) {
            if (!pcm || size % 2) fail(path);
            int16_t *samples = malloc(size);
            if (size && (!samples || fread(samples, 1, size, f) != size)) fail(path);
            mixer_set(slot, samples, size / 2);
            fclose(f);
            return;
        }
        if (fseek(f, (long)size + (size & 1), SEEK_CUR)) fail(path);
    }
}

static event_id_t event(const char *name)
{
    if (!strncasecmp(name, "EV_", 3)) name += 3;
    if (!strcasecmp(name, "click")) return EV_CLICK;
    if (!strcasecmp(name, "thump")) return EV_THUMP;
    if (!strcasecmp(name, "grab")) return EV_GRAB;
    if (!strcasecmp(name, "claw")) return EV_CLAW;
    for (int i = 1; i < EV_COUNT; i++)
        if (mixer_names[i] && !strcasecmp(name, mixer_names[i] + 4)) return i;
    fail(name);
}

static FILE *out;
static unsigned frame;

static bool render(void)
{
    static bool previous;
    int16_t pcm[160];
    bool playing = mixer_render(pcm, 160);
    if (!previous && playing) /* Full volume, including the device's first millisecond. */
        for (int i = 0; i < 16; i++) pcm[i] = (int16_t)(pcm[i] * (i * (1.f / 16)));
    previous = playing;
    if (frame >= (UINT32_MAX - 36) / sizeof pcm || fwrite(pcm, sizeof pcm, 1, out) != 1)
        fail("cannot write audio");
    frame++;
    return playing;
}

int main(int argc, char **argv)
{
    if (argc != 4) fail("usage: tools/hear.sh SOUNDS_DIR EVENTS.txt OUT.wav");
    mixer_reset();
    for (int i = 0; i < MIX_SOUNDS; i++) if (mixer_names[i]) load(argv[1], i);
    FILE *events = fopen(argv[2], "r");
    if (!events) fail(argv[2]);
    out = fopen(argv[3], "wb");
    if (!out || fseek(out, 44, SEEK_SET)) fail(argv[3]);
    char line[512], kind[16], name[32], extra;
    double last = 0;
    while (fgets(line, sizeof line, events)) {
        line[strcspn(line, "#")] = 0;
        double t;
        int pos, lcd;
        float strength, across;
        int fields = sscanf(line, "%lf %15s %n", &t, kind, &pos);
        if (fields == EOF) continue;
        if (fields != 2 || !isfinite(t) || t < last || t > (UINT32_MAX - 36) / 32000.) fail(line);
        last = t;
        while (frame < t * 100 - 1e-7) render();
        const char *args = line + pos;
        if (!strcmp(kind, "event") && sscanf(args, "%31s %f %c", name, &strength, &extra) == 2 &&
            strength >= 0 && strength <= 1)
            mixer_event((lebu_event_t){event(name), strength});
        else if (!strcmp(kind, "grain") && sscanf(args, "%f %f %d %c", &strength, &across, &lcd, &extra) == 3 &&
                 strength >= 0 && strength <= 1 && across >= -1 && across <= 1 && (lcd == 0 || lcd == 1))
            mixer_grain(strength, across, lcd);
        else if (!strcmp(kind, "rub") && sscanf(args, "%f %c", &strength, &extra) == 1 &&
                 strength >= 0 && strength <= 1)
            mixer_rub(strength);
        else fail(line);
    }
    if (ferror(events) || fclose(events)) fail(argv[2]);
    while (render()) {}
    uint32_t bytes = frame * 320;
    uint32_t header[] = {0x46464952, bytes + 36, 0x45564157, 0x20746d66, 16,
                         0x00010001, 16000, 32000, 0x00100002, 0x61746164, bytes};
    if (fseek(out, 0, SEEK_SET) || fwrite(header, sizeof header, 1, out) != 1 || fclose(out))
        fail(argv[3]);
    return 0;
}
