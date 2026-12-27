#include "../include/lcd.h"
#include "../include/vec.h"
#include <math.h>
#include <string.h>

static const uint64_t sprite[SPRITE_H] = {
#include "sprite.inc"
};

bool sprite_cell(int cx, int cy)
{
    return (sprite[cy] >> cx) & 1;
}

enum { O = LCD_ORIGIN, W = LCD_SIZE, HUD = 5, ROWS = HUD + SPRITE_H };

static void pet_rows(uint64_t rows[ROWS], const lcd_view_t *v, bool night)
{
    bool happy = v->joy > .3f;
    int hop = happy && !night && fsin(v->t * 16) * 1.99f >= 1;
    int bob = !night && fsin(v->t * 3.4f) > .25f;
    bool blink = night || fmodf(v->t, 3.7f) < .14f;
    bool wag = !night && fsin(v->t * (happy ? 22 : 9)) > 0;
    for (int y = 0; y < SPRITE_H; y++) {
        uint64_t bits = sprite[y];
        if (blink && y >= 8 && y <= 11) {
            const uint64_t eyes = (15ULL << 11) | (15ULL << 21);
            bits = y == 10 ? bits & ~eyes : bits | eyes;
        }
        if (wag && y >= 19 && y < 24) {
            const uint64_t tail = 0xffULL << 28;
            bits = (bits & ~tail) | ((bits & tail) >> 1);
        }
        rows[HUD + y + (y < 19 ? bob : 0) - hop] |= bits;
    }

    static const uint8_t heart[2][4] = {{10, 21, 10, 4}, {10, 31, 14, 4}};
    static const uint8_t bone[4] = {17, 14, 17, 0}, moon[4] = {6, 3, 3, 6};
    for (int y = 0; y < 4; y++) {
        for (int h = 0; h < 3; h++) rows[y] |= heart[h < v->hearts][y] << (1 + h * 6);
        rows[y] |= (uint64_t)bone[y] << 25 | (uint64_t)moon[y] << 31;
    }
    if (v->act == ACT_FEED && v->act_t < 2) {
        int y = (int)(-5 + v->act_t * 26);
        y = HUD + (y > 18 ? 18 : y);
        float end = 7 - fmaxf(0, v->act_t - 1.1f) * 8;
        for (int x = 0; x < end; x++) {
            int bit = 1 << (3 + x);
            if (x == 0 || x == 6) {
                rows[y] |= bit;
                rows[y + 2] |= bit;
            } else rows[y + 1] |= bit;
        }
    }
    /* Keep the two Zs in the space between the hearts and the new controls. */
    if (night) for (int i = 0; i < 2; i++) {
        int x = 18 + i * 3, z = 3 + i;
        int y = HUD - 2 - i * 2 + ((int)(v->t * 2 + i * 3) & 1);
        for (int a = 0; a < z; a++) {
            int bit = 1 << (x + a);
            rows[y] |= bit;
            rows[y + z - 1] |= bit;
            rows[y + z - 1 - a] |= bit;
        }
    }
}

/* A translated 7x7 cell covers up to eight samples per axis. */
typedef struct {
    int x, y, fx, fy, alpha;
    uint16_t colour;
} layer_t;

static layer_t layer(float dx, float dy, int alpha, uint16_t colour)
{
    int x = (int)((SPRITE_X + dx) * 32 + .5f), y = (int)((SPRITE_Y + dy) * 32 + .5f);
    return (layer_t){x >> 5, y >> 5, x & 31, y & 31, alpha, colour};
}

