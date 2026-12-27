/* SPDX-License-Identifier: GPL-3.0-only */
/* EVI UI: the panel and the screen. Part of the unity build (after gfx.c and project.c); the host simulator
 * includes it too. (The frame of it, knobs, bands, presets and autosave, is FM-1 Windsynth's ui.c, itself
 * FoMni's and FiMba's.) The pages follow the mockups agreed in December 2026 ("EVI FM-1 Screen Mockups",
 * option D and plan 2): the Crumar's chrome dials, toggle levers and trimpots, each with its number.
 *
 *   HOME          Synth: BR. LEV., RES., S.E.D. and WAVE (K4 steps sawtooth, square, rectangle, DBL by setting
 *                 the rocker switches 2-4 as the panel would; TM is left alone). The switches as the panel
 *                 shows them, the waveform they make. Again, Volume: VOL., this preset's own level, beside the
 *                 three it is weighed against, over a meter. Again, Wave: the same four over the waveform as it
 *                 sounds
 *   ENV           Pitch: TUNE, FINE, SCALE, PORT; the note as tuned, and the portamento button (PLAY) with
 *                 its glide. Again, Touch: the TM switch, TM SENS, RETURN (the pad springs back to centre
 *                 when held still, as the original) and RANGE; the pad, the bend and the width it gives
 *   SEL           Model 1-6: the model's unknowns, four at a time, with what to listen for. Those that make the
 *                 sound are saved with the preset; the player's (breath, glide ends, TM, output) are for every one
 *   GLO           Breath (for every preset): ZERO, SENS, CURVE, KNEE over breath in against breath used.
 *                 Again, Setup: breath SOURCE, portamento CC, MIDI channel, speaker; the MIDI arriving
 *   FX            the effects, saved with the preset (option B of the mockups): FX, the delay's MIX and
 *                 TIME and the reverb's MIX and DECAY, with the chain they make. Again, Delay: MODE (the
 *                 lever: TAPE up, CLEAN down), FEEDBACK, DUCK, TIME, over its echoes. Again, Reverb: TYPE,
 *                 TONE, SIZE, MOD, over its tail. Again, Reverb: PRE-DLY, LOW END, SHIMMER, DECAY (TIME and
 *                 DECAY twice: on FX too)
 *   EDIT, SELECT  every page in turn
 *   PLAY          the portamento button (latched: lit while on; CC65 from MIDI holds it too)
 *   ALGORITHM     the waveform, as K4 on HOME
 *   KNOB 1-4      the page's values      PRESETS the preset (1-64)      OCT- / OCT+ the keys' octave
 *   the keys      play notes (F3 up, chromatic), at full breath (they sense no pressure)
 *   SAVE          the sound into a preset of the player's: K1-K4 the words of its name, PRESETS where to, SAVE saves; held
 *                 1.5 s: the init sound (SAVE again to confirm). What you play is kept by itself, a few
 *                 seconds after a change, when quiet.
 *
 * TODO: sketch pages for a mod matrix before adding it: the Crumar had none, so it needs its own look
 * (see docs/TODO.md).
 *
 * MIDI never passes through here: evi_app reads it in the audio interrupt, every 1.45 ms. */
#include "../dsp/fastmath.h"
#include "../wind/wind_fx.h"
#include "qr.inc"

enum { V_SYNTH, V_VOL, V_WAVE, V_PITCH, V_TOUCH, V_MOD, V_MODEL1, V_MODEL2, V_MODEL3, V_MODEL4, V_MODEL5, V_MODEL6, V_BREATH, V_SETUP,
       V_CTRL, V_SHARE,
       V_FX, V_FXDELAY, V_FXREV, V_FXREV2, V_FXREV3, NVIEWS };
static const char *const VIEW_NAME[NVIEWS] = {"Synth", "Volume", "Wave", "Pitch", "Touch", "Mod", "Model", "Model", "Model",
                                              "Model", "Model", "Model", "Breath", "Setup", "Controls", "Share",
                                              "FX", "Delay", "Reverb", "Reverb", "Reverb"};
static const uint8_t VIEW_BTN[NVIEWS] = {B_HOME, B_HOME, B_HOME, B_ENV, B_ENV, B_ENV, B_SEL, B_SEL, B_SEL, B_SEL, B_SEL, B_SEL,
                                         B_GLO, B_GLO, B_GLO, B_GLO,
                                         B_FX, B_FX, B_FX, B_FX, B_FX};
#define K_NONE 255                     /* a knob with nothing on it */
#define K_WAVE 254                     /* the waveform, through switches 2-4 */
#define K_SLOT 253                     /* Mod: which slot the other three knobs set */
static const uint8_t VIEW_KNOB[NVIEWS][4] = {
    {P_BRLEV, P_RES, P_SED, K_WAVE},
    {P_BRLEV, P_RES, P_SED, P_VOL},                    /* (the first three as on Synth) VOL. is weighed against them */
    {P_BRLEV, P_RES, P_SED, P_VOL},                    /* Wave: the same four, over what they do to it */
    {P_TUNE, P_FINE, P_SCALE, P_PORT},
    {P_SW_TM, P_TMSENS, P_TMRET, EVI_CAL_TMRANGE},
    {K_SLOT, P_M1SRC, P_M1DST, P_M1AMT},               /* (slot 1's: knob_of adds the slot's place) */
    {EVI_CAL_KF, EVI_CAL_FMIN, EVI_CAL_FSVCA, EVI_CAL_VCALAW},
    {EVI_CAL_REST, EVI_CAL_LEVOCT, EVI_CAL_DRIVE, EVI_CAL_ASYM},
    {EVI_CAL_RESMAX, EVI_CAL_RESCOMP, EVI_CAL_RECT, EVI_CAL_TMPW},
    {EVI_CAL_DBLWAVE, EVI_CAL_DBLRATE, EVI_CAL_DBLDEPTH, K_NONE},
    {EVI_CAL_BRSLEW, EVI_CAL_PORTMIN, EVI_CAL_PORTMAX, EVI_CAL_OUT},
    {EVI_CAL_TMHP, K_NONE, K_NONE, K_NONE},
    {P_BRZERO, P_BRSENS, EVI_CAL_BRCURVE, EVI_CAL_KNEE},
    {P_BSRC, P_PSRC, P_MIDICH, P_SPEAKER},
    {P_CBITE, P_CPEDAL, P_CAUX1, P_CAUX2},
    {K_NONE, K_NONE, K_NONE, K_NONE},                  /* Share: the QR code */
    {P_DLMIX, P_DLTIME, P_RVMIX, P_RVDECAY},           /* FX: what you play with, the delay's and the reverb's */
    {P_DLMODE, P_DLFB, P_DLDUCK, P_DLTIME},            /* (TIME and DECAY again, as on FX) */
    {P_RVTYPE, P_RVTONE, P_RVSIZE, P_RVMOD},
    {P_RVPRE, P_RVLOW, P_RVSHIM, P_RVDECAY},
    {P_RVBRTH, P_RVMIX, K_NONE, K_NONE},               /* (MIX again: what the curve is under) */
};
#define SAVE_HOLD_MS 1500u
#define RESET_ASK_MS 5000u
#define KEY_F3 53                      /* the lowest key's MIDI note */

/* the colours: a black anodised panel with white legends (one theme; the host's checks read it in this
 * order: 0 bg, 1 panel, 2 line, 3 dim, 4 text, 5 white, 6 accent, 7 accent tint, 8 blue, 9 blue tint) */
typedef struct {
    uint16_t bg, panel, line, dim, text, white, acc, acc_t, blue, blue_t;
} theme_t;
static const theme_t THEMES[1] = {
    {RGB(16, 17, 18), RGB(23, 24, 26), RGB(43, 44, 47), RGB(140, 139, 134), RGB(236, 235, 230),
     RGB(246, 246, 244), RGB(232, 120, 52), RGB(58, 33, 18), RGB(98, 174, 252), RGB(30, 58, 66)},
};
#define THEME (&THEMES[0])
#define K_BG (THEME->bg)
#define K_PANEL (THEME->panel)
#define K_LINE (THEME->line)
#define K_DIM (THEME->dim)
#define K_TEXT (THEME->text)
#define K_ACC (THEME->acc)
#define K_BLUE (THEME->blue)
#define K_RULE RGB(34, 35, 38)
#define K_TRACK RGB(38, 39, 42)
#define K_CHIP RGB(31, 32, 35)
#define K_HOTCHIP RGB(58, 33, 18)
#define K_HOT RGB(255, 154, 92)
#define K_MID RGB(163, 162, 156)
#define K_RED RGB(255, 59, 47)

/* the mod matrix's sources, each its own colour wherever it shows (WA_MS_*): off, breath, bite, note, pedal, aux 1, 2.
 * Not red, which warns, nor orange, the knob being turned */
static const uint8_t SRC_RGB[WA_MS_N][3] = {{236, 235, 230}, {70, 140, 255}, {61, 255, 110}, {255, 236, 60},
                                            {255, 61, 165}, {50, 230, 240}, {200, 120, 255}};
#define K_BREATH src_col(WA_MS_BREATH)
static const uint8_t CTL_SRC[WA_NCTL] = {WA_MS_BITE, WA_MS_PEDAL, WA_MS_AUX1, WA_MS_AUX2};
static uint16_t src_col(int s) { return RGB(SRC_RGB[s][0], SRC_RGB[s][1], SRC_RGB[s][2]); }

static struct {
    uint8_t view;
    uint32_t btn, keys, btn_used;
    uint32_t enc_t[NE];
    uint8_t dirty;
    uint32_t act_t;
    char msg[2][24];
    uint32_t msg_until;
    int8_t touched;
    uint32_t touch_until;
    uint32_t frame;
    uint32_t sig[3];                   /* the bands' hashes as drawn */
    uint32_t save_t, reset_ask;
    uint8_t saving, save_slot, word[4];  /* the Save page: open, where to, the name's words */
    uint8_t imported;                  /* the sound came as a code, the words with it (word[]), not saved yet */
    uint32_t midi_seen;
    uint8_t key_note[NKEYS];
    uint8_t slot;                      /* the Mod page's: 0..3, or 4, 5: ALL1, ALL2 */
} ui;
static const char *const SLOT_NAME[WA_NMOD] = {"1", "2", "3", "4", "ALL1", "ALL2"};

static int knob_of(int i)
{
    int k = VIEW_KNOB[ui.view][i];
    return ui.view == V_MOD && k != K_SLOT ? WA_MOD_AT[ui.slot] + k - P_M1SRC : k;
}

static void say(const char *a, const char *b)
{
    uint32_t i;
    for (i = 0; i < 23u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1300u;
}
void ui_say(const char *a, const char *b) { say(a, b); }
int ui_dirty(void) { return ui.dirty != 0; }

static void itoa_u(uint32_t v, char *b)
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
}

static void mark_dirty(void) { ui.dirty = 1; }
void ui_mark_dirty(void) { mark_dirty(); }

static int32_t s_len(const char *s)
{
    int32_t n = 0;
    while (s[n])
        n++;
    return n;
}

static char *s_cpy(char *d, const char *s)
{
    while (*s)
        *d++ = *s++;
    *d = 0;
    return d;
}

/* ------------------------------------------------------------ values --- */
static void say_param(int k)
{
    char t[16];
    wa_param_text(k, proj.par[k], t);
    say(wa_param_name(k), t);
}

static void knob_set(int k, int v)
{
    const wa_param_t *p = wa_param_info(k);
    v = v < p->lo ? p->lo : v > p->hi ? p->hi : v;
    if (v == proj.par[k])
        return;
    proj.par[k] = (int16_t)v;
    wa_set(k, v);
    mark_dirty();
}

/* knob acceleration by speed: a slow turn is one step a detent, a quick one up to 8 */
static uint8_t accel_off;              /* the host simulator's "spin": exact steps */
static int32_t accel(int role, int32_t s, int range)
{
    uint32_t now = plat_ms(), dt = now - ui.enc_t[role], a = (uint32_t)(s < 0 ? -s : s), m;
    ui.enc_t[role] = now;
    if (range <= 24 || !a || accel_off)
        return s;
    if (a > 1)
        dt /= a;
    m = dt < 15u ? 8u : dt < 30u ? 5u : dt < 60u ? 2u : 1u;
    return s * (int32_t)m;
}

/* the waveform, as the switches make it (owner's manual): DBL over everything; switch 3 down sawtooth;
 * switch 3 up square, or rectangle with switch 2 up too */
enum { WAVE_SAW, WAVE_SQUARE, WAVE_RECT, WAVE_DBL, WAVE_N };
static const char *const WAVE_NAME[WAVE_N] = {"SAWTOOTH", "SQUARE", "RECTANGLE", "DBL"};
static const char *const WAVE_SHORT[WAVE_N] = {"SAW", "SQR", "RECT", "DBL"};
static int wave_now(void)
{
    if (proj.par[P_SW_DBL])
        return WAVE_DBL;
    if (!proj.par[P_SW_SAW])
        return WAVE_SAW;
    return proj.par[P_SW_RECT] ? WAVE_RECT : WAVE_SQUARE;
}
static void wave_set(int w)
{
    knob_set(P_SW_DBL, w == WAVE_DBL);
    if (w != WAVE_DBL) {
        knob_set(P_SW_SAW, w != WAVE_SAW);
        knob_set(P_SW_RECT, w == WAVE_RECT);
    }
}
static void wave_step(int32_t e)       /* one detent a step, stopping at each end */
{
    int w = wave_now() + (e > 0 ? 1 : -1);
    w = w < 0 ? 0 : w >= WAVE_N ? WAVE_N - 1 : w;
    wave_set(w);
}

static void turn(int role, int k, int32_t e)
{
    const wa_param_t *p;
    if (!e || k == K_NONE)
        return;
    if (k == K_WAVE) {
        wave_step(e);
        return;
    }
    if (k == K_SLOT) {
        int s = ui.slot + (e > 0 ? 1 : -1);
        ui.slot = (uint8_t)(s < 0 ? 0 : s >= WA_NMOD ? WA_NMOD - 1 : s);
        return;
    }
    p = wa_param_info(k);
    if (k == P_DLMODE)                 /* the delay's lever: TAPE up, CLEAN down */
        knob_set(k, e > 0 ? WA_DL_TAPE : WA_DL_CLEAN);
    else if (k == EVI_CAL_DBLWAVE || (wa_mod_slot(k) >= 0 && k != WA_MOD_AT[wa_mod_slot(k)] + 2))   /* one detent a step */
        knob_set(k, proj.par[k] + (e > 0 ? 1 : -1));
    else if (p->lo == 0 && p->hi == 1) /* a switch: a turn up puts it up, down down */
        knob_set(k, e > 0 ? 1 : 0);
    else
        knob_set(k, proj.par[k] + accel(role, e, p->hi - p->lo));
}

/* ------------------------------------------------------------- keys --- */
static int key_note(int k) { return KEY_F3 + k + 12 * proj.par[P_OCTAVE]; }

static void key_down(int k)
{
    int n = key_note(k);
    n = n < 0 ? 0 : n > 127 ? 127 : n;
    ui.key_note[k] = (uint8_t)n;
    wa_key(n, 1);
}

static void key_up(int k) { wa_key(ui.key_note[k], 0); }

/* ------------------------------------------------------------ buttons --- */
static void set_view(int v)
{
    ui.view = (uint8_t)v;
    ui.touched = -1;
}

static void preset_name(int slot, char *t)          /* "P01", or "U01" for the player's */
{
    t[0] = slot >= USER0 ? 'U' : 'P';
    slot = slot >= USER0 ? slot - USER0 : slot;
    t[1] = (char)('0' + (slot + 1) / 10);
    t[2] = (char)('0' + (slot + 1) % 10);
    t[3] = 0;
}

static void reset_defaults(void)
{
    int k;
    for (k = 0; k < P_NPARAMS; k++)
        if (!wa_param_global(k))
            knob_set(k, wa_param_info(k)->def);
    mark_dirty();
    say("INIT", "SOUND");
}

/* ------------------------------------------------------------ the Save page --- */
/* SAVE opens it over the page; K1-K4 the words, ALGORITHM any name that fits, PRESETS where to (the player's only:
 * the preset played if it is one, else the first empty), SAVE saves, any other button doesn't. */
static void save_random(void)
{
    static uint32_t r;
    static const uint8_t NONE[4] = {128, 40, 25, 154};   /* of 256: how often a word is left out */
    char t[NAME_LONG];
    int i, n, used;
    r ^= plat_ms() | 1u;
    do {
        for (i = used = 0; i < 4; i++) {
            r = r * 1664525u + 1013904223u;
            ui.word[i] = (r >> 24) < NONE[i] ? 0u : (uint8_t)(1u + (r >> 8 & 0xFFFFu) % (WORDS[i].n - 1u));
            used += ui.word[i] != 0u;
        }
        n = words_name(ui.word, t);
    } while (used < 2 || n > NAME_MAX);
}

static void save_open(void)
{
    int f = preset_free();
    ui.saving = 1;
    ui.msg_until = 0;
    memset(ui.sig, 0, sizeof ui.sig);
    ui.save_slot = (uint8_t)(proj.preset >= USER0 && !ui.imported ? proj.preset : f < 0 ? USER0 : f);
    if (!ui.imported && !preset_words(proj.preset, ui.word))
        save_random();
}

static void save_close(void)
{
    ui.saving = 0;
    memset(ui.sig, 0, sizeof ui.sig);
}

static void save_button(int b)
{
    char n[NAME_LONG], t[4];
    int len = words_name(ui.word, n);
    if (b == B_SAVE && (!len || len > NAME_MAX))
        return;                                     /* (it says why) */
    save_close();
    preset_name(ui.save_slot, t);
    if (b != B_SAVE)
        say("NOT SAVED", 0);
    else if (preset_store(ui.save_slot, ui.word) == 0) {
        ui.imported = 0;
        mark_dirty();
        say("SAVED", t);
    } else
        say("NOT SAVED", "FLASH ERROR");
}

