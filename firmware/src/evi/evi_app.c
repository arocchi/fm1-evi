/* SPDX-License-Identifier: MPL-2.0 */
/* Copyright (C) 2026 Jeff Croft (FM-1 Windsynth's wind_app, which this is adapted from) and Alessio Rocchi.
 * This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL
 * was not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/. */
/* The EVI instrument on the FM-1: see evi_app.h. */
#include "evi_app.h"
#include "../dsp/fastmath.h"
#include "../wind/wind_fx.h"

const char *const WA_NOTE_NAME[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

/* the knobs' names on the screen (the panel's, short enough for a quarter of it) */
static const char *const NAME[P_NPARAMS] = {
    [P_VOL] = "VOL.", [P_BRLEV] = "BR.LEV.", [P_RES] = "RES.", [P_SED] = "S.E.D.",
    [P_SW_TM] = "TM", [P_SW_RECT] = "RECT", [P_SW_SAW] = "SAW/SQ", [P_SW_DBL] = "DBL",
    [P_TUNE] = "TUNE", [P_FINE] = "FINE", [P_SCALE] = "SCALE", [P_PORT] = "PORT",
    [P_TMSENS] = "TM SENS", [P_BRZERO] = "BR ZERO", [P_BRSENS] = "BR SENS",
    [EVI_CAL_KF] = "BR>CUT", [EVI_CAL_FMIN] = "SWEEP -", [EVI_CAL_FSVCA] = "VCA +",
    [EVI_CAL_VCALAW] = "VCA LAW", [EVI_CAL_REST] = "REST", [EVI_CAL_LEVOCT] = "LEV RNG",
    [EVI_CAL_DRIVE] = "DRIVE", [EVI_CAL_ASYM] = "ASYM", [EVI_CAL_RESMAX] = "RES MAX",
    [EVI_CAL_RESCOMP] = "RES CMP", [EVI_CAL_RECT] = "RECT", [EVI_CAL_DBLRATE] = "DBL RATE",
    [EVI_CAL_DBLDEPTH] = "DBL DPTH", [EVI_CAL_DBLTRACK] = "", [EVI_CAL_TMPW] = "TM>PW",
    [EVI_CAL_TMRANGE] = "RANGE", [EVI_CAL_TMHP] = "TM RET", [EVI_CAL_BRCURVE] = "CURVE",
    [EVI_CAL_BRSLEW] = "BR SLEW", [EVI_CAL_PORTMIN] = "PORT MIN", [EVI_CAL_PORTMAX] = "PORT MAX",
    [EVI_CAL_OUT] = "OUTPUT", [EVI_CAL_KNEE] = "KNEE", [EVI_CAL_DBLWAVE] = "DBL LFO",
    [P_PORTON] = "PORT BTN", [P_BSRC] = "SOURCE", [P_PSRC] = "PORT CC", [P_MIDICH] = "MIDI CH",
    [P_SPEAKER] = "SPEAKER", [P_OCTAVE] = "OCTAVE", [P_TMRET] = "RETURN",
    [P_RVTYPE] = "TYPE", [P_RVMIX] = "MIX", [P_RVDECAY] = "DECAY", [P_RVTONE] = "TONE", [P_RVPRE] = "PRE-DLY",
    [P_RVSIZE] = "SIZE", [P_RVMOD] = "MOD", [P_RVLOW] = "LOW END", [P_RVSHIM] = "SHIMMER",
    [P_DLMODE] = "MODE", [P_DLMIX] = "MIX", [P_DLTIME] = "TIME", [P_DLFB] = "FEEDBACK", [P_DLDUCK] = "DUCK",
    [P_RVBRTH] = "BY BREATH",
    [P_M1SRC] = "SOURCE", [P_M1DST] = "DEST", [P_M1AMT] = "AMOUNT", [P_M2SRC] = "SOURCE", [P_M2DST] = "DEST",
    [P_M2AMT] = "AMOUNT", [P_M3SRC] = "SOURCE", [P_M3DST] = "DEST", [P_M3AMT] = "AMOUNT",
    [P_CBITE] = "BITE", [P_CPEDAL] = "PEDAL", [P_CAUX1] = "AUX 1", [P_CAUX2] = "AUX 2",
    [P_MASRC] = "SOURCE", [P_MADST] = "DEST", [P_MAAMT] = "AMOUNT",
    [P_M4SRC] = "SOURCE", [P_M4DST] = "DEST", [P_M4AMT] = "AMOUNT",
    [P_MBSRC] = "SOURCE", [P_MBDST] = "DEST", [P_MBAMT] = "AMOUNT",
};
static const char *const RV_TYPE[WF_RV_NTYPE] = {"CLOUD", "HALL", "PLATE", "ROOM", "SHIMMER"};

const char *const WA_MOD_SRC[WA_MS_N] = {"OFF", "BITE", "BREATH", "NOTE", "PEDAL", "AUX 1", "AUX 2"};
const char *const WA_MOD_DST[WA_MD_N] = {"BR. LEV.", "RES.", "S.E.D.", "DRIVE", "PITCH", "VOL.", "DBL DPTH", "DBL RATE",
                                         "DLY MIX", "REV MIX", "PORT"};
const uint8_t WA_MOD_PAR[WA_MD_N] = {P_BRLEV, P_RES, P_SED, P_DRIVE, P_TUNE, P_VOL, EVI_CAL_DBLDEPTH, EVI_CAL_DBLRATE,
                                     P_DLMIX, P_RVMIX, P_PORT};

const uint8_t WA_MOD_AT[WA_NMOD] = {P_M1SRC, P_M2SRC, P_M3SRC, P_M4SRC, P_MASRC, P_MBSRC};
int wa_mod_slot(int k)
{
    int i;
    for (i = 0; i < WA_NMOD; i++)
        if (k >= WA_MOD_AT[i] && k < WA_MOD_AT[i] + 3)
            return i;
    return -1;
}

static wa_param_t PARAMS[P_NPARAMS];
static evi_voice_t voice;
static uint8_t port_btn, port_cc, psrc = 65, tm_ret;
static float tm_ret_time = 0.3f;        /* the model's TM RET: used while RETURN is on */
volatile wa_state_t wa_state;
volatile wa_midi_t wa_midi_log[WA_MIDI_LOG];
volatile uint32_t wa_midi_n;

static int16_t rnd(float x) { return (int16_t)(x < 0.f ? x - 0.5f : x + 0.5f); }

static void params_init(void)
{
    int i;
    if (PARAMS[P_VOL].name)
        return;
    for (i = EVI_NPARAMS; i < P_RIG0; i++)          /* the empty slots: nothing to set, never shown */
        PARAMS[i] = (wa_param_t){"", 0, 0, 0};
    for (i = 0; i < EVI_NPARAMS; i++) {
        const evi_param_info_t *e = evi_param_info(i);
        wa_param_t *p = &PARAMS[i];
        p->name = NAME[i];
        if (e->kind == EVI_SWITCH)
            p->lo = 0, p->hi = 1, p->def = rnd(e->def);
        else if (i == P_TUNE || i == P_FINE || i == P_SCALE)
            p->lo = rnd(e->lo), p->hi = rnd(e->hi), p->def = rnd(e->def);   /* semitones, cents */
        else if (i == EVI_CAL_DBLWAVE)
            p->lo = 1, p->hi = 2, p->def = 1;
        else if (i < EVI_CAL_KF)
            p->lo = 0, p->hi = 100, p->def = rnd(e->def * 100.f);          /* a knob: 0..100 */
        else
            p->lo = 0, p->hi = 1000, p->def = rnd((e->def - e->lo) / (e->hi - e->lo) * 1000.f);
    }
    PARAMS[P_PORTON] = (wa_param_t){NAME[P_PORTON], 0, 1, 0};
    PARAMS[P_BSRC] = (wa_param_t){NAME[P_BSRC], 0, 128, 2};
    PARAMS[P_PSRC] = (wa_param_t){NAME[P_PSRC], 0, 128, 65};
    PARAMS[P_MIDICH] = (wa_param_t){NAME[P_MIDICH], 0, 16, 0};
    PARAMS[P_SPEAKER] = (wa_param_t){NAME[P_SPEAKER], 0, WA_SPK_N - 1, WA_SPK_AUTO};
    PARAMS[P_OCTAVE] = (wa_param_t){NAME[P_OCTAVE], -2, 2, 0};
    PARAMS[P_TMRET] = (wa_param_t){NAME[P_TMRET], 0, 1, 0};
    /* the effects. Hall, Mod 25, Decay 44, Mix 51 as chosen by ear (claude/fm1-effects-comparison.md); Tape at
     * 350 ms, Feedback 45, the ducking off; the delay's Mix 0 (off) to start */
    PARAMS[P_RVTYPE] = (wa_param_t){NAME[P_RVTYPE], 0, WF_RV_NTYPE - 1, WF_RV_HALL};
    PARAMS[P_RVMIX] = (wa_param_t){NAME[P_RVMIX], 0, 100, 51};
    PARAMS[P_RVDECAY] = (wa_param_t){NAME[P_RVDECAY], 0, 100, 44};
    PARAMS[P_RVTONE] = (wa_param_t){NAME[P_RVTONE], 0, 100, 60};
    PARAMS[P_RVPRE] = (wa_param_t){NAME[P_RVPRE], 0, WF_PRE_MAX_MS, 20};
    PARAMS[P_RVSIZE] = (wa_param_t){NAME[P_RVSIZE], 0, 100, 50};
    PARAMS[P_RVMOD] = (wa_param_t){NAME[P_RVMOD], 0, 100, 25};
    PARAMS[P_RVLOW] = (wa_param_t){NAME[P_RVLOW], -50, 50, 0};
    PARAMS[P_RVSHIM] = (wa_param_t){NAME[P_RVSHIM], 0, 100, 50};
    PARAMS[P_DLMODE] = (wa_param_t){NAME[P_DLMODE], 0, WA_DL_N - 1, WA_DL_TAPE};
    PARAMS[P_DLMIX] = (wa_param_t){NAME[P_DLMIX], 0, 100, 0};
    PARAMS[P_DLTIME] = (wa_param_t){NAME[P_DLTIME], 20, 1100, 350};   /* (the full-rate line: 1.1 s at most) */
    PARAMS[P_DLFB] = (wa_param_t){NAME[P_DLFB], 0, 100, 45};
    PARAMS[P_DLDUCK] = (wa_param_t){NAME[P_DLDUCK], 0, 100, 0};
    PARAMS[P_RVBRTH] = (wa_param_t){NAME[P_RVBRTH], -100, 100, 0};
    for (i = 0; i < WA_NMOD; i++) {                    /* the mod slots: off */
        int k = WA_MOD_AT[i];
        PARAMS[k] = (wa_param_t){NAME[k], 0, WA_MS_N - 1, WA_MS_OFF};
        PARAMS[k + 1] = (wa_param_t){NAME[k + 1], 0, WA_MD_N - 1, WA_MD_BRLEV};
        PARAMS[k + 2] = (wa_param_t){NAME[k + 2], -100, 100, 0};
    }
    PARAMS[P_CBITE] = (wa_param_t){NAME[P_CBITE], -1, 128, 1};           /* mod wheel, as many controllers send it */
    PARAMS[P_CPEDAL] = (wa_param_t){NAME[P_CPEDAL], -1, 128, 4};         /* MIDI's foot controller */
    PARAMS[P_CAUX1] = (wa_param_t){NAME[P_CAUX1], -1, 128, -1};
    PARAMS[P_CAUX2] = (wa_param_t){NAME[P_CAUX2], -1, 128, -1};
    PARAMS[EVI_CAL_TMHP].lo = 25;                      /* TM RET: a time (RETURN turns it on and off) */
    PARAMS[EVI_CAL_TMHP].def = 150;                    /* 0.3 s */
}

const wa_param_t *wa_param_info(int i)
{
    params_init();
    return &PARAMS[i >= 0 && i < P_NPARAMS ? i : 0];
}
const char *wa_param_name(int i) { return wa_param_info(i)->name; }

int wa_param_global(int i)
{
    switch (i) {
    case P_VOL: case P_BRLEV: case P_RES: case P_SED: case P_SW_TM: case P_SW_RECT: case P_SW_SAW: case P_SW_DBL:
    case P_TUNE: case P_PORT: case P_TMSENS:
    case P_RVTYPE: case P_RVMIX: case P_RVDECAY: case P_RVTONE: case P_RVPRE: case P_RVSIZE: case P_RVMOD:
    case P_RVLOW: case P_RVSHIM: case P_DLMODE: case P_DLMIX: case P_DLTIME: case P_DLFB: case P_DLDUCK:
    case P_RVBRTH:
    case P_M1SRC: case P_M1DST: case P_M1AMT: case P_M2SRC: case P_M2DST: case P_M2AMT:
    case P_M3SRC: case P_M3DST: case P_M3AMT: case P_M4SRC: case P_M4DST: case P_M4AMT:
        return 0;                      /* the sound: the synth box, TUNE, PORT, TM SENS and the effects, the mod slots 1-4 */
    case EVI_CAL_KF: case EVI_CAL_FMIN: case EVI_CAL_FSVCA: case EVI_CAL_VCALAW: case EVI_CAL_REST: case EVI_CAL_LEVOCT:
    case EVI_CAL_DRIVE: case EVI_CAL_ASYM: case EVI_CAL_RESMAX: case EVI_CAL_RESCOMP: case EVI_CAL_RECT:
    case EVI_CAL_TMPW: case EVI_CAL_DBLRATE: case EVI_CAL_DBLDEPTH: case EVI_CAL_DBLTRACK:
    case EVI_CAL_DBLWAVE:
        return 0;                      /* and the half of the model that makes it (BANK_FORMAT 3) */
    case EVI_CAL_BRSLEW:
        return 0;                      /* the attack (BANK_FORMAT 4) */
    default:
        return 1;                      /* the player and his instrument: breath, TM RANGE and RET, PORT's ends, the rig, the mod slots ALL */
    }
}

float wa_param_value(int i, int v)
{
    const evi_param_info_t *e = evi_param_info(i);
    if (!e)
        return (float)v;
    if (e->kind == EVI_SWITCH || i == P_TUNE || i == P_FINE || i == P_SCALE || i == EVI_CAL_DBLWAVE)
        return (float)v;
    if (i < EVI_CAL_KF)
        return (float)v * 0.01f;
    return e->lo + (e->hi - e->lo) * (float)v * 0.001f;
}

/* ------------------------------------------------------------ text (no C library on the device) --- */
static char *put_u(char *b, uint32_t v)
{
    char t[12];
    int n = 0;
    do {
        t[n++] = (char)('0' + v % 10u);
        v /= 10u;
    } while (v);
    while (n)
        *b++ = t[--n];
    *b = 0;
    return b;
}
static char *put_s(char *b, const char *s)
{
    while (*s)
        *b++ = *s++;
    *b = 0;
    return b;
}
static char *put_i(char *b, int v, int plus)
{
    if (v < 0)
        *b++ = '-', v = -v;
    else if (plus && v > 0)
        *b++ = '+';
    return put_u(b, (uint32_t)v);
}
/* x with d decimals (d 0..3) */
static char *put_f(char *b, float x, int d)
{
    static const int P10[4] = {1, 10, 100, 1000};
    int32_t q;
    if (x < 0.f)
        *b++ = '-', x = -x;
    q = (int32_t)(x * (float)P10[d] + 0.5f);
    b = put_u(b, (uint32_t)(q / P10[d]));
    if (d) {
        int k;
        *b++ = '.';
        for (k = d - 1; k >= 0; k--)
            *b++ = (char)('0' + q / P10[k] % 10);
        *b = 0;
    }
    return b;
}

static uint8_t mod_src[WA_NMOD], mod_dst[WA_NMOD];
static int8_t mod_amt[WA_NMOD];

/* what one step of an amount does with its source at full (the note: per octave), in the destination's units. The
 * note's tracking is in hundredths, 100 following it fully: an octave of cutoff, or twice the DBL rate, an octave.
 * DBL RATE's is in octaves: the slots multiply it. */
static float mod_step(int s, int d)
{
    const wa_param_t *p = &PARAMS[WA_MOD_PAR[d]];
    if (d == WA_MD_PITCH)
        return WA_MOD_PITCH_ST;
    if (d == WA_MD_DBLRATE)
        return s == WA_MS_NOTE ? 0.01f : 0.05f;
    if (d == WA_MD_BRLEV && s == WA_MS_NOTE)
        return 1.0f / voice.p[EVI_CAL_LEVOCT];
    return (float)(p->hi - p->lo) * 0.01f;
}

/* DBL RATE's knob at v, `oct` octaves up: on the knob's scale (past its ends too, as far as the voice goes) */
static float rate_up(float v, float oct)
{
    const evi_param_info_t *e = evi_param_info(EVI_CAL_DBLRATE);
    float hz = (e->lo + (e->hi - e->lo) * v * 0.001f) * fm_exp2f(oct);
    hz = hz < 0.01f ? 0.01f : hz > 64.0f ? 64.0f : hz;
    return (hz - e->lo) / (e->hi - e->lo) * 1000.0f;
}

/* an amount, in its destination's units */
static void amount_text(int src, int d, int v, char *t)
{
    float x;
    if (!v) {
        put_s(t, "0");
        return;
    }
    if (d == WA_MD_DBLRATE && src != WA_MS_NOTE) {   /* times as fast */
        x = fm_exp2f((float)v * 0.05f);
        *t++ = 'x';
        put_f(t, x, x < 9.95f ? 2 : 1);
        return;
    }
    *t++ = v < 0 ? '-' : '+';
    v = v < 0 ? -v : v;
    if (src == WA_MS_NOTE && (d == WA_MD_BRLEV || d == WA_MD_DBLRATE)) {
        put_s(put_u(t, (uint32_t)v), "%");
        return;
    }
    switch (d) {
    case WA_MD_DRIVE:
        x = wa_param_value(WA_MOD_PAR[d], 10 * v) - wa_param_value(WA_MOD_PAR[d], 0);
        put_f(t, x, 2);
        return;
    case WA_MD_PITCH: put_s(put_f(t, (float)v * WA_MOD_PITCH_ST, 1), " st"); return;
    case WA_MD_DBLDEPTH: put_s(put_u(t, (uint32_t)v), "%"); return;
    case WA_MD_DLMIX: case WA_MD_RVMIX: put_s(put_f(t, (float)v * 0.5f, v & 1), " dB"); return;
    default: put_f(t, (float)v * 0.1f, 1); return;
    }
}

void wa_param_text(int i, int v, char *t)
{
    const evi_param_info_t *e = evi_param_info(i);
    t[0] = 0;
    if (wa_mod_slot(i) >= 0) {
        int s = wa_mod_slot(i), w = i - WA_MOD_AT[s];
        if (w == 0)
            put_s(t, WA_MOD_SRC[v >= 0 && v < WA_MS_N ? v : 0]);
        else if (w == 1)
            put_s(t, WA_MOD_DST[v >= 0 && v < WA_MD_N ? v : 0]);
        else
            amount_text(mod_src[s], mod_dst[s], v, t);
        return;
    }
    switch (i) {
    case P_BRLEV: case P_SED:                       /* marked - and + either side of 12 o'clock */
        if (v == 50) put_s(t, "0");
        else { t[0] = v < 50 ? '-' : '+'; put_f(t + 1, (float)(v < 50 ? 50 - v : v - 50) * 0.1f, 1); }
        return;
    case P_VOL: case P_RES: case P_TMSENS: case P_BRZERO: case P_BRSENS:
        put_f(t, (float)v * 0.1f, 1);               /* 0 .. 10 */
        return;
    case P_PORT: {                                  /* its time constant */
        float s = wa_port_time(v);
        if (s < 0.9995f)
            put_s(put_u(t, (uint32_t)(s * 1000.0f + 0.5f)), " ms");
        else
            put_s(put_f(t, s, s < 9.95f ? 2 : 1), " s");
        return;
    }
    case P_SW_TM: case P_SW_RECT: case P_SW_SAW: case P_SW_DBL:
        put_s(t, v ? "UP" : "DOWN");
        return;
    case P_TUNE: put_s(put_i(t, v, 1), " st"); return;
    case P_FINE: put_s(put_i(t, v, 1), "c"); return;
    case P_SCALE: if (v == 0) put_s(t, "2:1"); else put_s(put_i(t, v, 1), "c"); return;   /* 2:1: equal temperament */
    case P_TMRET: put_s(t, v ? "CENTRE" : "HOLD"); return;
    case EVI_CAL_TMRANGE: put_s(put_f(t, wa_param_value(i, v), 1), " st"); return;
    case EVI_CAL_KNEE:                              /* in breath steps, as the controller sends them */
        if (v == 0) put_s(t, "OFF"); else put_u(put_s(t, "CC "), (uint32_t)(wa_param_value(i, v) * 127.0f + 0.5f));
        return;
    case EVI_CAL_BRSLEW: case EVI_CAL_PORTMIN:     /* ms reads better than 0.004 s */
        put_s(put_f(t, wa_param_value(i, v) * (i == EVI_CAL_BRSLEW ? 1.0f : 1000.0f), 1), " ms");
        return;
    case EVI_CAL_BRCURVE: {
        float c = wa_param_value(i, v);
        if (c > -0.005f && c < 0.005f) put_s(t, "LIN");
        else { t[0] = c < 0.f ? '-' : '+'; put_f(t + 1, c < 0.f ? -c * 10.f : c * 10.f, 1); }
        return;
    }
    case P_PORTON: put_s(t, v ? "ON" : "OFF"); return;
    case P_CBITE: case P_CPEDAL: case P_CAUX1: case P_CAUX2:
        if (v < 0) { put_s(t, "OFF"); return; }
        /* fall through */
    case P_BSRC: if (v >= 128) put_s(t, "AT"); else put_u(put_s(t, "CC"), (uint32_t)v); return;
    case P_PSRC: if (v >= 128) put_s(t, "OFF"); else put_u(put_s(t, "CC"), (uint32_t)v); return;
    case P_MIDICH: if (v == 0) put_s(t, "OMNI"); else put_u(t, (uint32_t)v); return;
    case P_SPEAKER: put_s(t, v == WA_SPK_ON ? "ON" : "AUTO"); return;
    case P_OCTAVE: put_i(t, v, 1); return;
    case P_RVTYPE: put_s(t, RV_TYPE[v >= 0 && v < WF_RV_NTYPE ? v : 0]); return;
    case P_RVDECAY: {                               /* the reverb time, RT60 */
        float s = wf_decay_s((float)v * 0.01f);
        put_s(put_f(t, s, s < 9.95f ? 1 : 0), " s");
        return;
    }
    case P_RVPRE: case P_DLTIME: put_s(put_u(t, (uint32_t)v), " ms"); return;
    case EVI_CAL_DBLWAVE: put_s(t, v == 1 ? "TRI" : "SAW"); return;
    case EVI_CAL_DBLDEPTH:
        put_s(put_u(t, (uint32_t)(wa_param_value(i, v) * 100.0f + 0.5f)), "%");
        return;
    case EVI_CAL_DRIVE: put_f(t, wa_param_value(i, v), 2); return;
    case P_RVLOW: case P_RVBRTH: if (v == 0) put_s(t, "0"); else put_i(t, v, 1); return;
    case P_DLMODE: put_s(t, v == WA_DL_CLEAN ? "CLEAN" : "TAPE"); return;
    case P_DLDUCK: if (v == 0) put_s(t, "OFF"); else put_u(t, (uint32_t)v); return;
    case P_RVMIX: case P_DLMIX: if (v == 0) put_s(t, "OFF"); else put_u(t, (uint32_t)v); return;
    case P_RVTONE: case P_RVSIZE: case P_RVMOD: case P_RVSHIM: case P_DLFB: put_u(t, (uint32_t)v); return;
    default: break;
    }
    if (e) {                                         /* the model: its value, in its unit */
        float x = wa_param_value(i, v), a = x < 0.f ? -x : x;
        char *b = put_f(t, x, a >= 100.f ? 0 : a >= 10.f ? 1 : a >= 1.f || e->unit[0] ? 2 : 3);
        if (e->unit[0] == 'x' || e->unit[0] == 's')  /* "4.0x", "0.30s"; "6.0 oct", "15 Hz" */
            put_s(b, e->unit);
        else if (e->unit[0] && e->unit[0] != 'c')    /* (not "ct": too wide) */
            put_s(put_s(b, " "), e->unit);
    }
}

/* ------------------------------------------------------------ the panel's keys --- */
#define KQ 32u
static volatile uint32_t kq[KQ];
static volatile uint32_t kq_w, kq_r;
#define KQ_PANIC 0xFFFFFFFFu
static void kq_put(uint32_t v)
{
    if (kq_w - kq_r >= KQ)
        return;
    kq[kq_w % KQ] = v;
    __asm__ volatile("" ::: "memory");
    kq_w++;
}
void wa_key(int note, int on) { kq_put((uint32_t)(note & 0x7F) | (on ? 0x100u : 0u)); }
void wa_panic(void) { kq_put(KQ_PANIC); }

/* ------------------------------------------------------------ settings --- */
/* The mod matrix, in the audio interrupt before each block. A destination that no slot moves is left to wa_set; one
 * that a slot has just let go gets its knob's value back. */
static uint8_t ctl_in[WA_NCTL];                      /* the controls' last values */
static int16_t ctl_cc[WA_NCTL] = {1, 4, -1, -1};     /* ...and what they come on (P_CBITE..) */
static uint8_t glide5, seen65;                       /* CC5, the glide strip; a portamento switch has come too */
static volatile int16_t knob[WA_MD_N];               /* each destination's setting, as wa_set had it last */
static void mod_put(int d, float v, int held)        /* v: in the setting's units; held: by a slot */
{
    int k = WA_MOD_PAR[d];
    const wa_param_t *p = &PARAMS[k];
    if (d != WA_MD_PITCH && d != WA_MD_DBLRATE)      /* (pitch: semitones on top of TUNE; the rate: rate_up's limits) */
        v = v < (float)p->lo ? (float)p->lo : v > (float)p->hi ? (float)p->hi : v;
    wa_state.mod[d] = d == WA_MD_PITCH ? v - (float)knob[d] : v;
    if (d == WA_MD_PORT) {
        evi_set(&voice, EVI_PORT, v * 0.01f * (glide5 ? (float)glide5 * (1.0f / 127.0f) : 1.0f));
    } else if (d == WA_MD_DLMIX || d == WA_MD_RVMIX) {
        /* a slot that takes a mix to 0 leaves it on, at -50 dB: switching on clears its buffers, too much work
         * for every bite */
        float mix = held && v < 0.1f ? 0.001f : v * 0.01f;
        if (d == WA_MD_DLMIX)
            wf_cfg.dl_mix = mix;
        else
            wf_cfg.rv_mix = mix;
    } else if (d == WA_MD_PITCH) {
        voice.p[k] = v;
    } else if (k < EVI_CAL_KF) {
        voice.p[k] = v * 0.01f;
    } else {
        const evi_param_info_t *e = evi_param_info(k);
        voice.p[k] = e->lo + (e->hi - e->lo) * v * 0.001f;
    }
}
static void mod_block(void)
{
    static const uint8_t CTL_SRC[WA_NCTL] = {WA_MS_BITE, WA_MS_PEDAL, WA_MS_AUX1, WA_MS_AUX2};
    static uint8_t on[WA_MD_N];
    static float ctl[WA_NCTL];
    float src[WA_MS_N], sum[WA_MD_N], key;
    uint8_t use[WA_MD_N];
    int i, d;
    for (i = 0; i < WA_NCTL; i++) {                  /* 7 ms: 128 steps, and a controller's few messages, made smooth */
        float x = (float)ctl_in[i] * (1.0f / 127.0f);
        ctl[i] += (x - ctl[i]) * 0.18f;
        if (fm_fabsf(x - ctl[i]) < 0.0005f)
            ctl[i] = x;
        src[CTL_SRC[i]] = ctl[i];
        wa_state.ctl[i] = ctl_in[i];
    }
    src[WA_MS_OFF] = 0.0f;
    src[WA_MS_BREATH] = evi_state(&voice)->breath;   /* as the voice has it: after the Breath page */
    /* the pitch that sounds, as the voice makes it: the note (OCTAVE in it) or its glide, TUNE, FINE, the pad's bend (a
     * block old), what the other inputs' slots add to PITCH, and SCALE. NOTE to PITCH alone is left out: it would feed
     * itself */
    key = (voice.port ? voice.pitch : voice.note) + (float)knob[WA_MD_PITCH] + voice.p[EVI_FINE] * 0.01f + evi_state(&voice)->bend;
    for (i = 0; i < WA_NMOD; i++)
        if (mod_dst[i] == WA_MD_PITCH && mod_src[i] != WA_MS_NOTE)
            key += (float)mod_amt[i] * src[mod_src[i]] * WA_MOD_PITCH_ST;
    src[WA_MS_NOTE] = (key - 60.0f) * (1.0f + voice.p[EVI_SCALE] * (1.0f / 1200.0f)) * (1.0f / 12.0f);
    wa_state.key = src[WA_MS_NOTE];
    for (d = 0; d < WA_MD_N; d++)
        sum[d] = 0.0f, use[d] = 0;
    for (i = 0; i < WA_NMOD; i++) {
        float add = 0.0f;
        if (mod_src[i] && mod_amt[i]) {
            d = mod_dst[i];
            add = (float)mod_amt[i] * src[mod_src[i]] * mod_step(mod_src[i], d);
            if (d == WA_MD_DBLRATE)                  /* what this one adds to the rate the others have made */
                add = rate_up((float)knob[d] + sum[d], add) - ((float)knob[d] + sum[d]);
            sum[d] += add;
            use[d] = 1;
        }
        wa_state.slot[i] = add;
    }
    for (d = 0; d < WA_MD_N; d++) {
        if (d == WA_MD_PORT)                         /* the glide strip: up to PORT's time at its full */
            use[d] |= glide5 != 0u;
        if (use[d] || on[d])
            mod_put(d, (float)knob[d] + sum[d], use[d]);
        else
            wa_state.mod[d] = d == WA_MD_PITCH ? 0.0f : (float)knob[d];
        on[d] = use[d];
    }
}

float wa_mod_full(int i)
{
    int s = mod_src[i], d = mod_dst[i];
    float x = (float)mod_amt[i] * mod_step(s, d);
    if (!s || s == WA_MS_NOTE)
        return 0.0f;
    return d == WA_MD_DBLRATE ? rate_up((float)knob[d], x) - (float)knob[d] : x;
}

void wa_set(int k, int v)
{
    int d;
    if (k < 0 || k >= P_NPARAMS)
        return;
    for (d = 0; d < WA_MD_N; d++)
        if (WA_MOD_PAR[d] == k)
            knob[d] = (int16_t)v;
    if (wa_mod_slot(k) >= 0) {
        int s = wa_mod_slot(k);
        switch (k - WA_MOD_AT[s]) {
        case 0: mod_src[s] = (uint8_t)(v > 0 && v < WA_MS_N ? v : 0); break;
        case 1: mod_dst[s] = (uint8_t)(v > 0 && v < WA_MD_N ? v : 0); break;
        default: mod_amt[s] = (int8_t)v; break;
        }
        return;
    }
    if (k == EVI_CAL_TMHP) {                         /* TM RET: the time; RETURN says whether */
        tm_ret_time = wa_param_value(k, v);
        evi_set(&voice, EVI_CAL_TMHP, tm_ret ? tm_ret_time : 0.0f);
        return;
    }
    if (k < EVI_NPARAMS) {
        evi_set(&voice, k, wa_param_value(k, v));
        return;
    }
    if (k >= P_CBITE && k <= P_CAUX2) {
        if (ctl_cc[k - P_CBITE] != v)
            ctl_in[k - P_CBITE] = 0;                 /* (what the old CC left) */
        ctl_cc[k - P_CBITE] = (int16_t)v;
        if (v == 5)                                  /* the strip for something else: it no longer glides */
            glide5 = 0;
        return;
    }
    switch (k) {
    case P_TMRET:
        tm_ret = v != 0;
        evi_set(&voice, EVI_CAL_TMHP, tm_ret ? tm_ret_time : 0.0f);
        break;
    case P_PORTON: port_btn = v != 0; break;
    case P_BSRC: wc_cfg.breath_src = (uint8_t)v; break;
    case P_PSRC: psrc = (uint8_t)v; break;
    case P_MIDICH: wc_cfg.channel = (uint8_t)v; break;
    case P_RVTYPE: wf_cfg.rv_type = (uint8_t)v; break;
    case P_RVMIX: wf_cfg.rv_mix = (float)v * 0.01f; break;
    case P_RVDECAY: wf_cfg.rv_decay = (float)v * 0.01f; break;
    case P_RVTONE: wf_cfg.rv_tone = (float)v * 0.01f; break;
    case P_RVPRE: wf_cfg.rv_pre_ms = (float)v; break;
    case P_RVSIZE: wf_cfg.rv_size = (float)v * 0.01f; break;
    case P_RVMOD: wf_cfg.rv_mod = (float)v * 0.01f; break;
    case P_RVLOW: wf_cfg.rv_low = (float)v * 0.02f; break;
    case P_RVSHIM: wf_cfg.rv_shim = (float)v * 0.01f; break;
    case P_DLMODE: wf_cfg.dl_mode = v == WA_DL_CLEAN ? WF_DL_DIGITAL : WF_DL_TAPE; break;
    case P_DLMIX: wf_cfg.dl_mix = (float)v * 0.01f; break;
    case P_DLTIME: wf_cfg.dl_ms = (float)v; break;
    case P_DLFB: wf_cfg.dl_fb = (float)v * 0.01f; break;
    case P_DLDUCK: wf_cfg.dl_duck = (float)v * 0.01f; break;
    case P_RVBRTH: wf_cfg.rv_breath = (float)v * 0.01f; break;
    default: break;
    }
}

float wa_breath_map(float in) { return evi_breath_map(&voice, in); }

float wa_port_time(int v)
{
    float lo = voice.p[EVI_CAL_PORTMIN], hi = voice.p[EVI_CAL_PORTMAX];
    if (hi < lo)
        hi = lo;
    return lo * fm_exp2f((float)v * 0.01f * fm_log2f(hi / lo));
}

void wa_init(void)
{
    int i;
    params_init();
    wc_init();
    /* wind_ctl as a plain MIDI front end: the voice does its own breath conditioning, portamento and TM */
    wc_cfg.breath_curve = 0;
    wc_cfg.bend_range = 0;
    wc_cfg.glide = 0;
    wc_cfg.glide_depth = 0;
    wc_cfg.glide_src = WC_SRC_OFF;
    wc_cfg.transpose = 0;
    wc_cfg.tune = 0;
    wc_cfg.key_breath = 1.0f;
    evi_init(&voice, WV_SR);
    wf_init();                         /* (distortion and modulation stay at Mix 0: off, no work) */
    for (i = 0; i < P_NPARAMS; i++)
        wa_set(i, PARAMS[i].def);
    wa_state.top = -1;
}

static int port_now(void) { return port_btn || port_cc || (glide5 && !seen65); }

static void drain(int (*midi_in)(uint32_t *pkt))
{
    uint32_t pkt;
    int i;
    while (kq_r != kq_w) {
        uint32_t v = kq[kq_r % KQ];
        kq_r++;
        if (v == KQ_PANIC) {
            wc_reset();
            port_cc = glide5 = 0;
            for (i = 0; i < WA_NCTL; i++)
                ctl_in[i] = 0;
        } else {
            wc_key((int)(v & 0x7Fu), (v & 0x100u) != 0u);
        }
    }
    while (midi_in && midi_in(&pkt)) {
        uint32_t st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0xFFu, d2 = (pkt >> 24) & 0xFFu;
        /* the portamento button from MIDI (CC65 by default: a switch, on at 64 and up) */
        if (wc_cfg.channel == 0 || wc_cfg.channel == (st & 15u) + 1u) {
            int is_cc = (st & 0xF0u) == 0xB0u, taken = 0;
            if (is_cc && d1 == psrc)
                port_cc = d2 >= 64u, seen65 = 1;
            for (i = 0; i < WA_NCTL; i++) {
                taken |= ctl_cc[i] == 5;
                if (is_cc && ctl_cc[i] == (int)d1)
                    ctl_in[i] = (uint8_t)d2;
                else if ((st & 0xF0u) == 0xD0u && ctl_cc[i] == 128)
                    ctl_in[i] = (uint8_t)d1;
            }
            if (is_cc && d1 == 5u && !taken)
                glide5 = (uint8_t)d2;
        }
        wc_midi(st, d1, d2);
        if ((st & 0xF0u) != 0xF0u && !((st & 0xF0u) == 0xB0u && d1 == 34u)) {   /* (not breath's LSB: noise) */
            volatile wa_midi_t *m = &wa_midi_log[wa_midi_n % WA_MIDI_LOG];
            m->st = (uint8_t)st, m->d1 = (uint8_t)d1, m->d2 = (uint8_t)d2;
            wa_midi_n++;
        }
        wa_state.midi_seen++;
    }
}

wa_scope_t wa_scope;
static void scope(float ph0, const float *buf, uint32_t k)     /* ph0: the oscillator's phase before this block */
{
    static float pos, step, last;
    static int at = -1;                                         /* -1: waiting for a period to start */
    float dt = evi_state(&voice)->hz * (1.0f / WV_SR);
    if (!wa_scope.want) {
        at = -1;
    } else if (dt > 0.0f) {
        if (at < 0) {
            pos = (1.0f - ph0) / dt;
            step = 2.0f / (dt * (float)(WA_SCOPE_N - 1));
            at = pos < (float)k ? 0 : -1;
        }
        while (at >= 0 && at < WA_SCOPE_N && pos <= (float)(k - 1)) {     /* (-1..0: from the block before's last) */
            int i = pos < 0.0f ? -1 : (int)pos;
            float a = i < 0 ? last : buf[i], b = buf[i + 1 < (int)k ? i + 1 : i];
            wa_scope.y[at++] = a + (b - a) * (pos - (float)i);
            pos += step;
        }
        pos -= (float)k;
        if (at == WA_SCOPE_N) {
            at = -1;
            __asm__ volatile("" ::: "memory");
            wa_scope.want = 0;
        }
    }
    last = buf[k - 1];
}

void wa_render(int32_t *out, uint32_t n, uint32_t gain_q12, int (*midi_in)(uint32_t *pkt))
{
    float g = (float)gain_q12 * (1.0f / 4096.0f), pk = 0.0f;
    float buf[WA_BLOCK];
    while (n) {
        uint32_t k = n > WA_BLOCK ? WA_BLOCK : n, i;
        wc_out_t c;
        const evi_state_t *s;
        const wc_mon_t *mon;
        float breath;
        drain(midi_in);
        wc_block(k, WV_SR, &c);
        mon = wc_monitor();
        /* a MIDI note with no breath source heard yet (a keyboard): its velocity stands in for breath (the
         * panel's keys come at full breath from wind_ctl) */
        breath = c.breath_in;
        if (!mon->t_breath && mon->ch[3] != 0u)
            breath = c.gate > 0.5f ? c.velocity : 0.0f;
        evi_note(&voice, c.note, c.gate > 0.5f);
        evi_breath(&voice, breath);
        evi_tm(&voice, c.bend);
        /* CC5 alone turns it on too: a glide strip sends 0 when it isn't touched. With a switch as well, that decides */
        evi_port(&voice, port_now());
        mod_block();
        {
            float ph0 = voice.phase;
            evi_render(&voice, buf, k);
            scope(ph0, buf, k);
        }
        for (i = 0; i < k; i++) {
            float x = buf[i] * g;
            int32_t q;
            if (x > 1.f) x = 1.f;
            if (x < -1.f) x = -1.f;
            q = (int32_t)(x * 8388607.0f);
            out[2 * i] = out[2 * i + 1] = q;
        }
        s = evi_state(&voice);
        wf_note(s->hz, s->vca);
        wf_breath(s->breath);
        wf_process(out, k);            /* the delay, then the reverb; at Mix 0 the voice, bit for bit */
        for (i = 0; i < k; i++) {
            int32_t l = out[2 * i] < 0 ? -out[2 * i] : out[2 * i], r = out[2 * i + 1] < 0 ? -out[2 * i + 1] : out[2 * i + 1];
            float a = (float)(l > r ? l : r) * (1.0f / 8388607.0f);
            pk = a > pk ? a : pk;
        }
        wa_state.note = c.note;
        wa_state.gate = c.gate;
        wa_state.breath = s->breath;
        wa_state.breath_in = breath;
        wa_state.bend = c.bend;
        wa_state.cutoff = s->cutoff;
        wa_state.vca = s->vca;
        wa_state.voice = s->peak;
        wa_state.duty = s->duty;
        wa_state.pitch = s->pitch;
        wa_state.top = wc_top_note();
        wa_state.port = port_now();
        wa_state.mon = *mon;
        out += 2 * k;
        n -= k;
    }
    wa_state.level = pk;
}