static void cells(uint16_t *row, int l, int r, int y, const layer_t *p, const uint64_t *bits, int n)
{
    int line = y - p->y;
    if (line < 0 || line >= n * LCD_CELL) return;
    int f = line & 7, a = p->alpha;
    if (!f) a = (a * (32 - p->fy) + 16) >> 5;
    if (f == 7) a = (a * p->fy + 16) >> 5;
    if (!a) return;
    int left = (a * (32 - p->fx) + 16) >> 5, right = (a * p->fx + 16) >> 5;
    uint64_t mask = bits[line / LCD_CELL];
    for (int x = p->x; mask && x < r; x += LCD_CELL, mask >>= 1) {
        if (!(mask & 1)) continue;
        if (x >= l) row[x] = mix565(row[x], p->colour, left);
        int begin = x + 1 < l ? l : x + 1, end = x + 7 > r ? r : x + 7;
        if (a == 32) {
            for (int i = begin; i < end; i++) row[i] = p->colour;
        } else {
            for (int i = begin; i < end; i++) row[i] = mix565(row[i], p->colour, a);
        }
        if (right && x + 7 >= l && x + 7 < r) row[x + 7] = mix565(row[x + 7], p->colour, right);
    }
}

static uint16_t wall(int x, int y)
{
    /* 8.8 slopes to the two corners. Dither before reducing to five bits. */
    int d = x + y + 1 - 2 * O - W;
    int grey = 20 + ((d < 0 ? -d * 20 : d * 31) >> 8);
    int blue = 22 + ((d < 0 ? -d * 21 : d * 33) >> 8);
    int bias = ((x & 1) * 2) ^ ((y & 1) * 3);
    return rgb565(grey + bias * 2, grey + bias, blue + bias * 2);
}

