/* SPDX-License-Identifier: GPL-3.0-only */
/* The factory presets: the first slots, until something is saved over them. Each is the init sound (the
 * owner's manual's first sound: every knob at 12 o'clock, every switch down) with the settings it changes.
 * Apart from the first, these are starting points of ours, not settings from the manual or a recording;
 * VOL. levels them to about the same loudness (made by tools/presets_audition.py and presets_factory.py,
 * which render, measure and write them).
 * Part of project.c. */

typedef struct {
    uint8_t k;
    int16_t v;
} fac_set_t;
typedef struct {
    const char *name;                    /* as the screen shows it (at most 15) */
    const fac_set_t *set;                /* ...ended by P_NPARAMS */
} factory_t;

#define END {P_NPARAMS, 0}

/* The owner's manual's first sound: every knob at 12, every switch down. */
static const fac_set_t F_FIRST_SOUND[] = {END};
/* Fitted to a recording of a Crumar EVI: a plain saw, a little resonance, rounder when soft; its long echo. */
static const fac_set_t F_THE_REAL_THING[] = {{P_VOL, 44}, {P_BRLEV, 55}, {P_RES, 20}, {P_SED, 30}, {P_PORT, 54},
    {P_RVMIX, 40}, {P_RVDECAY, 34}, {P_DLMIX, 62}, {P_DLTIME, 770}, {P_DLFB, 35}, END};
/* DBL's rolling saw and rectangle, filter side, a tape echo under a hall: the classic lead. */
static const fac_set_t F_STEINER_LEAD[] = {{P_BRLEV, 44}, {P_RES, 35}, {P_SED, 82}, {P_SW_DBL, 1}, {P_RVMIX, 52},
    {P_DLMIX, 74}, {P_DLTIME, 380}, {P_DLFB, 35}, {P_DLDUCK, 30}, END};
/* Easy Does It's steady response on DBL: the rolling pulse under the saw, a gentle chorus; a plate. */
static const fac_set_t F_TWO_OF_A_KIND[] = {{P_VOL, 56}, {P_BRLEV, 48}, {P_RES, 24}, {P_SED, 35}, {P_SW_DBL, 1},
    {P_RVTYPE, 2}, {P_RVMIX, 44}, {P_RVDECAY, 34}, END};
/* A fretless bass after Jaco Pastorius: DBL two octaves down, rolling slowly; PLAY for the slides; a plate. */
static const fac_set_t F_PASTORIUS[] = {{P_VOL, 58}, {P_BRLEV, 34}, {P_RES, 22}, {P_SED, 40}, {P_SW_DBL, 1},
    {P_TUNE, -24}, {P_PORT, 46}, {P_RVTYPE, 2}, {P_RVMIX, 42}, {P_RVDECAY, 28}, {EVI_CAL_DBLRATE, 245},
    {P_M1SRC, WA_MS_NOTE}, {P_M1DST, WA_MD_DBLRATE}, {P_M1AMT, 100}, END};
/* Growls low, and high up (A5, say) hard breath drops it to the octave below. */
static const fac_set_t F_GROWLY_OLD_SAX[] = {{P_VOL, 43}, {P_BRLEV, 45}, {P_RES, 83}, {P_SED, 0}, {P_SW_RECT, 1},
    {P_SW_SAW, 1}, {P_RVTYPE, 2}, {P_RVMIX, 52}, {P_RVDECAY, 34}, {P_DLMIX, 52}, {P_DRIVE, 306}, {EVI_CAL_KF, 258},
    {EVI_CAL_FMIN, 273}, {EVI_CAL_FSVCA, 341}, {EVI_CAL_VCALAW, 12}, {EVI_CAL_REST, 53}, {EVI_CAL_ASYM, 191}, END};
/* Darker than Bright Brass, and it breaks into the octave below on hard high notes, D#5 to G5. */
static const fac_set_t F_FRONT_ROW_RIOT[] = {{P_VOL, 60}, {P_BRLEV, 52}, {P_RES, 73}, {P_SED, 0}, {P_RVTYPE, 3},
    {P_RVMIX, 50}, {P_RVDECAY, 24}, {P_DRIVE, 370}, END};
/* Rounder than Velvet Sax: mostly fundamental, opening a little with breath; a darker room. */
static const fac_set_t F_BUTTER_HORN[] = {{P_VOL, 42}, {P_BRLEV, 48}, {P_RES, 0}, {P_SED, 20}, {P_RVTYPE, 3},
    {P_RVMIX, 56}, {P_RVDECAY, 28}, {P_RVTONE, 45}, END};
