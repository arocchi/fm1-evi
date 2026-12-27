/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 Alessio Rocchi */
/* evi: the Steiner-Crumar EVI voice. See evi.h, and docs/voice-spec.md for the sources. */
#include "evi.h"

#define P EVI_GRP_PANEL
#define I EVI_GRP_INSTR
#define C EVI_GRP_CAL
#define K EVI_KNOB
#define S EVI_SWITCH
static const evi_param_info_t INFO[EVI_NPARAMS] = {
    [EVI_VOL]        = {"vol", "VOL.", P, K, 0, 1, 0.5f, "", "MANUAL", ""},
    [EVI_BRLEV]      = {"brlev", "BR. LEV.", P, K, 0, 1, 0.5f, "", "MANUAL", ""},
    [EVI_RES]        = {"res", "RES.", P, K, 0, 1, 0.5f, "", "MANUAL", ""},
    [EVI_SED]        = {"sed", "S.E.D.", P, K, 0, 1, 0.5f, "", "MANUAL", ""},
    [EVI_SW_TM]      = {"tm", "TM", P, S, 0, 1, 0, "", "MANUAL", ""},
    [EVI_SW_RECT]    = {"rect", "RECT", P, S, 0, 1, 0, "", "MANUAL", ""},
    [EVI_SW_SAW]     = {"saw", "SAW/SQ", P, S, 0, 1, 0, "", "MANUAL", ""},
    [EVI_SW_DBL]     = {"dbl", "DBL", P, S, 0, 1, 0, "", "MANUAL", ""},
    [EVI_TUNE]       = {"tune", "TUNE", P, K, -24, 24, 0, "st", "MANUAL", ""},
    [EVI_FINE]       = {"fine", "TUNE (fine)", I, K, -100, 100, 0, "ct", "MANUAL", ""},
    [EVI_SCALE]      = {"scale", "SCALE", I, K, -50, 50, 0, "ct/oct", "MANUAL", ""},
    [EVI_PORT]       = {"port", "PORT", I, K, 0, 1, 0.3f, "", "MANUAL", ""},
    [EVI_TM_SENS]    = {"tmsens", "TM SENS", I, K, 0, 1, 0.5f, "", "MANUAL", ""},
    [EVI_BR_ZERO]    = {"brzero", "BREATH ZERO", I, K, 0, 1, 0.1f, "", "MANUAL", ""},
    [EVI_BR_SENS]    = {"brsens", "BREATH SENS", I, K, 0, 1, 0.5f, "", "MANUAL", ""},
    [EVI_CAL_KF]     = {"kf", "breath to cutoff at S.E.D. +", C, K, 0, 10, 6, "oct", "UNKNOWN", "How much breath opens the filter, in octaves, with S.E.D. fully to +."},
    [EVI_CAL_FMIN]   = {"fmin", "sweep left at S.E.D. -", C, K, 0, 1, 0.25f, "", "UNKNOWN", "How much breath still opens the filter with S.E.D. fully to -."},
    [EVI_CAL_FSVCA]  = {"fsvca", "VCA opening at S.E.D. +", C, K, 1, 20, 4, "x", "UNKNOWN", "How quickly breath opens the amplifier with S.E.D. fully to +."},
    [EVI_CAL_VCALAW] = {"vcalaw", "VCA law (lin..exp)", C, K, 0, 1, 0, "", "UNKNOWN", "Response of the amplifier to breath: 0 is linear, 1 is exponential."},
    [EVI_CAL_REST]   = {"rest", "resting cutoff, BR. LEV. -", C, K, 5, 200, 15, "Hz", "UNKNOWN", "Filter cutoff when you are not blowing, with BR. LEV. fully to -."},
    [EVI_CAL_LEVOCT] = {"levoct", "BR. LEV. range", C, K, 2, 14, 10, "oct", "UNKNOWN", "Range of the BR. LEV. knob, in octaves."},
    [EVI_CAL_DRIVE]  = {"drive", "filter drive", C, K, 0.1f, 4, 0.6f, "", "UNKNOWN", "Level of the oscillator going into the filter. Higher is more distorted."},
    [EVI_CAL_ASYM]   = {"asym", "filter asymmetry", C, K, 0, 0.5f, 0.1f, "", "INFERENCE", "Asymmetry of the filter distortion. Higher adds more even harmonics."},
    [EVI_CAL_RESMAX] = {"resmax", "resonance at RES. +", C, K, 0, 6, 4.3f, "", "INFERENCE", "Resonance with RES. fully to +. Above 4, the filter self-oscillates."},
    [EVI_CAL_RESCOMP]= {"rescomp", "resonance level make-up", C, K, 0, 1, 0, "", "UNKNOWN", "Makes up for the volume lost when RES. goes up. 0 is off."},
    [EVI_CAL_RECT]   = {"rectduty", "rectangle duty cycle", C, K, 0.05f, 0.5f, 0.25f, "", "UNKNOWN", "Duty cycle of the rectangular wave."},
    [EVI_CAL_DBLRATE]= {"dblrate", "DBL PWM rate", C, K, 0.05f, 8, 0.7f, "Hz", "UNKNOWN", "Speed of the DBL LFO. To follow the note, use NOTE to DBL RATE on the Mod page."},
    [EVI_CAL_DBLDEPTH]={"dbldepth", "DBL PWM depth", C, K, 0, 1, 0.35f, "", "UNKNOWN", "How much the DBL LFO changes the duty cycle. Only for TRI."},
    [EVI_CAL_DBLTRACK]={"dbltrack", "(no longer used)", C, K, 0, 1, 0, "", "-", ""},   /* a mod slot does it: NOTE to DBL RATE */
    [EVI_CAL_TMPW]   = {"tmpw", "TM to duty cycle", C, K, 0, 0.45f, 0.3f, "", "UNKNOWN", "How much the TM pad changes the duty cycle, when the TM switch is up."},
    [EVI_CAL_TMRANGE]= {"tmrange", "TM pitch range", C, K, 0, 12, 2, "st", "UNKNOWN", "Range of the TM pad, in semitones."},
    [EVI_CAL_TMHP]   = {"tmhp", "TM return time (0: holds)", C, K, 0, 2, 0, "s", "MANUAL", "How long the pitch takes to go back, when RETURN is on."},
    [EVI_CAL_BRCURVE]= {"brcurve", "breath curve", C, K, -1, 1, 0, "", "UNKNOWN", "Breath curve: slower start (-), linear, or faster start (+)."},
    [EVI_CAL_BRSLEW] = {"brslew", "breath smoothing", C, K, 0.5f, 50, 5, "ms", "BY EAR", "Smooths the breath signal. Higher values make the attack softer."},
    [EVI_CAL_PORTMIN]= {"portmin", "PORT at SHORT", C, K, 0.002f, 0.4f, 0.02f, "s", "UNKNOWN", "Portamento time with PORT at minimum, per octave."},
    [EVI_CAL_PORTMAX]= {"portmax", "PORT at LONG", C, K, 0.1f, 8, 2, "s", "UNKNOWN", "Portamento time with PORT at maximum, per octave."},
    [EVI_CAL_OUT]    = {"out", "output level", C, K, 0, 2, 1, "", "-", "Output level."},
    /* the knee: 0..CC 50 of the controller's 7-bit breath, CC 25 to start (chosen by ear on an EWI USB) */
    [EVI_CAL_KNEE]   = {"knee", "soft start below this breath (0: off)", C, K, 0, 50.f / 127.f, 25.f / 127.f, "",
                        "UNKNOWN", "Below this breath level, the volume goes up more gradually."},
    [EVI_CAL_DBLWAVE]= {"dblwave", "DBL LFO: 1 triangle, 2 sawtooth", C, K, 1, 2, 1, "", "UNKNOWN",
                        "Waveform of the DBL LFO: triangle or sawtooth."},
};
#undef P
#undef I
#undef C
#undef K
#undef S

