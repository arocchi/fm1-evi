/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 Alessio Rocchi */
/* evi_render: play a MIDI file through the EVI voice into a WAV, for comparing settings by ear.
 *
 *   evi_render IN.mid OUT.wav [id=value ...] [--csv STATE.csv] [--sr RATE] [--tail SECONDS]
 *
 * MIDI: notes (mono, last note wins, legato falls back to the one still held), breath on CC2 (or
 * channel pressure), pitch bend as the TM pad, CC65 the portamento button. Parameters by their ids
 * (evi_render --list prints them). The WAV is 32-bit float mono. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../firmware/src/evi/evi.h"

typedef struct { double t; uint8_t st, d1, d2; } ev_t;
static ev_t *evs;
static int nev, cap;

static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static uint32_t vlq(const uint8_t **p, const uint8_t *end)
{
    uint32_t v = 0;
    while (*p < end) {
        uint8_t c = *(*p)++;
        v = v << 7 | (c & 0x7F);
        if (!(c & 0x80)) break;
    }
    return v;
}
static void add(double t, uint8_t st, uint8_t d1, uint8_t d2)
{
    if (nev == cap) {
        cap = cap ? cap * 2 : 1024;
        evs = realloc(evs, sizeof(ev_t) * cap);
    }
    evs[nev].t = t; evs[nev].st = st; evs[nev].d1 = d1; evs[nev].d2 = d2;
    nev++;
}
static int cmp(const void *a, const void *b)
{
    const ev_t *x = a, *y = b;
    return x->t < y->t ? -1 : x->t > y->t ? 1 : 0;
}

/* tempo changes are taken from any track, in order (good enough for files we write ourselves) */
static int load_midi(const char *path)
{
    FILE *f = fopen(path, "rb");
    long len;
    uint8_t *buf;
    const uint8_t *p, *end;
    int ntrk, div, t;
    if (!f) return -1;
    fseek(f, 0, SEEK_END);
    len = ftell(f);
    fseek(f, 0, SEEK_SET);
    buf = malloc(len);
    if (fread(buf, 1, len, f) != (size_t)len) { fclose(f); return -1; }
    fclose(f);
    if (len < 14 || memcmp(buf, "MThd", 4)) return -1;
    ntrk = buf[10] << 8 | buf[11];
    div = buf[12] << 8 | buf[13];
    if (div & 0x8000) return -1;        /* SMPTE time: not supported */
    p = buf + 8 + rd32(buf + 4);
    for (t = 0; t < ntrk && p + 8 <= buf + len; t++) {
        uint32_t tl = rd32(p + 4), tick = 0;
        double sec = 0, tempo = 500000.0;
        uint8_t run = 0;
        const uint8_t *q = p + 8;
        end = q + tl;
        while (q < end) {
            uint32_t d = vlq(&q, end);
            uint8_t st;
            tick += d;
            sec += d * tempo / 1e6 / div;
            st = *q;
            if (st & 0x80) q++; else st = run;
            if (st == 0xFF) {
                uint8_t ty = *q++;
                uint32_t l = vlq(&q, end);
                if (ty == 0x51 && l == 3) tempo = q[0] << 16 | q[1] << 8 | q[2];
                q += l;
            } else if (st == 0xF0 || st == 0xF7) {
                q += vlq(&q, end);
            } else {
                uint8_t d1 = *q++, d2 = 0;
                run = st;
                if ((st & 0xE0) != 0xC0) d2 = *q++;
                add(sec, st, d1, d2);
            }
        }
        p = end;
    }
    qsort(evs, nev, sizeof(ev_t), cmp);
    free(buf);
    return 0;
}

static void wav_header(FILE *f, uint32_t frames, uint32_t sr)
{
    uint32_t data = frames * 4, v;
    uint16_t s;
    fwrite("RIFF", 1, 4, f); v = 36 + data; fwrite(&v, 4, 1, f);
    fwrite("WAVEfmt ", 1, 8, f); v = 16; fwrite(&v, 4, 1, f);
    s = 3; fwrite(&s, 2, 1, f); s = 1; fwrite(&s, 2, 1, f);
    fwrite(&sr, 4, 1, f); v = sr * 4; fwrite(&v, 4, 1, f);
    s = 4; fwrite(&s, 2, 1, f); s = 32; fwrite(&s, 2, 1, f);
    fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f);
}

static evi_voice_t voice;
static int stack[16], nstack;

