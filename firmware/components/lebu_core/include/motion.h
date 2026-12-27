/* Turns raw IMU readings into tilt, gravity and shakes. Axes are already the screen's: x right, y up, z towards the viewer.
 * accel_g is what the sensor feels: held still and upright it reads (0, +1, 0). */
#pragma once
#include "raster.h"
#include "motion_tuning.h"

typedef struct {
    vec2 tilt;     /* -1..1, reaching 1 at MOTION_FULL_TILT_DEG from however she was being held */
    vec3 gravity;  /* unit vector the pixels fall along: (0,-1,0) when upright */
    vec3 jolt;     /* which way things inside are thrown by the hand moving, in g; 0 when it is still */
    /* Where the person looking at her is, in degrees from straight out of the screen: x to the screen's right, y above. Known
     * by the gyro from the last time she was held still. roll: like tilt.x, but only the turning of a steering wheel. */
    bool tracked;  /* false in a replay without them: then tilt says it all */
    vec2 you;
    float roll;
    float shake;   /* 0, or 0..1 strength for exactly one read: LCD shake or repeat */
    bool shaking;  /* and is still going on */
    bool still;    /* neither pushed nor turned. Between the two the hand is tilting */
    vec3 swing;    /* while shaking: the way things inside are thrown by this swing, in g, for exactly one read; else 0 */
} motion_out_t;

typedef struct {
    vec3 grav, fast;            /* filtered gravity reading; what is left after removing it */
    vec3 jolt;                  /* fast, smoothed over a few samples */
    vec3 rest;                  /* the slowly followed "straight at me" pose tilt is measured from */
    vec3 you, drift;            /* the way to the person looking; what the gyro says when nothing turns, degrees a second */
    float you_clock, you_far, roll0, lying;
    bool lost;                  /* she does not know yet how she is being held */
    float clock, square, turn, quiet, repeat;
    float age[3][MOTION_SHAKE_REVERSALS + 1];
    int8_t sign[3];
    bool primed, shaking, reported;
    vec3 rising, last_swing;
    uint8_t pending;            /* device.c takes both one-shots by clearing just this mask */
    float strength;
    vec3 swing;
} motion_t;

void motion_init(motion_t *m);
void motion_feed(motion_t *m, vec3 accel_g, vec3 gyro_dps, float dt);
motion_out_t motion_read(motion_t *m);