const evi_param_info_t *evi_param_info(int id)
{
    return id >= 0 && id < EVI_NPARAMS ? &INFO[id] : 0;
}

int evi_param_find(const char *id)
{
    int i;
    for (i = 0; i < EVI_NPARAMS; i++) {
        const char *a = INFO[i].id, *b = id;
        while (*a && *a == *b)
            a++, b++;
        if (*a == 0 && *b == 0)
            return i;
    }
    return -1;
}

/* ------------------------------------------------------------ maths (no libm) --- */
typedef union { float f; uint32_t u; } fu_t;

static float ex2(float x)                /* 2^x, to about 2e-5 */
{
    int i;
    float f, p;
    fu_t r;
    if (x < -100.f) x = -100.f;
    if (x > 100.f) x = 100.f;
    i = (int)x;
    if ((float)i > x) i--;
    f = x - (float)i;
    p = 1.f + f * (0.69314718f + f * (0.24022651f + f * (0.05550411f + f * (0.00961813f +
        f * (0.00133336f + f * 0.00015403f)))));
    r.u = (uint32_t)(i + 127) << 23;
    return p * r.f;
}

static float lg2(float x)                /* log2(x), x > 0 */
{
    fu_t r;
    int e;
    float m, t, t2;
    r.f = x;
    e = (int)((r.u >> 23) & 255u) - 127;
    r.u = (r.u & 0x7FFFFFu) | (127u << 23);
    m = r.f;
    t = (m - 1.f) / (m + 1.f);
    t2 = t * t;
    return (float)e + 2.8853900f * t * (1.f + t2 * (1.f / 3 + t2 * (1.f / 5 + t2 * (1.f / 7 + t2 / 9.f))));
}

