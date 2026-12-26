# Licensing

EVI for FM-1 is free software. As a whole, the source and the built firmware are under the GNU General Public License,
version 3 only (`GPL-3.0-only`, full text in `LICENSE`). Some files can also be used on their own under a more permissive
licence. Each file says which in its first line (`SPDX-License-Identifier`).

If you distribute this firmware, or firmware made from its GPL parts, you must give the people you give it to the complete
corresponding source under the same licence.

## This project's own work

| What | Licence |
| --- | --- |
| The EVI voice: `firmware/src/evi/evi.c`, `evi.h`. Its renderer (`host/evi_render.c`, `host/preset_render.c`), its tests (`tests/core/`), the preset tools (`tools/presets_*.py`, `tools/breath_take.py`) and the small C library for the browser build (`web/emu/libc/`). Copyright (c) 2026 Alessio Rocchi | MIT (`LICENSES/MIT.txt`) |
| The instrument layer: `firmware/src/evi/evi_app.c`, `evi_app.h`. Adapted from FM-1 Windsynth's `wind_app`. Copyright (C) 2026 Jeff Croft and Alessio Rocchi | MPL-2.0 (`LICENSES/MPL-2.0.txt`) |
| The pages and presets (`firmware/src/app/`, including `factory.inc`, `share.inc`, `words.inc`), `tools/preset_code.py`, the web pages (`web/site/`, `web/emu/index.html`), `tests/scenarios/` | GPL-3.0-only |
| The plugin and the Android app: `plugin/` except `plugin/virtual-fm1/` | GPL-3.0-only |

The built programs, `build/preset_render` included, combine these with GPL parts, so a program you distribute is under the GPL.

## What it is built on

| What | Origin | Licence |
| --- | --- | --- |
| Platform: `firmware/hal/`, `firmware/loader/`, `firmware/src/{libc,lcd,gfx,usb,storage,ota,midi_uart}.c`, `firmware/crt0.S`, `firmware/app.ld`, `tools/` (build, package, install, rescue, font), `web/fm1*.js` | [Felucca](https://github.com/hugelton/Felucca), Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments, as changed for [X0X](https://github.com/charlesvestal/fm1-x0x) and [FoMni](https://github.com/charlesvestal/fm1-fomni), and here | GPL-3.0-only |
| `firmware/src/app/{panel,plat_fm1,main_fm1}.c`, `firmware/src/main.c`, `host/windsynth_host.c`, `web/emu/`, the frame of `firmware/src/app/ui.c` and `project.c` | adapted from FoMni (itself from X0X and Felucca), by way of FM-1 Windsynth | GPL-3.0-only |
| `firmware/src/dsp/fastmath.h` | FoMni / X0X | GPL-3.0-only |
| Platform tests (`tests/host/{fastmath,encoder,uac,trs}_test.c`, `tests/{storage,ota,ldr}_test.c`, `tests/install_test.py`), the simulated FM-1 for the installer's tests (`tests/web/fake_fm1.mjs`) | FoMni / Felucca | GPL-3.0-only |
| The scenario runner in the simulator, parts of the UI's frame | [FiMba-1](https://github.com/jadamsowers/fm1-fimba), Adam Sowers | GPL-3.0-only |
| MIDI wind control and the effects: `firmware/src/wind/` | [FM-1 Windsynth](https://github.com/jcroft/fm1-windsynth), Copyright (C) 2026 Jeff Croft; the effects changed here (`docs/fm1-fx.patch` and later changes) | MPL-2.0 (`firmware/src/wind/LICENSE`, `LICENSES/MPL-2.0.txt`) |
| The tool that gives each plugin instance its own state, the sample-rate converter (`plugin/virtual-fm1/`), and the Android project (`plugin/android/`), changed here | [Virtual FM-1](https://github.com/jbschooley/Virtual-FM-1), Copyright (C) 2026 Jacob Schooley | GPL-3.0-or-later |
| The web installer's page and its tests | FM-1 Windsynth, from FoMni and Felucca | GPL-3.0-only |

The MPL covers files, not whole programs: changes to those files stay under the MPL, and it allows combining them with GPL
code (section 3.3), as here.

## Third-party material

| What | Licence | Where |
| --- | --- | --- |
| Barlow Semi Condensed (The Barlow Project Authors), the screen's font | SIL OFL 1.1 | `assets/fonts/BarlowSemiCondensed-*.ttf`, `assets/fonts/Barlow-OFL.txt` |
| Terminus (Dimitar Toshkov Zhekov), an alternative font set | SIL OFL 1.1 | `assets/fonts/ter-u*.bdf`, `assets/fonts/Terminus-LICENSE.txt` |
| JieLi AC79 SDK: `uboot.boot`, `cfg_tool.bin`, `eq_cfg_hw.bin`, placed in every released `.fwsc` (contents unmodified; the last two are stored encrypted, as the whole app region is) | Apache-2.0 (`LICENSES/Apache-2.0.txt`) | not in this repository: <https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK> |
| The update loader in every released `.fwsc`, taken from FM-1 Windsynth 0.1.2's release. Its source is `firmware/loader/` and the files it includes | GPL-3.0-only | see BUILDING.md |
| JUCE 9, the framework of the plugin and the Android app. A built plugin or app is therefore also under the AGPL's terms | AGPL-3.0-only | not in this repository: <https://github.com/juce-framework/JUCE> |

## Names

Steiner, Crumar, EVI, M-VAVE, FM-1, Felucca and Hügelton Instruments are names of their respective owners. This is
independent firmware, not affiliated with, endorsed by or supported by any of them. It contains no code, samples or
graphics from the Steiner-Crumar EVI. The model was written from its owner's manual, public datasheets and listening.

## Radio

The firmware never enables the FM-1's Bluetooth or Wi-Fi radio.
