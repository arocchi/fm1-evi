/* SPDX-License-Identifier: MIT */
/* A QR code, version 4-M (33 x 33), up to 90 characters of 0-9 A-Z $%*+-./: and space; one fixed mask. No tables.
 * Part of ui.c. */


#define QR_N 33
#define QR_D 64                            /* data codewords: 2 blocks of 32, 18 check each */
static uint8_t qr_m[QR_N][QR_N];                  /* bit 0 dark, bit 1 taken */
static uint8_t qr_mul(uint8_t a, uint8_t b)
{
    uint8_t r = 0;
    for (; b; b >>= 1, a = (uint8_t)(a << 1 ^ (a & 128 ? 0x1D : 0)))
        if (b & 1) r ^= a;
    return r;
}
static void qr_put(int y, int x, int v) { qr_m[y][x] = (uint8_t)(2 | v); }
static void qr_finder(int y, int x)
{
    int i, j;
    for (i = -1; i < 8; i++)
        for (j = -1; j < 8; j++)
            if (y + i >= 0 && y + i < QR_N && x + j >= 0 && x + j < QR_N) {
                int a = i < 3 ? 3 - i : i - 3, b = j < 3 ? 3 - j : j - 3, d = a > b ? a : b;
                qr_put(y + i, x + j, d != 2 && d != 4);
            }
}
static int qr_alnum(char c)
{
    static const char S[] = " $%*+-./:";
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
    int i;
    for (i = 0; i < 8 && S[i] != c; i++)
        ;
    return 36 + i;
}
static uint8_t qr_cw[100];
static int qr_nb;
static void qr_bits(uint32_t v, int n) { while (n--) { qr_cw[qr_nb >> 3] |= (uint8_t)((v >> n & 1) << (7 - (qr_nb & 7))); qr_nb++; } }
static const uint8_t *qr_make(const char *s)    /* QR_N x QR_N, bit 0: dark */
{
    int n = 0, i, j, k, y, x, up, b;
    uint8_t g[19] = {1}, out[100], r[2][18];
    while (s[n])
        n++;
    memset(qr_m, 0, sizeof qr_m); memset(qr_cw, 0, sizeof qr_cw); qr_nb = 0;
    qr_bits(2, 4); qr_bits((uint32_t)n, 9);
    for (i = 0; i + 1 < n; i += 2) qr_bits((uint32_t)(qr_alnum(s[i]) * 45 + qr_alnum(s[i + 1])), 11);
    if (i < n) qr_bits((uint32_t)qr_alnum(s[i]), 6);
    qr_nb = qr_nb + 4 > QR_D * 8 ? QR_D * 8 : qr_nb + 4;
    for (i = (qr_nb + 7) >> 3, k = 0; i < QR_D; i++, k ^= 1) qr_cw[i] = k ? 0x11 : 0xEC;
    for (i = 0, b = 1; i < 18; i++, b = qr_mul((uint8_t)b, 2))   /* the generator, 18 roots */
        for (j = i + 1; j > 0; j--) g[j] = (uint8_t)(qr_mul(g[j], 1) ^ qr_mul(g[j - 1], (uint8_t)b));
    for (k = 0; k < 2; k++) {
        memset(r[k], 0, 18);
        for (i = 0; i < 32; i++) {
            uint8_t f = qr_cw[k * 32 + i] ^ r[k][0];
            for (j = 0; j < 17; j++) r[k][j] = r[k][j + 1];
            r[k][17] = 0;
            for (j = 0; j < 18; j++) r[k][j] ^= qr_mul(g[j + 1], f);
        }
    }
    for (i = 0; i < 100; i++) out[i] = i < 64 ? qr_cw[(i & 1) * 32 + (i >> 1)] : r[i & 1][(i - 64) >> 1];
    qr_finder(0, 0); qr_finder(0, QR_N - 7); qr_finder(QR_N - 7, 0);
    for (i = -2; i <= 2; i++) for (j = -2; j <= 2; j++) qr_put(26 + i, 26 + j, (i == 2 || i == -2 || j == 2 || j == -2) || (!i && !j));
    for (i = 8; i < QR_N - 8; i++) { qr_put(6, i, !(i & 1)); qr_put(i, 6, !(i & 1)); }
    {   /* format: level M, mask 0: 101010000010010 */
        uint32_t f = 0x5412;
        for (i = 0; i < 15; i++) {
            int v = (int)(f >> i & 1);
            if (i < 6) qr_put(i, 8, v); else if (i < 8) qr_put(i + 1, 8, v); else qr_put(QR_N - 15 + i, 8, v);
            if (i < 8) qr_put(8, QR_N - 1 - i, v); else if (i < 9) qr_put(8, 7, v); else qr_put(8, 14 - i, v);
        }
        qr_put(QR_N - 8, 8, 1);
    }
    for (x = QR_N - 1, up = 1, k = 0; x > 0; x -= 2, up ^= 1) {
        if (x == 6) x--;
        for (i = 0; i < QR_N; i++)
            for (j = 0; j < 2; j++) {
                y = up ? QR_N - 1 - i : i;
                if (qr_m[y][x - j] & 2) continue;
                b = k < 800 ? out[k >> 3] >> (7 - (k & 7)) & 1 : 0; k++;
                qr_m[y][x - j] = (uint8_t)(b ^ !((y + x - j) & 1));
            }
    }
    return &qr_m[0][0];
}