static void save_turn(void)
{
    int32_t e;
    int i;
    for (i = 0; i < 4; i++)
        if ((e = plat_enc(EN_K1 + i)) != 0) {
            int n = WORDS[i].n;
            ui.word[i] = (uint8_t)(((int)ui.word[i] + (int)(e % n) + n) % n);
        }
    if (plat_enc(EN_ALGO))
        save_random();
    if ((e = plat_enc(EN_PRESET)) != 0) {
        int s = (int)ui.save_slot + (int)e;
        ui.save_slot = (uint8_t)(s < USER0 ? USER0 : s >= USER0 + NUSER ? USER0 + NUSER - 1 : s);
    }
    (void)plat_enc(EN_SELECT);
}

#ifdef OM_HOST
/* a preset code from outside: played at once, and SAVE offers its name for an empty slot. 0: taken */
static int ui_import(const char *text)
{
    uint8_t w[4];
    char t[NAME_LONG];
    if (share_read(text, proj.par, w) != 0)
        return -1;
    project_apply();
    if (ui.saving)
        save_close();
    ui.imported = w[0] < 63u;
    if (ui.imported) {
        memcpy(ui.word, w, 4);
        words_name(w, t);
    } else {                                        /* a factory preset, or one made from it */
        int s = (w[1] << 6 | w[2]) < NFACTORY ? w[1] << 6 | w[2] : 0;
        int16_t par[P_NPARAMS];
        memcpy(par, proj.par, sizeof par);
        preset_load(s);
        memcpy(proj.par, par, sizeof par);
        project_apply();
        s_cpy(t, preset_title(s));
    }
    mark_dirty();
    say("IMPORTED", t);
    return 0;
}
#endif

static void reset_ask(int on)
{
    ui.reset_ask = on ? plat_ms() + RESET_ASK_MS : 0u;
    if (on) {
        say("RESET?", "SAVE: YES");
        ui.msg_until = ui.reset_ask;
    } else {
        say("KEPT", 0);
    }
}

static void button(int b)
{
    int v;
    if (ui.saving) {
        save_button(b);
        return;
    }
    if (ui.reset_ask) {
        ui.reset_ask = 0u;
        if (b == B_SAVE)
            reset_defaults();
        else
            say("KEPT", 0);
        return;
    }
    if (VIEW_BTN[ui.view] == b) {                   /* pressed again: its next page, or round to its first */
        v = ui.view + 1;
        if (v >= NVIEWS || VIEW_BTN[v] != b)
            for (v = ui.view; v > 0 && VIEW_BTN[v - 1] == b; v--)
                ;
        set_view(v);
        return;
    }
    for (v = 0; v < NVIEWS; v++)
        if (VIEW_BTN[v] == b) {
            set_view(v);
            return;
        }
    switch (b) {
    case B_EDIT: set_view((ui.view + 1) % NVIEWS); break;
    case B_PLAY:                                    /* the portamento button */
        knob_set(P_PORTON, !proj.par[P_PORTON]);
        say("PORTAMENTO", proj.par[P_PORTON] ? "ON" : "OFF");
        break;
    case B_OCTDN: case B_OCTUP:
        knob_set(P_OCTAVE, proj.par[P_OCTAVE] + (b == B_OCTUP ? 1 : -1));
        say_param(P_OCTAVE);
        break;
    case B_SAVE:
        save_open();
        break;
    default: break;
    }
}

static void input(void)
{
    uint32_t btn = plat_buttons(), keys = plat_keys(), ch, i;
    int32_t e;
    ch = btn ^ ui.btn;
    ui.btn = btn;
    for (i = 0; i < NB; i++) {
        uint32_t m = 1u << i;
        if (!(ch & m))
            continue;
        if (btn & m) {
            ui.btn_used &= ~m;
            if (i == B_SAVE)
                ui.save_t = plat_ms();
        } else if (!(ui.btn_used & m)) {
            button((int)i);
        }
    }
    if ((btn >> B_SAVE & 1u) && !(ui.btn_used >> B_SAVE & 1u) && !ui.reset_ask && !ui.saving &&
        plat_ms() - ui.save_t >= SAVE_HOLD_MS) {
        reset_ask(1);
        ui.btn_used |= 1u << B_SAVE;
    }
    if (ui.reset_ask && (int32_t)(plat_ms() - ui.reset_ask) >= 0)
        reset_ask(0);
    ch = keys ^ ui.keys;
    if (ui.reset_ask && (ch & keys))
        reset_ask(0);
    ui.keys = keys;
    for (i = 0; i < NKEYS; i++)
        if (ch >> i & 1u) {
            if (keys >> i & 1u)
                key_down((int)i);
            else
                key_up((int)i);
        }
    if (btn || keys || ch)
        ui.act_t = plat_ms();
    if (wa_state.midi_seen != ui.midi_seen) {
        ui.midi_seen = wa_state.midi_seen;
        ui.act_t = plat_ms();
    }
    if (ui.saving) {
        save_turn();
        return;
    }
    if ((e = plat_enc(EN_SELECT)) != 0)
        set_view((ui.view + (e > 0 ? 1 : NVIEWS - 1)) % NVIEWS);
    if ((e = plat_enc(EN_PRESET)) != 0) {
        int s = proj.preset, n;
        for (n = e < 0 ? -(int)e : (int)e; n; n--)
            s = preset_step(s, e > 0 ? 1 : -1);
        if (s != proj.preset) {
            char t[4];
            preset_load(s);
            ui.imported = 0;
            mark_dirty();
            preset_name(s, t);
            say(t, preset_title(s));
        }
    }
    if ((e = plat_enc(EN_ALGO)) != 0) {             /* the waveform, as K4 on HOME */
        wave_step(e);
        say("WAVE", WAVE_NAME[wave_now()]);
    }
    for (i = 0; i < 4; i++)
        if ((e = plat_enc(EN_K1 + (int)i)) != 0) {
            turn(EN_K1 + (int)i, knob_of((int)i), e);
            ui.touched = (int8_t)i;
            ui.touch_until = plat_ms() + 1200u;
            ui.act_t = plat_ms();
        }
}

/* ------------------------------------------------------------ drawing --- */
/* three bands: the header (27 px with its rule), the knobs (92), the page below them (121) */
#define HDR_H 27
#define KNB_Y 27
#define KNB_H 92
#define LOW_Y 119
#define LOW_H 121
#define MAIN_Y KNB_Y                   /* (the host's checks: the area under the header) */
#define MAIN_H (KNB_H + LOW_H)
#define STRIP_Y 92                     /* the MIDI / breath strip, in the lower band */

static uint32_t hash(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }
static uint32_t hashf(uint32_t h, float v, float q) { return hash(h, (uint32_t)(int32_t)(v * q)); }

static void cv_round(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint16_t c)
{
    static const uint8_t IN[7][6] = {{0}, {1}, {1, 0}, {2, 1, 0}, {2, 1, 0, 0}, {3, 2, 1, 0, 0}, {4, 2, 1, 1, 0, 0}};
    int32_t j;
    if (r > 6)
        r = 6;
    if (r > h / 2)
        r = h / 2;
    if (r > w / 2)
        r = w / 2;
    cv_rect(x, y + r, w, h - 2 * r, c);
    for (j = 0; j < r; j++) {
        int32_t d = IN[r][j];
        cv_rect(x + d, y + j, w - 2 * d, 1, c);
        cv_rect(x + d, y + h - 1 - j, w - 2 * d, 1, c);
    }
}

static void text_c(int32_t cx, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(cx - text_w(f, s) / 2, y, f, s, c);
}

static void text_r(int32_t rx, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(rx - text_w(f, s), y, f, s, c);
}

/* words wrapped to w, at most n lines */
static void text_wrap(int32_t x, int32_t y, int32_t w, const felucca_font_t *f, const char *s, uint16_t c, int32_t lh,
                      int n)
{
    char line[48];
    while (*s && n-- > 0) {
        int32_t len = 0, cut = 0;
        while (s[len] && len < 47) {
            line[len] = s[len];
            line[len + 1] = 0;
            if (text_w(f, line) > w)
                break;
            if (s[len] == ' ')
                cut = len;
            len++;
        }
        if (!s[len] || !cut)
            cut = len;
        line[cut] = 0;
        cv_text(x, y, f, line, c);
        s += cut;
        while (*s == ' ')
            s++;
        y += lh;
    }
}

/* anti-aliased shapes: a pixel blended in by a in 0..256 */
static void blend(int32_t x, int32_t y, uint16_t c, uint32_t a)
{
    uint16_t *q;
    uint32_t bg, r, g, b;
    if (!a || (uint32_t)x >= cv_w || y < cv_y0 || y >= cv_y1)
        return;
    q = &cv_px[(uint32_t)y * cv_w + (uint32_t)x];
    if (a >= 256u) {
        *q = swap16(c);
        return;
    }
    bg = swap16(*q);
    r = ((c >> 11) * a + (bg >> 11) * (256u - a) + 128u) >> 8;      /* rounded: cut off, faint greys turn green */
    g = (((c >> 5) & 63u) * a + ((bg >> 5) & 63u) * (256u - a) + 128u) >> 8;
    b = ((c & 31u) * a + (bg & 31u) * (256u - a) + 128u) >> 8;
    *q = swap16((uint16_t)(r << 11 | g << 5 | b));
}

static uint32_t cover(float d) /* d: how far inside the edge, px */
{
    d += 0.5f;
    return d <= 0.0f ? 0u : d >= 1.0f ? 256u : (uint32_t)(d * 256.0f);
}

static uint16_t mix565(uint16_t a, uint16_t b, float t)
{
    uint32_t k = (uint32_t)(fm_clampf(t, 0.0f, 1.0f) * 256.0f);
    uint32_t r = ((a >> 11) * (256u - k) + (b >> 11) * k) >> 8;
    uint32_t g = (((a >> 5) & 63u) * (256u - k) + ((b >> 5) & 63u) * k) >> 8;
    uint32_t bb = ((a & 31u) * (256u - k) + (b & 31u) * k) >> 8;
    return (uint16_t)(r << 11 | g << 5 | bb);
}

static void disc(float cx, float cy, float r, uint16_t c, uint32_t fade)
{
    int32_t x, y;
    for (y = (int32_t)(cy - r - 1.0f); y <= (int32_t)(cy + r + 1.0f); y++)
        for (x = (int32_t)(cx - r - 1.0f); x <= (int32_t)(cx + r + 1.0f); x++) {
            float dx = (float)x + 0.5f - cx, dy = (float)y + 0.5f - cy;
            blend(x, y, c, cover(r - fm_sqrtf(dx * dx + dy * dy)) * fade >> 8);
        }
}

/* a disc shaded like turned metal: light from the upper left, from hi through mid to lo */
static void metal(float cx, float cy, float r, uint16_t hi, uint16_t mid, uint16_t lo, uint32_t fade)
{
    int32_t x, y;
    float lx = cx - 0.3f * r, ly = cy - 0.4f * r, span = 1.0f / (1.6f * r);
    for (y = (int32_t)(cy - r - 1.0f); y <= (int32_t)(cy + r + 1.0f); y++)
        for (x = (int32_t)(cx - r - 1.0f); x <= (int32_t)(cx + r + 1.0f); x++) {
            float dx = (float)x + 0.5f - cx, dy = (float)y + 0.5f - cy, ex = (float)x + 0.5f - lx, ey = (float)y + 0.5f - ly;
            float t = fm_sqrtf(ex * ex + ey * ey) * span;
            uint16_t c = t < 0.5f ? mix565(hi, mid, t * 2.0f) : mix565(mid, lo, t * 2.0f - 1.0f);
            blend(x, y, c, cover(r - fm_sqrtf(dx * dx + dy * dy)) * fade >> 8);
        }
}

/* a stroke from (x0,y0) to (x1,y1), w wide, round ends */
static void seg(float x0, float y0, float x1, float y1, float w, uint16_t c, uint32_t fade)
{
    float hw = w * 0.5f, vx = x1 - x0, vy = y1 - y0, l2 = vx * vx + vy * vy;
    int32_t x, y, xa = (int32_t)(fm_minf(x0, x1) - hw - 1.0f), xb = (int32_t)(fm_maxf(x0, x1) + hw + 1.0f);
    int32_t ya = (int32_t)(fm_minf(y0, y1) - hw - 1.0f), yb = (int32_t)(fm_maxf(y0, y1) + hw + 1.0f);
    for (y = ya; y <= yb; y++)
        for (x = xa; x <= xb; x++) {
            float px = (float)x + 0.5f - x0, py = (float)y + 0.5f - y0;
            float t = l2 > 0.0f ? fm_clampf((px * vx + py * vy) / l2, 0.0f, 1.0f) : 0.0f;
            float dx = px - t * vx, dy = py - t * vy;
            blend(x, y, c, cover(hw - fm_sqrtf(dx * dx + dy * dy)) * fade >> 8);
        }
}

/* a polyline from n points (x, y pairs), offset by (ox, oy) */
static void poly(const int8_t *pt, int n, float ox, float oy, float w, uint16_t c, uint32_t fade)
{
    int i;
    for (i = 1; i < n; i++)
        seg(ox + pt[2 * i - 2], oy + pt[2 * i - 1], ox + pt[2 * i], oy + pt[2 * i + 1], w, c, fade);
}

/* a toggle switch's hex nut, its corners left and right, r to a corner */
static void hexnut(float cx, float cy, float r, uint32_t fade)
{
    int32_t x, y;
    float h = r * 0.866f;
    for (y = (int32_t)(cy - r - 1.0f); y <= (int32_t)(cy + r + 1.0f); y++)
        for (x = (int32_t)(cx - r - 1.0f); x <= (int32_t)(cx + r + 1.0f); x++) {
            float dx = fm_fabsf((float)x + 0.5f - cx), dy = fm_fabsf((float)y + 0.5f - cy);
            float d = fm_maxf(dy - h, dx * 0.866f + dy * 0.5f - h);
            float t = ((float)x + 0.5f - cx + (float)y + 0.5f - cy + 2.0f * r) / (4.0f * r);
            blend(x, y, mix565(RGB(216, 217, 220), RGB(104, 106, 110), t), cover(-d) * fade >> 8);
        }
}

/* the bat-handle toggle: nut, lever, tip; s scales it; pos -1 down .. 1 up */
static void toggle_f(float cx, float cy, float s, float pos, uint32_t fade)
{
    float ty = cy - 13.0f * s * pos;
    hexnut(cx, cy, 9.0f * s, fade);
    disc(cx, cy, 3.0f * s, RGB(42, 43, 46), fade);
    seg(cx, cy, cx, ty, 5.0f * s, RGB(201, 202, 204), fade);
    disc(cx, ty, 4.0f * s, RGB(138, 139, 142), fade);
    disc(cx, ty, 3.4f * s, RGB(244, 244, 241), fade);
}
static void toggle(float cx, float cy, float s, int up, uint32_t fade) { toggle_f(cx, cy, s, up ? 1.0f : -1.0f, fade); }

/* the panel's dial: chrome skirt, black cap, white pointer (at deg degrees; v 0..1 over 270 of them) */
#define DIAL_N 42                      /* the skirt and cap, drawn once: they cost the most of anything here */
static uint16_t dial_px[DIAL_N * DIAL_N];                  /* colour, over no background */
static uint8_t dial_a[DIAL_N * DIAL_N], dial_made;         /* how much of it covers, 0..128 */
static void dial_make(void)
{
    int32_t x, y;
    for (y = 0; y < DIAL_N; y++)
        for (x = 0; x < DIAL_N; x++) {
            float dx = (float)x + 0.5f - 21.0f, dy = (float)y + 0.5f - 21.0f, d = fm_sqrtf(dx * dx + dy * dy);
            float ex = dx + 6.0f, ey = dy + 8.0f, t = fm_sqrtf(ex * ex + ey * ey) * (1.0f / 32.0f);     /* as metal() */
            uint16_t c = t < 0.5f ? mix565(RGB(246, 246, 244), RGB(163, 165, 169), t * 2.0f)
                                  : mix565(RGB(163, 165, 169), RGB(58, 59, 62), t * 2.0f - 1.0f);
            c = mix565(c, RGB(90, 92, 97), (float)cover(14.2f - d) * (1.0f / 256.0f));
            c = mix565(c, RGB(27, 28, 30), (float)cover(13.5f - d) * (1.0f / 256.0f));
            dial_px[y * DIAL_N + x] = c;
            dial_a[y * DIAL_N + x] = (uint8_t)(cover(20.0f - d) >> 1);
        }
    dial_made = 1;
}

static void dial_deg(float cx, float cy, float deg, uint32_t fade)
{
    float a = deg * (FM_PI / 180.0f);
    int32_t x, y, x0 = (int32_t)cx - 21, y0 = (int32_t)cy - 21, i = 0;
    if (!dial_made)
        dial_make();
    for (y = 0; y < DIAL_N; y++)
        for (x = 0; x < DIAL_N; x++, i++)
            blend(x0 + x, y0 + y, dial_px[i], (uint32_t)dial_a[i] * fade >> 7);
    seg(cx, cy, cx + fm_sinf(a) * 11.0f, cy - fm_cosf(a) * 11.0f, 2.4f, RGB(246, 246, 244), fade);
}
static void dial_f(float cx, float cy, float v, uint32_t fade)
{
    dial_deg(cx, cy, -135.0f + 270.0f * fm_clampf(v, 0.0f, 1.0f), fade);
}
static void dial(float cx, float cy, float v) { dial_f(cx, cy, v, 256u); }

