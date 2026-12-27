/* SPDX-License-Identifier: GPL-3.0-only */
/* EVI as a library: the whole FM-1 app (screen, presets, voice, effects) for the plugin and the Android app.
 *
 * Its state is not in the program's variables but in a block each instance owns: evp_state_size() bytes, set up by
 * evp_state_init(), and evp_bind()-ed on the calling thread before any other call (plugin/virtual-fm1/fel_state.py
 * rewrites the compiled core that way). So a DAW can hold any number of independent EVIs.
 *
 * Two threads may use one state, split as on the FM-1, where the audio interrupt runs in the middle of the screen's
 * loop: the audio thread calls evp_midi and evp_render, the other one everything else. evp_boot needs both stopped. */
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define EVP_BLOCK 64u                       /* evp_render's frames: the instrument's control block (1.45 ms) */
#define EVP_RATE 44117.647                  /* the FM-1's sample rate, which the instrument is written for */
#define EVP_NBUTTON 14u                     /* FX SEL ENV LFO EDIT GLO HOME SAVE ARP SEQ PLAY REC OCT- OCT+ */
#define EVP_NKEY 27u                        /* from F3 */
#define EVP_NKNOB 7u                        /* SELECT ALGORITHM PRESETS KNOB1..4 */

void evp_bind(void *state);                 /* these three are written by fel_state.py */
uint64_t evp_state_size(void);
int evp_state_init(void *state);

/* audio thread */
int evp_midi(uint32_t st, uint32_t d1, uint32_t d2);        /* 0: the queue is full */
void evp_render(int32_t *stereo);           /* EVP_BLOCK frames, 24-bit values */

/* the other thread */
void evp_boot(int animate);                 /* power on from what is stored; animate: the start-up screen */
void evp_tick(uint32_t ms);                 /* that much time passes: input, autosave, a screen frame */
void evp_button(uint32_t b, int down);
void evp_key(uint32_t k, int down);
void evp_knob(uint32_t k, int32_t steps);
const uint16_t *evp_screen(void);           /* 240 x 240, RGB565, byte-swapped as the panel takes it */
void evp_lights(uint32_t *buttons, uint32_t *keys, uint32_t *dim_keys);

/* what the FM-1 keeps in flash: the sound being played and the player's presets, as numbered objects */
uint32_t evp_nobjects(void);
uint32_t evp_object_max(void);
void evp_flush(void);                       /* unsaved changes into the objects */
int evp_object_get(uint32_t id, uint8_t *dst);              /* its bytes, -1: none */
void evp_object_put(uint32_t id, const uint8_t *src, int n);        /* before evp_boot; n < 0: none */

#ifdef __cplusplus
}
#endif
