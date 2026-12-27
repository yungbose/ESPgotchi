#pragma once
#include "lebu.h"
#include "pack.h"

void sound_start(const pak_t *pak);
void device_events(lebu_t *l);
bool sound_voice(void);  /* consumes a pending utterance */
void sound_volume(float gain);  /* 0..1 */
uint32_t sound_gaps(void);      /* 5 ms pieces of silence the speaker had to fill in during a sound: any at all is a fault */

void haptic_event(lebu_event_t e);
void haptic_grain(void);  /* strongest hit this tick, above .5 */
