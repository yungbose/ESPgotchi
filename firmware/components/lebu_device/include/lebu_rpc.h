/* Remote test commands, service 0x1E0B. Handlers run on the Iris task; the game picks the results up in its own time.
 *  1 stats   "r" also resets        2 bench   case name           3 result
 *  4 motion  binary: u8 first, then samples of six int16 (g*1000, dps*10) at 100 Hz. first=1 starts a new recording,
 *            first=0 appends, first=2 plays it
 *  5 touch   binary: same first byte, then samples of three int16 (ms since start, x, y); x < 0 lifts the finger
 *  6 do      "short" "long" "voice" "dark" "light" "near" "left" "right" | "move N" | "state N" | "hearts N" | "te 0|1" | "hold 0|1"
 *            "visit" | "cache MB": how much of its memory the picture cache uses
 *            "set sound 0|1" takes effect before the reply and lasts until restart
 *            "reclaim" maintenance only, after uploads finish. Replies at once, blocks uploads,
 *            reports "reclaiming":1 in stats and restarts after the sweep, even on failure
 *  7 info    what she is doing
 *  8 phases  a line per phase: name, frames, mean us, worst us, frames over 60 ms, mean drawing us, mean tick us, frames whose picture was late; "r" resets;
 *            "s" the last twelve frames over 55 ms: phase, tenths of a second, us, hairs | tick, prepare, top, bottom of the frame before | of this one
 *  9 hand    the last three minutes of real movement, at 100 Hz: "start" clears it, "stop" replies with the count, then a
 *            number replies with samples from there, laid out as in 4 */
#pragma once
#include <stdbool.h>
#include "lebu.h"
#define LEBU_RPC_SERVICE 0x1E0B
void lebu_rpc_start(void);
void lebu_rpc_poll(lebu_t *l, const lebu_input_t *in);                      /* once per frame, on the game task; l may be NULL */
void lebu_rpc_hand(const float a[3], const float g[3]);     /* every real sample, in screen axes */
bool lebu_rpc_motion(float out[6]);                 /* the next recorded sample, if a recording is playing */
void lebu_rpc_input(lebu_input_t *in, float dt);    /* adds buttons, voice and touches being played */
bool lebu_rpc_held(void);                           /* "hold 1": time stands still, for screenshots */
