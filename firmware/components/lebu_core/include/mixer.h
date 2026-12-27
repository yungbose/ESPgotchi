#pragma once
#include "lebu.h"

/* One 16 kHz mono stream. All calls belong to the audio task.
 * Reset, then bind the samples by slot. Unbound slots are silent.
 * Samples stay mapped until playback ends. */
enum {
    MIX_CLICK1 = EV_COUNT, MIX_BEAD = MIX_CLICK1 + 3, MIX_NOTE = MIX_BEAD + 24,
    MIX_BEEP = MIX_NOTE + 10, MIX_RUB = MIX_BEEP + 5, MIX_SOUNDS = MIX_RUB + 6
};
extern const char *const mixer_names[MIX_SOUNDS];
void mixer_reset(void);
void mixer_set(int slot, const int16_t *pcm, int n);
void mixer_event(lebu_event_t e);
void mixer_grain(float strength, float across, bool lcd);
void mixer_rub(float speed);  /* refresh while moving; expires after 60 ms */

/* The original dry sounds. Step 1 plays at the recorded pitch. */
bool mixer_play(const int16_t *pcm, int n, float gain, float step, bool click);
bool mixer_render(int16_t *out, int n);  /* includes the room until silent */