/* VOL.: between linear and square up to 0.6; above, more and more on top of that, 12 dB at the end: room to
 * bring up a setting whose filter keeps most of the sound (BR. LEV. and S.E.D. low) */
float evi_vol_gain(float v)
{
    float g = 0.5f * (v + v * v), t = (v - 0.6f) * 2.5f;
    return t > 0.0f ? g * ex2(1.9932f * t) : g;
}

static float th(float x)                 /* tanh, rational; exact at +-3 where it meets +-1 */
{
    float x2;
    if (x > 3.f) return 1.f;
    if (x < -3.f) return -1.f;
    x2 = x * x;
    return x * (27.f + x2) / (27.f + 9.f * x2);
}

static float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }

static float onepole(float time_s, float sr)    /* 1 - e^(-1/(time*sr)) */
{
    if (time_s * sr < 1e-3f)
        return 1.f;
    return 1.f - ex2(-1.442695f / (time_s * sr));
}

/* polyBLEP: the step correction around a discontinuity at phase 0 */
static float blep(float t, float dt)
{
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.f;
    }
    if (t > 1.f - dt) {
        t = (t - 1.f) / dt;
        return t * t + t + t + 1.f;
    }
    return 0.f;
}

/* 2x decimator: a 31-tap halfband (Kaiser, beta 8), odd taps from the centre */
static const float HB[8] = {0.31304553f, -0.09122481f, 0.04153670f, -0.01922764f,
                            0.00802032f, -0.00273444f, 0.00064225f, -0.00004963f};

/* ------------------------------------------------------------ the voice --- */
static void coefs(evi_voice_t *v)
{
    float *p = v->p, lo = p[EVI_CAL_PORTMIN], hi = p[EVI_CAL_PORTMAX];
    if (hi < lo)
        hi = lo;
    /* linear, constant-rate portamento: PORT sets the seconds per octave (a recorded Crumar glides so) */
    v->port_step = 12.f / (lo * ex2(p[EVI_PORT] * lg2(hi / lo)) * v->sr);
    v->k_slew = onepole(p[EVI_CAL_BRSLEW] * 0.001f, v->sr);
    v->k_tmhp = p[EVI_CAL_TMHP] > 0.f ? onepole(p[EVI_CAL_TMHP], v->sr) : 0.f;
    v->k_dc = 1.f - 6.2831853f * 8.f / v->sr;
}

void evi_reset(evi_voice_t *v)
{
    int i;
    v->gate = 0;
    v->port = 0;
    v->breath_in = 0.f;
    v->tm_in = 0.f;
    v->pitch = v->note;
    v->b = v->tm_lp = v->phase = v->lfo = 0.f;
    for (i = 0; i < 4; i++)
        v->s[i] = 0.f;
    v->dc_x = v->dc_y = 0.f;
    for (i = 0; i < EVI_HB * 2; i++)
        v->hb[i] = 0.f;
    v->hb_i = 0;
    v->jump = 1;
}