/* the instrument's trimpot: a slotted screw in a dark well, a dot on the slot's end that the value turns */
static void trimpot(float cx, float cy, float v)
{
    float a = (-135.0f + 270.0f * fm_clampf(v, 0.0f, 1.0f)) * (FM_PI / 180.0f), s = fm_sinf(a), c = -fm_cosf(a);
    disc(cx, cy, 17.5f, RGB(56, 57, 61), 256u);
    disc(cx, cy, 16.5f, RGB(6, 6, 7), 256u);
    metal(cx, cy, 11.0f, RGB(201, 202, 205), RGB(140, 141, 145), RGB(85, 87, 91), 256u);
    seg(cx - s * 8.0f, cy - c * 8.0f, cx + s * 8.0f, cy + c * 8.0f, 3.0f, RGB(26, 26, 28), 256u);
    disc(cx + s * 14.0f, cy + c * 14.0f, 1.6f, K_HOT, 256u);
}

/* the name, EVI, as three plain letters h px high (1.67 h wide): each row is a few spans, their ends blended */
static void wordmark(int32_t x, int32_t y, int32_t h, uint16_t c, uint32_t fade)
{
    float k = (float)h * 0.01f, cov[256];
    int32_t w = (int32_t)(167.0f * k) + 2, j, i, n;
    int q, m;
    if (w > 256)
        return;
    for (j = 0; j < h; j++) {
        for (i = 0; i < w; i++)
            cov[i] = 0.0f;
        for (q = 0; q < 4; q++) {                   /* four lines a row */
            float v = ((float)j + 0.125f + 0.25f * (float)q) / k, sp[8];
            n = 0;
            sp[n++] = 0.0f;
            sp[n++] = v < 17.0f || v >= 83.0f ? 54.0f : v >= 41.0f && v < 58.0f ? 50.0f : 19.0f;
            sp[n++] = 64.0f + 0.26f * v;
            if (v < 74.0f) {
                sp[n++] = 84.0f + v * (16.0f / 74.0f);
                sp[n++] = 116.0f - v * (16.0f / 74.0f);
            }
            sp[n++] = 136.0f - 0.26f * v;
            sp[n++] = 148.0f;
            for (m = 0; m < n; m += 2) {
                float x0 = sp[m] * k, x1 = (m + 1 < n ? sp[m + 1] : 167.0f) * k;
                for (i = (int32_t)x0; i < w && (float)i < x1; i++)
                    cov[i] += 0.25f * (fm_minf(x1, (float)i + 1.0f) - fm_maxf(x0, (float)i));
            }
        }
        for (i = 0; i < w; i++)
            if (cov[i] > 0.0f)
                blend(x + i, y + j, c, (uint32_t)(fm_minf(cov[i], 1.0f) * 256.0f) * fade >> 8);
    }
}

/* the waveforms as small drawings, w x h about 72 x 26 (int8 points) */
static const int8_t W_SAW[] = {2, 22, 18, 4, 18, 22, 34, 4, 34, 22, 50, 4, 50, 22, 66, 4, 66, 22};
static const int8_t W_SQR[] = {2, 22, 2, 4, 10, 4, 10, 22, 18, 22, 18, 4, 26, 4, 26, 22, 34, 22, 34, 4, 42, 4, 42, 22,
                               50, 22, 50, 4, 58, 4, 58, 22, 66, 22, 66, 4};
static const int8_t W_RECT[] = {2, 22, 2, 4, 6, 4, 6, 22, 18, 22, 18, 4, 22, 4, 22, 22, 34, 22, 34, 4, 38, 4, 38, 22,
                                50, 22, 50, 4, 54, 4, 54, 22, 66, 22, 66, 4};
static const int8_t W_DBLP[] = {2, 19, 2, 8, 8, 8, 8, 19, 18, 19, 18, 8, 26, 8, 26, 19, 34, 19, 34, 8, 44, 8, 44, 19,
                                50, 19, 50, 8, 60, 8, 60, 19, 66, 19};
static void wave_drawing(float x, float y, int w, uint16_t c)
{
    if (w == WAVE_SAW || w == WAVE_DBL)
        poly(W_SAW, (int)sizeof W_SAW / 2, x, y, 1.6f, c, 256u);
    if (w == WAVE_SQUARE)
        poly(W_SQR, (int)sizeof W_SQR / 2, x, y, 1.6f, c, 256u);
    if (w == WAVE_RECT)
        poly(W_RECT, (int)sizeof W_RECT / 2, x, y, 1.6f, c, 256u);
    if (w == WAVE_DBL)
        poly(W_DBLP, (int)sizeof W_DBLP / 2, x, y, 1.4f, RGB(236, 235, 230), 200u);
}

/* START-UP: the panel powers up (below); while it hands over to the page, it draws over each band of it */
static struct {
    uint8_t on;
    uint32_t t0, last;
} boot_a;
static void boot_over(int band);

/* ------------------------------------------------------------- the header --- */
static void draw_header(void)
{
    char t[24];
    int msg = ui.msg_until && (int32_t)(ui.msg_until - plat_ms()) > 0, edited = preset_edited();
    int first = ui.view, n = 0, v;
    uint32_t h;
    if (!msg)
        ui.msg_until = 0u;
    while (first > 0 && VIEW_BTN[first - 1] == VIEW_BTN[ui.view])
        first--;
    for (v = first; v < NVIEWS && VIEW_BTN[v] == VIEW_BTN[ui.view]; v++)
        n++;
    h = hash(hash(2166136261u, ui.view | (uint32_t)ui.dirty << 10 | (uint32_t)msg << 11 | (uint32_t)edited << 12),
             (uint32_t)proj.preset);
    if (msg)
        h = hash(hash(h, (uint32_t)ui.msg[0][0] << 8 | ui.msg[0][1]), ui.msg_until);
    if (ui.view == V_SETUP)
        h = hash(h, plat_cpu_pct() | plat_xruns() << 8);
    if (h == ui.sig[0])
        return;
    ui.sig[0] = h;
    cv_begin(240, HDR_H, K_BG);
    cv_rect(0, HDR_H - 1, 240, 1, K_RULE);
    if (msg) {
        int32_t x = cv_text(10, 5, &FONT_B, ui.msg[0], K_TEXT);
        cv_text(x + 8, 5, &FONT_B, ui.msg[1], K_ACC);
        cv_blit(0, 0);
        return;
    }
    {   /* the page, and a dot for each of its button's pages, this one lit */
        int32_t x = cv_text(10, 5, &FONT_B, VIEW_NAME[ui.view], K_TEXT) + 6;
        if (n > 1)
            for (v = 0; v < n; v++)
                disc((float)x + 2.5f + (float)v * 9.0f, 13.0f, 2.6f, first + v == ui.view ? K_TEXT : RGB(58, 59, 63), 256u);
    }
    if (ui.view == V_SETUP) {                       /* the version and the audio load */
        int32_t w = 4;
        s_cpy(t, "CPU ");
        itoa_u(plat_cpu_pct(), t + w);
        w = s_len(t);
        t[w++] = '%';
        t[w] = 0;
        if (plat_xruns()) {
            t[w++] = ' ';
            t[w++] = 'X';
            itoa_u(plat_xruns(), t + w);
        }
        text_r(232, 7, &FONT_XS, t, K_DIM);
        for (w = 0; OM_VERSION[w] && OM_VERSION[w] != ' ' && w < 15; w++)
            t[w] = OM_VERSION[w];
        t[w] = 0;
        text_r(232 - text_w(&FONT_XS, "CPU 100%") - 10, 7, &FONT_XS, t, K_DIM);
    } else if (ui.view == V_BREATH || ui.view == V_CTRL) {
        text_r(232, 7, &FONT_XS, "FOR EVERY PRESET", K_DIM);
    } else {                                        /* the preset, and its name if it has one */
        const char *title = preset_title(proj.preset);
        int32_t x = 232;
        if (title) {
            char up[20];
            int i;
            for (i = 0; title[i] && i < 19; i++)
                up[i] = title[i] >= 'a' && title[i] <= 'z' ? (char)(title[i] - 32) : title[i];
            up[i] = 0;
            text_r(x, 7, &FONT_XS, up, K_DIM);
            x -= text_w(&FONT_XS, up) + 5;
        }
        preset_name(proj.preset, t);
        if (edited)
            t[3] = '*', t[4] = 0;
        text_r(x, 5, &FONT_B, t, K_TEXT);
    }
    if (boot_a.on)
        boot_over(0);
    cv_blit(0, 0);
}

/* ------------------------------------------------------------- the knobs --- */
enum { KD_DIAL, KD_TOGGLE, KD_TRIM, KD_WAVE, KD_PAIR, KD_SOURCE, KD_GAUGE, KD_BIG, KD_STEP, KD_LIST, KD_AMOUNT, KD_CTRL, KD_NONE };
static int knob_kind(int k)
{
    if (k == K_NONE)
        return KD_NONE;
    if (k == K_WAVE)
        return KD_WAVE;
    if (ui.view == V_MOD)
        return k == K_SLOT || k != WA_MOD_AT[ui.slot] + 2 ? KD_LIST : KD_AMOUNT;
    if (ui.view >= V_MODEL1 && ui.view <= V_MODEL6)
        return KD_GAUGE;
    if (k == P_BSRC)
        return KD_SOURCE;
    if (ui.view == V_CTRL)
        return KD_CTRL;
    if (ui.view == V_SETUP)
        return KD_BIG;
    switch (k) {
    case P_SW_TM: case P_DLMODE: return KD_TOGGLE;
    case P_RVTYPE: return KD_STEP;
    case P_TMSENS: case P_BRZERO: case P_BRSENS: return KD_TRIM;
    case P_TMRET: return KD_PAIR;
    case P_BSRC: return KD_SOURCE;
    default: return KD_DIAL;
    }
}

/* breath came on its source in the last second (the monitor counts in blocks of WA_BLOCK frames) */
static int breath_fresh(void)
{
    uint32_t t = wa_state.mon.t_breath;
    return t && wa_state.mon.clock - t < (uint32_t)(WV_SR / (float)WA_BLOCK);
}

static float knob_pos(int k)
{
    const wa_param_t *p = wa_param_info(k);
    return p->hi > p->lo ? (float)(proj.par[k] - p->lo) / (float)(p->hi - p->lo) : 0.0f;
}

/* ---- the mod matrix on a knob: a pie from the knob's pointer to where the setting is now, a slice for each input
 * in its colour (what adds goes one way, what takes away the other), dark as far as each can go; and the number as it
 * is now, in the input's colour, or, with several, each one's in turn, once a second, for its share of the move. */
typedef struct {
    int d;                             /* the destination on this knob, -1 none, or no slot moves it */
    int live;                          /* an input is moving it now */
    int both;                          /* some add, some take away: `pos` is in neither slice's edge */
    float own, pos;                    /* the knob, and where it is now, 0..1 */
    int n;
    struct { float a, b, fa, fb; uint16_t c; } pie[WA_NMOD];      /* from, to: now, and at the input's full */
    uint16_t col;
    int16_t rgb[3];                    /* the colour, x 64, on its way to the next: -1 none yet */
    uint32_t t;
} kmod_t;
static kmod_t kmod[4];

static uint32_t src_now(int s)         /* how far a source is out, 0..127 (the note: octaves from C4, x 127) */
{
    int i;
    for (i = 0; i < WA_NCTL; i++)
        if (CTL_SRC[i] == s)
            return wa_state.ctl[i];
    if (s == WA_MS_BREATH)
        return (uint32_t)(fm_clampf(wa_state.breath, 0.0f, 1.0f) * 127.0f);
    if (s == WA_MS_NOTE && wa_state.top >= 0)
        return (uint32_t)(fm_fabsf(wa_state.key) * 127.0f);
    return 0u;
}

static void kmod_step(kmod_t *m, int k)
{
    uint32_t w[WA_MS_N] = {0}, sum = 0u, now = plat_ms(), at;
    const wa_param_t *p;
    float span, x, up, down, fup, fdown;
    int i, s, n = 0;
    m->d = -1, m->live = 0, m->both = 0, m->n = 0;
    for (i = 0; i < WA_MD_N; i++)
        if (WA_MOD_PAR[i] == k)
            m->d = i;
    if (m->d < 0 || ui.view == V_MOD) {
        m->d = -1;
        return;
    }
    p = wa_param_info(k);
    span = 1.0f / (float)(p->hi - p->lo);
    m->own = up = down = fup = fdown = knob_pos(k);
    for (i = 0; i < WA_NMOD; i++) {
        const int16_t *q = &proj.par[WA_MOD_AT[i]];
        if (!q[0] || !q[2] || q[1] != m->d)
            continue;
        w[q[0]] += (uint32_t)(q[2] < 0 ? -q[2] : q[2]) * src_now(q[0]);
        m->pie[n].c = src_col(q[0]);
        x = wa_mod_full(i) * span;                  /* (the note has no full: 0) */
        if (x < 0.0f)
            m->pie[n].fa = fdown, m->pie[n].fb = fdown = fm_clampf(fdown + x, 0.0f, 1.0f);
        else
            m->pie[n].fa = fup, m->pie[n].fb = fup = fm_clampf(fup + x, 0.0f, 1.0f);
        x = wa_state.slot[i] * span;
        if (x < 0.0f)
            m->pie[n].a = down, m->pie[n].b = down = fm_clampf(down + x, 0.0f, 1.0f);
        else
            m->pie[n].a = up, m->pie[n].b = up = fm_clampf(up + x, 0.0f, 1.0f);
        n++;
    }
    m->n = n;
    if (!n) {
        m->d = -1;
        return;
    }
    m->both = up - m->own > 0.004f && m->own - down > 0.004f;
    m->pos = fm_clampf((wa_state.mod[m->d] + (m->d == WA_MD_PITCH ? (float)proj.par[k] : 0.0f) - (float)p->lo) * span, 0.0f, 1.0f);
    for (i = 0, n = 0, s = 0; i < WA_MS_N; i++)
        if (w[i])
            sum += w[i], n++, s = i;
    if (!sum) {
        m->rgb[0] = -1;
        return;
    }
    m->live = 1;
    if (n > 1) {
        while (sum > 0xFFFFu) {                     /* (the note's octaves, or two slots of one input) */
            for (i = 0, sum = 0u; i < WA_MS_N; i++)
                w[i] >>= 1, sum += w[i];
        }
        at = (now * 66u & 0xFFFFu) * sum >> 16;     /* where in the second: 65536 a round, no division */
        for (i = 0; i < WA_MS_N; i++) {
            if (at < w[i])
                break;
            at -= w[i];
        }
        s = i < WA_MS_N ? i : s;
    }
    if (n == 1 || m->rgb[0] < 0) {
        for (i = 0; i < 3; i++)
            m->rgb[i] = (int16_t)(SRC_RGB[s][i] * 64);
    } else if (now != m->t) {                       /* the fade: a quarter of the way there every frame */
        for (i = 0; i < 3; i++)
            m->rgb[i] = (int16_t)(m->rgb[i] + ((SRC_RGB[s][i] * 64 - m->rgb[i]) >> 2));
    }
    m->t = now;
    m->col = RGB(m->rgb[0] >> 6, m->rgb[1] >> 6, m->rgb[2] >> 6);
}

/* a slice from a to b (0..1 over a knob's 270 degrees), r px */
static void slice(float cx, float cy, float r, float a, float b, uint16_t c)
{
    float t = a, sa, ca, sb, cb;
    int32_t x, y;
    int wide;
    if (b < a)
        a = b, b = t;
    if (b - a < 0.003f)
        return;
    wide = b - a > 180.0f / 270.0f;
    a = (-135.0f + 270.0f * a) * (FM_PI / 180.0f), b = (-135.0f + 270.0f * b) * (FM_PI / 180.0f);
    sa = fm_sinf(a), ca = fm_cosf(a), sb = fm_sinf(b), cb = fm_cosf(b);
    for (y = (int32_t)(cy - r) - 1; y <= (int32_t)(cy + r) + 1; y++)
        for (x = (int32_t)(cx - r) - 1; x <= (int32_t)(cx + r) + 1; x++) {
            float dx = (float)x + 0.5f - cx, dy = (float)y + 0.5f - cy, in = r - fm_sqrtf(dx * dx + dy * dy);
            float da = dx * ca + dy * sa, db = -(dx * cb + dy * sb), e;    /* px past the first edge, before the second */
            if (in <= -0.5f)
                continue;
            e = wide ? (da > db ? da : db) : (da < db ? da : db);
            blend(x, y, c, cover(e < in ? e : in));
        }
}

/* the pie over a dial's cap, or inside a gauge; ptr: the knob's own pointer on top, 0 none (a gauge shows it round it) */
static void kmod_draw(const kmod_t *m, float cx, float cy, float r, float ptr)
{
    int i;
    float a;
    if (m->d < 0)
        return;
    for (i = 0; i < m->n; i++)
        slice(cx, cy, r, m->pie[i].fa, m->pie[i].fb, mix565(RGB(20, 21, 23), m->pie[i].c, 0.27f));
    for (i = 0; i < m->n; i++)
        slice(cx, cy, r, m->pie[i].a, m->pie[i].b, m->pie[i].c);
    if (m->both) {                                  /* where they leave it */
        a = (-135.0f + 270.0f * m->pos) * (FM_PI / 180.0f);
        seg(cx, cy, cx + fm_sinf(a) * r, cy - fm_cosf(a) * r, 1.6f, RGB(16, 17, 18), 256u);
    }
    if (ptr > 0.0f) {
        a = (-135.0f + 270.0f * m->own) * (FM_PI / 180.0f);
        seg(cx, cy, cx + fm_sinf(a) * ptr, cy - fm_cosf(a) * ptr, 2.4f, RGB(246, 246, 244), 256u);
    }
}

