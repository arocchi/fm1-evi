/* SPDX-License-Identifier: MPL-2.0 */
/* Copyright (C) 2026 Jeff Croft (FM-1 Windsynth's wind_app, which this is adapted from) and Alessio Rocchi.
 * This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL
 * was not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/. */
/* The EVI instrument on the FM-1: wind control (wind_ctl: MIDI, the panel's keys, breath) into the EVI voice
 * (evi.c), with the settings that are saved (P_*) and the state the screen shows. It keeps the wa_* entry
 * points of FM-1 Windsynth's wind_app, so the platform (main_fm1.c, the host and the web shells) is unchanged.
 *
 * Threads: wa_render() runs in the audio interrupt and is the only caller of wind_ctl and of the voice's
 * render; wa_set() and wa_key() come from the UI. */
#pragma once
#include <stdint.h>
#include "evi.h"
#include "../wind/wind_ctl.h"
#include "../wind/wind_voice.h"            /* WV_SR */

#define WA_BLOCK 64                    /* frames per control block (1.45 ms) */

/* Parameters, by the slot they are saved in. The voice's own come first, in evi.h's order (P_k is EVI_k), and
 * grow at their end; the rig's start at P_RIG0 whatever the voice grows to, so a saved rig setting never
 * moves (0.1's mistake: RELEASE pushed them all along one slot and old saves read shifted). Slots between the
 * voice's last and P_RIG0 are empty. Add new rig settings at the end. */
#define P_RIG0 64
enum {
    P_VOL = EVI_VOL, P_BRLEV = EVI_BRLEV, P_RES = EVI_RES, P_SED = EVI_SED,
    P_SW_TM = EVI_SW_TM, P_SW_RECT = EVI_SW_RECT, P_SW_SAW = EVI_SW_SAW, P_SW_DBL = EVI_SW_DBL,
    P_TUNE = EVI_TUNE, P_FINE = EVI_FINE, P_SCALE = EVI_SCALE, P_PORT = EVI_PORT,
    P_TMSENS = EVI_TM_SENS, P_BRZERO = EVI_BR_ZERO, P_BRSENS = EVI_BR_SENS,
    P_CAL0 = EVI_CAL_KF,                               /* the model's unknowns, 0..1000 over their range */
    P_DRIVE = EVI_CAL_DRIVE, P_BRSLEW = EVI_CAL_BRSLEW, /* ...of which a factory preset may set these */
    P_PORTON = P_RIG0,                                 /* the portamento button (PLAY), latched */
    P_BSRC,                                            /* breath: CC 0..127, or 128 aftertouch */
    P_PSRC,                                            /* the portamento button from MIDI: CC, or 128 none */
    P_MIDICH,                                          /* 0 omni, 1..16 */
    P_SPEAKER, P_OCTAVE,
    P_TMRET,                                           /* the TM pad returns to centre when held still (manual) */
    /* the effects (wind_fx, after the voice; the Crumar had none): saved with each preset */
    P_RVTYPE,                                          /* Cloud, Hall, Plate, Room, Shimmer */
    P_RVMIX,                                           /* 0..100: 0 off, then 0.5 dB a step (a send) */
    P_RVDECAY, P_RVTONE, P_RVPRE, P_RVSIZE, P_RVMOD, P_RVLOW, P_RVSHIM,
    P_DLMODE,                                          /* WA_DL_TAPE or WA_DL_CLEAN */
    P_DLMIX,                                           /* 0..100: 0 off, then 0.5 dB a step (a send) */
    P_DLTIME,                                          /* ms */
    P_DLFB, P_DLDUCK,                                  /* 0..100 */
    P_RVBRTH,                                          /* the reverb by breath: -100 more when soft .. 100 more when hard */
    /* the mod matrix: slots saved with each preset, and one for every preset (the rig's). More at the end */
    P_M1SRC, P_M1DST, P_M1AMT,
    P_M2SRC, P_M2DST, P_M2AMT,
    P_M3SRC, P_M3DST, P_M3AMT,
    P_MASRC, P_MADST, P_MAAMT,
    P_CBITE, P_CPEDAL, P_CAUX1, P_CAUX2,               /* the CC each control comes on: 0..127, 128 aftertouch, -1 off */
    P_M4SRC, P_M4DST, P_M4AMT,                         /* a fourth slot saved with the preset, a second for every one */
    P_MBSRC, P_MBDST, P_MBAMT,
    P_NPARAMS
};
#define P_NCAL (EVI_NPARAMS - EVI_CAL_KF)
typedef char p_voice_fits[EVI_NPARAMS <= P_RIG0 ? 1 : -1];   /* the voice has outgrown its slots: move P_RIG0
                                                             * and bump PROJ_FORMAT */