void lcd_draw(const surf_t *s, const lcd_view_t *v)
{
    int y0 = s->y0 > O ? s->y0 : O, y1 = s->y1 < O + W ? s->y1 : O + W;
    if (y0 >= y1) return;
    float dx = -v->tilt.x * 9, dy = v->tilt.y * 9;
    bool night = v->pet && (v->asleep || v->act == ACT_SLEEP);
    uint64_t rows[ROWS] = {0};
    if (v->pet) pet_rows(rows, v, night);
    layer_t ghost = layer(dx, dy, (int)(v->ghost * 32 + .5f), rgb565(60, 70, 44));
    layer_t ink = layer(dx, dy - HUD * LCD_CELL, 32, night ? rgb565(20, 24, 16) : rgb565(36, 42, 28));
    int ix = ink.x - SPRITE_X, iy = ink.y - SPRITE_Y + HUD * LCD_CELL;
    layer_t shade = layer(dx + 3 - v->tilt.x * 10 + v->pop * 10,
                          dy - HUD * LCD_CELL + 4 + v->tilt.y * 10 + v->pop * 10,
                          night ? 19 : 21, night ? rgb565(67, 75, 54) : rgb565(127, 138, 102));

    /* Split each 11/255 black grid line over its two neighbouring pixels. */
    uint16_t grid[3][LCD_CELL];
    for (int j = 0; j < 3; j++) for (int i = 0; i < LCD_CELL; i++) {
        int ax = i == 0 ? ink.fx : i == 7 ? 32 - ink.fx : 0;
        int ay = j == 0 ? ink.fy : j == 2 ? 32 - ink.fy : 0;
        int light = 8192 - 11 * (ax + ay);
        grid[j][i] = rgb565(((night ? 89 : 167) * light + 4096) >> 13,
                            ((night ? 98 : 178) * light + 4096) >> 13,
                            ((night ? 74 : 139) * light + 4096) >> 13);
    }

    /* Project the three gloss stops onto x. Each row advances by 1/.8 pixels. */
    const float length = W * 2.05f;
    uint8_t gloss[128];
    float peak = 32 * (.17f + v->pop * .5f);
    for (int i = 0; i < 128; i++) {
        float t = i * (1.f / length);
        gloss[i] = (uint8_t)(peak * (t < .12f ? t * (1.f / .12f) : (.20f - t) * (1.f / .08f)) + .5f);
    }
    float start = O + v->tilt.x * 150 + length * .3f;
    int sx = (int)roundf(30 - v->tilt.x * 24);
    int sy = (int)roundf(14 + v->tilt.y * 14);
    int opacity = (int)(v->shadow * .6f * 32 * 256 / 255 + .5f);

    /* Insets to the first pixel centre inside each circular corner. */
    static const uint8_t outer[26] = {21,17,15,13,11,10,9,8,7,6,5,4,4,3,3,2,2,1,1,1,1};
    static const uint8_t inner[21] = {16,13,11,9,8,7,6,5,4,3,3,2,2,1,1,1};
    for (int y = y0; y < y1; y++) {
        uint16_t *row = s->px + y * s->w;
        int k = y - O;
        if (k >= W / 2) k = W - 1 - k;
        int edge = k < 26 ? outer[k] : 0;
        int x0 = O + edge, x1 = O + W - edge;
        int j = y - O - iy;
        int coverage = j == 7 ? 32 - ink.fy : j == W - 7 ? ink.fy : 32;
        if (j >= W / 2) j = W - 1 - j + (ink.fy != 0);
        if (j < 7) {
            for (int x = x0; x < x1; x++) row[x] = wall(x, y);
            continue;
        }
        /* Draw the row either side of whatever will hide its middle. */
        const int whole0 = x0, whole1 = x1;
        int h0 = x1, h1 = x1;
        if (v->hide && v->hide[y][1] > v->hide[y][0]) {
            h0 = v->hide[y][0] < x0 ? x0 : v->hide[y][0] > x1 ? x1 : v->hide[y][0];
            h1 = v->hide[y][1] > x1 ? x1 : v->hide[y][1] < h0 ? h0 : v->hide[y][1];
        }
        for (int side = 0; side < 2; side++) {
        x0 = side ? h1 : whole0; x1 = side ? whole1 : h0;
        if (x0 >= x1) continue;
        int inset = 7 + (j < 28 ? inner[j - 7] : 0);
        int left = O + ix + inset, right = O + W + ix - inset + (ink.fx != 0);
        int l = left < x0 ? x0 : left, r = right > x1 ? x1 : right;
        for (int x = x0; x < l && x < x1; x++) row[x] = wall(x, y);
        for (int x = r > x0 ? r : x0; x < x1; x++) row[x] = wall(x, y);
        if (l >= r) continue;

        int line = (y - SPRITE_Y - iy) & 7;
        const uint16_t *tile = grid[line == 0 ? 0 : line == 7 ? 2 : 1];
        int x = l;
        for (; x < r && ((x - ix) & 7); x++) row[x] = tile[(x - ix) & 7];
        for (; x + 8 <= r; x += 8) memcpy(row + x, tile, sizeof grid[0]);
        for (; x < r; x++) row[x] = tile[(x - ix) & 7];
        if (ghost.alpha) cells(row, l, r, y, &ghost, sprite, SPRITE_H);
        if (v->pet) {
            cells(row, l, r, y, &shade, rows, ROWS);
            cells(row, l, r, y, &ink, rows, ROWS);
        }

        /* The soft silhouette has two fractional bits per source coordinate. */
        if (opacity && v->shadow_a && y >= sy && y < sy + 480) {
            const uint8_t *src = v->shadow_a + ((y - sy) >> 2) * 120;
            int end = r < sx + 480 ? r : sx + 480;
            for (int i = l > sx ? l : sx; i < end; ) {
                int u = (i - sx) >> 2, stop = sx + 4 * (u + 1);
                if (stop > end) stop = end;
                int a = (src[u] * opacity + 128) >> 8;
                if (a) for (; i < stop; i++) row[i] = mix565(row[i], 0, a);
                i = stop;
            }
        }
        if (y < O + 46) {
            int a = (int)((O + 45.5f - y) * (107.f * 32 / (46 * 255)) + .5f);
            for (int i = l; i < r; i++) row[i] = mix565(row[i], 0, a);
        }
        int g = (int)roundf(start - (y + .5f - O) * 1.25f - .5f);
        int last = g + 128 < r ? g + 128 : r;
        for (int i = g > l ? g : l; i < last; i++) {
            int a = gloss[i - g];
            if (a) row[i] = mix565(row[i], 0xffff, a);
        }
        if (coverage < 32)
            for (int i = l; i < r; i++) row[i] = mix565(wall(i, y), row[i], coverage);
        if (ink.fx && l == left) row[l] = mix565(row[l], wall(l, y), ink.fx);
        if (ink.fx && r == right) row[r - 1] = mix565(wall(r - 1, y), row[r - 1], ink.fx);
        }
    }
}
