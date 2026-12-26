/* SPDX-License-Identifier: GPL-3.0-only */
/* The words a preset's name is made of, one list a knob; word 0 is none. Presets and preset codes keep the
 * words' numbers: add words at a list's end only (63 at most), and never move or remove one.
 * Part of project.c, and of host/preset_render.c. */
#define NAME_MAX 15                      /* a name longer than this isn't saved */
#define NAME_LONG 48                     /* room for the longest the lists make */
static const char *const WORDS1[] = {"", "a", "the", "my", "very", "too", "not", "big", "old", "pure", "almost", "barely", "mostly"};
static const char *const WORDS2[] = {"", "warm", "dark", "bright", "jazzy", "brassy", "velvet", "metallic", "nasal", "echoy", "roomy",
                                     "spacey", "retro", "modern", "golden", "rusty", "wobbly", "growly", "sleepy", "angry", "lazy",
                                     "spicy", "steinery", "crumary", "breckery"};
static const char *const WORDS3[] = {"", "horn", "brass", "flugel", "trumpet", "tuba", "sax", "reed", "flute", "oboe", "violin",
                                     "guitar", "lead", "synth", "bass", "kazoo", "duck", "goose"};
static const char *const WORDS4[] = {"", "in space", "on Mars", "at sea", "in church", "in a hall", "in Utah", "at 3 am", "in 1980",
                                     "from 2099", "underwater"};
#define NW(a) ((uint8_t)(sizeof a / sizeof a[0]))
static const struct { const char *const *w; uint8_t n; } WORDS[4] = {{WORDS1, NW(WORDS1)}, {WORDS2, NW(WORDS2)},
                                                                     {WORDS3, NW(WORDS3)}, {WORDS4, NW(WORDS4)}};
#undef NW

/* the name four words make, into t (NAME_LONG): capitals but for a, am and what starts a place, unless first. Its length. */
static int words_name(const uint8_t w[4], char *t)
{
    int i, n = 0;
    for (i = 0; i < 4; i++) {
        const char *s = w[i] < WORDS[i].n ? WORDS[i].w[w[i]] : "";
        int j;
        if (*s && n)
            t[n++] = ' ';
        for (j = 0; s[j]; j++) {
            int start = !j || s[j - 1] == ' ', small = (i == 3 && !j && s[0] != 'u') || (j && s[j] == 'a' && (s[j + 1] == ' ' || s[j + 1] == 'm'));
            t[n] = start && (!small || !n) && s[j] >= 'a' && s[j] <= 'z' ? (char)(s[j] - 32) : s[j];
            n++;
        }
    }
    t[n] = 0;
    return n;
}
