/* What her tongue, breath and paws leave on the glass. Spit that streaks, drips, wipes away in two passes and dries. It bends
 * and lights whatever is already drawn. Look: the third one in design/approved/lick-options.jpg. */
#pragma once
#include <stddef.h>
#include "vec.h"

#define WET_CELL 3                      /* pixels to a cell of its surface */
#define WET_N (480 / WET_CELL)
#define WET_REACH 16                    /* rows the drawing may look past itself */
#define WET_RING_BYTES (2 * (2 * WET_REACH + 1) * 480 * 2)

/* Where her tongue touches the glass, in screen pixels. dir: the way it is moving, radians, 0 to the right, clockwise on
 * screen (+y is down). press 0..1; 0 is off the glass. */
typedef struct { vec2 at; float half, deep, dir, press; } wet_tongue_t;
typedef struct { bool squeak, snap; float strength; } wet_said_t;   /* since the last wet_said() */
typedef struct wet wet_t;

size_t wet_size(void);
void wet_init(wet_t *w, uint32_t seed, void *ring);     /* ring: WET_RING_BYTES in the fastest memory there is */
void wet_clear(wet_t *w);                               /* dry at once: she has gone back into the LCD */
/* Called every tick she licks: lays spit all the way from where the tongue was to where it is. */
void wet_lick(wet_t *w, const wet_tongue_t *from, const wet_tongue_t *to);
/* Thrown from the tongue, v in pixels a second. After fly seconds it slaps onto the glass and runs. */
void wet_fling(wet_t *w, vec2 from, vec2 v, float r, float fly);
/* This one lands at to on her nose instead. Call wet_nose before each step while she is close.
 * When she leaves it falls off. Neither flying nor perched gobs count towards wet_at or wet_left. */
void wet_perch(wet_t *w, vec2 from, vec2 to, float r, float fly);
void wet_nose(wet_t *w, vec2 at);
void wet_swallow(wet_t *w);      /* off her nose in .1 s, or immediately if still flying */
void wet_breathe(wet_t *w, vec2 at, float r, float amount);     /* amount: 1 is as misty as it gets, in one call */
void wet_paw(wet_t *w, vec2 at, float r);               /* a faint smudge where a pad was */
void wet_step(wet_t *w, vec2 gravity, bool down, vec2 finger, float dt);        /* gravity in g, +y down the screen */
bool wet_active(const wet_t *w);                        /* anything left to see */
float wet_at(const wet_t *w, vec2 at);                  /* 0..1: how much spit there is here, not breath or smudges */
bool wet_misty(const wet_t *w, vec2 at);               /* mist at least a quarter white under the finger */
float wet_left(const wet_t *w);                         /* 0..1: how much of the last lick is still where she put it */
float wet_rubbing(const wet_t *w);                    /* motion over film this tick, before it was wiped */
wet_said_t wet_said(wet_t *w);

/* Once a frame, in this order. Everything with a part runs as two halves at the same time, one on each core. */
bool wet_shape(wet_t *w, int box[4]);                   /* how far it reaches: x0,y0,x1,y1 in pixels; false if nowhere */
void wet_press(wet_t *w, wet_tongue_t t);              /* hide wet layers behind the picture's current contact */
void wet_fill(wet_t *w, int part);
void wet_seam(wet_t *w, const uint16_t *px, int split); /* after everything else is drawn, before the halves start */
/* Either the whole half, or consecutive strips from the seam outwards, with WET_REACH rows drawn ahead. */
void wet_draw(wet_t *w, uint16_t *px, int y0, int y1, int split, int part);
