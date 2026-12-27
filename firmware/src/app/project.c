/* SPDX-License-Identifier: GPL-3.0-only */
/* EVI project (Windsynth's, its migrations dropped): one flash object (OBJ_PROJ). A project of another format, or none (or FoMni's),
 * gives the defaults. Part of the unity build, after app.h. */
project_t proj;

void project_defaults(void)
{
    int i;
    memset(&proj, 0, sizeof proj);
    proj.magic = PROJ_MAGIC;
    proj.format = PROJ_FORMAT;
    for (i = 0; i < P_NPARAMS; i++)
        proj.par[i] = wa_param_info(i)->def;
}

/* A project of this format loads. Each value out of its range (a setting this version added, that an older
 * project has no room for, or one whose range has changed) takes its default; the rest are kept. */
/* BR SLEW's default was 4 ms before PROJ_FORMAT 7 and BANK_FORMAT 6, and clicked on hard staccatos: 5 ms now, also
 * where 4 was saved */
static void slew_4_to_5(int16_t *par)
{
    if (par[EVI_CAL_BRSLEW] == 71)
        par[EVI_CAL_BRSLEW] = 91;
}

/* DBL before PROJ_FORMAT 8 and BANK_FORMAT 7: DBL DPTH went to 48 %, and there was no DBL LFO:
 * dbl_upgrade (share.inc). A DBL LFO of 0, a first model since dropped, is out of range, so it reads as the triangle */
static void dbl_upgrade(int16_t *par);
static void track_upgrade(int16_t *par);         /* 0.9.0's DBL TRK, now a mod slot; 0 in a sound from since */
static uint32_t project_format;         /* the format it was saved in */
static int project_valid(int bytes)
{
    int i, have = (bytes - 8) / 2, at;           /* the values the saved project holds */
    if (proj.magic != PROJ_MAGIC || proj.format < 2u || proj.format > PROJ_FORMAT)
        return 0;                                /* (format 1's rig settings can't be placed: defaults) */
    if (have > PROJ_NPAR_OF(proj.format))        /* (its spare bytes, zeros, are not settings) */
        have = PROJ_NPAR_OF(proj.format);
    at = 8 + 2 * PROJ_NPAR_OF(proj.format);      /* the preset follows its format's values */
    proj.preset = at < bytes ? ((const uint8_t *)&proj)[at] : 0u;
    project_format = proj.format;
    proj.format = PROJ_FORMAT;
    if (proj.preset >= USER0 + NUSER)
        proj.preset = 0;
    for (i = 0; i < P_NPARAMS; i++) {
        const wa_param_t *p = wa_param_info(i);
        if (i >= have || proj.par[i] < p->lo || proj.par[i] > p->hi)
            proj.par[i] = p->def;
    }
    track_upgrade(proj.par);
    return 1;
}

/* the factory's 34 before PROJ_FORMAT 9, by where each is now (High Lead, 23, was dropped) */
static uint8_t factory_moved(int slot)
{
    static const uint8_t NOW[34] = {0, 22, 26, 30, 32, 3, 23, 27, 21, 10, 25, 2, 24, 31, 19, 18,
                                    29, 28, 11, 12, 15, 13, 14, 0, 33, 20, 34, 17, 16, 1, 9, 8, 7, 6};
    return slot >= 0 && slot < 34 ? NOW[slot] : 0u;
}

static void presets_upgrade(int save);
int project_load(void)
{
    int n;
    memset(&proj, 0, sizeof proj);
    n = plat_store_load(OBJ_PROJ, &proj, sizeof proj);
    if (n >= 8 && project_valid(n)) {
        if (project_format < 7u)
            slew_4_to_5(proj.par);
        if (project_format < 8u)
            dbl_upgrade(proj.par);
        if (project_format < 6u)
            presets_upgrade(1);
        else if (project_format < 9u && proj.preset < USER0)
            proj.preset = factory_moved(proj.preset);
        preset_peek();
        return 0;
    }
    project_defaults();
    presets_upgrade(0);                  /* (presets, but no project: theirs alone) */
    preset_peek();
    return -1;
}

