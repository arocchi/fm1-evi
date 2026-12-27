/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 Alessio Rocchi */
/* evi: a model of the Steiner-Crumar EVI's synthesizer voice, as portable C.
 *
 * One VCO (sawtooth, square, rectangle; DBL = sawtooth + rectangle with slow automatic PWM), an
 * SSM2040-style 4-pole OTA lowpass (exponential cutoff, linear resonance, soft saturation per stage), a
 * VCA, and no envelopes: breath alone articulates, balanced between the VCA and the filter by S.E.D.
 * See docs/voice-spec.md for where each behaviour comes from (MANUAL, DATASHEET, INFERENCE, UNKNOWN).
 *
 * Single-precision float, no allocation, no libm, no globals: a voice is a plain struct the caller owns,
 * so the same file builds for the FM-1, the host, WebAssembly and Android. */
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define EVI_OS 2                        /* oversampling of the oscillator and filter */
#define EVI_HB 32                       /* decimator history (power of two) */

/* Parameters, in the order they are saved: add new ones at the end. */
enum {
    /* the synth box, left to right as on the panel (MANUAL) */
    EVI_VOL, EVI_BRLEV, EVI_RES, EVI_SED,
    EVI_SW_TM, EVI_SW_RECT, EVI_SW_SAW, EVI_SW_DBL,   /* rocker switches 1..4: 0 down, 1 up */
    EVI_TUNE,                                         /* wide range, semitones */
    /* the instrument's side (MANUAL) */
    EVI_FINE,                                         /* cents */
    EVI_SCALE,                                        /* octave size: cents added per octave */
    EVI_PORT,                                         /* portamento time, SHORT 0 .. LONG 1 */
    EVI_TM_SENS, EVI_BR_ZERO, EVI_BR_SENS,            /* the trimpots under the cover */
    /* calibration: the unknowns, tuned by ear against recordings (not on any panel) */
    EVI_CAL_KF,                                       /* octaves the cutoff rises at full breath, S.E.D. + */
    EVI_CAL_FMIN,                                     /* share of that sweep left at S.E.D. - */
    EVI_CAL_FSVCA,                                    /* S.E.D. +: how fast breath opens the VCA (x breath) */
    EVI_CAL_VCALAW,                                   /* VCA law: 0 linear .. 1 exponential */
    EVI_CAL_REST,                                     /* resting cutoff at BR.LEV fully -, Hz */
    EVI_CAL_LEVOCT,                                   /* BR.LEV's range, octaves */
    EVI_CAL_DRIVE,                                    /* level into the filter's stages */
    EVI_CAL_ASYM,                                     /* the stages' asymmetry (even harmonics) */
    EVI_CAL_RESMAX,                                   /* resonance feedback at RES. fully + */
    EVI_CAL_RESCOMP,                                  /* passband loss made up as RES. rises: 0 none */
    EVI_CAL_RECT,                                     /* the rectangle's duty cycle */
    EVI_CAL_DBLRATE,                                  /* DBL's PWM, Hz */
    EVI_CAL_DBLDEPTH,                                 /* ...its depth, duty cycle +- */
    EVI_CAL_DBLTRACK,                                 /* no longer used (0.9.0: its rate following the pitch, 0..1); keeps its place */
    EVI_CAL_TMPW,                                     /* TM switch up: duty cycle change at full TM */
    EVI_CAL_TMRANGE,                                  /* semitones at full TM and TM SENS fully + */
    EVI_CAL_TMHP,                                     /* TM change-sensitive (returns to centre): 0 off, else its time, s */
    EVI_CAL_BRCURVE,                                  /* breath curve: - softer start, + quicker */
    EVI_CAL_BRSLEW,                                   /* breath smoothing, ms */
    EVI_CAL_PORTMIN, EVI_CAL_PORTMAX,                 /* PORT's time constant at SHORT and LONG, s */
    EVI_CAL_OUT,                                      /* output level */
    EVI_CAL_KNEE,                                     /* breath below this fades in on a soft curve (0: off) */
    EVI_CAL_DBLWAVE,                                  /* DBL's LFO: 1 triangle, 2 sawtooth */
    EVI_NPARAMS
};

