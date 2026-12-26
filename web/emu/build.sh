#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# EVI in the browser: the host simulator (the whole FM-1 app) compiled to WebAssembly, plus its page.
#   web/emu/build.sh  ->  build/emu/{index.html, worklet.js, windsynth.wasm} and build/emu/EVI.html (one file)
# With Emscripten (emcc) when it is there, as Windsynth builds it; otherwise with plain clang for wasm32 and the
# small C library in web/emu/libc (no SDK to install). Same sources and flags as host/build_host.sh.
set -e
cd "$(dirname "$0")/../.."
PY="${PYTHON:-python3}"
mkdir -p build/gen build/emu
[ -f build/gen/felucca_font.h ] || "$PY" tools/gen_font.py build/gen/felucca_font.h >/dev/null
SRC="web/emu/windsynth_web.c firmware/src/wind/wind_ctl.c firmware/src/wind/wind_fx.c firmware/src/evi/evi_app.c firmware/src/evi/evi.c"
DEFS="-DOM_HOST -DOM_WEB -DOM_VERSION=\"$(printf %s "${OM_VERSION:-DEV}" | tr a-z A-Z)\" -Ifirmware/src -Ibuild/gen"
WARN="-Wall -Wno-unused-function -Wno-unused-parameter -Wno-unused-variable"
if command -v emcc >/dev/null 2>&1 && [ -z "${EVI_CLANG:-}" ]; then
    emcc -O2 -ffp-contract=off -std=gnu99 $WARN $DEFS \
        --no-entry -sSTANDALONE_WASM -sSTACK_SIZE=1048576 -sINITIAL_MEMORY=33554432 -sFILESYSTEM=0 \
        -o build/emu/windsynth.wasm $SRC
else
    CLANG="${CLANG:-clang}"
    $CLANG --target=wasm32 -O2 -ffp-contract=off -std=gnu99 -ffreestanding -nostdlib -nostdinc \
        -isystem "$($CLANG -print-resource-dir)/include" -isystem web/emu/libc/include $WARN $DEFS \
        -Wl,--no-entry -Wl,--export-dynamic -Wl,--export=__heap_base -Wl,-z,stack-size=1048576 \
        -Wl,--initial-memory=33554432 -Wl,--gc-sections \
        -o build/emu/windsynth.wasm $SRC web/emu/libc/libc.c
fi
cp web/emu/worklet.js build/emu/
cp web/emu/index.html build/emu/index.html
echo "emu: build/emu ($(wc -c < build/emu/windsynth.wasm) B wasm)"
"$PY" web/emu/make_standalone.py build/emu build/emu/EVI.html
