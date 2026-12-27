/* SPDX-License-Identifier: GPL-3.0-only */
/* EVI app (from Windsynth's): the project (everything that is saved) and the app's entry points. Included by the unity
 * build after gfx.c (drawing helpers in scope) and by the host simulator. (FoMni's app.h, reshaped.) */
#pragma once
#include <stdint.h>
#include "plat.h"
#include "../evi/evi_app.h"

#ifndef OM_VERSION                       /* a release build passes its own (tools/build.py --release) */
#define OM_VERSION "DEV"
#endif
#define PROJ_MAGIC 0x31495645u           /* "EVI1": never a Windsynth, FiMba or FoMni project */
/* The format counts the settings a project holds: a newer version reads an older project's values and
 * gives the settings it lacks their defaults (its spare bytes, zeros, are never taken for settings).
 * Add a setting at the end of P_*, bump the format, and add its count here. */
#define PROJ_FORMAT 12u                  /* 1: the first (its rig settings moved when the voice grew: not read);
                                          * 2: the rig's settings at fixed slots from P_RIG0 (71 values);
                                          * 3: the effects after them (85 values);
                                          * 4: the reverb by breath;
                                          * 5: the same values; the model's sound (DRIVE...) goes with the presets;
                                          * 6: the same values; the player's presets apart from the factory's;
                                          * 7: BR SLEW 5 ms where it was 4;
                                          * 8: DBL LFO, and DBL DPTH up to 100 % (was 48);
                                          * 9: the factory presets in another order;
                                          * 10: the mod matrix after the reverb by breath (98 values);
                                          * 11: the controls' CCs. 12: two more mod slots */
#define PROJ_NPAR_OF(f) ((f) >= 12u ? P_NPARAMS : (f) == 11u ? 102 : (f) == 10u ? 98 : (f) >= 4u ? 86 : (f) == 3u ? 85 : (f) == 2u ? 71 : 45)

typedef struct {
    uint32_t magic, format;
    int16_t par[P_NPARAMS];              /* evi_app.h P_*: the sound being played (the edit buffer) and the rig */
    uint8_t preset;                      /* the preset it came from: a factory one, or USER0 + one of the player's */
    uint8_t rsv[31];                     /* room to grow: an older, shorter project loads (zeros here) */
} project_t;

extern project_t proj;

void project_defaults(void);
int project_load(void);                  /* 0 = loaded; else defaults are in place */
int project_save(void);                  /* 0 = saved and verified */
void project_apply(void);                /* every value to the engine (boot, load) */
#ifdef OM_HOST
void project_forget(void);               /* the host's restart: the preset cache dropped, as RAM is */
#endif

/* presets, by slot: the factory's from 0 (factory.inc, never written), the player's from USER0, 16 to a bank object */
#define USER0 64
#define NUSER 32
#define NPRESETS 64                      /* (slots before PROJ_FORMAT 6, and the most the factory's may be) */
#define PRESET_NPAR 112                  /* room per preset: settings to come fit without a new format */
int preset_used(int slot);
int preset_step(int slot, int dir);      /* the next one that holds a sound, that way; itself at an end */
int preset_free(void);                   /* the player's first empty slot, -1: none */
void preset_load(int slot);              /* its sound into the project, applied (the rig is kept) */
int preset_store(int slot, const uint8_t w[4]);      /* the project's sound into a slot of the player's, named: 0 = saved */
int preset_edited(void);                 /* 1: the sound differs from its preset's */
void preset_peek(void);                  /* the project's preset as stored, for preset_edited (project_load) */
const char *preset_title(int slot);      /* its name, 0: empty (the player's: until the next call) */
int preset_words(int slot, uint8_t w[4]);            /* the words of it, 0: it has none */
void project_share(char *t);             /* the sound being played as a preset code (89 bytes) */

void ui_init(void);
void ui_splash(void);                   /* start-up: the first screen, before anything is loaded */
void ui_boot(void);                     /* after ui_init: the panel powers up, then the Synth page */
void ui_screen_safe(uint32_t pc, int starting);
void ui_screen_crash(const uint32_t v[5]);
void ui_screen_restarted(uint32_t pc);
void ui_frame(void);
void ui_input_only(void);
#ifdef OM_HOST
void ui_repaint(void);
#endif
int ui_dirty(void);
void ui_mark_dirty(void);                /* unsaved again: autosave writes it */
void ui_say(const char *a, const char *b);