/* Sax in Disguise without the nasal edge: no resonance, a stronger fundamental; a darker room. */
static const fac_set_t F_VELVET_SAX[] = {{P_VOL, 38}, {P_BRLEV, 62}, {P_RES, 0}, {P_SED, 0}, {P_RVTYPE, 3},
    {P_RVMIX, 54}, {P_RVDECAY, 26}, {P_RVTONE, 45}, {P_BRSLEW, 293}, END};
/* After a live lead, warm and sax-like: breath moves the loudness, the tone stays mid-bright; a room. */
static const fac_set_t F_SAX_IN_DISGUISE[] = {{P_BRLEV, 65}, {P_RES, 20}, {P_SED, 0}, {P_RVTYPE, 3}, {P_RVMIX, 50},
    {P_RVDECAY, 26}, END};
/* After a live solo (Winelight): open and cutting, from round at soft breath to blazing at full; a short room. */
static const fac_set_t F_BRIGHT_BRASS[] = {{P_VOL, 39}, {P_BRLEV, 70}, {P_RES, 15}, {P_SED, 30}, {P_RVTYPE, 3},
    {P_RVMIX, 50}, {P_RVDECAY, 24}, END};
/* The square into the shimmer reverb, more of it the harder you blow: the tail climbs an octave at a time. */
static const fac_set_t F_SHIMMER_HORN[] = {{P_VOL, 25}, {P_BRLEV, 40}, {P_RES, 25}, {P_SED, 75}, {P_SW_SAW, 1},
    {P_RVTYPE, 4}, {P_RVMIX, 64}, {P_RVDECAY, 60}, {P_RVSHIM, 55}, {P_RVBRTH, 50}, END};
/* A dark square into Cloud's moving tail: swells that bloom and drift. */
static const fac_set_t F_CLOUD_SWELL[] = {{P_VOL, 25}, {P_BRLEV, 18}, {P_RES, 30}, {P_SED, 100}, {P_SW_SAW, 1},
    {P_RVTYPE, 0}, {P_RVMIX, 72}, {P_RVDECAY, 70}, {P_RVMOD, 40}, END};
/* Long tape repeats that keep coming back, darker each time. */
static const fac_set_t F_DUB_ECHO[] = {{P_VOL, 30}, {P_BRLEV, 30}, {P_SED, 90}, {P_SW_RECT, 1}, {P_SW_SAW, 1},
    {P_RVTYPE, 3}, {P_RVMIX, 45}, {P_DLMIX, 85}, {P_DLTIME, 600}, {P_DLFB, 62}, {P_DLDUCK, 20}, END};
/* One quick clean repeat, a small room: tight and present. */
static const fac_set_t F_SLAPBACK[] = {{P_VOL, 40}, {P_BRLEV, 60}, {P_RES, 20}, {P_RVTYPE, 3}, {P_RVMIX, 50},
    {P_RVDECAY, 25}, {P_DLMODE, 1}, {P_DLMIX, 82}, {P_DLTIME, 110}, {P_DLFB, 8}, END};
/* A tape echo that steps back while you play (DUCK) and sings in the gaps. */
static const fac_set_t F_TAPE_ECHO[] = {{P_VOL, 41}, {P_BRLEV, 45}, {P_RES, 30}, {P_SED, 75}, {P_RVMIX, 48},
    {P_DLMIX, 82}, {P_DLDUCK, 35}, END};
/* The same growl kept for hard breath on low notes: BR. LEV. low, clean until pushed. */
static const fac_set_t F_PUSH_TO_GROWL[] = {{P_VOL, 65}, {P_BRLEV, 15}, {P_RES, 88}, {P_SED, 40}, {P_DRIVE, 305},
    END};
/* A growl: DRIVE and RES. high, so the filter answers every second period; low notes, from soft breath. */
static const fac_set_t F_GROWLER[] = {{P_VOL, 46}, {P_BRLEV, 45}, {P_RES, 84}, {P_SED, 0}, {P_SW_RECT, 1},
    {P_SW_SAW, 1}, {P_DRIVE, 305}, END};
/* A square with the filter nearly closed at rest: breathy, flute-soft, lots of hall. It opens a little with the
 * note, so soft high notes sound. */
static const fac_set_t F_SOFT_FLUTE[] = {{P_VOL, 65}, {P_BRLEV, 12}, {P_RES, 5}, {P_SED, 100}, {P_SW_SAW, 1},
    {P_TMSENS, 40}, {P_RVMIX, 60}, {P_RVDECAY, 50}, {P_M1SRC, WA_MS_NOTE}, {P_M1DST, WA_MD_BRLEV}, {P_M1AMT, 30}, END};
