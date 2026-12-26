/* SPDX-License-Identifier: GPL-3.0-only */
/* A preset as text: "EVI2" and 72 letters (base 32: A-Z, 2-7), for the Share page's QR code, the emulator's box
 * and host/preset_render. 45 bytes: the four words of its name, 6 bits each (63, x, y: factory preset x * 64 + y);
 * then every setting a preset holds, in P_* order, each less its lowest value in as many bits as its range needs;
 * zeros; a CRC-16 of the rest. A setting added, moved or given another range makes it "EVI3"; an "EVI1" (before DBL LFO) reads in too.
 * Part of project.c, and of host/preset_render.c. */
#define SHARE_BYTES 45
#define SHARE_LEN 76

/* a sound from before DBL LFO: its depth on the new scale (0..100 %, was 0..48), and the triangle */
static void dbl_upgrade(int16_t *par)
{
    par[EVI_CAL_DBLDEPTH] = (int16_t)((par[EVI_CAL_DBLDEPTH] * 48 + 50) / 100);
    par[EVI_CAL_DBLWAVE] = 1;
}

static uint16_t share_crc(const uint8_t *p, int n)
{
    uint32_t c = 0xFFFFu;
    int i;
    while (n--)
        for (c ^= (uint32_t)*p++ << 8, i = 0; i < 8; i++)
            c = (c << 1 ^ (c & 0x8000u ? 0x1021u : 0u)) & 0xFFFFu;
    return (uint16_t)c;
}

/* what a setting counts from: its lowest value (DBL LFO from 0, once a value of its own: codes made then still read) */
static int share_lo(int k) { return k == EVI_CAL_DBLWAVE ? 0 : wa_param_info(k)->lo; }

static int share_bits(int k)
{
    const wa_param_t *p = wa_param_info(k);
    int n = 0;
    if (wa_param_global(k) || !wa_param_name(k) || !wa_param_name(k)[0])
        return 0;
    while (1 << n <= p->hi - share_lo(k))
        n++;
    return n;
}

static void share_put(uint8_t *b, int *at, uint32_t v, int n)
{
    while (n--) {
        b[*at >> 3] |= (uint8_t)((v >> n & 1u) << (7 - (*at & 7)));
        ++*at;
    }
}

static void share_make(const int16_t *par, const uint8_t w[4], char *t)      /* t: SHARE_LEN + 1 */
{
    uint8_t b[SHARE_BYTES + 1];
    int at = 0, k, i;
    memset(b, 0, sizeof b);
    for (i = 0; i < 4; i++)
        share_put(b, &at, w[i], 6);
    for (k = 0; k < P_NPARAMS; k++)
        share_put(b, &at, (uint32_t)(par[k] - share_lo(k)), share_bits(k));
#ifdef OM_HOST
    if (at > 8 * (SHARE_BYTES - 2)) {
        fprintf(stderr, "a preset takes %d bits: more than its code holds\n", at);
        abort();
    }
#endif
    i = share_crc(b, SHARE_BYTES - 2);
    b[SHARE_BYTES - 2] = (uint8_t)(i >> 8);
    b[SHARE_BYTES - 1] = (uint8_t)i;
    memcpy(t, "EVI2", 4);
    for (i = 0; i < SHARE_LEN - 4; i++) {
        int q = i * 5, v = ((b[q >> 3] << 8 | b[(q >> 3) + 1]) >> (11 - (q & 7))) & 31;
        t[4 + i] = (char)(v < 26 ? 'A' + v : '2' + v - 26);
    }
    t[SHARE_LEN] = 0;
}

#ifdef OM_HOST
/* text back into a preset's settings and words (the player's own settings are left): 0, or -1: not a whole code.
 * Spaces and line ends are skipped, small letters taken. */
static int share_read(const char *t, int16_t *par, uint8_t w[4])
{
    uint8_t b[SHARE_BYTES];
    int n = 0, at = 0, k, i, old = 0;
    memset(b, 0, sizeof b);
    for (; *t; t++) {
        char c = *t >= 'a' && *t <= 'z' ? (char)(*t - 32) : *t;
        int v = c >= 'A' && c <= 'Z' ? c - 'A' : c >= '2' && c <= '7' ? c - '2' + 26 : -1;
        if (c == ' ' || c == '\n' || c == '\r' || c == '\t')
            continue;
        if (n == 3 && c == '1')
            old = 1, c = '2';
        if (n < 4 ? c != "EVI2"[n] : v < 0 || n >= SHARE_LEN)
            return -1;
        if (n++ >= 4)
            share_put(b, &at, (uint32_t)v, 5);
    }
    if (n != SHARE_LEN || share_crc(b, SHARE_BYTES - 2) != (uint16_t)(b[SHARE_BYTES - 2] << 8 | b[SHARE_BYTES - 1]))
        return -1;
    for (at = 0, k = -4; k < P_NPARAMS; k++) {
        int bits = k < 0 ? 6 : old && k == EVI_CAL_DBLWAVE ? 0 : share_bits(k), v = 0;
        for (i = 0; i < bits; i++, at++)
            v = v << 1 | (b[at >> 3] >> (7 - (at & 7)) & 1);
        if (k < 0)
            w[k + 4] = (uint8_t)v;
        else if (bits) {
            const wa_param_t *p = wa_param_info(k);
            v += share_lo(k);
            par[k] = (int16_t)(v > p->hi ? p->hi : v < p->lo ? p->lo : v);
        }
    }
    if (old)
        dbl_upgrade(par);
    return 0;
}
#endif