static void midi(const ev_t *e)
{
    uint8_t ty = e->st & 0xF0;
    int i;
    if (ty == 0x90 && e->d2 > 0) {
        for (i = 0; i < nstack; i++)
            if (stack[i] == e->d1) { memmove(stack + i, stack + i + 1, (nstack - i - 1) * sizeof(int)); nstack--; break; }
        if (nstack < 16) stack[nstack++] = e->d1;
        evi_note(&voice, (float)e->d1, 1);
    } else if (ty == 0x80 || ty == 0x90) {
        for (i = 0; i < nstack; i++)
            if (stack[i] == e->d1) { memmove(stack + i, stack + i + 1, (nstack - i - 1) * sizeof(int)); nstack--; break; }
        if (nstack) evi_note(&voice, (float)stack[nstack - 1], 1);
        else evi_note(&voice, (float)e->d1, 0);
    } else if (ty == 0xB0 && e->d1 == 2) {
        evi_breath(&voice, e->d2 / 127.f);
    } else if (ty == 0xB0 && e->d1 == 65) {
        evi_port(&voice, e->d2 >= 64);
    } else if (ty == 0xD0) {
        evi_breath(&voice, e->d1 / 127.f);
    } else if (ty == 0xE0) {
        int b = (e->d2 << 7 | e->d1) - 8192;
        evi_tm(&voice, b / 8192.f);
    }
}

int main(int argc, char **argv)
{
    const char *csv = 0;
    float sr = 44117.647f, tail = 0.5f;
    FILE *out, *cf = 0;
    int a, e = 0;
    uint32_t frame = 0, total;
    float buf[64];
    if (argc >= 2 && !strcmp(argv[1], "--list")) {
        for (a = 0; a < EVI_NPARAMS; a++) {
            const evi_param_info_t *pi = evi_param_info(a);
            printf("%-10s %-36s %8g .. %-8g default %-8g %s [%s]\n", pi->id, pi->label, pi->lo, pi->hi, pi->def,
                   pi->unit, pi->source);
        }
        return 0;
    }
    if (argc < 3) {
        fprintf(stderr, "usage: evi_render IN.mid OUT.wav [id=value ...] [--csv F] [--sr R] [--tail S] | --list\n");
        return 2;
    }
    evi_init(&voice, sr);
    for (a = 3; a < argc; a++) {
        char *eq = strchr(argv[a], '=');
        if (!strcmp(argv[a], "--csv") && a + 1 < argc) csv = argv[++a];
        else if (!strcmp(argv[a], "--sr") && a + 1 < argc) sr = (float)atof(argv[++a]);
        else if (!strcmp(argv[a], "--tail") && a + 1 < argc) tail = (float)atof(argv[++a]);
        else if (eq) {
            int id;
            *eq = 0;
            id = evi_param_find(argv[a]);
            if (id < 0) { fprintf(stderr, "no parameter %s (--list)\n", argv[a]); return 2; }
            evi_set(&voice, id, (float)atof(eq + 1));
        } else { fprintf(stderr, "?? %s\n", argv[a]); return 2; }
    }
    if (voice.sr != sr) {               /* --sr came after the parameters: keep them */
        float keep[EVI_NPARAMS];
        memcpy(keep, voice.p, sizeof keep);
        evi_init(&voice, sr);
        for (a = 0; a < EVI_NPARAMS; a++) evi_set(&voice, a, keep[a]);
    }
    if (load_midi(argv[1])) { fprintf(stderr, "can't read %s\n", argv[1]); return 1; }
    total = (uint32_t)(((nev ? evs[nev - 1].t : 0) + tail) * sr);
    out = fopen(argv[2], "wb");
    if (!out) return 1;
    wav_header(out, total - total % 64, (uint32_t)(sr + 0.5f));
    if (csv) {
        cf = fopen(csv, "w");
        fprintf(cf, "t,pitch,hz,breath,cutoff,vca,duty,peak,raw,gate\n");
    }
    while (frame + 64 <= total) {
        const evi_state_t *s;
        while (e < nev && evs[e].t * sr <= frame) midi(&evs[e++]);
        evi_render(&voice, buf, 64);
        fwrite(buf, 4, 64, out);
        frame += 64;
        s = evi_state(&voice);
        if (cf)
            fprintf(cf, "%.4f,%.3f,%.3f,%.4f,%.1f,%.4f,%.3f,%.4f,%.4f,%d\n", frame / sr, s->pitch, s->hz, s->breath,
                    s->cutoff, s->vca, s->duty, s->peak, voice.breath_in, voice.gate);
    }
    fclose(out);
    if (cf) fclose(cf);
    return 0;
}