int project_save(void) { return plat_store_save(OBJ_PROJ, &proj, sizeof proj); }

void project_apply(void)
{
    int i;
    for (i = 0; i < P_NPARAMS; i++)
        wa_set(i, proj.par[i]);
}

/* ------------------------------------------------------------ presets --- */
/* The factory's play from factory.inc and are never written. The player's NUSER are in the last two of the four
 * bank objects; the first two are from before BANK_FORMAT 5, when all 64 slots could be saved over: what the
 * player had in them is moved once (presets_upgrade), and they are left as they were. */
#define BANK_MAGIC 0x4B4E4245u           /* "EBNK" */
#define BANK_N 16                        /* presets per bank object */
#define BANK_USER 2                      /* the first of the player's */
#define BANK_FORMAT 7u                   /* 7: DBL LFO, DBL DPTH up to 100 %; 6: BR SLEW 5 ms for 4; 5: the player's only, with names; 4: BR SLEW; 3: each preset holds the model's sound too;
                                          * before, every preset played the project's, and its own slots held the defaults */
enum { NM_NONE, NM_FACTORY, NM_WORDS, NM_OLD };      /* name[0]. NONE: empty (before 5: the player's);
                                          * FACTORY: before 5; WORDS: name[1..4]; OLD: moved from slot name[1] */
typedef struct {
    uint32_t magic;
    uint16_t format, npar;               /* npar: the values each preset holds (P_NPARAMS when saved) */
    struct {
        char name[12];
        int16_t par[PRESET_NPAR];
    } p[BANK_N];
} bank_t;
typedef char bank_fits[sizeof(bank_t) <= PLAT_STORE_MAX ? 1 : -1];

static bank_t bank;
static int bank_at = -1;                 /* the bank in `bank`, -1 none */
static int16_t snd[P_NPARAMS];           /* the project's preset as stored: what "edited" compares with */

#ifdef OM_HOST
/* the host's restart: what a device's cleared RAM forgets, so presets come back from the store */
void project_forget(void)
{
    bank_at = -1;
    memset(&bank, 0xA5, sizeof bank);
    memset(snd, 0, sizeof snd);
}
#endif

#include "factory.inc"
#include "words.inc"
#include "share.inc"

/* the same sound: every setting but the rig's */
static int same_sound(const int16_t *a, const int16_t *b)
{
    int k;
    for (k = 0; k < P_NPARAMS; k++)
        if (!wa_param_global(k) && a[k] != b[k])
            return 0;
    return 1;
}

/* one bank into `bank`, all empty if it was never saved (0) */
static int bank_read(int b)
{
    int n, i, k;
    if (bank_at == b)
        return 1;
    memset(&bank, 0, sizeof bank);
    n = plat_store_load(OBJ_BANK0 + (uint32_t)b, &bank, sizeof bank);
    if (n < 8 || bank.magic != BANK_MAGIC || bank.npar > PRESET_NPAR) {
        memset(&bank, 0, sizeof bank);
        bank.format = BANK_FORMAT;
        n = 0;
    }
    for (i = 0; i < BANK_N; i++)          /* what a preset lacks (newer settings), or holds out of range: defaults */
        for (k = 0; k < P_NPARAMS; k++) {
            const wa_param_t *p = wa_param_info(k);
            if (k >= bank.npar || bank.p[i].par[k] < p->lo || bank.p[i].par[k] > p->hi)
                bank.p[i].par[k] = p->def;
        }
    if (bank.format == 5u || bank.format == 6u) {
        for (i = 0; i < BANK_N; i++) {
            if (bank.format == 5u)
                slew_4_to_5(bank.p[i].par);
            dbl_upgrade(bank.p[i].par);
        }
        bank.format = BANK_FORMAT;       /* (in flash with the next save) */
    }
    for (i = 0; i < BANK_N; i++)
        track_upgrade(bank.p[i].par);
    bank.magic = BANK_MAGIC;
    bank.npar = P_NPARAMS;
    bank_at = b;
    return n != 0;
}