/* a setting's value now, as its number reads */
static void kmod_text(const kmod_t *m, int k, char *t)
{
    float v = wa_state.mod[m->d];
    int32_t c;
    if (m->d != WA_MD_PITCH) {
        wa_param_text(k, (int)(v + 0.5f), t);
        return;
    }
    v += (float)proj.par[k];
    c = (int32_t)(fm_fabsf(v) * 10.0f + 0.5f);
    if (c)
        *t++ = v < 0.0f ? '-' : '+';
    itoa_u((uint32_t)(c / 10), t);
    t += s_len(t);
    *t++ = '.', *t++ = (char)('0' + c % 10);
    s_cpy(t, " st");
}

/* the value's chip under each knob: orange while it is being turned */
static uint16_t chip_c;                /* the number's colour, when an input moves it (0: as ever) */
static void chip(int32_t cx, int32_t y, const char *t, int hot)
{
    int32_t w = text_w(&FONT_B, t) + 8;
    w = w < 42 ? 42 : w > 58 ? 58 : w;
    cv_round(cx - w / 2, y, w, 18, 3, hot ? K_HOTCHIP : K_CHIP);
    text_c(cx, y + 1, &FONT_B, t, hot ? K_HOT : chip_c ? chip_c : K_TEXT);
}

/* the ramp printed under each dial on the synth box (low to high) */
static void ramp_f(float cx, float y, uint32_t fade)
{
    seg(cx - 17.0f, y + 5.0f, cx - 5.0f, y + 5.0f, 1.0f, K_TEXT, fade);
    seg(cx - 5.0f, y + 5.0f, cx + 1.0f, y + 0.5f, 1.0f, K_TEXT, fade);
    seg(cx + 1.0f, y + 0.5f, cx + 14.0f, y + 0.5f, 1.0f, K_TEXT, fade);
    disc(cx + 17.0f, y + 0.5f, 0.9f, K_TEXT, fade);
}
static void ramp(float cx, float y) { ramp_f(cx, y, 256u); }

/* WAVE's four places: the marks round the knob, and the waveforms in a row under it */
static const float WAVE_DEG[4] = {-60.0f, -20.0f, 20.0f, 60.0f};
static void wave_places(int32_t cx, int w, uint32_t fade)
{
    static const int8_t G0[] = {0, 7, 6, 1, 6, 7}, G1[] = {0, 7, 0, 1, 4, 1, 4, 7, 8, 7, 8, 1},
                        G2[] = {0, 7, 0, 1, 2, 1, 2, 7, 8, 7, 8, 1}, G3[] = {0, 7, 6, 1, 6, 7, 8, 7, 8, 3, 10, 3, 10, 7};
    static const int8_t *const G[4] = {G0, G1, G2, G3};
    static const uint8_t GN[4] = {3, 6, 6, 7};
    int j;
    for (j = 0; j < 4; j++) {
        float a = WAVE_DEG[j] * (FM_PI / 180.0f);
        disc((float)cx + fm_sinf(a) * 17.0f, 26.0f - fm_cosf(a) * 17.0f, 1.4f, j == w ? K_ACC : RGB(58, 59, 63), fade);
        poly(G[j], GN[j], (float)cx - 26.0f + (float)j * 14.0f, 48.0f, 1.1f, j == w ? K_ACC : K_DIM, fade);
    }
}

/* Mod: a source, a control with what it comes on (the Controls page's): "BITE (CC1)" */
static void source_text(int s, char *t)
{
    static const int8_t CTL[WA_MS_N] = {-1, -1, 0, -1, 1, 2, 3};
    s_cpy(t, WA_MOD_SRC[s]);
    if (CTL[s] < 0)
        return;
    t += s_len(t);
    s_cpy(t, " (");
    wa_param_text(P_CBITE + CTL[s], proj.par[P_CBITE + CTL[s]], t + 2);
    s_cpy(t + s_len(t), ")");
}

/* Mod: a destination or an amount whose slot is off */
static int mod_off(int k) { return k != K_SLOT && k != WA_MOD_AT[ui.slot] && !proj.par[WA_MOD_AT[ui.slot]]; }

static void draw_knob(int i, int hot)
{
    int k = knob_of(i), kind = knob_kind(k);
    int32_t cx = 30 + i * 60;
    char t[16];
    const char *label;
    if (kind == KD_NONE)
        return;
    label = k == K_WAVE ? "WAVE" : k == K_SLOT ? "SLOT" : wa_param_name(k);
    if (k != K_WAVE && k != K_SLOT)
        wa_param_text(k, proj.par[k], t);
    chip_c = 0;
    if (kmod[i].d >= 0 && kmod[i].live && !hot) {   /* (while it is turned: its own value) */
        kmod_text(&kmod[i], k, t);
        chip_c = kmod[i].col;
    }
    switch (kind) {
    case KD_WAVE: {                                 /* a selector: four marks, the waveforms in a row under it */
        int w = wave_now();
        dial_deg((float)cx, 26.0f, WAVE_DEG[w], 256u);
        wave_places(cx, w, 256u);
        text_c(cx, 58, &FONT_XS, "WAVE", K_TEXT);
        chip(cx, 73, WAVE_SHORT[w], hot);
        return;
    }
    case KD_DIAL:
        if (ui.view <= V_WAVE) {   /* as the synth box prints it: knob, ramp, legend */
            dial((float)cx, 26.0f, knob_pos(k));
            ramp((float)cx, 49.0f);
            text_c(cx, 58, &FONT_XS, label, K_TEXT);
            kmod_draw(&kmod[i], (float)cx, 26.0f, 13.4f, 11.0f);
        } else if (ui.view == V_FX) {               /* under the DELAY / REVERB brackets */
            text_c(cx, 13, &FONT_XS, label, K_TEXT);
            dial((float)cx, 46.0f, knob_pos(k));
            kmod_draw(&kmod[i], (float)cx, 46.0f, 13.4f, 11.0f);
        } else if (k == P_RVSHIM && proj.par[P_RVTYPE] != WF_RV_SHIMMER) {   /* the Shimmer type's alone */
            text_c(cx, 2, &FONT_XS, label, K_DIM);
            dial_f((float)cx, 37.0f, knob_pos(k), 90u);
            cv_round(cx - 21, 73, 42, 18, 3, K_CHIP);
            text_c(cx, 74, &FONT_B, "-", K_DIM);
            return;
        } else {                                    /* as the instrument prints it: legend above */
            text_c(cx, 2, &FONT_XS, label, K_TEXT);
            dial((float)cx, 37.0f, knob_pos(k));
            kmod_draw(&kmod[i], (float)cx, 37.0f, 13.4f, 11.0f);
            if (k == P_PORT) {                      /* SHORT to LONG, as the ramp the synth box uses */
                ramp((float)cx, 61.0f);
            } else if (k == P_SCALE) {
                text_c(cx, 58, &FONT_XS, "OCTAVE", K_MID);
            }
        }
        chip(cx, 73, t, hot);
        return;
    case KD_TOGGLE:
        text_c(cx, 2, &FONT_XS, label, K_TEXT);
        if (k == P_DLMODE) {                        /* TAPE up, CLEAN down, printed beside the lever */
            int up = proj.par[k] == WA_DL_TAPE;
            toggle((float)cx - 8.0f, 39.0f, 1.2f, up, 256u);
            cv_text(cx + 4, 17, &FONT_XS, "TAPE", up ? K_TEXT : K_DIM);
            cv_text(cx + 4, 49, &FONT_XS, "CLEAN", up ? K_DIM : K_TEXT);
        } else {
            toggle((float)cx, 38.0f, 1.3f, proj.par[k] != 0, 256u);
        }
        chip(cx, 73, t, hot);
        return;
    case KD_STEP: {                                 /* a selector: a mark for each place, as WAVE's */
        const wa_param_t *p = wa_param_info(k);
        int n = p->hi - p->lo + 1, at = proj.par[k] - p->lo, j;
        float step = n > 1 ? 180.0f / (float)(n - 1) : 0.0f, a;
        text_c(cx, 2, &FONT_XS, label, K_TEXT);
        a = -90.0f + step * (float)at;
        dial_deg((float)cx, 37.0f, a, 256u);
        for (j = 0; j < n; j++) {
            a = (-90.0f + step * (float)j) * (FM_PI / 180.0f);
            disc((float)cx + fm_sinf(a) * 17.0f, 37.0f - fm_cosf(a) * 17.0f, 1.4f, j == at ? K_ACC : RGB(58, 59, 63), 256u);
        }
        chip(cx, 73, t, hot);
        return;
    }
    case KD_TRIM:
        text_c(cx, 2, &FONT_XS, label, K_TEXT);
        trimpot((float)cx, 37.0f, knob_pos(k));
        chip(cx, 73, t, hot);
        return;
    case KD_PAIR: {                                 /* two choices, the one set outlined */
        int on = proj.par[k] != 0;
        text_c(cx, 2, &FONT_XS, label, K_TEXT);
        cv_round(cx - 26, 20, 52, 18, 3, on ? K_RULE : K_ACC);
        cv_round(cx - 25, 21, 50, 16, 3, K_BG);
        text_c(cx, 22, &FONT_XS, "HOLD", on ? K_DIM : K_HOT);
        cv_round(cx - 26, 42, 52, 18, 3, on ? K_ACC : K_RULE);
        cv_round(cx - 25, 43, 50, 16, 3, K_BG);
        text_c(cx, 44, &FONT_XS, "CENTRE", on ? K_HOT : K_DIM);
        chip(cx, 73, t, hot);
        return;
    }
    case KD_SOURCE: {                               /* setup: where breath comes from, and a lamp when it does */
        int v = proj.par[k], fresh = breath_fresh();
        char big[8];
        const char *sub = fresh ? "ARRIVING" : "WAITING";
        int32_t sx = cx - (text_w(&FONT_XS, sub) + 9) / 2;
        if (v >= 128) {
            s_cpy(big, "AT");
        } else {
            s_cpy(big, "CC");
            itoa_u((uint32_t)v, big + 2);
        }
        text_c(cx, 4, &FONT_XS, label, K_MID);
        text_c(cx, 24, &FONT_M, big, hot ? K_HOT : K_TEXT);
        disc((float)sx + 2.5f, 63.0f, 2.6f, fresh ? K_BREATH : RGB(58, 59, 63), 256u);
        cv_text(sx + 9, 56, &FONT_XS, sub, K_DIM);
        return;
    }
    case KD_GAUGE: {                                /* not a panel control: a plain gauge, value, unit, source */
        const evi_param_info_t *e = evi_param_info(k);
        float v = knob_pos(k), j;
        uint16_t col = hot ? K_HOT : K_TEXT;
        if (k == EVI_CAL_DBLDEPTH && proj.par[EVI_CAL_DBLWAVE] == 2)      /* the sawtooth goes all the way round */
            s_cpy(t, "-"), v = 0.0f;
        text_c(cx, 2, &FONT_XS, label, hot ? K_TEXT : K_MID);
        for (j = 0.0f; j < 1.0f; j += 1.0f / 24.0f) {
            float a0 = (-135.0f + 270.0f * j) * (FM_PI / 180.0f), a1 = (-135.0f + 270.0f * (j + 1.0f / 24.0f)) * (FM_PI / 180.0f);
            seg((float)cx + fm_sinf(a0) * 14.0f, 34.0f - fm_cosf(a0) * 14.0f, (float)cx + fm_sinf(a1) * 14.0f,
                34.0f - fm_cosf(a1) * 14.0f, 3.6f, j < v ? col : K_TRACK, 256u);
        }
        kmod_draw(&kmod[i], (float)cx, 34.0f, 10.4f, 0.0f);
        text_c(cx, 52, &FONT_B, t, chip_c ? chip_c : col);
        {
            const char *src = !e || e->source[0] == '-' ? "" : e->source[0] == 'M' ? "MANUAL" : e->source[0] == 'I' ? "APPROX." : "BY EAR";
            uint16_t tc = src[0] == 'B' ? K_ACC : src[0] == 'M' ? K_TEXT : K_BLUE;
            int32_t w = text_w(&FONT_XS, src) + 8;
            if (src[0]) {
                cv_round(cx - w / 2, 73, w, 14, 3, tc);
                cv_round(cx - w / 2 + 1, 74, w - 2, 12, 3, K_BG);
                text_c(cx, 73, &FONT_XS, src, tc);
            }
        }
        return;
    }
    case KD_CTRL: {                                 /* a control: the CC it comes on, and where it is */
        int32_t w = (int32_t)wa_state.ctl[i] * 44 / 127;
        text_c(cx, 4, &FONT_XS, label, src_col(CTL_SRC[i]));
        text_c(cx, 24, &FONT_M, t, hot ? K_HOT : proj.par[k] < 0 ? K_DIM : K_TEXT);
        cv_round(cx - 22, 62, 44, 5, 2, K_TRACK);
        if (w > 2)
            cv_round(cx - 22, 62, w, 5, 2, src_col(CTL_SRC[i]));
        return;
    }
    case KD_LIST: {                                 /* Mod: one of a list, with the one before and after it */
        int at = k == K_SLOT ? ui.slot : proj.par[k], n = k == K_SLOT ? WA_NMOD : wa_param_info(k)->hi + 1, off = mod_off(k), j;
        int32_t w = k == K_SLOT ? 34 : k == WA_MOD_AT[ui.slot] ? 66 : 50;
        text_c(cx, 2, &FONT_XS, label, K_TEXT);
        cv_round(cx - w / 2, 37, w, 20, 3, hot ? K_HOTCHIP : K_CHIP);
        for (j = -1; j <= 1; j++) {
            if (at + j < 0 || at + j >= n)
                continue;
            if (k == K_SLOT)
                s_cpy(t, SLOT_NAME[at + j]);
            else if (k == WA_MOD_AT[ui.slot])
                source_text(at + j, t);
            else
                wa_param_text(k, at + j, t);
            text_c(cx, 40 + 20 * j, &FONT_XS, t, k == WA_MOD_AT[ui.slot] && at + j ? mix565(K_BG, src_col(at + j), j ? 0.6f : 1.0f)
                                                 : j || off ? K_DIM : hot ? K_HOT : K_TEXT);
        }
        if (k == WA_MOD_AT[ui.slot] && at == WA_MS_NOTE)         /* the note it leaves alone */
            text_c(cx, 77, &FONT_XS, "0 at C4", K_MID);
        return;
    }
    case KD_AMOUNT:                                 /* Mod: nothing at 12 o'clock */
        text_c(cx, 2, &FONT_XS, label, K_TEXT);
        dial_f((float)cx, 37.0f, knob_pos(k), mod_off(k) ? 90u : 256u);
        chip(cx, 73, t, hot);
        return;
    case KD_BIG: {                                  /* setup: the value large */
        static const char *const SUB[4] = {"", "BUTTON", "CHANNEL", "USB: OFF"};
        text_c(cx, 4, &FONT_XS, label, K_MID);
        text_c(cx, 24, &FONT_M, t, hot ? K_HOT : K_TEXT);
        text_c(cx, 56, &FONT_XS, SUB[i], K_DIM);
        return;
    }
    default: return;
    }
}

/* FX: DELAY over K1-K2, REVERB over K3-K4, each with its mode or type */
static void fx_brackets(void)
{
    static const char *const RV[WF_RV_NTYPE] = {"CLOUD", "HALL", "PLATE", "ROOM", "SHIMMER"};
    const char *name[2] = {"DELAY", "REVERB"};
    const char *kind[2];
    int g;
    kind[0] = proj.par[P_DLMODE] == WA_DL_CLEAN ? "CLEAN" : "TAPE";
    kind[1] = RV[proj.par[P_RVTYPE] >= 0 && proj.par[P_RVTYPE] < WF_RV_NTYPE ? proj.par[P_RVTYPE] : 0];
    for (g = 0; g < 2; g++) {
        int32_t x0 = 6 + g * 120, x1 = x0 + 108, w = text_w(&FONT_XS, name[g]) + 4 + text_w(&FONT_XS, kind[g]);
        int32_t tx = (x0 + x1) / 2 - w / 2;
        cv_rect(x0, 6, tx - 4 - x0, 1, RGB(58, 59, 63));
        cv_rect(tx + w + 4, 6, x1 - (tx + w + 4), 1, RGB(58, 59, 63));
        tx = cv_text(tx, 0, &FONT_XS, name[g], K_MID) + 4;
        cv_text(tx, 0, &FONT_XS, kind[g], K_HOT);
    }
}

/* the reverb by breath, in words, where its page has no knobs: what soft and hard breath send, against MIX */
static void breath_ends(void)
{
    float a = (float)proj.par[P_RVBRTH] * 0.01f;
    int j;
    for (j = 0; j < 2; j++) {
        char t[12];
        int32_t y = 15 + 34 * j;
        uint32_t db = (uint32_t)(0.5f - 6.0206f * fm_log2f(wf_breath_send(a, (float)j)));
        cv_text(134, y + 3, &FONT_XS, j ? "HARD" : "SOFT", K_MID);
        if (db)
            t[0] = '-', itoa_u(db, t + 1);
        else
            s_cpy(t, "0");
        s_cpy(t + s_len(t), " dB");
        cv_round(170, y, 58, 20, 3, K_CHIP);
        text_c(199, y + 2, &FONT_B, t, K_TEXT);
    }
}

static struct {
    float y[WA_SCOPE_N], peak;
    uint32_t seq;
    int have, odd;                     /* odd: unsteady ones passed over */
} sc;
static void scope_step(void);           /* the Wave page, below */

