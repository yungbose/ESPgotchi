/* The retro LCD sunk into the black frame, with pixel Lebu on it. */
#pragma once
#include "raster.h"

#define LCD_ORIGIN 84   /* opening: 312 px square at (84,84), radius 26 */
#define LCD_SIZE 312
#define LCD_CELL 8
#define SPRITE_X 96     /* screen position of sprite cell (0,0) */
#define SPRITE_Y 138
#define SPRITE_W 36
#define SPRITE_H 31

typedef enum { ACT_NONE, ACT_FEED, ACT_SLEEP } lcd_act_t;
typedef struct {
    vec2 tilt;          /* -1..1 */
    bool pet;           /* draw pixel Lebu, her hearts and the icons */
    bool asleep;
    float ghost;        /* 0..1: faint sprite left behind when she is out */
    float shadow;       /* 0..1: her shadow on the LCD (needs shadow_a) */
    float pop;          /* 1 just after she lands back in the LCD, falling to 0 */
    float joy;          /* 0..1: hopping and fast wagging */
    float t;            /* seconds in this state: drives bobbing, blinking, wagging */
    int hearts;         /* 0..3 */
    lcd_act_t act;
    float act_t;        /* seconds since the action began */
    const int16_t (*hide)[2]; /* per screen row, a run something solid will cover, or NULL: left undrawn */
    const uint8_t *shadow_a; /* 120x120 soft silhouette, or NULL */
} lcd_view_t;

/* Draws everything inside the opening. Pixels outside the opening are not touched. Honours s->y0 and s->y1. */
void lcd_draw(const surf_t *s, const lcd_view_t *v);
/* '#' cells of design/sprite.txt. */
bool sprite_cell(int cx, int cy);