static int bank_write(void)
{
    int b = bank_at;
    if (plat_store_save(OBJ_BANK0 + (uint32_t)b, &bank, sizeof bank) == 0)
        return 0;
    bank_at = -1;                        /* (re-read: what flash holds) */
    return -1;
}

/* a preset of the player's: its place in `bank`, read in */
static int user_at(int u)
{
    bank_read(BANK_USER + u / BANK_N);
    return u % BANK_N;
}

static int user_free(void)               /* the first empty one, -1: none */
{
    int u;
    for (u = 0; u < NUSER; u++)
        if (bank.p[user_at(u)].name[0] == NM_NONE)
            return u;
    return -1;
}

/* does the bank read in, from before BANK_FORMAT 5, hold something of the player's at i? Its settings, brought up to
 * date, are then in par: presets from before BANK_FORMAT 3 and 4 take the model's sound and the BR SLEW they were
 * heard with, the project's. */
static int old_own(int i, int16_t *par)
{
    static int16_t init[P_NPARAMS];
    int k;
    if (bank.p[i].name[0] == NM_FACTORY)
        return 0;
    factory_sound(-1, init);
    if (same_sound(bank.p[i].par, init))
        return 0;
    memcpy(par, bank.p[i].par, sizeof init);
    for (k = EVI_CAL_KF; k < EVI_NPARAMS; k++)
        if (!wa_param_global(k) && (bank.format < 3u || (bank.format < 4u && k == EVI_CAL_BRSLEW)))
            par[k] = proj.par[k];
    slew_4_to_5(par);
    if (bank.format >= 3u)               /* (from the project: brought up to date with it) */
        dbl_upgrade(par);
    else
        par[EVI_CAL_DBLWAVE] = 1;
    return 1;
}

/* once, at boot (no sound yet), for a project from before PROJ_FORMAT 6: the player's presets into the player's
 * banks. The last thing written is the project, so a power cut in the middle only makes it start again. */
static void presets_upgrade(int save)
{
    static int16_t par[P_NPARAMS];
    int b, i, u, now = proj.preset, to = factory_moved(now);
    for (b = BANK_USER; b < BANK_USER + NUSER / BANK_N; b++) {      /* these stay where they are */
        if (!bank_read(b) || bank.format >= BANK_FORMAT)
            continue;
        for (i = 0; i < BANK_N; i++) {
            int own = old_own(i, par);
            memset(bank.p[i].name, 0, sizeof bank.p[i].name);
            if (own) {
                memcpy(bank.p[i].par, par, sizeof par);
                bank.p[i].name[0] = NM_OLD;
                bank.p[i].name[1] = (char)(b * BANK_N + i + 1);
            }
        }
        bank.format = BANK_FORMAT;
        bank_write();
    }
    if (now >= BANK_USER * BANK_N && now < NPRESETS && bank.p[user_at(now - BANK_USER * BANK_N)].name[0] == NM_OLD)
        to = USER0 + now - BANK_USER * BANK_N;
    for (b = 0; b < BANK_USER; b++)                                 /* and these move */
        for (i = 0; i < BANK_N; i++) {
            int slot = b * BANK_N + i;
            if (!bank_read(b) || bank.format >= BANK_FORMAT || !old_own(i, par))
                continue;
            for (u = 0; u < NUSER; u++) {                           /* (moved already, before a power cut) */
                int at = user_at(u);
                if (bank.p[at].name[0] == NM_OLD && bank.p[at].name[1] == slot + 1)
                    break;
            }
            if (u == NUSER) {
                int at;
                if ((u = user_free()) < 0)
                    continue;
                at = user_at(u);
                memcpy(bank.p[at].par, par, sizeof par);
                bank.p[at].name[0] = NM_OLD;
                bank.p[at].name[1] = (char)(slot + 1);
                bank_write();
            }
            if (slot == now)
                to = USER0 + u;
        }
    proj.preset = (uint8_t)to;
    if (save)
        project_save();
}