static void draw_knobs(void)
{
    uint32_t h = hash(hash(2166136261u, ui.view), (uint32_t)(uint8_t)ui.touched), i;
    int now_touch = ui.touch_until && (int32_t)(ui.touch_until - plat_ms()) > 0;
    if (!now_touch)
        ui.touch_until = 0u;
    for (i = 0; i < 4; i++) {
        int k = knob_of((int)i);
        h = hash(h, k == K_NONE ? 0xFFFFu : k == K_WAVE ? 0xEEEE0000u | (uint32_t)wave_now() : k == K_SLOT ? 0xDDDD0000u | ui.slot
                                                         : (uint32_t)(uint16_t)proj.par[k] | (uint32_t)k << 16);
        if (knob_kind(k) == KD_CTRL)
            h = hash(h, wa_state.ctl[i]);
        if (knob_kind(k) == KD_SOURCE)
            h = hash(h, (uint32_t)breath_fresh());
    }
    for (i = P_M1SRC; i < P_NPARAMS; i++)           /* (the slots, and the CCs between them) */
        h = hash(h, (uint32_t)proj.par[i]);
    for (i = 0; i < 4; i++) {
        kmod_step(&kmod[i], knob_of((int)i));
        if (kmod[i].d >= 0 && kmod[i].live) {
            int j;
            h = hash(hashf(hashf(h, wa_state.mod[kmod[i].d], 10.0f), kmod[i].pos, 8192.0f), kmod[i].col);
            for (j = 0; j < kmod[i].n; j++)
                h = hashf(h, kmod[i].pie[j].b, 8192.0f);
        }
    }
    if (ui.view == V_FX || ui.view == V_FXDELAY || ui.view == V_FXREV2)   /* what these show besides their own */
        h = hash(hash(hash(h, (uint32_t)proj.par[P_DLMODE]), (uint32_t)proj.par[P_RVTYPE]),
                 (uint32_t)proj.par[P_DLMIX] | (uint32_t)proj.par[P_DLTIME] << 8);
    h = hash(h, (uint32_t)now_touch);
    if (h == ui.sig[1])
        return;
    ui.sig[1] = h;
    cv_begin(240, KNB_H, K_BG);
    if (ui.view == V_FX)
        fx_brackets();
    if (ui.view == V_FXREV3)
        breath_ends();
    for (i = 0; i < 4; i++)
        draw_knob((int)i, now_touch && ui.touched == (int)i);
    if (boot_a.on)
        boot_over(1);
    cv_blit(0, KNB_Y);
}

/* ------------------------------------------------------------- the page below --- */
/* the cutoff on a bar: 20 Hz .. 20 kHz, in octaves */
static float cut_pos(float hz) { return hz <= 20.0f ? 0.0f : fm_clampf(fm_log2f(hz / 20.0f) * (1.0f / 9.97f), 0.0f, 1.0f); }

static void note_text(int n, char t[8])
{
    int oct = (n >= 0 ? n / 12 : (n - 11) / 12) - 1, i = 0;
    const char *nm = WA_NOTE_NAME[((n % 12) + 12) % 12];
    t[i++] = nm[0];
    if (nm[1])
        t[i++] = nm[1];
    if (oct < 0)
        t[i++] = '-', oct = -oct;
    if (oct >= 10)
        t[i++] = (char)('0' + oct / 10 % 10);
    t[i++] = (char)('0' + oct % 10);
    t[i] = 0;
}

/* the strip at the bottom of every page: MIDI, the red LED lit by breath, breath and cutoff, the note */
static void draw_strip(void)
{
    char t[8];
    float b = wa_state.breath;
    int32_t y = STRIP_Y, wb = (int32_t)(fm_clampf(b, 0.0f, 1.0f) * 142.0f), wc = (int32_t)(cut_pos(wa_state.cutoff) * 142.0f);
    cv_text(8, y + 1, &FONT_XS, "MIDI", K_TEXT);
    wa_param_text(P_MIDICH, proj.par[P_MIDICH], t);
    cv_text(8, y + 13, &FONT_XS, t, wa_state.midi_seen ? K_MID : K_DIM);
    disc(48.0f, (float)y + 13.0f, 6.5f, K_BREATH, (uint32_t)(b * 70.0f));                 /* its glow */
    disc(48.0f, (float)y + 13.0f, 4.0f, mix565(mix565(K_BG, K_BREATH, 0.27f), K_BREATH, 0.15f + 0.85f * b), 256u);
    cv_round(60, y + 7, 142, 5, 2, K_TRACK);
    if (wb > 2)
        cv_round(60, y + 7, wb, 5, 2, K_BREATH);
    cv_round(60, y + 16, 142, 5, 2, K_TRACK);
    if (wc > 2)
        cv_round(60, y + 16, wc, 5, 2, K_MID);
    if (wa_state.top >= 0) {                        /* the note played (not bent, not tuned) */
        note_text((int)(wa_state.note + 0.5f + 1200.0f) - 1200, t);
        text_r(234, y, &FONT_M, t, wa_state.gate > 0.5f ? K_TEXT : K_DIM);
    }
}

static uint32_t strip_hash(uint32_t h)
{
    h = hashf(h, wa_state.breath, 142.0f);
    h = hashf(h, cut_pos(wa_state.cutoff), 142.0f);
    h = hash(h, (uint32_t)(int32_t)(wa_state.note + 0.5f + 1200.0f) | (uint32_t)(wa_state.gate > 0.5f) << 16 |
                    (uint32_t)(wa_state.top >= 0) << 17 | (uint32_t)(wa_state.midi_seen != 0u) << 18);
    return h;
}

/* the four switches' silkscreen: above, an arrow over TM and switch 2, the square over switch 3; below, TM,
 * the rectangle, the saw, DBL */
static const float SX[4] = {22.0f, 54.0f, 88.0f, 120.0f};
static int sw_dim(int i, int w) { return i == 0 || (w == WAVE_DBL && (i == 1 || i == 2)); }
static void switch_silk(uint32_t f)
{
    static const int8_t SQ[] = {0, 7, 0, 1, 6, 1, 6, 7, 12, 7, 12, 1};
    static const int8_t PU[] = {0, 8, 5, 8, 5, 0, 9, 0, 9, 8, 14, 8};
    static const int8_t CA[] = {0, 8, 6, 0, 12, 8};
    float k = (float)f * (1.0f / 256.0f);
    uint32_t d = 140u * f >> 8;
    seg(SX[0] - 4.0f, 9.0f, SX[1] + 4.0f, 9.0f, 1.1f, K_TEXT, d);
    seg(SX[0] - 4.0f, 9.0f, SX[0], 6.0f, 1.1f, K_TEXT, d);
    seg(SX[0] - 4.0f, 9.0f, SX[0], 12.0f, 1.1f, K_TEXT, d);
    seg(SX[1] + 4.0f, 9.0f, SX[1], 6.0f, 1.1f, K_TEXT, d);
    seg(SX[1] + 4.0f, 9.0f, SX[1], 12.0f, 1.1f, K_TEXT, d);
    poly(SQ, 6, SX[2] - 6.0f, 4.0f, 1.1f, K_TEXT, f);
    text_c((int32_t)SX[0], 56, &FONT_XS, "TM", mix565(K_BG, RGB(120, 120, 118), k));
    poly(PU, 6, SX[1] - 7.0f, 58.0f, 1.1f, K_TEXT, f);
    poly(CA, 3, SX[2] - 6.0f, 58.0f, 1.1f, K_TEXT, f);
    text_c((int32_t)SX[3], 56, &FONT_XS, "DBL", mix565(K_BG, K_TEXT, k));
}

/* HOME: the rocker switches as the panel shows them, with its silkscreen; the waveform they make */
static void low_synth(void)
{
    int w = wave_now(), i;
    cv_rect(6, 0, 228, 1, K_RULE);
    cv_rect(6, 86, 228, 1, K_RULE);
    switch_silk(256u);
    for (i = 0; i < 4; i++)
        toggle(SX[i], 36.0f, 1.0f, proj.par[P_SW_TM + i] != 0, sw_dim(i, w) ? 110u : 256u);
    /* the bracket: the switches K4 sets */
    seg(SX[1] - 10.0f, 74.0f, SX[1] - 10.0f, 77.0f, 1.0f, K_ACC, 256u);
    seg(SX[1] - 10.0f, 77.0f, SX[3] + 10.0f, 77.0f, 1.0f, K_ACC, 256u);
    seg(SX[3] + 10.0f, 77.0f, SX[3] + 10.0f, 74.0f, 1.0f, K_ACC, 256u);
    /* what they make */
    cv_round(146, 6, 88, 74, 5, K_PANEL);
    wave_drawing(154.0f, 12.0f, w, K_ACC);
    text_c(190, 44, &FONT_XS, WAVE_NAME[w], K_TEXT);
    text_c(190, 60, &FONT_XS, proj.par[P_SW_TM] ? "TM UP" : "TM DOWN", K_DIM);
}

/* ENV, Pitch: the note as tuned; the portamento button and its glide */
static void low_pitch(void)
{
    char t[16], d[16];
    int off = proj.par[P_FINE];
    int32_t x;
    float hz = 440.0f * fm_exp2f((wa_state.pitch - 69.0f) * (1.0f / 12.0f)), tau = wa_port_time((int)(wa_state.mod[WA_MD_PORT] + 0.5f));
    int on = wa_state.port;
    cv_rect(6, 0, 228, 1, K_RULE);
    cv_rect(6, 86, 228, 1, K_RULE);
    if (wa_state.top >= 0)                          /* the note played, with TUNE; FINE as the cents */
        note_text((int)(wa_state.note + 0.5f + 1200.0f) - 1200 + proj.par[P_TUNE], t);
    else
        s_cpy(t, "--");
    x = cv_text(10, 6, &FONT_L, t, K_TEXT);
    if (off) {
        d[0] = off > 0 ? '+' : '-';
        itoa_u((uint32_t)(off > 0 ? off : -off), d + 1);
        s_cpy(d + s_len(d), "c");
        cv_text(x + 4, 18, &FONT_B, d, K_ACC);
    }
    {
        int32_t hzi = (int32_t)(hz * 10.0f + 0.5f);
        itoa_u((uint32_t)(hzi / 10), d);
        x = s_len(d);
        d[x++] = '.';
        d[x++] = (char)('0' + hzi % 10);
        s_cpy(d + x, " Hz");
        cv_text(10, 44, &FONT_XS, wa_state.top >= 0 ? d : "", K_MID);
    }
    cv_text(10, 60, &FONT_XS, proj.par[P_SCALE] ? "OCTAVE STRETCHED" : "OCTAVE 2:1", K_DIM);
    /* the portamento button (PLAY) and the glide it gives */
    cv_round(110, 6, 124, 74, 5, K_PANEL);
    cv_round(116, 11, 30, 15, 3, on ? K_ACC : K_TRACK);
    text_c(131, 12, &FONT_XS, "PLAY", on ? K_BG : K_DIM);
    cv_text(152, 12, &FONT_XS, on ? "PORT ON" : "PORT OFF", on ? K_TEXT : K_DIM);
    seg(118.0f, 70.0f, 134.0f, 70.0f, 1.4f, RGB(92, 93, 97), 256u);
    seg(134.0f, 32.0f, 134.0f, 76.0f, 1.0f, K_LINE, 256u);
    if (on) {
        float px = 134.0f, py = 70.0f, k = 1.0f / fm_clampf(tau / 0.6f, 0.05f, 1.0f), s;
        for (s = 1.0f; s <= 30.0f; s += 1.0f) {
            float nx = 134.0f + 92.0f * s / 30.0f, ny = 70.0f - 34.0f * (1.0f - fm_expf(-s / 30.0f * 5.0f * k));
            seg(px, py, nx, ny, 1.6f, K_BLUE, 256u);
            px = nx, py = ny;
        }
        wa_param_text(P_PORT, (int)(wa_state.mod[WA_MD_PORT] + 0.5f), d);
        text_r(228, 58, &FONT_XS, d, K_MID);
    } else {
        seg(134.0f, 70.0f, 134.0f, 36.0f, 1.6f, K_BLUE, 256u);
        seg(134.0f, 36.0f, 226.0f, 36.0f, 1.6f, K_BLUE, 256u);
        text_r(228, 58, &FONT_XS, "JUMPS", K_MID);
    }
}

/* ENV again, Touch: the pad, the bend it gives, and the width with TM up */
static void low_touch(void)
{
    char t[24], d[12];
    float bend = wa_state.bend, sens = (float)proj.par[P_TMSENS] * 0.01f;
    float range = wa_param_value(EVI_CAL_TMRANGE, proj.par[EVI_CAL_TMRANGE]);
    float st = bend * sens * range, half = fm_fabsf(bend) * 28.0f;
    int tmup = proj.par[P_SW_TM] != 0;
    int32_t x;
    cv_rect(6, 0, 228, 1, K_RULE);
    cv_rect(6, 86, 228, 1, K_RULE);
    text_c(54, 6, &FONT_XS, "BEND IN", K_TEXT);
    cv_round(24, 26, 60, 24, 6, RGB(42, 43, 46));
    if (half >= 1.0f)
        cv_round(bend < 0.0f ? 54 - (int32_t)half : 54, 31, (int32_t)half, 14, 4, K_BLUE);
    cv_rect(54, 22, 1, 32, K_DIM);
    seg(20.0f, 38.0f, 6.0f, 38.0f, 1.2f, K_MID, 256u);
    seg(6.0f, 38.0f, 10.0f, 35.0f, 1.2f, K_MID, 256u);
    seg(6.0f, 38.0f, 10.0f, 41.0f, 1.2f, K_MID, 256u);
    seg(88.0f, 38.0f, 102.0f, 38.0f, 1.2f, K_MID, 256u);
    seg(102.0f, 38.0f, 98.0f, 35.0f, 1.2f, K_MID, 256u);
    seg(102.0f, 38.0f, 98.0f, 41.0f, 1.2f, K_MID, 256u);
    cv_text(6, 58, &FONT_XS, "DOWN", K_MID);
    text_r(102, 58, &FONT_XS, "UP", K_MID);
    {
        int32_t c = (int32_t)(fm_fabsf(st) * 100.0f + 0.5f);
        d[0] = st < 0.0f ? '-' : '+';
        itoa_u((uint32_t)(c / 100), d + 1);
        x = s_len(d);
        d[x++] = '.';
        d[x++] = (char)('0' + c / 10 % 10);
        d[x++] = (char)('0' + c % 10);
        s_cpy(d + x, " st");
        cv_text(cv_text(112, 6, &FONT_B, "pitch ", K_TEXT), 6, &FONT_B, d, K_BLUE);
    }
    if (tmup) {
        int32_t wd = (int32_t)(wa_state.duty * 100.0f + 0.5f);
        s_cpy(t, "duty 0.");
        t[7] = (char)('0' + wd / 10 % 10), t[8] = (char)('0' + wd % 10), t[9] = 0;
        s_cpy(t + 9, " (TM up)");
        cv_text(112, 28, &FONT_XS, t, K_ACC);
    } else {
        cv_text(112, 28, &FONT_XS, "duty: not changed", K_DIM);
    }
    text_wrap(112, 46, 120, &FONT_XS, proj.par[P_TMRET] ? "Pitch goes back when you hold still, as on the original."
                                                         : "Pitch stays bent while you hold.", K_DIM, 13, 3);
}

/* GLO, Breath: breath in against breath used; ZERO's silent zone; the dot is the player */
static void low_breath(void)
{
    char t[24];                                    /* (a label and a value's 12 bytes) */
    float in = wa_state.breath_in, used = wa_breath_map(in), px = 14.0f, py = 76.0f, i;
    int full = 128, k;
    float zero = (float)proj.par[P_BRZERO] * 0.01f * 0.25f;
    cv_round(6, 0, 228, 86, 6, K_PANEL);
    cv_rect(14, 76, 214, 1, RGB(58, 59, 63));
    cv_rect(14, 8, 1, 69, RGB(58, 59, 63));
    for (k = 15; k < 15 + (int32_t)(zero * 213.0f); k++)
        for (i = 8.0f; i < 76.0f; i += 1.0f)
            blend(k, (int32_t)i, K_BREATH, 30u);
    for (i = 0.0f; i <= 1.0f; i += 1.0f / 64.0f)     /* straight through, for comparison */
        if (((int32_t)(i * 64.0f)) % 4 < 2)
            blend(14 + (int32_t)(i * 213.0f), 76 - (int32_t)(i * 68.0f), RGB(70, 71, 75), 256u);
    for (i = 1.0f / 48.0f; i <= 1.0001f; i += 1.0f / 48.0f) {
        float nx = 14.0f + i * 213.0f, ny = 76.0f - wa_breath_map(i) * 68.0f;
        seg(px, py, nx, ny, 1.8f, K_TEXT, 256u);
        px = nx, py = ny;
    }
    for (k = 0; k <= 127; k++)
        if (wa_breath_map((float)k / 127.0f) >= 0.999f) {
            full = k;
            break;
        }
    seg(14.0f + in * 213.0f, 76.0f, 14.0f + in * 213.0f, 76.0f - used * 68.0f, 1.0f, K_BREATH, 150u);
    disc(14.0f + in * 213.0f, 76.0f - used * 68.0f, 3.5f, K_BREATH, 256u);
    /* labels where the curve isn't: top left (it starts low), bottom right (it ends high) */
    s_cpy(t, "USED ");
    itoa_u((uint32_t)(used * 100.0f + 0.5f), t + 5);
    s_cpy(t + s_len(t), "%");
    cv_text(20, 6, &FONT_XS, t, K_MID);
    if (proj.par[P_BRZERO]) {
        s_cpy(t, "SILENT BELOW ");
        itoa_u((uint32_t)(zero * 127.0f + 0.5f), t + 13);
        cv_text(20, 20, &FONT_XS, t, RGB(255, 106, 92));
    }
    if (proj.par[EVI_CAL_KNEE]) {                  /* the knee: where the soft start meets the straight line */
        s_cpy(t, "SOFT TO ");
        wa_param_text(EVI_CAL_KNEE, proj.par[EVI_CAL_KNEE], t + 8);
        cv_text(20, proj.par[P_BRZERO] ? 34 : 20, &FONT_XS, t, K_MID);
    }
    if (full <= 127) {
        s_cpy(t, "FULL AT ");
        itoa_u((uint32_t)full, t + 8);
        text_r(226, 46, &FONT_XS, t, K_MID);
    } else {
        text_r(226, 46, &FONT_XS, "NEVER FULL", RGB(255, 106, 92));
    }
    s_cpy(t, "IN ");
    itoa_u((uint32_t)(in * 127.0f + 0.5f), t + 3);
    text_r(226, 60, &FONT_XS, t, K_MID);
}

