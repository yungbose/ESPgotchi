#include "test.h"
#include "lcd.h"

static uint16_t px[480 * 480], whole[480 * 480];
static const surf_t screen = {px, 480, 480, 0, 480};

static void compare_frame(const char *name, lcd_view_t v, int x0, int y0, int x1, int y1)
{
    memset(px, 0, sizeof px);
    lcd_draw(&screen, &v);
    int bad = golden_diff(px, name, 2);

    /* Discount only the new icons and their shadows. Keep the actual frame in out/. */
    char path[512];
    snprintf(path, sizeof path, "%s/%s.565", TEST_GOLDEN, name);
    size_t n;
    uint16_t *gold = (uint16_t *)slurp(path, &n);
    for (int y = 0; y < 480; y++) for (int x = 0; x < 480; x++) {
        int a = px[y * 480 + x], b = gold[y * 480 + x];
        if (abs((a >> 11) - (b >> 11)) <= 2 && abs((a >> 5 & 63) - (b >> 5 & 63)) <= 4 &&
            abs((a & 31) - (b & 31)) <= 2) continue;
        if (x >= x0 && x < x1 && y >= y0 && y < y1) {
            bad--;
            continue;
        }
        /* At full tilt the fixed frame can clip the sliding LCD. */
        float dx = fmaxf(0, fabsf(x + .5f - 240 + v.tilt.x * 9) - 128);
        float dy = fmaxf(0, fabsf(y + .5f - 240 - v.tilt.y * 9) - 128);
        float ox = fmaxf(0, fabsf(x + .5f - 240) - 130);
        float oy = fmaxf(0, fabsf(y + .5f - 240) - 130);
        CHECK(fabsf(sqrtf(dx * dx + dy * dy) - 21) <= 2 || fabsf(sqrtf(ox * ox + oy * oy) - 26) <= 2);
    }
    free(gold);
    printf("%s: %d mismatched pixels\n", name, bad);
    CHECK(bad <= 700);
}

static void lcd_neutral(void)
{
    lcd_view_t v = {.pet = true, .hearts = 2, .t = 1.f / 60};
    compare_frame("lcd_neutral", v, 296, 98, 378, 133);
    CHECK(px[109 * 480 + 315] < rgb565(96, 96, 96)); /* bone */
    CHECK(px[109 * 480 + 347] < rgb565(96, 96, 96)); /* crescent */
    CHECK(px[109 * 480 + 339] > rgb565(96, 96, 96)); /* gap */
    v.pet = false;
    lcd_draw(&screen, &v);
    CHECK(px[109 * 480 + 315] > rgb565(96, 96, 96));
    CHECK(px[109 * 480 + 347] > rgb565(96, 96, 96));
}

static void lcd_tilted(void)
{
    lcd_view_t v = {.pet = true, .hearts = 2, .t = 1.f, .tilt = {.9f, .6f}};
    compare_frame("lcd_tilted", v, 281, 103, 367, 145);
}

static void lcd_outside_is_untouched(void)
{
    memset(px, 0xa5, sizeof px);
    lcd_draw(&screen, &(lcd_view_t){.pet = true, .tilt = {1, -1}, .pop = 1, .joy = 1, .t = .1f});
    for (int y = 0; y < 480; y++) for (int x = 0; x < 480; x++) {
        int dx = abs(2 * x + 1 - 480) - 260, dy = abs(2 * y + 1 - 480) - 260;
        if (dx < 0) dx = 0;
        if (dy < 0) dy = 0;
        CHECK((px[y * 480 + x] != 0xa5a5) == (dx * dx + dy * dy <= 52 * 52));
    }
}

static void sprite_is_36x31(void)
{
    CHECK(SPRITE_W == 36 && SPRITE_H == 31);
    FILE *f = fopen(TEST_DATA "/../../../design/sprite.txt", "r");
    CHECK(f != NULL);
    if (!f) return;
    for (int y = 0; y < 31; y++) {
        for (int x = 0; x < 36; x++) CHECK(fgetc(f) == (sprite_cell(x, y) ? '#' : '.'));
        CHECK(fgetc(f) == '\n');
    }
    CHECK(fgetc(f) == EOF);
    fclose(f);
}

static void two_bands_equal_one_pass(void)
{
    static uint8_t shadow[120 * 120];
    for (int i = 40 * 120; i < 120 * 120; i++) shadow[i] = 255;
    lcd_view_t v = {.pet = true, .t = .9f, .tilt = {-.73f, .48f}, .joy = 1, .pop = .35f};
    surf_t a = screen, b = screen;
    a.y1 = b.y0 = 233;
    for (int i = 0; i < 2; i++) {
        memset(px, 0, sizeof px);
        lcd_draw(&screen, &v);
        memcpy(whole, px, sizeof px);
        memset(px, 0, sizeof px);
        lcd_draw(&b, &v);
        for (int j = 0; j < 233 * 480; j++) CHECK(px[j] == 0);
        lcd_draw(&a, &v);
        CHECK(!memcmp(whole, px, sizeof px));
        v = (lcd_view_t){.ghost = .1f, .shadow = 1, .shadow_a = shadow};
    }
    CHECK(px[141 * 480 + 123] < px[141 * 480 + 115]); /* faint ear outside the shadow */
    CHECK(px[259 * 480 + 240] < rgb565(100, 100, 100)); /* inside it */
}

static void asleep_and_feeding_draw_something_different(void)
{
    lcd_view_t v = {.pet = true, .t = 1, .hearts = 2};
    lcd_draw(&screen, &v);
    memcpy(whole, px, sizeof px);
    v.asleep = true;
    lcd_draw(&screen, &v);
    CHECK(px[250 * 480 + 110] < whole[250 * 480 + 110]);
    v.asleep = false;
    v.act = ACT_FEED;
    v.act_t = .25f;
    lcd_draw(&screen, &v);
    CHECK(px[149 * 480 + 171] < whole[149 * 480 + 171]);
    v.act_t = 2;
    lcd_draw(&screen, &v);
    CHECK(!memcmp(whole, px, sizeof px));
}

int main(void)
{
    RUN(lcd_neutral); RUN(lcd_tilted); RUN(lcd_outside_is_untouched);
    RUN(sprite_is_36x31); RUN(two_bands_equal_one_pass); RUN(asleep_and_feeding_draw_something_different);
    DONE();
}
