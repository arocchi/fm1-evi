/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 Alessio Rocchi */
/* preset_render: play timed MIDI through the whole instrument (wind_ctl, the EVI voice, the effects) with
 * the settings given, into a stereo WAV: for auditioning presets as the FM-1 plays them.
 *
 *   preset_render EVENTS.txt OUT.wav [P_NAME=value ...] [--tail SECONDS] [--gain Q12]
 *   preset_render --code CODE [K=V]  a preset code read: its name, its settings as the screen shows them; with
 *                                   settings changed (K a P_NAME or a number), the new code
 *   (CODE also goes where a P_NAME=value does)
 *   preset_render --list            the settings by name, with their range and default
 *
 * EVENTS.txt: one MIDI message a line, "seconds status data1 data2" (decimal or 0x hex), in time order.
 * Settings are evi_app.h's P_* by name (P_RVMIX=60), in the units the screen's knobs step in; anything not
 * given keeps its default, as a preset leaves it. The WAV is 16-bit stereo at the FM-1's rate. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../firmware/src/evi/evi_app.h"
#define OM_HOST 1
#include "../firmware/src/app/words.inc"
#include "../firmware/src/app/share.inc"

#define N(x) {#x, x}
static const struct { const char *name; int k; } SET[] = {
    N(P_VOL), N(P_BRLEV), N(P_RES), N(P_SED), N(P_SW_TM), N(P_SW_RECT), N(P_SW_SAW), N(P_SW_DBL),
    N(P_TUNE), N(P_FINE), N(P_SCALE), N(P_PORT), N(P_TMSENS), N(P_BRZERO), N(P_BRSENS),
    N(P_PORTON), N(P_BSRC), N(P_PSRC), N(P_MIDICH), N(P_OCTAVE), N(P_TMRET),
    N(P_RVTYPE), N(P_RVMIX), N(P_RVDECAY), N(P_RVTONE), N(P_RVPRE), N(P_RVSIZE), N(P_RVMOD), N(P_RVLOW),
    N(P_RVSHIM), N(P_DLMODE), N(P_DLMIX), N(P_DLTIME), N(P_DLFB), N(P_DLDUCK), N(P_RVBRTH), N(P_DRIVE), N(P_BRSLEW),
    N(P_M1SRC), N(P_M1DST), N(P_M1AMT), N(P_M2SRC), N(P_M2DST), N(P_M2AMT), N(P_M3SRC), N(P_M3DST), N(P_M3AMT),
    N(P_M4SRC), N(P_M4DST), N(P_M4AMT), N(P_MASRC), N(P_MADST), N(P_MAAMT), N(P_MBSRC), N(P_MBDST), N(P_MBAMT),
    N(EVI_CAL_KF), N(EVI_CAL_FMIN), N(EVI_CAL_FSVCA), N(EVI_CAL_VCALAW), N(EVI_CAL_REST), N(EVI_CAL_ASYM),
    N(EVI_CAL_DBLWAVE), N(EVI_CAL_DBLRATE), N(EVI_CAL_DBLDEPTH), N(EVI_CAL_DBLTRACK),
    {"P_KNEE", EVI_CAL_KNEE}, {"P_BRCURVE", EVI_CAL_BRCURVE}, {"P_BRSLEW", EVI_CAL_BRSLEW},
};
#undef N
#define NSET ((int)(sizeof SET / sizeof SET[0]))

typedef struct { double t; uint32_t pkt; } ev_t;
static ev_t *ev;
static int nev, at;
static double now;

static int midi_in(uint32_t *pkt)                /* the events due by now, as USB-MIDI packets */
{
    if (at < nev && ev[at].t <= now) {
        *pkt = ev[at++].pkt;
        return 1;
    }
    return 0;
}

static void wr16(FILE *f, unsigned v) { fputc((int)(v & 255u), f); fputc((int)(v >> 8 & 255u), f); }
static void wr32(FILE *f, unsigned v) { wr16(f, v & 0xFFFFu); wr16(f, v >> 16); }