/* SEL, Model: what the knob being turned does, what to listen for */
static void low_model(void)
{
    int i = ui.touched >= 0 && ui.touched < 4 && knob_of(ui.touched) != K_NONE ? ui.touched : 0;
    int k = knob_of(i);
    const evi_param_info_t *e = evi_param_info(k);
    cv_rect(6, 0, 228, 1, K_RULE);
    cv_rect(6, 86, 228, 1, K_RULE);
    if (!e)
        return;
    cv_text(10, 6, &FONT_B, wa_param_name(k), K_HOT);
    text_r(230, 8, &FONT_XS, wa_param_global(k) ? "EVERY PRESET" : "THIS PRESET", K_DIM);
    text_wrap(10, 26, 220, &FONT_XS, e->hint, K_TEXT, 14, 2);
    text_wrap(10, 56, 220, &FONT_XS, e->source[0] == 'M' ? "From the original manual."
                                     : e->source[0] == 'I' ? "Estimated from the filter datasheet."
                                     : e->source[0] == '-' ? "" : "Set by ear: no official information available.",
              K_DIM, 14, 2);
}

/* the control that comes on a CC (128: aftertouch), 0 none */
static const char *ctl_named(int cc)
{
    static const char *const N[WA_NCTL] = {"bite", "pedal", "aux 1", "aux 2"};
    int i;
    for (i = 0; i < WA_NCTL; i++)
        if (proj.par[P_CBITE + i] == cc)
            return N[i];
    return 0;
}

static uint16_t ctl_col(int cc)
{
    int i;
    for (i = 0; i < WA_NCTL && proj.par[P_CBITE + i] != cc; i++)
        ;
    return i < WA_NCTL ? src_col(CTL_SRC[i]) : K_TEXT;
}

/* GLO again, Setup and Controls: the MIDI arriving, newest first */
static void low_setup(void)
{
    uint32_t n = wa_midi_n, j;
    int32_t y = 20;
    cv_round(6, 0, 228, 86, 6, K_PANEL);
    cv_text(14, 4, &FONT_XS, "ARRIVING", K_MID);
    if (plat_midi_missed()) {                       /* the MIDI IN jack: bytes the UART lost count of */
        char t[24];
        s_cpy(t, "RECOVERED ");
        itoa_u(plat_midi_missed(), t + 10);
        text_r(226, 4, &FONT_XS, t, K_HOT);
    }
    for (j = 0; j < 5u && j < n; j++, y += 13) {
        const volatile wa_midi_t *m = &wa_midi_log[(n - 1u - j) % WA_MIDI_LOG];
        uint32_t ty = m->st & 0xF0u;
        char kind[12], val[12];
        const char *note = "", *c;
        uint16_t dot = K_TEXT;
        kind[0] = val[0] = 0;
        if (ty == 0xB0u) {
            s_cpy(kind, "CC");
            itoa_u(m->d1, kind + 2);
            itoa_u(m->d2, val);
            if (m->d1 == (uint32_t)proj.par[P_BSRC])
                note = "breath", dot = K_BREATH;
            else if (m->d1 == (uint32_t)proj.par[P_PSRC])
                note = "portamento button", dot = K_ACC;
            else if ((c = ctl_named((int)m->d1)) != 0)
                note = c, dot = ctl_col((int)m->d1);
            else if (m->d1 == 5u)
                note = "glide", dot = K_ACC;
            else if (m->d1 == 2u || m->d1 == 11u)
                note = "breath? check SOURCE", dot = K_HOT;
        } else if (ty == 0x90u || ty == 0x80u) {
            s_cpy(kind, "NOTE");
            note_text((int)m->d1, val);
            note = ty == 0x90u && m->d2 ? "on" : "off", dot = src_col(WA_MS_NOTE);
        } else if (ty == 0xE0u) {
            int b = (int)((uint32_t)m->d2 << 7 | m->d1) - 8192;
            s_cpy(kind, "BEND");
            val[0] = b < 0 ? '-' : '+';
            itoa_u((uint32_t)((b < 0 ? -b : b) * 100 / 8192), val + 1);
            note = "the TM pad", dot = K_TEXT;
        } else if (ty == 0xD0u) {
            s_cpy(kind, "PRESS");
            itoa_u(m->d1, val);
            note = proj.par[P_BSRC] >= 128 ? "breath" : (c = ctl_named(128)) != 0 ? c : "";
            dot = proj.par[P_BSRC] >= 128 || !ctl_named(128) ? K_BREATH : ctl_col(128);
        } else {
            s_cpy(kind, "MIDI");
        }
        disc(16.0f, (float)y + 7.0f, 2.5f, dot, 256u);
        cv_text(24, y, &FONT_XS, kind, K_TEXT);
        cv_text(66, y, &FONT_XS, val, K_TEXT);
        cv_text(102, y, &FONT_XS, note, K_MID);
    }
    if (!n)
        cv_text(14, 24, &FONT_XS, "No MIDI received yet.", K_DIM);
}

/* ------------------------------------------------------------- the effects --- */
/* a Mix as its level under the dry (the send: 0 off, then 0.5 dB a step to 0 dB at 100) */
static void mix_db(int mix, char *t)
{
    if (mix <= 0) {
        s_cpy(t, "OFF");
        return;
    }
    if (mix >= 100) {
        s_cpy(t, "0 dB");
        return;
    }
    t[0] = '-';
    itoa_u((uint32_t)((100 - mix) / 2), t + 1);
    if ((100 - mix) & 1)
        s_cpy(t + s_len(t), ".5");
    s_cpy(t + s_len(t), " dB");
}

/* dB (0 at the top, -60 at the bottom) to a row of a plot from y0 to y1 */
static float db_row(float db, float y0, float y1) { return y0 + fm_clampf(-db * (1.0f / 60.0f), 0.0f, 1.0f) * (y1 - y0); }

/* FX: the chain, left to right, each effect with how loud it comes back */
static void low_fx(void)
{
    static const char *const NAME[4] = {"VOICE", "DELAY", "REVERB", "OUT"};
    char sub[16];
    int j;
    cv_round(6, 0, 228, 86, 6, K_PANEL);
    for (j = 0; j < 4; j++) {
        int32_t x = 11 + j * 56, w = 50;
        int on = j == 1 ? wa_state.mod[WA_MD_DLMIX] >= 0.5f : j == 2 ? wa_state.mod[WA_MD_RVMIX] >= 0.5f : 1;
        uint16_t edge = (j == 1 || j == 2) && on ? K_ACC : RGB(58, 59, 63);
        cv_round(x, 8, w, 32, 4, edge);
        cv_round(x + 1, 9, w - 2, 30, 3, K_PANEL);
        cv_text(x + 5, 10, &FONT_XS, NAME[j], on ? K_TEXT : K_DIM);
        if (j == 0)
            s_cpy(sub, "DRY");
        else if (j == 3)
            s_cpy(sub, "MASTER");
        else
            mix_db((int)(wa_state.mod[j == 1 ? WA_MD_DLMIX : WA_MD_RVMIX] + 0.5f), sub);    /* (as it is now) */
        cv_text(x + 5, 24, &FONT_XS, sub, (j == 1 || j == 2) && on ? K_HOT : K_DIM);
        if (j < 3) {                                /* the arrow to the next */
            seg((float)(x + w + 1), 21.0f, (float)(x + w + 4), 24.0f, 1.2f, K_DIM, 256u);
            seg((float)(x + w + 4), 24.0f, (float)(x + w + 1), 27.0f, 1.2f, K_DIM, 256u);
        }
    }
    cv_text(12, 48, &FONT_XS, "MIX: 0 is off, each step is 0.5 dB.", K_DIM);
    cv_text(12, 62, &FONT_XS, "Press FX again for more settings.", K_DIM);
}

/* FX again, Delay: the echoes over 2 s, each a bar as loud as it comes back; the part DUCK takes while the
 * note sounds (here 0.9 s of it, the echoes ducked to about 1 - 0.9 DUCK) */
static void low_fxdelay(void)
{
    char t[24];
    int mix = proj.par[P_DLMIX], n, count = 0, tape = proj.par[P_DLMODE] == WA_DL_TAPE;
    float ms = (float)proj.par[P_DLTIME], fb = (float)proj.par[P_DLFB] * 0.01f, duck = (float)proj.par[P_DLDUCK] * 0.01f;
    float first = (float)(mix - 100) * 0.5f, ddb = 6.0206f * fm_log2f(fm_maxf(1.0f - 0.9f * duck, 0.001f));
    const float x0 = 16.0f, xw = 210.0f, span = 2.0f, note = 0.9f, y0 = 16.0f, y1 = 72.0f;
    int32_t xn = (int32_t)(x0 + note / span * xw), x, y;
    cv_round(6, 0, 228, 86, 6, K_PANEL);
    cv_rect(16, 72, 210, 1, RGB(58, 59, 63));
    cv_rect(16, (int32_t)db_row(-20.0f, y0, y1), 210, 1, K_RULE);
    cv_rect(16, (int32_t)db_row(-40.0f, y0, y1), 210, 1, K_RULE);
    cv_round(16, 77, xn - 16, 3, 1, K_DIM);         /* the note */
    if (duck > 0.0f && mix > 0)
        for (y = (int32_t)y0; y < (int32_t)y1; y++)
            for (x = 16; x < xn; x++)
                blend(x, y, K_BLUE, 22u);
    for (n = 1; mix > 0 && (float)n * ms * 0.001f <= span; n++) {
        float tt = (float)n * ms * 0.001f, full = first + 6.0206f * (float)(n - 1) * fm_log2f(fm_maxf(fb, 1e-6f));
        float db = tt < note ? full + ddb : full, dark = tape ? fm_maxf(0.35f, 1.0f - 0.13f * (float)(n - 1)) : 1.0f;
        int32_t bx = (int32_t)(x0 + tt / span * xw) - 1, yf = (int32_t)db_row(full, y0, y1), yd = (int32_t)db_row(db, y0, y1);
        if (full < -60.0f)
            break;
        if (yd > yf)
            cv_rect(bx, yf, 3, yd - yf, RGB(58, 59, 63));
        cv_rect(bx, yd, 3, (int32_t)y1 - yd, tape ? mix565(K_PANEL, K_ACC, dark) : K_TEXT);
        count++;
    }
    s_cpy(t, "ECHO 1  ");
    mix_db(mix, t + 8);
    cv_text(14, 1, &FONT_XS, t, K_MID);
    if (mix > 0) {
        itoa_u((uint32_t)count, t);
        s_cpy(t + s_len(t), " TO -60 dB");
        text_r(226, 1, &FONT_XS, t, K_MID);
    } else {
        text_r(226, 1, &FONT_XS, "OFF: SET MIX IN FX", K_HOT);
    }
    if (duck > 0.0f && mix > 0) {
        s_cpy(t, "DUCKING ABOUT ");
        itoa_u((uint32_t)(-ddb + 0.5f), t + 14);
        s_cpy(t + s_len(t), " dB");
        cv_text(18, 16, &FONT_XS, t, K_BLUE);
    }
    cv_text(xn + 4, 72, &FONT_XS, "NOTE", K_DIM);
    text_r(226, 72, &FONT_XS, "2 s", K_DIM);
}

/* FX again, Reverb: the note, then the reverb from its own level (MIX), falling 60 dB in the reverb time
 * (DECAY) */
static void low_fxrev(void)
{
    char t[24];
    int mix = proj.par[P_RVMIX], i;
    float rt = wf_decay_s((float)proj.par[P_RVDECAY] * 0.01f), wet = (float)(mix - 100) * 0.5f;
    float span = fm_clampf((float)(int32_t)(rt * 1.4f + 0.999f), 2.0f, 8.0f), note = 0.4f;
    const float x0 = 16.0f, xw = 210.0f, y0 = 14.0f, y1 = 72.0f;
    float px = 0.0f, py = 0.0f, xr = x0 + fm_minf(1.0f, (note + rt) / span) * xw;
    int32_t xn = (int32_t)(x0 + note / span * xw), x, y;
    cv_round(6, 0, 228, 86, 6, K_PANEL);
    cv_rect(16, 72, 210, 1, RGB(58, 59, 63));
    cv_rect(16, (int32_t)db_row(-20.0f, y0, y1), 210, 1, K_RULE);
    cv_rect(16, (int32_t)db_row(-40.0f, y0, y1), 210, 1, K_RULE);
    for (y = (int32_t)y0; y < (int32_t)y1; y++)     /* the note, full level */
        for (x = 16; x < xn; x++)
            blend(x, y, K_TEXT, 14u);
    seg(16.0f, y0, (float)xn, y0, 1.6f, K_DIM, 256u);
    if (mix > 0) {
        for (i = 0; i <= 64; i++) {                 /* the tail, a straight line in dB, shaded under */
            float tt = note + (span - note) * (float)i / 64.0f, db = wet - 60.0f * (tt - note) / rt;
            float nx = x0 + tt / span * xw, ny = db_row(db, y0, y1);
            if (i) {
                for (x = (int32_t)px; x < (int32_t)nx; x++)
                    for (y = (int32_t)py; y < (int32_t)y1; y++)
                        blend(x, y, K_ACC, 40u);
                seg(px, py, nx, ny, 1.8f, K_HOT, 256u);
            }
            px = nx, py = ny;
            if (db < -60.0f)
                break;
        }
        for (y = (int32_t)y0; y < (int32_t)y1; y += 4)   /* where it has faded 60 dB */
            cv_rect((int32_t)xr, y, 1, 2, K_ACC);
        s_cpy(t, "RT60 ");
        wa_param_text(P_RVDECAY, proj.par[P_RVDECAY], t + 5);
        cv_text((int32_t)fm_clampf(xr - (float)text_w(&FONT_XS, t) - 4.0f, (float)xn + 4.0f, 170.0f), 56, &FONT_XS, t, K_HOT);
    }
    cv_text(18, 16, &FONT_XS, "NOTE", K_DIM);
    s_cpy(t, "WET ");
    mix_db(mix, t + 4);
    text_r(226, 1, &FONT_XS, t, mix > 0 ? K_MID : K_HOT);
    cv_text(14, 72, &FONT_XS, "SET MIX IN FX", K_DIM);
    itoa_u((uint32_t)span, t);
    s_cpy(t + s_len(t), " s");
    text_r(226, 72, &FONT_XS, t, K_DIM);
}

/* FX again, Reverb: its first second, a sketch of what these move (not a measurement): the gap before the
 * reverb starts (PRE-DLY), its waver (MOD), the bass's tail against the rest (LOW END) */
static void low_fxrev2(void)
{
    char t[24];
    int low = proj.par[P_RVLOW], i, shim = proj.par[P_RVTYPE] == WF_RV_SHIMMER;
    float t0 = (float)proj.par[P_RVPRE] * 0.001f, mod = (float)proj.par[P_RVMOD] * 0.01f;
    float rate[2] = {1.0f, fm_exp2f(-(float)low / 50.0f)};
    const float x0 = 16.0f, xw = 210.0f, span = 1.0f, y0 = 24.0f, y1 = 72.0f;
    int32_t xp = (int32_t)(x0 + t0 / span * xw), x, y, c;
    cv_round(6, 0, 228, 86, 6, K_PANEL);
    cv_rect(16, 72, 210, 1, RGB(58, 59, 63));
    for (y = 14; y < (int32_t)y1; y++)              /* the gap before the reverb */
        for (x = 16; x < xp; x++)
            blend(x, y, K_TEXT, 12u);
    seg(16.0f, 14.0f, 16.0f, y1, 2.0f, K_DIM, 256u);
    for (c = 1; c >= 0; c--) {                      /* the bass (blue) under the rest (orange) */
        float px = 0.0f, py = 0.0f;
        for (i = 0; i <= 80; i++) {
            float tt = t0 + (span - t0) * (float)i / 80.0f;
            float nx = x0 + tt / span * xw;
            float ny = fm_minf(y1, y0 + (tt - t0) * rate[c] * 40.0f + (c ? 0.6f : 1.0f) * fm_sinf(tt * 26.0f) * mod * 4.0f);
            if (i)
                seg(px, py, nx, ny, c ? 1.6f : 1.8f, c ? K_BLUE : K_HOT, 256u);
            px = nx, py = ny;
        }
    }
    cv_text(20, 1, &FONT_XS, "NOTE", K_DIM);
    s_cpy(t, "PRE ");
    wa_param_text(P_RVPRE, proj.par[P_RVPRE], t + 4);
    cv_text(xp + 4 < 150 ? xp + 4 : 150, 58, &FONT_XS, t, K_MID);
    text_r(226, 1, &FONT_XS, low > 0 ? "LONGER BASS" : low < 0 ? "SHORTER BASS" : "", K_BLUE);
    if (low)
        text_r(226, 13, &FONT_XS, "MID AND HIGH", K_HOT);
    cv_text(14, 72, &FONT_XS, shim ? "SHIMMER: OCTAVE UP" : "SHIMMER TYPE ONLY", shim ? K_HOT : K_DIM);
    text_r(226, 72, &FONT_XS, "1 s", K_DIM);
}

/* FX again, Reverb: how much of the voice goes into it, from soft breath to hard (BY BREATH), as wind_fx has it;
 * the dot is the breath now */