/* The narrow rectangle, filtered and resonant: oboe and double reed. */
static const fac_set_t F_NASAL_REED[] = {{P_VOL, 32}, {P_BRLEV, 40}, {P_RES, 45}, {P_SED, 85}, {P_SW_RECT, 1},
    {P_SW_SAW, 1}, {P_RVTYPE, 2}, {P_RVMIX, 50}, {P_RVDECAY, 36}, END};
/* An octave down, the filter side, dark at rest: a soft, blown low brass. */
static const fac_set_t F_TUBA[] = {{P_VOL, 37}, {P_BRLEV, 22}, {P_RES, 15}, {P_SED, 90}, {P_TUNE, -12},
    {P_RVTYPE, 3}, {P_RVMIX, 42}, {P_RVDECAY, 28}, END};
/* Soft and dark, as a flugelhorn for ballads: the filter almost shut at rest, opening slowly; a room. */
static const fac_set_t F_FLUGEL[] = {{P_VOL, 41}, {P_BRLEV, 22}, {P_RES, 18}, {P_SED, 92}, {P_RVTYPE, 3},
    {P_RVMIX, 50}, {P_RVDECAY, 32}, END};
/* After EVI-NER's MELLOW BRASS: shut at rest, resonant, opening about 50x with breath; a dry hall. */
static const fac_set_t F_MELLOW_BRASS[] = {{P_VOL, 39}, {P_BRLEV, 24}, {P_RES, 62}, {P_SED, 92}, {P_RVMIX, 46},
    {P_RVDECAY, 40}, END};
/* Easy Does It an octave darker: soft and round, still steady; a room. */
static const fac_set_t F_LAST_CALL[] = {{P_VOL, 47}, {P_BRLEV, 40}, {P_RES, 22}, {P_SED, 35}, {P_RVTYPE, 3},
    {P_RVMIX, 46}, {P_RVDECAY, 34}, END};
/* A square heavily filtered and a little resonant: a cup-muted trumpet in a room. */
static const fac_set_t F_MUTED_HORN[] = {{P_VOL, 28}, {P_BRLEV, 28}, {P_RES, 55}, {P_SED, 95}, {P_SW_SAW, 1},
    {P_RVTYPE, 3}, {P_RVMIX, 52}, {P_RVDECAY, 34}, END};
/* A bright, hollow guitar-synth style horn lead: the square, more loudness than filter, a ducked tape echo. */
static const fac_set_t F_SYNTH_HORN[] = {{P_VOL, 30}, {P_BRLEV, 58}, {P_RES, 28}, {P_SED, 45}, {P_SW_SAW, 1},
    {P_RVMIX, 52}, {P_DLMIX, 72}, {P_DLTIME, 330}, {P_DLFB, 25}, {P_DLDUCK, 40}, END};
/* A simple, warm lead for playing tunes: mostly loudness, a steady tone, a little resonance; a plate. */
static const fac_set_t F_EASY_DOES_IT[] = {{P_VOL, 47}, {P_RES, 28}, {P_SED, 35}, {P_RVTYPE, 2}, {P_RVMIX, 44},
    {P_RVDECAY, 34}, END};
/* Easy Does It brighter and plainer still: open at rest, very little resonance; a plate. */
static const fac_set_t F_BROAD_DAYLIGHT[] = {{P_VOL, 43}, {P_BRLEV, 62}, {P_RES, 20}, {P_SED, 30}, {P_RVTYPE, 2},
    {P_RVMIX, 44}, {P_RVDECAY, 34}, END};
/* Filter side with RES. well up: a vocal, whistling top on every swell. */
static const fac_set_t F_RESONANT[] = {{P_VOL, 33}, {P_BRLEV, 25}, {P_RES, 85}, {P_SED, 100}, END};
/* TM up: the pad moves the square's width as well as the pitch. Rock it for a wah. */
static const fac_set_t F_WAH_SQUARE[] = {{P_VOL, 29}, {P_BRLEV, 30}, {P_RES, 62}, {P_SED, 100}, {P_SW_TM, 1},
    {P_SW_SAW, 1}, {P_TMSENS, 80}, {P_RVMIX, 50}, END};
