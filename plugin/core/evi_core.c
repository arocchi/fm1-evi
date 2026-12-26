/* SPDX-License-Identifier: GPL-3.0-only */
/* See evi_core.h. One unit: the host simulator (host/windsynth_host.c: the whole app against a simulated FM-1) and
 * the instrument, every writable variable marked by the pragma below, which plugin/virtual-fm1/fel_state.py moves
 * into a block per instance. So: no writable variable outside the pragma, no malloc, and Clang only. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "evi_core.h"

#if !defined(__clang__) || !defined(FEL_BSS_SECTION)
#error "built with Clang through fel_state_build.py (plugin/CMakeLists.txt)"
#endif
#define EVP_PRAGMA(x) _Pragma(#x)
#define EVP_SECTIONS(b, d) EVP_PRAGMA(clang section bss = b data = d)
EVP_SECTIONS(FEL_BSS_SECTION, FEL_DATA_SECTION)

#define OM_PLUGIN 1
#include "../../host/windsynth_host.c"
#include "../../firmware/src/evi/evi.c"
#include "../../firmware/src/evi/evi_app.c"
#include "../../firmware/src/wind/wind_ctl.c"
#include "../../firmware/src/wind/wind_fx.c"

typedef char evp_same_block[EVP_BLOCK == WA_BLOCK ? 1 : -1];
typedef char evp_same_panel[EVP_NBUTTON == NB && EVP_NKEY == NKEYS && EVP_NKNOB == NE ? 1 : -1];

int evp_midi(uint32_t st, uint32_t d1, uint32_t d2)
{
    if (mi_w - mi_r >= MQ)
        return 0;
    min_q[mi_w++ % MQ] = st >> 4 | (st & 0xFFu) << 8 | (d1 & 0x7Fu) << 16 | (d2 & 0x7Fu) << 24;
    return 1;
}
void evp_render(int32_t *stereo) { wa_render(stereo, EVP_BLOCK, 4096u, plat_midi_in); }

void evp_boot(int animate)
{
    boot();
    if (animate)
        ui_boot();
}
void evp_tick(uint32_t ms)
{
    now_ms += ms;
    ui_frame();
}
/* a press or a turn is taken at once, so a tap shorter than a screen frame is not lost */
void evp_button(uint32_t b, int down)
{
    if (b >= NB)
        return;
    held_btn = down ? held_btn | 1u << b : held_btn & ~(1u << b);
    ui_input_only();
}
void evp_key(uint32_t k, int down)
{
    if (k >= NKEYS)
        return;
    held_keys = down ? held_keys | 1u << k : held_keys & ~(1u << k);
    ui_input_only();
}
void evp_knob(uint32_t k, int32_t steps)
{
    if (k >= NE)
        return;
    enc_acc[k] += steps;
    ui_input_only();
}
const uint16_t *evp_screen(void) { return fb; }
void evp_lights(uint32_t *b, uint32_t *k, uint32_t *d)
{
    *b = lit_btn;
    *k = lit_keys;
    *d = dim_keys;
}

uint32_t evp_nobjects(void) { return OBJ_NOBJ; }
uint32_t evp_object_max(void) { return PLAT_STORE_MAX; }
void evp_flush(void)
{
    if (ui_dirty())
        project_save();
}
int evp_object_get(uint32_t id, uint8_t *dst)
{
    if (id >= OBJ_NOBJ || !store_have[id])
        return -1;
    memcpy(dst, store[id], (size_t)store_len[id]);
    return store_len[id];
}
void evp_object_put(uint32_t id, const uint8_t *src, int n)
{
    if (id >= OBJ_NOBJ)
        return;
    store_have[id] = n >= 0;
    store_len[id] = n < 0 ? 0 : n > (int)PLAT_STORE_MAX ? (int)PLAT_STORE_MAX : n;
    if (n > 0)
        memcpy(store[id], src, (size_t)store_len[id]);
}
