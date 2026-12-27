/* The one place to change how the device feels in the hand. */
#pragma once
#define MOTION_FULL_TILT_DEG 35.f   /* tilt that counts as "all the way". Smaller = more sensitive */
#define MOTION_ENERGY_S .12f        /* longer smooths bumps out of the mean square */
#define MOTION_TURN_S .10f          /* longer bridges pauses in turning */
#define MOTION_JOLT_S .02f          /* longer softens the hand's instantaneous push */
#define MOTION_PEAK_G .45f          /* smaller counts gentler reversals and swings */
#define MOTION_SHAKE_G .6f          /* smaller wakes her on less energy */
#define MOTION_SHAKE_HARD_G 3.f     /* smaller gives full strength sooner */
#define MOTION_SHAKE_MIN .25f       /* larger gives gentle shakes more weight */
#define MOTION_REVERSALS 2          /* more delays going limp */
#define MOTION_SHAKE_REVERSALS 3    /* more makes it harder to leave the LCD */
#define MOTION_TILT_DPS_G 270.f     /* a tilt mostly turns, a shake mostly pushes: more turning than this for each g is no shake. Measured: tilts 400, shakes up to 160. Larger lets wilder tilts count */
#define MOTION_SHAKE_WINDOW_S .5f   /* longer accepts slower reversals */
#define MOTION_SHAKE_REPEAT_S .5f   /* longer spaces the reports further apart */
#define MOTION_END_G .3f            /* larger lets the shake end sooner */
#define MOTION_END_S .1f            /* longer bridges quiet spots in a shake */
#define MOTION_STILL_G .25f         /* larger forgives small pushes */
#define MOTION_STILL_DPS 15.f       /* larger forgives small turns */
#define MOTION_SWING_COS .5f        /* larger requires closer agreement between the peak and the filtered jolt */
#define MOTION_FILTER_G .25f        /* larger trusts accelerometer readings further from 1 g */
#define MOTION_FILTER_S .35f        /* longer lets the gyro lead for longer */
#define MOTION_YOU_S 10.f           /* turned and held there, she goes on looking at you this long, then takes the new way for straight on */
#define MOTION_YOU_EASE_S 1.5f      /* and how gently. Larger = slower */
#define MOTION_YOU_FAR_DEG 50.f     /* for three seconds further round than this, nobody is looking: begin again */
#define MOTION_HELD_S .8f           /* the first steady hold after being picked up or shaken: from here on that is straight on */
#define MOTION_TABLE_DPS .7f        /* lying on something. Measured: a table .1, a steady hand 2 */
#define MOTION_RECENTRE_DPS 10.f    /* larger allows recentring during faster turns */
#define MOTION_RECENTRE_G .1f       /* larger allows recentring with more movement */
#define MOTION_RECENTRE_TILT .8f    /* larger starts recentring sooner at wider angles */
#define MOTION_RECENTRE_S 6.0f      /* how slowly a new way of holding her becomes "straight" */

/* Which way the sensor is mounted: the screen's right, up and out-of-the-screen as signs of the sensor's x, y, z.
 * Espressif documents x. The other two are worked out, not confirmed by hand. If her pixels fall towards the TOP of the
 * screen when you hold the device upright, change the last two to -1. */
#define MOTION_AXIS_X 1.f
#define MOTION_AXIS_Y 1.f
#define MOTION_AXIS_Z 1.f