typedef struct {
    const char *name;
    int16_t lo, hi, def;
} wa_param_t;
const wa_param_t *wa_param_info(int i);
const char *wa_param_name(int i);
int wa_param_global(int i);            /* 1: the player's and the rig's, not the sound's (kept out of presets) */
void wa_param_text(int i, int v, char *buf);   /* the value as the screen shows it (12 bytes) */
float wa_param_value(int i, int v);    /* the value the voice gets */

/* The mod matrix (the Mod page). Each slot adds amount x source to its destination's knob, and the sum is kept in
 * the knob's range. A source is 0 at rest: the controls and breath go to 1, the note counts octaves from C4 (below it, less
 * than 0), as it sounds: after TUNE, FINE, SCALE, the glide, the bend and the other slots' PITCH. An amount is in hundredths of the knob's range, so up to all of it;
 * but pitch: fifths of a semitone; DBL RATE: 1/20 of an octave, a ratio; the note to BR. LEV. or DBL RATE: hundredths of
 * an octave per octave, 100 % following it fully. */
#define WA_NMOD 6                              /* 1..4 the preset's, then ALL1 and ALL2 */
extern const uint8_t WA_MOD_AT[WA_NMOD];       /* each slot's source; its destination and amount follow */
int wa_mod_slot(int k);                        /* the slot a setting belongs to, -1 none */
float wa_mod_full(int slot);                   /* what a slot adds with its input at full, in its destination's units (the note: 0) */
enum { WA_MS_OFF, WA_MS_BREATH, WA_MS_BITE, WA_MS_NOTE, WA_MS_PEDAL, WA_MS_AUX1, WA_MS_AUX2, WA_MS_N };
#define WA_NCTL 4                              /* bite, pedal, aux 1, aux 2: P_CBITE.. */
enum { WA_MD_BRLEV, WA_MD_RES, WA_MD_SED, WA_MD_DRIVE, WA_MD_PITCH, WA_MD_VOL, WA_MD_DBLDEPTH, WA_MD_DBLRATE,
       WA_MD_DLMIX, WA_MD_RVMIX, WA_MD_PORT, WA_MD_N };
extern const uint8_t WA_MOD_PAR[WA_MD_N];      /* the setting each destination moves (pitch: TUNE) */
extern const char *const WA_MOD_SRC[WA_MS_N], *const WA_MOD_DST[WA_MD_N];
#define WA_MOD_PITCH_ST 0.2f                   /* semitones a step of the amount */

enum { WA_SPK_AUTO, WA_SPK_ON, WA_SPK_N };
enum { WA_DL_TAPE, WA_DL_CLEAN, WA_DL_N };     /* the delay's two modes: wind_fx's Tape and Digital */
extern const char *const WA_NOTE_NAME[12];

float wa_breath_map(float breath_in);  /* breath in -> breath used, as BREATH ZERO / SENS / CURVE make it */
float wa_port_time(int v);              /* PORT at v (0..100): the glide's time constant, s */

/* the MIDI that arrived lately, newest at (wa_midi_n - 1) % WA_MIDI_LOG (written in the audio interrupt) */
#define WA_MIDI_LOG 8u
typedef struct { uint8_t st, d1, d2; } wa_midi_t;
extern volatile wa_midi_t wa_midi_log[WA_MIDI_LOG];
extern volatile uint32_t wa_midi_n;

void wa_init(void);
void wa_set(int k, int v);
void wa_key(int note, int on);
void wa_panic(void);
void wa_render(int32_t *out_lr, uint32_t n, uint32_t gain_q12, int (*midi_in)(uint32_t *pkt));

typedef struct {
    float note, gate, breath, bend;    /* wind_ctl's note and gate; the voice's conditioned breath; TM -1..1 */
    float breath_in;                   /* the breath as it comes, 0..1 */
    float cutoff;                      /* Hz */
    float vca, duty;
    float pitch;                       /* semitones, as the oscillator plays (TM, tune, portamento) */
    float level;                       /* the output's peak in the last block, 0..1 */
    float voice;                       /* the voice's own: after VOL., before the effects and MASTER */
    int top;                           /* the note sounding (MIDI number), -1 none yet */
    int port;                          /* the portamento button, as the voice has it */
    float mod[WA_MD_N];                /* each destination's value now, in its setting's units (pitch: semitones added) */
    float slot[WA_NMOD];               /* what each slot adds now, in its destination's units (pitch: semitones) */
    float key;                         /* the note as a source: octaves from C4 */
    uint8_t ctl[WA_NCTL];              /* the controls as they came, 0..127 */
    uint32_t midi_seen;
    wc_mon_t mon;
} wa_state_t;
extern volatile wa_state_t wa_state;

/* the voice's waveform for the Wave page: two periods from the oscillator's start, after the filter, the VCA and
 * VOL. (before the effects and MASTER). The page sets `want`; the render fills it and clears `want`. */
#define WA_SCOPE_N 225
typedef struct {
    volatile int want;
    float y[WA_SCOPE_N];
} wa_scope_t;
extern wa_scope_t wa_scope;