void evi_init(evi_voice_t *v, float sample_rate)
{
    int i;
    v->sr = sample_rate;
    for (i = 0; i < EVI_NPARAMS; i++)
        v->p[i] = INFO[i].def;
    v->note = 60.f;
    evi_reset(v);
    coefs(v);
    v->st.pitch = 60.f;
    v->st.hz = v->st.breath = v->st.cutoff = v->st.vca = v->st.peak = 0.f;
    v->st.duty = 0.5f;
}

void evi_set(evi_voice_t *v, int id, float value)
{
    if (id < 0 || id >= EVI_NPARAMS)
        return;
    if (INFO[id].kind == EVI_SWITCH)
        value = value >= 0.5f ? 1.f : 0.f;
    v->p[id] = clampf(value, INFO[id].lo, INFO[id].hi);
    coefs(v);
}

float evi_get(const evi_voice_t *v, int id) { return id >= 0 && id < EVI_NPARAMS ? v->p[id] : 0.f; }

void evi_note(evi_voice_t *v, float note, int gate)
{
    if (gate && !v->gate && v->b < 1e-4f)
        v->pitch = note, v->jump = 1;    /* from silence: no glide in from the last phrase */
    v->note = note;
    v->gate = gate != 0;
}

void evi_breath(evi_voice_t *v, float breath) { v->breath_in = clampf(breath, 0.f, 1.f); }
void evi_tm(evi_voice_t *v, float tm) { v->tm_in = clampf(tm, -1.f, 1.f); }
void evi_port(evi_voice_t *v, int on) { v->port = on != 0; }
float evi_ahead(const evi_voice_t *v, uint32_t n)
{
    float d = v->note - v->pitch, most = v->port ? v->port_step * (float)n : 0.f;
    float tm = v->k_tmhp > 0.f ? v->tm_in - v->tm_lp : v->tm_in;
    if (most > 0.f && (d > most || d < -most))
        d = d > 0.f ? most : -most;
    return v->pitch + d + tm * v->p[EVI_TM_SENS] * v->p[EVI_CAL_TMRANGE];
}
const evi_state_t *evi_state(const evi_voice_t *v) { return &v->st; }

float evi_breath_map(const evi_voice_t *v, float in)
{
    const float *p = v->p;
    const float zero = p[EVI_BR_ZERO] * 0.25f, gain = ex2((p[EVI_BR_SENS] - 0.5f) * 2.f);
    const float cv = p[EVI_CAL_BRCURVE], ca = cv >= 0.f ? 8.f * cv : 0.9f * cv;
    float x = clampf((in - zero) / (1.f - zero) * gain, 0.f, 1.f), knee = p[EVI_CAL_KNEE];
    x = x * (1.f + ca) / (1.f + ca * x);
    if (x < knee) {                      /* the soft start: x faded in by smoothstep(x / knee), meeting x at the knee */
        float t = x / knee;
        x *= t * t * (3.f - 2.f * t);
    }
    return x;
}

static float vca_law(float b, float law)
{
    return (1.f - law) * b + law * (ex2(b * 10.f) - 1.f) * (1.f / 1023.f);
}