static void low_fxrev3(void)
{
    char t[24];
    int amt = proj.par[P_RVBRTH];
    float a = (float)amt * 0.01f, b = fm_clampf(wa_state.breath, 0.0f, 1.0f), px = 0.0f, py = 0.0f;
    const float x0 = 16.0f, xw = 210.0f, y0 = 16.0f, y1 = 70.0f;
    int i, x, y;
    cv_round(6, 0, 228, 86, 6, K_PANEL);
    for (i = 0; i <= 3; i++)                        /* 0, -12, -24, -36 dB */
        cv_rect(16, (int32_t)(y0 + (y1 - y0) * (float)i / 3.0f), 210, 1, i == 3 ? RGB(58, 59, 63) : K_RULE);
    for (i = 0; i <= 42; i++) {
        float u = (float)i / 42.0f, db = 6.0206f * fm_log2f(wf_breath_send(a, u));
        float nx = x0 + u * xw, ny = y0 - db * (1.0f / 36.0f) * (y1 - y0);
        if (i) {
            for (x = (int32_t)px; x < (int32_t)nx; x++)
                for (y = (int32_t)py; y < (int32_t)y1; y++)
                    blend(x, y, K_ACC, 40u);
            seg(px, py, nx, ny, 1.8f, K_HOT, 256u);
        }
        px = nx, py = ny;
    }
    if (b > 0.0f)
        disc(x0 + b * xw, y0 - 6.0206f * fm_log2f(wf_breath_send(a, b)) * (1.0f / 36.0f) * (y1 - y0), 3.5f, K_BREATH, 256u);
    cv_text(14, 1, &FONT_XS, "REVERB AMOUNT", K_MID);
    s_cpy(t, "WET ");
    mix_db(proj.par[P_RVMIX], t + 4);
    text_r(226, 1, &FONT_XS, t, proj.par[P_RVMIX] > 0 ? K_MID : K_HOT);
    cv_text(14, 72, &FONT_XS, "SOFT", K_DIM);
    text_c(121, 72, &FONT_XS, "BREATH", K_DIM);
    text_r(226, 72, &FONT_XS, "HARD", K_DIM);
}

/* ------------------------------------------------------------- the Wave page --- */
/* the voice as it sounds, under Volume's knobs: two periods, still, at its real size, against the level from which it is
 * rounded off (what goes over it in red). It holds the last note's when nothing sounds. Behind it in grey, a
 * quiet wave again, enlarged to fill that height; how many times, beside the dB. */
static void scope_step(void)
{
    int i;
    if (wa_scope.want)
        return;
    if (sc.have >= 0 && wa_state.voice > 0.0005f) {
        if (sc.have) {                              /* (the first is what was there before anyone asked) */
            float pk = 0.0f, d = 0.0f;
            for (i = 0; i < WA_SCOPE_N; i++)
                pk = fm_maxf(pk, fm_fabsf(wa_scope.y[i]));
            for (i = 0; i < WA_SCOPE_N / 2; i++)    /* its two periods alike: steady, not a note starting or dying */
                d += fm_fabsf(wa_scope.y[i] - wa_scope.y[i + WA_SCOPE_N / 2]);
            if (pk > 0.0004f && (d < 0.06f * pk * (float)(WA_SCOPE_N / 2) || (++sc.odd > 8 && wa_state.gate > 0.5f))) {
                for (i = 0; i < WA_SCOPE_N; i++)
                    sc.y[i] = wa_scope.y[i];
                sc.peak = pk, sc.seq++, sc.odd = 0;
            }
        }
        sc.have = 1;
        wa_scope.want = 1;
    }
}

/* a column of a line from height ya to yb, w thick */
static void trace(int32_t x, float ya, float yb, float w, uint16_t c, uint32_t fade)
{
    float lo = fm_minf(ya, yb) - w * 0.5f, hi = fm_maxf(ya, yb) + w * 0.5f;
    int32_t y;
    for (y = (int32_t)lo; (float)y < hi; y++)
        blend(x, y, c, (uint32_t)(fm_clampf(fm_minf(hi, (float)y + 1.0f) - fm_maxf(lo, (float)y), 0.0f, 1.0f) * 256.0f) * fade >> 8);
}

/* the wave's name, and how to change it: the last line of Volume and Wave */
static void algo_line(void)
{
    cv_text(14, 71, &FONT_XS, WAVE_NAME[wave_now()], K_TEXT);
    text_r(226, 71, &FONT_XS, "ALGORITHM: NEXT WAVE", K_DIM);
}

static float level_db(float a);
static void db_text(float db, char *t);
static void low_wave(void)
{
    char t[16];
    int i, on = wa_state.voice > 0.0005f, sat = sc.peak > EVI_ROUND;
    const float y0 = 43.5f, k = 26.0f;
    cv_round(6, 0, 228, 86, 6, K_PANEL);
    cv_rect(8, 43, 224, 1, K_RULE);
    for (i = 8; i < 232; i += 6) {                  /* where the rounding starts */
        cv_rect(i, (int32_t)(y0 - EVI_ROUND * k), 3, 1, sat ? K_RED : RGB(70, 71, 75));
        cv_rect(i, (int32_t)(y0 + EVI_ROUND * k), 3, 1, sat ? K_RED : RGB(70, 71, 75));
    }
    cv_text(14, 1, &FONT_XS, sat ? "SATURATING" : "LEVEL", sat ? K_RED : K_MID);
    if (sc.seq) {
        float zoom = EVI_ROUND / fm_maxf(sc.peak, 0.0004f);
        if (zoom >= 1.25f)
            for (i = 0; i + 1 < WA_SCOPE_N; i++)
                trace(8 + i, y0 - k * zoom * sc.y[i], y0 - k * zoom * sc.y[i + 1], 1.4f, RGB(104, 105, 111), 256u);
        for (i = 0; i + 1 < WA_SCOPE_N; i++) {
            int over = fm_fabsf(sc.y[i]) > EVI_ROUND;
            trace(8 + i, y0 - k * sc.y[i], y0 - k * sc.y[i + 1], 2.0f, !on ? K_DIM : over ? K_RED : K_ACC, 256u);
        }
        db_text(level_db(sc.peak), t);
        text_r(226, 1, &FONT_XS, t, sat ? K_RED : K_TEXT);
        if (zoom >= 1.25f) {
            int32_t x = 226 - text_w(&FONT_XS, t) - 8;
            int z = (int)(zoom * (zoom < 9.95f ? 10.0f : 1.0f) + 0.5f);
            char u[16];
            s_cpy(u, "GREY x");
            itoa_u((uint32_t)(zoom < 9.95f ? z / 10 : z), u + 6);
            if (zoom < 9.95f) {
                s_cpy(u + s_len(u), ".");
                itoa_u((uint32_t)(z % 10), u + s_len(u));
            }
            text_r(x, 1, &FONT_XS, u, K_MID);
        }
    }
    if (!sc.seq)
        text_c(120, 36, &FONT_XS, "Play a note to see the wave.", K_DIM);
    algo_line();
}

/* HOME again, Volume: what comes out, in dB under full, with the loudest of the last 2 s; VOL.'s own part */
static struct {
    float now, peak;
    uint32_t t;
} vu;
static float level_db(float a) { return a > 0.001f ? 6.0206f * fm_log2f(a) : -60.0f; }
static void vu_step(void)
{
    float a = wa_state.voice;
    vu.now = a > vu.now ? a : vu.now * 0.85f;
    if (a >= vu.peak || plat_ms() - vu.t > 2000u)
        vu.peak = a, vu.t = plat_ms();
}
static void db_text(float db, char *t)
{
    int d = (int)(db < 0.0f ? 0.5f - db : db + 0.5f);
    t[0] = 0;
    if (d)
        t[0] = db < 0.0f ? '-' : '+', t[1] = 0;
    itoa_u((uint32_t)d, t + s_len(t));
    s_cpy(t + s_len(t), " dB");
}
static void low_vol(void)
{
    char t[24];
    float db = level_db(vu.now), pk = level_db(vu.peak);
    int32_t w = (int32_t)(210.0f * (db + 60.0f) * (1.0f / 60.0f)), p = (int32_t)(210.0f * (pk + 60.0f) * (1.0f / 60.0f)), x;
    cv_round(6, 0, 228, 86, 6, K_PANEL);
    cv_text(14, 4, &FONT_XS, pk > -4.4f ? "SATURATING" : "LEVEL, BEFORE MASTER", pk > -4.4f ? K_RED : K_MID);
    if (pk > -59.5f)
        db_text(pk, t);
    else
        s_cpy(t, "SILENT");
    text_r(226, 4, &FONT_XS, t, pk > -4.4f ? K_RED : K_TEXT);
    cv_round(16, 22, 210, 12, 3, K_TRACK);
    if (w > 3)
        cv_round(16, 22, w > 210 ? 210 : w, 12, 3, pk > -4.4f ? K_RED : K_ACC);
    if (p > 2)
        cv_rect(16 + (p > 208 ? 208 : p), 20, 2, 16, K_TEXT);
    for (x = 0; x <= 3; x++) {
        static const char *const M[4] = {"-60", "-40", "-20", "0"};
        if (x == 0)
            cv_text(16, 38, &FONT_XS, M[x], K_DIM);
        else if (x == 3)
            text_r(226, 38, &FONT_XS, M[x], K_DIM);
        else
            text_c(16 + 70 * x, 38, &FONT_XS, M[x], K_DIM);
    }
    s_cpy(t, "VOL. ");
    db_text(6.0206f * fm_log2f(fm_maxf(evi_vol_gain((float)proj.par[P_VOL] * 0.01f), 0.001f) * (1.0f / 0.375f)), t + 5);
    cv_text(14, 54, &FONT_XS, t, K_TEXT);
    cv_text(14 + text_w(&FONT_XS, t) + 6, 54, &FONT_XS, "compared to 5.0", K_DIM);
    algo_line();
}

/* ENV, Mod: the slots, each with its destination's range: the tick is the knob, the dark part how far it goes at the
 * source's full, the dot and the number where it is now (every slot counted) */
static void low_mod(void)
{
    int i, j;
    cv_rect(6, 0, 228, 1, K_RULE);
    cv_rect(6, 86, 228, 1, K_RULE);
    j = ui.slot < 2 ? 0 : ui.slot > WA_NMOD - 3 ? WA_NMOD - 4 : ui.slot - 1;      /* four at a time, round the one chosen */
    cv_rect(236, 4, 2, 79, K_TRACK);
    cv_rect(236, 4 + 79 * j / WA_NMOD, 2, 79 * 4 / WA_NMOD, K_MID);
    for (i = j; i < j + 4; i++) {
        const int16_t *m = &proj.par[WA_MOD_AT[i]];
        int32_t y = 4 + 20 * (i - j);
        int d = m[1], pitch = d == WA_MD_PITCH;
        const wa_param_t *p = wa_param_info(WA_MOD_PAR[d]);
        float lo = pitch ? -100.0f * WA_MOD_PITCH_ST : (float)p->lo, hi = pitch ? -lo : (float)p->hi;
        float rest = pitch ? 0.0f : (float)proj.par[WA_MOD_PAR[d]], now = wa_state.mod[d], k = 42.0f / (hi - lo), full, a, b;
        char t[16];
        if (i == ui.slot)
            cv_round(6, y, 228, 19, 3, RGB(38, 39, 42));
        cv_text(7, y + 3, &FONT_XS, SLOT_NAME[i], i == ui.slot ? K_HOT : K_MID);
        source_text(m[0], t);
        cv_text(37, y + 3, &FONT_XS, t, m[0] ? src_col(m[0]) : K_DIM);
        if (!m[0])
            continue;
        cv_text(101, y + 3, &FONT_XS, WA_MOD_DST[d], K_TEXT);
        cv_round(148, y + 8, 42, 3, 1, RGB(70, 71, 75));
        full = fm_clampf(rest + wa_mod_full(i), lo, hi);
        if (m[0] != WA_MS_NOTE) {                   /* (the note has no full) */
            a = full < rest ? full : rest, b = full < rest ? rest : full;
            cv_rect(148 + (int32_t)((a - lo) * k), y + 8, (int32_t)((b - a) * k + 0.5f), 3, mix565(K_BG, src_col(m[0]), 0.4f));
        }
        a = fm_clampf(now, lo, hi);
        b = a < rest ? rest : a, a = a < rest ? a : rest;
        cv_rect(148 + (int32_t)((a - lo) * k), y + 8, (int32_t)((b - a) * k + 0.5f), 3, src_col(m[0]));
        cv_rect(148 + (int32_t)((rest - lo) * k), y + 5, 1, 9, K_TEXT);
        disc(148.5f + (fm_clampf(now, lo, hi) - lo) * k, (float)y + 9.5f, 2.8f, src_col(m[0]), 256u);
        if (d == WA_MD_DLMIX || d == WA_MD_RVMIX) {
            mix_db((int)(now + 0.5f), t);
        } else if (pitch) {
            int32_t c = (int32_t)(fm_fabsf(now) * 10.0f + 0.5f);
            t[0] = now < 0.0f ? '-' : '+';
            itoa_u((uint32_t)(c / 10), t + (c != 0));
            if (c) {
                char *e = t + s_len(t);
                *e++ = '.', *e++ = (char)('0' + c % 10);
                s_cpy(e, " st");
            }
        } else {
            wa_param_text(WA_MOD_PAR[d], (int)(now + 0.5f), t);
        }
        text_r(231, y + 3, &FONT_XS, t, K_TEXT);
    }
}

static void draw_low(void)
{
    uint32_t h = hash(strip_hash(hash(2166136261u, ui.view)), (uint32_t)(uint8_t)ui.touched);
    int k;
    for (k = 0; k < 4; k++)
        h = hash(h, knob_of(k) == K_WAVE ? (uint32_t)wave_now() : knob_of(k) == K_NONE ? 0u : knob_of(k) == K_SLOT ? ui.slot : (uint32_t)proj.par[knob_of(k)]);
    switch (ui.view) {
    case V_SYNTH: h = hash(h, (uint32_t)proj.par[P_SW_TM]); break;
    case V_WAVE:
        scope_step();
        h = hash(hash(h, sc.seq), (uint32_t)wave_now() | (uint32_t)(wa_state.voice > 0.0005f) << 8);
        break;
    case V_VOL:
        vu_step();
        h = hash(h, (uint32_t)wave_now());
        h = hashf(hashf(h, level_db(vu.now), 3.5f), level_db(vu.peak), 3.5f);
        break;
    case V_PITCH: h = hashf(h, wa_state.mod[WA_MD_PORT], 1.0f), h = hash(hash(h, (uint32_t)wa_state.port), (uint32_t)(proj.par[P_PORTON])); break;
    case V_MOD:
        for (k = P_M1SRC; k < P_NPARAMS; k++)
            h = hash(h, (uint32_t)proj.par[k]);
        for (k = 0; k < WA_MD_N; k++)
            h = hashf(hash(h, (uint32_t)proj.par[WA_MOD_PAR[k]]), wa_state.mod[k], 10.0f);
        break;
    case V_TOUCH: h = hashf(hashf(h, wa_state.bend, 60.0f), wa_state.duty, 100.0f); break;
    case V_BREATH: h = hashf(h, wa_state.breath_in, 213.0f); break;
    case V_SETUP: case V_CTRL: h = hash(h, wa_midi_n + (plat_midi_missed() << 16)); break;
    case V_FX: case V_FXDELAY: case V_FXREV: case V_FXREV2:   /* (they show the others' settings too) */
        for (k = P_RVTYPE; k <= P_DLDUCK; k++)
            h = hash(h, (uint32_t)proj.par[k]);
        h = hashf(hashf(h, wa_state.mod[WA_MD_DLMIX], 1.0f), wa_state.mod[WA_MD_RVMIX], 1.0f);
        break;
    case V_FXREV3: h = hashf(h, wa_state.breath, 210.0f); break;
    default: break;
    }
    if (h == ui.sig[2])
        return;
    ui.sig[2] = h;
    cv_begin(240, LOW_H, K_BG);
    switch (ui.view) {
    case V_SYNTH: low_synth(); break;
    case V_VOL: low_vol(); break;
    case V_WAVE: low_wave(); break;
    case V_PITCH: low_pitch(); break;
    case V_TOUCH: low_touch(); break;
    case V_MOD: low_mod(); break;
    case V_BREATH: low_breath(); break;
    case V_SETUP: case V_CTRL: low_setup(); break;
    case V_FX: low_fx(); break;
    case V_FXDELAY: low_fxdelay(); break;
    case V_FXREV: low_fxrev(); break;
    case V_FXREV2: low_fxrev2(); break;
    case V_FXREV3: low_fxrev3(); break;
    default: low_model(); break;
    }
    draw_strip();
    if (boot_a.on)
        boot_over(2);
    cv_blit(0, LOW_Y);
}

/* ------------------------------------------------------------- start-up --- */
/* The synth box switched on: its red LED, its legends, the dials turning up to the preset's settings, the levers
 * flicked, the waveform drawn, the name. Dials, levers and legends are where the Synth page has them, so the page
 * fades in around them. The instrument already plays underneath; any key, button, knob or breath ends it. */
#define BOOT_HAND 1500u                /* the name fades out, */
#define BOOT_PAGE 1600u                /* then the page fades in */
#define BOOT_END 1800u

static uint32_t boot_ms(void) { return plat_ms() - boot_a.t0; }

/* 0 at a, 256 at b, eased */
static uint32_t ease(uint32_t t, uint32_t a, uint32_t b)
{
    float x = t <= a ? 0.0f : t >= b ? 1.0f : (float)(t - a) / (float)(b - a);
    return (uint32_t)(x * x * (3.0f - 2.0f * x) * 256.0f);
}

/* the first part (0..256) of a waveform's drawing */
static void poly_part(const int8_t *pt, int n, float ox, float oy, float w, uint16_t c, uint32_t part)
{
    float left = (float)part * (float)(n - 1) * (1.0f / 256.0f);
    int i;
    for (i = 1; i < n && left > 0.0f; i++, left -= 1.0f) {
        float f = fm_minf(left, 1.0f), x0 = ox + pt[2 * i - 2], y0 = oy + pt[2 * i - 1];
        seg(x0, y0, x0 + f * (float)(pt[2 * i] - pt[2 * i - 2]), y0 + f * (float)(pt[2 * i + 1] - pt[2 * i - 1]), w, c, 256u);
    }
}