int preset_used(int slot)
{
    if (slot >= USER0 && slot < USER0 + NUSER)
        return bank.p[user_at(slot - USER0)].name[0] != NM_NONE;
    return slot >= 0 && slot < NFACTORY;
}

/* the next preset that way round the list: the factory's, then the player's saved ones; itself at an end */
int preset_step(int slot, int dir)
{
    int s = slot;
    for (;;) {
        s += dir;
        if (s < 0 || s >= USER0 + NUSER)
            return slot;
        if (preset_used(s))
            return s;
    }
}

int preset_free(void)
{
    int u = user_free();
    return u < 0 ? -1 : USER0 + u;
}

static const int16_t *preset_par(int slot)
{
    static int16_t fac[P_NPARAMS];
    if (slot >= USER0 && preset_used(slot))
        return bank.p[user_at(slot - USER0)].par;
    factory_sound(slot, fac);
    return fac;
}

/* the project's preset, as stored, for preset_edited() (boot: the project names it) */
void preset_peek(void)
{
    if (!preset_used(proj.preset))
        proj.preset = 0;
    memcpy(snd, preset_par(proj.preset), sizeof snd);
}

void preset_load(int slot)
{
    const int16_t *par;
    int k;
    if (!preset_used(slot))
        return;
    par = preset_par(slot);
    proj.preset = (uint8_t)slot;
    for (k = 0; k < P_NPARAMS; k++)
        if (!wa_param_global(k) && proj.par[k] != par[k]) {
            proj.par[k] = par[k];
            wa_set(k, par[k]);
        }
    memcpy(snd, par, sizeof snd);
}

int preset_store(int slot, const uint8_t w[4])
{
    int k, at;
    if (slot < USER0 || slot >= USER0 + NUSER)       /* (never a factory one) */
        return -1;
    at = user_at(slot - USER0);
    for (k = 0; k < P_NPARAMS; k++)
        bank.p[at].par[k] = wa_param_global(k) ? wa_param_info(k)->def : proj.par[k];
    memset(bank.p[at].name, 0, sizeof bank.p[at].name);
    bank.p[at].name[0] = NM_WORDS;
    for (k = 0; k < 4; k++)
        bank.p[at].name[1 + k] = (char)w[k];
    if (bank_write() != 0)
        return -1;
    proj.preset = (uint8_t)slot;
    memcpy(snd, bank.p[at].par, sizeof snd);
    return 0;
}

int preset_edited(void) { return !same_sound(proj.par, snd); }

const char *preset_title(int slot)
{
    static char t[NAME_LONG];
    const char *n;
    if (slot < USER0)
        return slot >= 0 && slot < NFACTORY ? FACTORY[slot].name : 0;
    if (!preset_used(slot))
        return 0;
    n = bank.p[user_at(slot - USER0)].name;
    if (n[0] == NM_WORDS) {
        words_name((const uint8_t *)n + 1, t);
    } else {
        memcpy(t, "Old P", 5);
        t[5] = (char)('0' + n[1] / 10);
        t[6] = (char)('0' + n[1] % 10);
        t[7] = 0;
    }
    return t;
}

int preset_words(int slot, uint8_t w[4])
{
    const char *n;
    if (slot < USER0 || !preset_used(slot))
        return 0;
    n = bank.p[user_at(slot - USER0)].name;
    if (n[0] != NM_WORDS)
        return 0;
    memcpy(w, n + 1, 4);
    return 1;
}

void project_share(char *t)
{
    uint8_t w[4] = {0, 0, 0, 0};
    if (proj.preset < USER0) {
        w[0] = 63;
        w[1] = (uint8_t)(proj.preset >> 6);
        w[2] = (uint8_t)(proj.preset & 63);
    } else {
        preset_words(proj.preset, w);
    }
    share_make(proj.par, w, t);
}