/* Easy Does It's steady response on the square: hollower, clarinet-like; a plate. */
static const fac_set_t F_HOLLOW_PROMISE[] = {{P_VOL, 30}, {P_RES, 24}, {P_SED, 35}, {P_SW_SAW, 1}, {P_RVTYPE, 2},
    {P_RVMIX, 44}, {P_RVDECAY, 34}, END};
/* The square's hollow, odd harmonics, loudness more than filter: clarinet-like. */
static const fac_set_t F_REED[] = {{P_VOL, 24}, {P_BRLEV, 46}, {P_RES, 15}, {P_SED, 58}, {P_SW_SAW, 1},
    {P_RVTYPE, 3}, {P_RVMIX, 52}, {P_RVDECAY, 30}, END};
/* Easy Does It's steady response on the narrow rectangle: reedier, near a soprano sax; a plate. */
static const fac_set_t F_SNAKE_CHARMER[] = {{P_VOL, 34}, {P_BRLEV, 46}, {P_RES, 24}, {P_SED, 35}, {P_SW_RECT, 1},
    {P_SW_SAW, 1}, {P_RVTYPE, 2}, {P_RVMIX, 44}, {P_RVDECAY, 34}, END};
/* An octave down: a round brass bass in a small room. */
static const fac_set_t F_BASS_HORN[] = {{P_VOL, 42}, {P_BRLEV, 45}, {P_RES, 25}, {P_SED, 70}, {P_TUNE, -12},
    {P_RVTYPE, 3}, {P_RVMIX, 45}, {P_RVDECAY, 25}, END};
/* Two octaves down, the amp side, dry: a deep, plain bass for lines. */
static const fac_set_t F_SUB_BASS[] = {{P_VOL, 29}, {P_BRLEV, 30}, {P_RES, 10}, {P_SED, 25}, {P_SW_SAW, 1},
    {P_TUNE, -24}, {P_RVMIX, 0}, END};

static const factory_t FACTORY[] = {
    {"First Sound", F_FIRST_SOUND},
    {"The Real Thing", F_THE_REAL_THING},
    {"Steiner Lead", F_STEINER_LEAD},
    {"Two of a Kind", F_TWO_OF_A_KIND},
    {"Pastorius", F_PASTORIUS},
    {"Growly Old Sax", F_GROWLY_OLD_SAX},
    {"Front Row Riot", F_FRONT_ROW_RIOT},
    {"Butter Horn", F_BUTTER_HORN},
    {"Velvet Sax", F_VELVET_SAX},
    {"Sax in Disguise", F_SAX_IN_DISGUISE},
    {"Bright Brass", F_BRIGHT_BRASS},
    {"Shimmer Horn", F_SHIMMER_HORN},
    {"Cloud Swell", F_CLOUD_SWELL},
    {"Dub Echo", F_DUB_ECHO},
    {"Slapback", F_SLAPBACK},
    {"Tape Echo", F_TAPE_ECHO},
    {"Push to Growl", F_PUSH_TO_GROWL},
    {"Growler", F_GROWLER},
    {"Soft Flute", F_SOFT_FLUTE},
    {"Nasal Reed", F_NASAL_REED},
    {"Tuba", F_TUBA},
    {"Flugel", F_FLUGEL},
    {"Mellow Brass", F_MELLOW_BRASS},
    {"Last Call", F_LAST_CALL},
    {"Muted Horn", F_MUTED_HORN},
    {"Synth Horn", F_SYNTH_HORN},
    {"Easy Does It", F_EASY_DOES_IT},
    {"Broad Daylight", F_BROAD_DAYLIGHT},
    {"Resonant", F_RESONANT},
    {"Wah Square", F_WAH_SQUARE},
    {"Hollow Promise", F_HOLLOW_PROMISE},
    {"Reed", F_REED},
    {"Snake Charmer", F_SNAKE_CHARMER},
    {"Bass Horn", F_BASS_HORN},
    {"Sub Bass", F_SUB_BASS},
};
#define NFACTORY ((int)(sizeof FACTORY / sizeof FACTORY[0]))
typedef char factory_fits[NFACTORY <= NPRESETS ? 1 : -1];

#undef END

/* a slot's factory sound: the init sound, and what its preset changes (past the factory ones: init) */
static void factory_sound(int slot, int16_t *par)
{
    const fac_set_t *s;
    int k;
    for (k = 0; k < P_NPARAMS; k++)
        par[k] = wa_param_info(k)->def;
    if (slot < 0 || slot >= NFACTORY)
        return;
    for (s = FACTORY[slot].set; s->k < P_NPARAMS; s++)
        par[s->k] = s->v;
}