void evi_render(evi_voice_t *v, float *out, uint32_t n)
{
    const float *p = v->p;
    const float osr = v->sr * (float)EVI_OS;
    /* the panel, read once a block */
    const float sed = p[EVI_SED], fmin = p[EVI_CAL_FMIN], law = p[EVI_CAL_VCALAW];
    const float lev_oct = p[EVI_BRLEV] * p[EVI_CAL_LEVOCT];
    const float k = p[EVI_RES] * p[EVI_CAL_RESMAX];
    const float drive = p[EVI_CAL_DRIVE];
    const float comp = 1.f + p[EVI_CAL_RESCOMP] * k;
    const float asym = p[EVI_CAL_ASYM], tha = th(asym);
    const float vol = evi_vol_gain(p[EVI_VOL]) * p[EVI_CAL_OUT];
    const int dbl = p[EVI_SW_DBL] > 0.5f, sq = p[EVI_SW_SAW] > 0.5f, rect = p[EVI_SW_RECT] > 0.5f;
    const int lfosaw = p[EVI_CAL_DBLWAVE] > 1.5f, tmsw = p[EVI_SW_TM] > 0.5f;
    const float tune = p[EVI_TUNE] + p[EVI_FINE] * 0.01f, stretch = 1.f + p[EVI_SCALE] * (1.f / 1200.f);
    const float fc_max = osr * 0.23f < 20000.f ? osr * 0.23f : 20000.f;
    const float to[EVI_NRAMP] = {lev_oct, k, sed, drive, vol, tune, p[EVI_CAL_DBLDEPTH], p[EVI_CAL_DBLRATE]};
    const float per = 1.f / (float)n;
    float *at = v->at, step[EVI_NRAMP];
    float peak = 0.f, x, target, tm, ptot = 60.f, hz = 0.f, fc = 0.f, vca = 0.f, duty = 0.5f;
    uint32_t i;
    int j, q;

    /* breath, conditioned (BREATH ZERO an offset, BREATH SENS a gain, then the curve) */
    target = v->gate ? evi_breath_map(v, v->breath_in) : 0.f;

    if (v->jump || (!v->port && v->pitch != v->note)) {
        for (j = 0; j < EVI_NRAMP; j++)
            at[j] = to[j];
        v->jump = 0;
    }
    for (j = 0; j < EVI_NRAMP; j++)
        step[j] = (to[j] - at[j]) * per;

    for (i = 0; i < n; i++) {
        float b, dt, g, G, beta, G4, S, y4, xin, lfo_tri, o, sum = 0.f;

        /* control, at the sample rate */
        for (j = 0; j < EVI_NRAMP; j++)
            at[j] += step[j];
        v->b += (target - v->b) * v->k_slew;
        b = v->b;
        if (v->port && v->note - v->pitch > v->port_step)
            v->pitch += v->port_step;
        else if (v->port && v->pitch - v->note > v->port_step)
            v->pitch -= v->port_step;
        else
            v->pitch = v->note;
        tm = v->tm_in;
        if (v->k_tmhp > 0.f) {           /* change-sensitive: the pad's force returns to centre */
            v->tm_lp += (tm - v->tm_lp) * v->k_tmhp;
            tm -= v->tm_lp;
        }
        tm *= p[EVI_TM_SENS];
        ptot = v->pitch + at[EVI_R_TUNE] + tm * p[EVI_CAL_TMRANGE];
        ptot = 60.f + (ptot - 60.f) * stretch;
        hz = 440.f * ex2((ptot - 69.f) * (1.f / 12.f));
        dt = hz / osr;
        if (dt > 0.45f) dt = 0.45f;

        /* the rectangle's duty cycle: DBL's slow PWM, the TM pad when the TM switch is up */
        v->lfo += at[EVI_R_RATE] / v->sr;
        if (v->lfo >= 1.f) v->lfo -= 1.f;
        lfo_tri = v->lfo < 0.5f ? 4.f * v->lfo - 1.f : 3.f - 4.f * v->lfo;
        duty = dbl ? (lfosaw ? v->lfo : 0.5f + at[EVI_R_DEPTH] * lfo_tri) : rect ? p[EVI_CAL_RECT] : 0.5f;
        if (tmsw)
            duty += tm * p[EVI_CAL_TMPW];
        if (dbl) {                       /* the width goes round: at 0 or 1 the pulse is gone, and comes back */
            while (duty >= 1.f) duty -= 1.f;
            while (duty < 0.f) duty += 1.f;
        } else
            duty = clampf(duty, 0.02f, 0.98f);

        /* the cutoff: exponential in its CV (SSM2040); BR. LEV. the resting point, breath the sweep */
        fc = p[EVI_CAL_REST] * ex2(at[EVI_R_LEV] + p[EVI_CAL_KF] * (fmin + (1.f - fmin) * at[EVI_R_SED]) * b);
        if (fc > fc_max) fc = fc_max;
        x = 3.14159265f * fc / osr;      /* tan, Pade (x < 0.73 here) */
        g = x * (15.f - x * x) / (15.f - 6.f * x * x);
        G = g / (1.f + g);
        beta = 1.f / (1.f + g);
        G4 = G * G * G * G;

        /* the VCA: S.E.D. - breath drives it; + it opens early and the filter articulates */
        {
            float fs = b * p[EVI_CAL_FSVCA];
            if (fs > 1.f) fs = 1.f;
            vca = (1.f - at[EVI_R_SED]) * vca_law(b, law) + at[EVI_R_SED] * vca_law(fs, law);
        }

        for (q = 0; q < EVI_OS; q++) {
            float ph, saw, pul, osc, t2;
            ph = v->phase + dt;
            if (ph >= 1.f) ph -= 1.f;
            v->phase = ph;
            saw = 2.f * ph - 1.f - blep(ph, dt);
            t2 = ph - duty + 1.f;
            if (t2 >= 1.f) t2 -= 1.f;
            pul = (ph < duty ? 1.f : -1.f) + blep(ph, dt) - blep(t2, dt) - (2.f * duty - 1.f);
            if (dbl) {                          /* saw + pulse = the saw twice, less one shifted by the width */
                float p2 = ph - duty;
                if (p2 < 0.f) p2 += 1.f;
                pul = saw - (2.f * p2 - 1.f - blep(p2, dt));
            }
            osc = dbl ? 0.313f * (saw + pul) : sq ? pul : saw;
#ifdef EVI_TEST_IMPULSE                  /* tests: the filter alone, kicked once */
            {
                static int kicked;
                osc = kicked++ ? 0.f : 1.f;
            }
#endif

            /* four OTA one-poles, zero-delay feedback (linear prediction), tanh per stage */
            xin = osc * at[EVI_R_DRIVE] * comp;
            S = G * G * G * beta * v->s[0] + G * G * beta * v->s[1] + G * beta * v->s[2] + beta * v->s[3];
            y4 = (G4 * xin + S) / (1.f + at[EVI_R_RES] * G4);
            o = xin - at[EVI_R_RES] * y4;
            for (j = 0; j < 4; j++) {
                float u = th(o - v->s[j] + asym) - tha, w = G * u, y = w + v->s[j];
                v->s[j] = y + w;
                o = y;
            }
            /* into the decimator's history (kept twice over, so the taps read without wrapping) */
            v->hb[v->hb_i] = v->hb[v->hb_i + EVI_HB] = o / at[EVI_R_DRIVE];
            v->hb_i = (v->hb_i + 1) & (EVI_HB - 1);
        }
#if EVI_OS == 2
        {
            const float *h = &v->hb[v->hb_i + EVI_HB - 31];   /* the newest 31 samples, oldest first */
            sum = 0.5f * h[15];
            for (j = 0; j < 8; j++)
                sum += HB[j] * (h[14 - 2 * j] + h[16 + 2 * j]);
        }
#else
        sum = v->hb[(v->hb_i + EVI_HB - 1) & (EVI_HB - 1)];
#endif
        /* AC coupling, the VCA, VOL. */
        x = sum - v->dc_x + v->k_dc * v->dc_y;
        v->dc_x = sum;
        v->dc_y = x;
        x *= vca * at[EVI_R_VOL];
        if (x > EVI_ROUND) x = EVI_ROUND + (1.f - EVI_ROUND) * th((x - EVI_ROUND) * (1.f / (1.f - EVI_ROUND)));
        else if (x < -EVI_ROUND) x = -EVI_ROUND + (1.f - EVI_ROUND) * th((x + EVI_ROUND) * (1.f / (1.f - EVI_ROUND)));
        out[i] = x;
        if (x < 0.f) x = -x;
        if (x > peak) peak = x;
    }
    for (j = 0; j < EVI_NRAMP; j++)      /* (not the sums) */
        at[j] = to[j];
    v->st.pitch = ptot;
    v->st.hz = hz;
    v->st.breath = v->b;
    v->st.cutoff = fc;
    v->st.vca = vca;
    v->st.duty = duty;
    v->st.peak = peak;
}
