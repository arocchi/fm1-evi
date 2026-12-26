/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* MIDI IN on the TRS jack (ported from Felucca 1.0's midi_uart.c): PH8 -> input channel 1 -> UART1
 * RX, 31250 baud, RX DMA into a 128-byte ring, polled from the TIMER5 ISR outside the render, the
 * same context as usb_poll. Channel messages and Clock / Start / Continue / Stop go into midi_in_q
 * beside USB's, as USB-MIDI packets (cable 0, CIN = status >> 4), so the engine cannot tell them
 * apart; other system messages and SysEx are ignored (no SysEx -> UBOOT from the jack).
 *
 * The bytes are read by what the ring holds, not by the UART's count (EVI, 2026-12): on real FM-1s the count now
 * and then leaves out a byte the DMA did write (found by keremimo for Felucca [Salt], and by jvitkauskas for
 * fm1-base; this is our own code after their descriptions). Going by the count, the parser is then a byte behind
 * for good: the last byte of every burst waits for the next message, so a note starts, or stops, only when
 * something else is sent. Here every free slot holds FD (an undefined real-time byte: nothing sends it), a slot
 * read is freed again, and the count only tells that the DMA lapped us. */
#include "../hal/fm1_uart.h"   /* registers; relative, so the host test finds it too */

#define UM_RING 128u
#define UM_FREE 0xFDu
static volatile uint8_t um_ring[UM_RING] __attribute__((aligned(16)));
static struct {
    uint32_t rd;
    uint32_t counted, missed;                      /* bytes the UART counted; those it left out, so far */
    uint32_t bytes, drops, msgs;
    uint8_t st, need, got, d0, sysex;
} um;

static int um_put(uint32_t pkt)                    /* into midi_in_q (usb.c): 0 = full */
{
    if (mi_w - mi_r >= MQ)
        return 0;
    midi_in_q[mi_w % MQ] = pkt;
    RING_PUBLISH();
    mi_w++;
    return 1;
}

static void uart_midi_init(void)                   /* before TIMER5 starts: PORTH read-modify-write */
{
    uint32_t i;
    for (i = 0; i < UM_RING; i++)
        um_ring[i] = UM_FREE;
    fm1_uart1_midi_init(um_ring, UM_RING);
}

static uint32_t um_len(uint32_t s) { return (s & 0xE0u) == 0xC0u ? 1u : 2u; }   /* Cx Dx: 1, else 2 */

static void um_byte(uint32_t b)
{
    if (b >= 0xF8u) {                              /* real time: any time, keeps running status */
        if (b == 0xF8u || b == 0xFAu || b == 0xFBu || b == 0xFCu) {
            if (um_put(0xFu | b << 8))
                um.msgs++;
            else
                um.drops++;
        }
        return;
    }
    if (b & 0x80u) {
        um.sysex = b == 0xF0u;
        um.st = b < 0xF0u ? (uint8_t)b : 0;        /* system common / SysEx end running status */
        um.need = (uint8_t)um_len(b);
        um.got = 0;
        return;
    }
    if (um.sysex || !um.st)
        return;
    if (um.need == 2u && !um.got) {
        um.d0 = (uint8_t)b;
        um.got = 1;
        return;
    }
    {
        uint32_t d1 = um.need == 2u ? um.d0 : b, d2 = um.need == 2u ? b : 0u;
        um.got = 0;
        if (um_put((um.st >> 4) | (uint32_t)um.st << 8 | d1 << 16 | d2 << 24))
            um.msgs++;
        else
            um.drops++;
    }
}

/* the next byte; 0: none yet. A free slot with a taken one just after it was written too (the DMA goes in order):
 * a stray FD from the line, passed over */
static int um_next(uint8_t *b)
{
    uint32_t k;
    for (k = 0; k < 4u; k++) {
        uint32_t at = (um.rd + k) & (UM_RING - 1u);
        uint8_t v = um_ring[at];
        if (v != UM_FREE) {
            um_ring[at] = UM_FREE;
            um.rd = (at + 1u) & (UM_RING - 1u);
            *b = v;
            return 1;
        }
    }
    return 0;
}

static void uart_midi_take(uint32_t n)             /* n: the UART's count since the last call */
{
    uint32_t got = 0;
    uint8_t b;
    um.counted += n;
    if (n > UM_RING) {                             /* the DMA lapped us: from the oldest left, wait for a new status */
        um.drops += n - UM_RING;
        um.bytes += n - UM_RING;
        um.rd = (um.rd + n) & (UM_RING - 1u);
        um.st = um.got = um.sysex = 0;
    }
    while (got < UM_RING && um_next(&b)) {
        um_byte(b);
        got++;
    }
    um.bytes += got;
    if (!got && !n) {                              /* the line is quiet: what is over was never counted */
        if (um.bytes > um.counted)
            um.missed += um.bytes - um.counted;
        um.counted = um.bytes;
    }
}

static void uart_midi_poll(void) { uart_midi_take(fm1_uart1_rx_take()); }   /* TIMER5, outside the render */