static void boot_header(uint32_t t, uint32_t out)
{
    disc(15.0f, 13.0f, 8.0f, K_RED, (30u + (60u * (256u - ease(t, 100u, 900u)) >> 8)) * out >> 8);
    disc(15.0f, 13.0f, 4.0f, K_RED, out);
    cv_text(27, 6, &FONT_XS, "POWER", mix565(K_BG, K_MID, (float)(ease(t, 200u, 550u) * out >> 8) * (1.0f / 256.0f)));
}

static void boot_knobs(uint32_t t)
{
    uint32_t metal_f = 31u + (225u * ease(t, 100u, 450u) >> 8), leg = ease(t, 200u, 550u);
    uint16_t c = mix565(K_BG, K_TEXT, (float)leg * (1.0f / 256.0f));
    int i, w = wave_now();
    for (i = 0; i < 4; i++) {
        int32_t cx = 30 + i * 60;
        int k = VIEW_KNOB[V_SYNTH][i];
        float up = (float)ease(t, 250u + 80u * (uint32_t)i, 800u + 80u * (uint32_t)i) * (1.0f / 256.0f);
        float to = k == K_WAVE ? WAVE_DEG[w] : -135.0f + 270.0f * knob_pos(k);
        dial_deg((float)cx, 26.0f, -135.0f + (to + 135.0f) * up, metal_f);
        if (k == K_WAVE)
            wave_places(cx, w, leg);
        else
            ramp_f((float)cx, 49.0f, leg);
        text_c(cx, 58, &FONT_XS, k == K_WAVE ? "WAVE" : wa_param_name(k), c);
    }
}

static void boot_low(uint32_t t, uint32_t out)
{
    uint32_t metal_f = 31u + (225u * ease(t, 100u, 450u) >> 8), word = ease(t, 750u, 1050u) * out >> 8;
    uint32_t draw = ease(t, 700u, 1100u);
    int i, w = wave_now();
    switch_silk(ease(t, 200u, 550u));
    for (i = 0; i < 4; i++) {                       /* each lever flicked in turn, to end where it is set */
        uint32_t a = 400u + 100u * (uint32_t)i;
        float f = (float)ease(t, a, a + 110u) * (1.0f / 256.0f), b = (float)ease(t, a + 110u, a + 220u) * (1.0f / 256.0f);
        float pos = proj.par[P_SW_TM + i] ? 2.0f * f - 1.0f : 2.0f * (f - b) - 1.0f;
        toggle_f(SX[i], 36.0f, 1.0f, pos, metal_f * (sw_dim(i, w) ? 110u : 256u) >> 8);
    }
    if (w == WAVE_SAW || w == WAVE_DBL)
        poly_part(W_SAW, (int)sizeof W_SAW / 2, 154.0f, 12.0f, 1.6f, K_ACC, draw);
    if (w == WAVE_SQUARE)
        poly_part(W_SQR, (int)sizeof W_SQR / 2, 154.0f, 12.0f, 1.6f, K_ACC, draw);
    if (w == WAVE_RECT)
        poly_part(W_RECT, (int)sizeof W_RECT / 2, 154.0f, 12.0f, 1.6f, K_ACC, draw);
    if (word) {
        float k = (float)word * (1.0f / 256.0f);
        wordmark(10, 84, 32, RGB(246, 246, 244), word);
        cv_text(72, 80, &FONT_XS, "ELECTRONIC VALVE INSTRUMENT", mix565(K_BG, K_TEXT, k));
        cv_text(72, 92, &FONT_XS, "after the Steiner-Crumar", mix565(K_BG, K_MID, k));
        cv_text(72, 104, &FONT_XS, OM_VERSION, mix565(K_BG, K_DIM, k));      /* "DEV", or a release's number */
    }
}

/* over a band of the page: the page as far as it has faded in, the panel on top */
static void boot_over(int band)
{
    uint32_t t = boot_ms(), in = ease(t, BOOT_PAGE, BOOT_END), i, n = cv_w * cv_h;
    uint32_t bg = K_BG, k = 256u - in, br = (bg >> 11) * k + 128u, bgr = ((bg >> 5) & 63u) * k + 128u, bb = (bg & 31u) * k + 128u;
    uint16_t raw = swap16(bg);
    for (i = 0; i < n; i++)
        if (cv_px[i] != raw) {                      /* (most of a page is background) */
            uint32_t p = swap16(cv_px[i]);
            cv_px[i] = swap16(((p >> 11) * in + br) >> 8 << 11 | (((p >> 5) & 63u) * in + bgr) >> 8 << 5 |
                              ((p & 31u) * in + bb) >> 8);
        }
    if (band == 1)                                  /* (the header's LED has faded out by now) */
        boot_knobs(t);
    if (band == 2)
        boot_low(t, 0u);
}

/* the first thing on the screen, before anything is loaded: the LED */
void ui_splash(void)
{
    lcd_fill(0, 0, 240, 240, K_BG);
    cv_begin(240, HDR_H, K_BG);
    boot_header(0u, 256u);
    cv_blit(0, 0);
}

/* after ui_init: the panel powers up */
void ui_boot(void)
{
    boot_a.on = 1;
    boot_a.last = 0u;
    boot_a.t0 = plat_ms();
}

/* one frame of it; 0: it is over, or something was touched or played (not just any MIDI: a controller at rest may
 * send clock or active sensing): draw the page */
static int boot_frame(void)
{
    uint32_t t = boot_ms(), out = 256u - ease(t, BOOT_HAND, BOOT_PAGE);
    if (!boot_a.on)
        return 0;
    if (t >= BOOT_END || ui.btn || ui.keys || ui.touch_until || ui.msg_until || ui.view != V_SYNTH || ui.saving ||
        wa_state.gate > 0.5f || wa_state.breath > 0.02f) {
        boot_a.on = 0;
        memset(ui.sig, 0, sizeof ui.sig);
        return 0;
    }
    if (t > BOOT_PAGE) {
        memset(ui.sig, 0, sizeof ui.sig);
        draw_header();
        draw_knobs();
        draw_low();
        return 1;
    }
    cv_begin(240, HDR_H, K_BG);
    boot_header(t, out);
    cv_blit(0, 0);
    if (boot_a.last < 1100u) {                      /* (all in place by then) */
        cv_begin(240, KNB_H, K_BG);
        boot_knobs(t);
        cv_blit(0, KNB_Y);
    }
    if (boot_a.last < 1100u || t > BOOT_HAND) {
        cv_begin(240, LOW_H, K_BG);
        boot_low(t, out);
        cv_blit(0, LOW_Y);
    }
    boot_a.last = t;
    return 1;
}

/* ------------------------------------------------------------- when it goes wrong --- */
static void hex8(char *b, uint32_t v)
{
    uint32_t i;
    for (i = 0; i < 8u; i++)
        b[i] = "0123456789ABCDEF"[(v >> (28u - 4u * i)) & 15u];
    b[8] = 0;
}

static void fault_header(int32_t o, const char *name, uint16_t lamp)
{
    disc(16.0f, (float)(13 + o), 4.0f, lamp, 256u);
    cv_text(27, 5 + o, &FONT_B, name, K_TEXT);
    wordmark(205, 7 + o, 13, K_MID, 256u);
    cv_rect(0, 26 + o, 240, 1, K_RULE);
}

/* SAFE MODE (pc 0: no crash recorded; starting: PLAY was pressed) */
void ui_screen_safe(uint32_t pc, int starting)
{
    int32_t half;
    char t[16];
    s_cpy(t, "PC ");
    hex8(t + 3, pc);
    for (half = 0; half < 2; half++) {
        int32_t o = -120 * half;
        cv_begin(240, 120, K_BG);
        fault_header(o, "Safe mode", K_ACC);
        cv_text(12, 34 + o, &FONT_M, "IT CRASHED TWICE", K_TEXT);
        cv_text(12, 57 + o, &FONT_M, "WHILE STARTING", K_TEXT);
        cv_text(12, 86 + o, &FONT_S, "No sound, but USB works.", K_MID);
        cv_round(8, 110 + o, 224, 44, 5, K_CHIP);
        cv_text(18, 115 + o, &FONT_B, "WEB INSTALLER", K_TEXT);
        cv_text(18, 133 + o, &FONT_XS, "to install a firmware again", K_MID);
        cv_round(8, 160 + o, 224, 44, 5, K_HOTCHIP);
        cv_text(18, 165 + o, &FONT_B, starting ? "STARTING..." : "PLAY", K_HOT);
        cv_text(18, 183 + o, &FONT_XS, "to try again", K_TEXT);
        if (pc)
            cv_text(12, 214 + o, &FONT_XS, t, K_MID);
        text_r(228, 214 + o, &FONT_XS, OM_VERSION, K_MID);
        cv_blit(0, (uint32_t)(120 * half));
        lcd_sync();
    }
}

/* a crash: its five numbers, for the seconds before the restart */
void ui_screen_crash(const uint32_t v[5])
{
    static const char *const N[5] = {"CAUSE", "PC", "EMU", "DBG", "RETS"};
    int32_t half, i;
    char t[12];
    for (half = 0; half < 2; half++) {
        int32_t o = -120 * half;
        cv_begin(240, 120, K_BG);
        fault_header(o, "Crash", K_RED);
        cv_text(12, 34 + o, &FONT_M, "EVI STOPPED", K_TEXT);
        cv_text(12, 57 + o, &FONT_M, "RESTARTING...", K_TEXT);
        cv_text(12, 86 + o, &FONT_XS, "If it happens again, report these:", K_MID);
        for (i = 0; i < 5; i++) {
            int32_t y = 107 + 21 * i + o;
            cv_round(8, y, 224, 18, 4, K_CHIP);
            cv_text(16, y + 2, &FONT_XS, N[i], K_MID);
            hex8(t, v[i]);
            text_r(224, y + 1, &FONT_S, t, K_TEXT);
        }
        text_r(228, 217 + o, &FONT_XS, OM_VERSION, K_MID);
        cv_blit(0, (uint32_t)(120 * half));
        lcd_sync();
    }
}

/* started again after a crash: say so on the start-up screen, a moment */
void ui_screen_restarted(uint32_t pc)
{
    char t[16];
    s_cpy(t, "PC ");
    hex8(t + 3, pc);
    cv_begin(240, 60, K_BG);
    text_c(120, 0, &FONT_M, "RESTARTED", K_TEXT);
    text_c(120, 24, &FONT_S, "after a crash", K_MID);
    text_c(120, 44, &FONT_XS, t, K_MID);
    cv_blit(0, 90);
    lcd_sync();
}

/* ------------------------------------------------------------- the pages over the whole screen --- */
/* Save and Share are drawn in the bands' two lower pieces, each with its own offset */
#define K_OVER RGB(255, 106, 94)
static const char *word_at(int i, int d)
{
    const char *s = WORDS[i].w[(ui.word[i] + d + WORDS[i].n) % WORDS[i].n];
    return *s ? s : "-";
}

static void save_page(int32_t o)
{
    char t[NAME_LONG], u[16];
    int i, n = words_name(ui.word, t), used = preset_used(ui.save_slot), own = ui.save_slot == proj.preset;
    int ok = n && n <= NAME_MAX;
    const felucca_font_t *f = text_w(&FONT_L, t) <= 228 ? &FONT_L : text_w(&FONT_M, t) <= 228 ? &FONT_M : text_w(&FONT_B, t) <= 228 ? &FONT_B
                              : &FONT_S;
    int32_t x = 120 - text_w(f, t) / 2, y = 54 - f->h / 2 + o;
    char over[NAME_LONG];
    s_cpy(over, n > NAME_MAX ? t + NAME_MAX : "");
    if (n > NAME_MAX)
        t[NAME_MAX] = 0;
    x = cv_text(x, y, f, t, K_TEXT);
    if (n > NAME_MAX) {
        cv_text(x, y, f, over, K_OVER);
        itoa_u((uint32_t)(n - NAME_MAX), u);
        s_cpy(u + s_len(u), " TOO MANY");
        text_c(120, 72 + o, &FONT_XS, u, K_OVER);
    } else if (!n) {
        text_c(120, 48 + o, &FONT_S, "Turn a knob to pick a word", K_DIM);
    }
    for (i = 0; i < 4; i++) {
        int32_t cx = 33 + 58 * i;
        cv_round(cx - 28, 112 + o, 56, 22, 4, K_TRACK);
        text_c(cx, 95 + o, &FONT_XS, word_at(i, -1), K_DIM);
        text_c(cx, 117 + o, &FONT_XS, word_at(i, 0), ui.word[i] ? K_HOT : K_DIM);
        text_c(cx, 138 + o, &FONT_XS, word_at(i, 1), K_DIM);
    }
    cv_round(10, 176 + o, 220, 32, 5, K_CHIP);
    x = cv_text(20, 186 + o, &FONT_XS, "TO", K_MID) + 8;
    preset_name(ui.save_slot, u);
    x = cv_text(x, 185 + o, &FONT_B, u, K_HOT) + 8;
    if (!used)
        cv_text(x, 186 + o, &FONT_XS, "empty", K_MID);
    else if (own)
        cv_text(x, 186 + o, &FONT_XS, "update", K_TEXT);
    else {
        x = cv_text(x, 186 + o, &FONT_XS, "replaces ", K_OVER);
        cv_text(x, 186 + o, &FONT_XS, preset_title(ui.save_slot), K_OVER);
    }
    cv_text(10, 219 + o, &FONT_XS, !used ? "SAVE: save" : own ? "SAVE: update" : "SAVE: replace", ok ? K_HOT : RGB(111, 110, 105));
    text_r(230, 219 + o, &FONT_XS, "PRESETS: slot", K_MID);
}

/* the sound being played as a preset code: to photograph, or to copy by eye */
static char share_t[SHARE_LEN + 1];                /* 76 letters, or 88 with a mod slot in use */
static void share_page(int32_t o, const uint8_t *q)
{
    int32_t i, j;
    char t[24];
    int32_t w = s_len(share_t) / 4;
    cv_rect(42, 28 + o, 156, 156, 0xFFFFu);
    for (i = 0; i < QR_N; i++)
        for (j = 0; j < QR_N; j++)
            if (q[i * QR_N + j] & 1u)
                cv_rect(54 + 4 * j, 40 + 4 * i + o, 4, 4, 0u);
    for (i = 0; i < 4; i++) {
        memcpy(t, share_t + w * i, (uint32_t)w);
        t[w] = 0;
        text_c(120, 187 + 13 * i + o, &FONT_XS, t, K_TEXT);
    }
}

/* 0: no such page open */
static int draw_over(void)
{
    uint32_t h = 2166136261u;
    const uint8_t *q = 0;
    int i;
    if (ui.saving) {
        for (i = 0; i < 4; i++)
            h = hash(h, ui.word[i]);
        h = hash(h, ui.save_slot);
        if (h == ui.sig[1])
            return 1;
        cv_begin(240, HDR_H, K_BG);
        cv_rect(0, HDR_H - 1, 240, 1, K_RULE);
        cv_text(10, 5, &FONT_B, "Save", K_TEXT);
        cv_blit(0, 0);
    } else if (ui.view == V_SHARE) {
        draw_header();
        for (i = 0; i < P_NPARAMS; i++)
            if (!wa_param_global(i))
                h = hash(h, (uint32_t)proj.par[i]);
        h = hash(hash(h, proj.preset), 1u);
        if (h == ui.sig[1])
            return 1;
        project_share(share_t);
        q = qr_make(share_t);
    } else
        return 0;
    ui.sig[1] = ui.sig[2] = h;
    cv_begin(240, KNB_H, K_BG);
    if (q)
        share_page(-KNB_Y, q);
    else
        save_page(-KNB_Y);
    cv_blit(0, KNB_Y);
    cv_begin(240, LOW_H, K_BG);
    if (q)
        share_page(-LOW_Y, q);
    else
        save_page(-LOW_Y);
    cv_blit(0, LOW_Y);
    return 1;
}

/* the page's button lit, PLAY while portamento is on; the keys held, and the key of the note sounding */
static void leds(void)
{
    uint32_t b = 1u << VIEW_BTN[ui.view], k = ui.keys;
    int n = wa_state.top - KEY_F3 - 12 * proj.par[P_OCTAVE];
    if (wa_state.port)
        b |= 1u << B_PLAY;
    if (wa_state.gate > 0.5f && n >= 0 && n < NKEYS)
        k |= 1u << n;
    plat_leds(b, k, 0u);
}

/* AUTOSAVE: a few seconds after a change, when nothing sounds and nothing is touched */
#define AUTOSAVE_QUIET 4000u
static void autosave(void)
{
    uint32_t now = plat_ms();
    if (!ui.dirty || ui.btn || ui.keys || now - ui.act_t < AUTOSAVE_QUIET || wa_state.gate > 0.5f ||
        wa_state.level > 0.0005f)
        return;
    if (project_save() == 0)
        ui.dirty = 0;
    else
        ui.act_t = now;
}

void ui_init(void)
{
    memset(&ui, 0, sizeof ui);
    boot_a.on = 0;
    ui.touched = -1;
    ui.btn = ui.btn_used = plat_buttons();
    lcd_fill(0, 0, 240, 240, K_BG);
}

void ui_frame(void)
{
    input();
    autosave();
    if (!boot_frame()) {
        if (!draw_over()) {
            draw_header();
            draw_knobs();
            draw_low();
        }
    }
    leds();
    ui.frame++;
}

void ui_input_only(void) { input(); }

#ifdef OM_HOST
void ui_repaint(void)
{
    memset(ui.sig, 0, sizeof ui.sig);
    if (!draw_over()) {
        draw_header();
        draw_knobs();
        draw_low();
    }
}
#endif