int main(int argc, char **argv)
{
    FILE *in, *out;
    char line[256];
    double tail = 3.0, end = 0.0;
    uint32_t gain = 4096u, frames, done = 0, i;
    int a, cap = 0;
    static int32_t buf[2 * 256];
    wa_init();
    if (argc > 1 && !strcmp(argv[1], "--list")) {
        for (a = 0; a < NSET; a++) {
            const wa_param_t *p = wa_param_info(SET[a].k);
            printf("%-12s %6d .. %-6d default %d\n", SET[a].name, p->lo, p->hi, p->def);
        }
        return 0;
    }
    if (argc > 2 && !strcmp(argv[1], "--code")) {
        int16_t par[P_NPARAMS];
        uint8_t w[4];
        char t[NAME_LONG];
        int k, changed = argc > 3;
        for (k = 0; k < P_NPARAMS; k++)
            par[k] = wa_param_info(k)->def;
        if (share_read(argv[2], par, w) != 0) { fprintf(stderr, "not a whole preset code\n"); return 1; }
        for (a = 3; a < argc; a++) {
            char *eq = strchr(argv[a], '=');
            int j;
            if (!eq) return 2;
            *eq = 0;
            for (j = 0; j < NSET && strcmp(SET[j].name, argv[a]); j++)
                ;
            k = j < NSET ? SET[j].k : atoi(argv[a]);
            if ((j == NSET && (argv[a][0] < '0' || argv[a][0] > '9')) || k >= P_NPARAMS || !share_bits(k) ||
                atoi(eq + 1) < wa_param_info(k)->lo || atoi(eq + 1) > wa_param_info(k)->hi) {
                fprintf(stderr, "can't set %s\n", argv[a]);
                return 2;
            }
            par[k] = (int16_t)atoi(eq + 1);
        }
        for (k = 0; k < P_NPARAMS; k++)              /* (an amount's text needs its destination) */
            wa_set(k, par[k]);
        if (w[0] == 63)
            printf("name     factory P%02d\n", (w[1] << 6 | w[2]) + 1);
        else
            printf("name     %s\n", words_name(w, t) ? t : "(none)");
        for (k = 0; k < P_NPARAMS; k++)
            if (share_bits(k)) {
                wa_param_text(k, par[k], t);
                printf("%c %3d %-9s %6d  %s\n", par[k] == wa_param_info(k)->def ? ' ' : '*', k, wa_param_name(k), par[k], t);
            }
        if (changed) {
            char c[SHARE_LEN + 1];
            share_make(par, w, c);
            printf("code     %s\n", c);
        }
        return 0;
    }
    if (argc < 3) {
        fprintf(stderr, "usage: preset_render EVENTS.txt OUT.wav [P_NAME=value ...] [--tail S] [--gain Q12]\n");
        return 2;
    }
    for (a = 3; a < argc; a++) {
        char *eq = strchr(argv[a], '=');
        int j;
        if (!strcmp(argv[a], "--tail") && a + 1 < argc) { tail = atof(argv[++a]); continue; }
        if (!strcmp(argv[a], "--gain") && a + 1 < argc) { gain = (uint32_t)atoi(argv[++a]); continue; }
        if (!strncmp(argv[a], "EVI", 3) && argv[a][3] >= '0' && argv[a][3] <= '9') {
            int16_t par[P_NPARAMS];
            uint8_t w[4];
            if (share_read(argv[a], par, w) != 0) { fprintf(stderr, "not a whole preset code\n"); return 2; }
            for (j = 0; j < P_NPARAMS; j++)
                if (share_bits(j))
                    wa_set(j, par[j]);
            continue;
        }
        if (!eq) { fprintf(stderr, "not a setting: %s\n", argv[a]); return 2; }
        *eq = 0;
        for (j = 0; j < NSET && strcmp(SET[j].name, argv[a]); j++)
            ;
        if (j == NSET) { fprintf(stderr, "no setting %s (--list)\n", argv[a]); return 2; }
        {
            const wa_param_t *p = wa_param_info(SET[j].k);
            int v = atoi(eq + 1);
            if (v < p->lo || v > p->hi) { fprintf(stderr, "%s=%d: out of %d..%d\n", argv[a], v, p->lo, p->hi); return 2; }
            wa_set(SET[j].k, v);
        }
    }
    if (!(in = fopen(argv[1], "r"))) { perror(argv[1]); return 1; }
    while (fgets(line, sizeof line, in)) {
        double t;
        unsigned st, d1, d2;
        if (line[0] == '#' || sscanf(line, "%lf %i %i %i", &t, &st, &d1, &d2) != 4)
            continue;
        if (nev == cap) {
            cap = cap ? cap * 2 : 1024;
            ev = realloc(ev, sizeof(ev_t) * (size_t)cap);
        }
        ev[nev].t = t;
        ev[nev].pkt = (st >> 4 & 15u) | (st & 255u) << 8 | (d1 & 127u) << 16 | (d2 & 127u) << 24;
        nev++;
        end = t > end ? t : end;
    }
    fclose(in);
    frames = (uint32_t)((end + tail) * WV_SR);
    if (!(out = fopen(argv[2], "wb"))) { perror(argv[2]); return 1; }
    fwrite("RIFF", 1, 4, out); wr32(out, 36u + frames * 4u); fwrite("WAVEfmt ", 1, 8, out);
    wr32(out, 16u); wr16(out, 1u); wr16(out, 2u); wr32(out, 44118u); wr32(out, 44118u * 4u); wr16(out, 4u); wr16(out, 16u);
    fwrite("data", 1, 4, out); wr32(out, frames * 4u);
    while (done < frames) {
        uint32_t k = frames - done < 256u ? frames - done : 256u;
        now = (double)done / WV_SR;
        wa_render(buf, k, gain, midi_in);
        for (i = 0; i < 2u * k; i++) {
            int32_t s = buf[i] >> 8;                 /* 24-bit to 16 */
            wr16(out, (unsigned)(uint16_t)(int16_t)(s > 32767 ? 32767 : s < -32768 ? -32768 : s));
        }
        done += k;
    }
    fclose(out);
    return 0;
}