enum { EVI_GRP_PANEL, EVI_GRP_INSTR, EVI_GRP_CAL };
enum { EVI_KNOB, EVI_SWITCH };

typedef struct {
    const char *id;                     /* short, stable: saved files and URLs use it */
    const char *label;                  /* as printed on the hardware (or a description for CAL) */
    uint8_t group, kind;
    float lo, hi, def;
    const char *unit;                   /* "" for a plain knob position 0..1 */
    const char *source;                 /* MANUAL, INFERENCE or UNKNOWN: where the behaviour comes from */
    const char *hint;                   /* the model's unknowns: what to listen for when tuning it ("" else) */
} evi_param_info_t;

const evi_param_info_t *evi_param_info(int id);
int evi_param_find(const char *id);     /* -1: none */

enum { EVI_R_LEV, EVI_R_RES, EVI_R_SED, EVI_R_DRIVE, EVI_R_VOL, EVI_R_TUNE, EVI_R_DEPTH, EVI_R_RATE, EVI_NRAMP };

typedef struct {                        /* what the voice is doing (for screens and tests) */
    float pitch;                        /* semitones, after portamento, TM, tune and scale */
    float hz;                           /* the oscillator */
    float breath;                       /* conditioned breath 0..1 */
    float cutoff;                       /* Hz */
    float vca;                          /* 0..1 */
    float duty;                         /* the rectangle's duty cycle now */
    float peak;                         /* the last render's peak output */
} evi_state_t;

typedef struct {
    float sr;
    float p[EVI_NPARAMS];
    /* inputs */
    float note;                         /* semitones (MIDI note number), the held note */
    int gate;                           /* a note is held */
    int port;                           /* the portamento button */
    float breath_in;                    /* 0..1 */
    float tm_in;                        /* -1..1: the touch modulator (pitch bend stands in for it) */
    /* state */
    float pitch, b, tm_lp, phase, lfo, s[4], dc_x, dc_y;
    float hb[EVI_HB * 2];
    uint32_t hb_i;
    /* what the mod matrix may move, as the last block left it: each block goes on from there in a straight line, but
     * jumps with a note that jumps */
    float at[EVI_NRAMP];
    int jump;
    /* coefficients, from the parameters */
    float port_step, k_slew, k_tmhp, k_dc;
    evi_state_t st;
} evi_voice_t;

void evi_init(evi_voice_t *v, float sample_rate);        /* every parameter at its default */
void evi_reset(evi_voice_t *v);                          /* silent, nothing held (parameters kept) */
void evi_set(evi_voice_t *v, int id, float value);       /* clamped to its range */
float evi_get(const evi_voice_t *v, int id);
float evi_ahead(const evi_voice_t *v, uint32_t n);        /* the note with its glide and the TM pad's bend, n samples on */

void evi_note(evi_voice_t *v, float note, int gate);     /* the note to play, and whether one is held */
void evi_breath(evi_voice_t *v, float breath);           /* 0..1 (breath CC / 127) */
void evi_tm(evi_voice_t *v, float tm);                   /* -1..1 */
void evi_port(evi_voice_t *v, int on);                   /* the portamento button */

float evi_vol_gain(float v);              /* VOL. 0..1 as a gain */
#define EVI_ROUND 0.6f                   /* the voice's level from which it is rounded off, towards 1 */
void evi_render(evi_voice_t *v, float *out, uint32_t n); /* mono, at the sample rate given to evi_init */
const evi_state_t *evi_state(const evi_voice_t *v);
float evi_breath_map(const evi_voice_t *v, float breath);  /* breath in -> breath used (no smoothing, no gate) */

#ifdef __cplusplus
}
#endif
