/* Takes the app's frames apart. It plays a script as tools/preview.c does, and after every frame draws each layer again by itself,
 * with the app's own functions, over black and over white: what differs between the two is how much of the layer covers.
 * The LCD, at the back, covers everything, and her shadow is the LCD with it against the LCD without it.
 * Built and run by tools/take_apart.sh. Nothing in firmware/ is changed for it.
 * Writes OUT_DIR/layers.rgba: for every frame between FROM and TO seconds, 60 a second, LAYERS pictures of 480 x 480 x RGBA, in the order below.
 * And OUT_DIR/layers.txt, a line for each of them: seconds, hairs being drawn, and how far the layers put together again are from the real frame (mean
 * step out of 255, where there is no slime: slime bends what is under it, so it cannot be lifted off without a trace). */
#include "../firmware/components/lebu_core/src/lebu.c"

enum { L_LCD, L_SHADOW, L_TAIL, L_HER, L_HAIR, L_SLIME, L_HEARTS, L_FRAME, LAYERS };
#define PX (480 * 480)

static void rgb(uint16_t c, float out[3])
{
    out[0] = (c >> 11) * 255 / 31.f; out[1] = (c >> 5 & 63) * 255 / 63.f; out[2] = (c & 31) * 255 / 31.f;
}
static void draw_one(lebu_t *l, uint16_t *px, int layer)
{
    const surf_t s = {px, 480, 480, 0, 480};
    lcd_view_t v = l->view;
    const pak_item_t *o = &l->pic_over.it;
    const int16_t skip[4] = {o->x, o->y, (int16_t)(o->x + o->w), (int16_t)(o->y + o->h)};   /* as in draw_part: a picture of her head in place of her head */
    const bool whole = !l->has_over || l->over_a < 1;
    xform_t tail = l->xf;
    tail.dx += l->tail_dx; tail.ears = NULL;
    v.hide = NULL;                          /* the app leaves out what she covers; here it is all wanted */
    switch (layer) {
    case L_LCD: v.shadow = 0; lcd_draw(&s, &v); draw_pool(&s, l->glow, l->fall, NULL); break;     /* and the glow on the floor before it */
    case L_SHADOW: lcd_draw(&s, &v); draw_pool(&s, l->glow, l->fall, NULL); break;      /* the same again, with her shadow on it */
    case L_TAIL: if (l->body_a > 0 && l->has_tail && l->live_tail) sprite_draw(&s, &l->pic_tail, &tail, l->body_a, NULL, NULL); break;
    case L_HER:
        if (l->body_a <= 0) break;
        if (l->has_old) draw_her(&s, l, &l->pic_old, l->body.old, l->body_a, NULL);
        if (l->has_body) draw_her(&s, l, &l->pic_body, l->body.now, l->body_a * (l->has_old ? l->body.fade : 1), whole ? NULL : skip);
        if (l->has_over) sprite_draw(&s, &l->pic_over, &l->xf, l->body_a * l->over_a, NULL, NULL);
        if (l->has_blink) sprite_draw(&s, &l->pic_blink, &l->xf, l->body_a, NULL, NULL);
        break;
    case L_HAIR: if (l->body_a > 0 && l->hair_lines) hair_draw(&s, l->hair, (vec2){240, 446}, (vec2){l->xf.shear, 0}, (vec2){l->xf.sx, l->xf.sy}); break;
    case L_SLIME: {
        uint16_t *was = l->px;
        box_t box = {0, 0, 480, 480};
        l->px = px;
        if (scene_wet(l, &box)) scene_draw_wet(l);
        l->px = was;
        break;
    }
    case L_HEARTS: draw_floaters(&s, l); break;
    }
}

static float from_s = 0, to_s = 1e9f;
static void take_apart(lebu_t *l, int k, const uint16_t *frame, const char *dir)
{
    static uint16_t dark[PX], light[PX];
    static uint8_t out[LAYERS][PX][4];
    static float sum[PX][3];
    static FILE *raw, *log;
    if (k / 60.f < from_s || k / 60.f >= to_s) return;
    if (!raw) {
        char p[512];
        snprintf(p, sizeof p, "%s/layers.rgba", dir); raw = fopen(p, "wb");
        snprintf(p, sizeof p, "%s/layers.txt", dir); log = fopen(p, "w");
        if (!raw || !log) { perror(p); exit(1); }
    }
    memset(sum, 0, sizeof sum);
    for (int n = 0; n < L_FRAME; n++) {
        memset(dark, 0, sizeof dark); memset(light, 255, sizeof light);
        draw_one(l, dark, n);
        if (n <= L_SHADOW) memcpy(light, dark, sizeof light); else draw_one(l, light, n);
        for (int i = 0; i < PX; i++) {
            float d[3], w[3], a = 0;
            uint8_t *o = out[n][i];
            rgb(dark[i], d);
            if (n == L_LCD) {               /* the back of it all: it covers whatever it touches */
                a = dark[i] != 0;
                for (int c = 0; c < 3; c++) o[c] = (uint8_t)(d[c] + .5f);
            } else if (n == L_SHADOW) {     /* how much darker the same LCD is */
                const uint8_t *plain = out[L_LCD][i];
                const int bright = plain[0] + plain[1] + plain[2];
                a = plain[3] && bright ? 1 - (d[0] + d[1] + d[2]) / bright : 0;
                o[0] = o[1] = o[2] = 0;
            } else {
                rgb(light[i], w);
                a = 1 - ((w[0] - d[0]) + (w[1] - d[1]) + (w[2] - d[2])) / 765;
                for (int c = 0; c < 3; c++) o[c] = a > .01f ? (uint8_t)clampf(d[c] / a + .5f, 0, 255) : 0;
            }
            a = clampf(a, 0, 1);
            o[3] = (uint8_t)(a * 255 + .5f);
            for (int c = 0; c < 3; c++) sum[i][c] += a * (o[c] - sum[i][c]);
        }
    }
    double off = 0; int dry = 0;
    for (int i = 0; i < PX; i++) {
        float f[3];
        rgb(frame[i], f);
        for (int c = 0; c < 3; c++) out[L_FRAME][i][c] = (uint8_t)(f[c] + .5f);
        out[L_FRAME][i][3] = 255;
        if (out[L_SLIME][i][3]) continue;
        dry++;
        for (int c = 0; c < 3; c++) off += fabsf(sum[i][c] - f[c]) / 3;
    }
    fwrite(out, 1, sizeof out, raw);
    fprintf(log, "%.3f %d %.2f\n", k / 60., l->hair_lines / 3, off / (dry ? dry : 1));
}
#define AFTER_DRAW(l, k, dir) take_apart(l, k, fb[(k) % 3], dir)
#define main preview_main
#include "preview.c"
#undef main
int main(int argc, char **argv)     /* PACK OUT_DIR SEED [FROM TO] */
{
    if (argc > 5) { from_s = (float)atof(argv[4]); to_s = (float)atof(argv[5]); }
    return preview_main(argc, argv);
}
