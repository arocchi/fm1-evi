#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# EVI host tests: the maths, the platform pieces kept from Felucca / X0X / FoMni / Windsynth, the EVI
# voice, and the whole firmware app in the simulator (tests/scenarios/*.scn), with screenshots and audio
# in build/scenarios/.
#   tests/run_tests.sh
set -u
cd "$(dirname "$0")/.."
CC="${CC:-cc}"
FAIL=0
OUT=build/host
mkdir -p "$OUT" build/scenarios
run() {
    name="$1"; shift
    if "$@" > "$OUT/$name.log" 2>&1; then
        echo "  ok   $name"
    else
        echo "  FAIL $name (see $OUT/$name.log)"
        grep 'FAIL' "$OUT/$name.log" | head -10 | sed 's/^/       /'
        tail -15 "$OUT/$name.log" | sed 's/^/       /'
        FAIL=1
    fi
}
run fastmath sh -c "$CC -O2 -ffp-contract=off -Wall -Wextra -Werror -o $OUT/fastmath_test tests/host/fastmath_test.c -lm && $OUT/fastmath_test"
run encoder sh -c "$CC -O2 -w -Ifirmware/hal -o $OUT/encoder_test tests/host/encoder_test.c && $OUT/encoder_test"
run uac sh -c "$CC -O2 -w -Ifirmware/src -Ifirmware/hal -o $OUT/uac_test tests/host/uac_test.c -lm && $OUT/uac_test"
run trs sh -c "$CC -O2 -w -Ifirmware/src -Ifirmware/hal -o $OUT/trs_test tests/host/trs_test.c && $OUT/trs_test"
run flash-ok sh -c "$CC -O2 -std=c99 -Wall -Wextra -Werror -Ifirmware/hal -o $OUT/flash_ok_test tests/host/flash_ok_test.c && $OUT/flash_ok_test"
# the EVI voice: tuning, silence without breath, S.E.D., resonance, the switches, TM, portamento; and the
# core alone with -fsanitize when there is one
run evi-core python3 tests/core/test_core.py
SAN="-fsanitize=address,undefined -fno-sanitize-recover=all"
if echo 'int main(void){return 0;}' | $CC $SAN -x c -o $OUT/san_probe - >/dev/null 2>&1; then
    run evi-core-sanitized sh -c "$CC -O1 -g -std=c99 $SAN -o $OUT/evi_render_san host/evi_render.c firmware/src/evi/evi.c && \
        $OUT/evi_render_san build/core/busy.mid $OUT/busy_san.wav res=1 dbl=1 tm=1 drive=4"
fi
# the voice builds freestanding, as on the device and in WebAssembly: no libm, no C library
run evi-freestanding $CC -std=c99 -Wall -Wextra -Werror -Wdouble-promotion -ffreestanding -fno-builtin -c \
    -o $OUT/evi_free.o firmware/src/evi/evi.c
# the effects (Windsynth's, with docs/fm1-fx.patch and later changes, as the EVI builds them): off is bit-exact, decay times,
# stereo, shimmer, echo times, Ping-pong, distortion, modulation, switching, the Mix as a send, the ducking;
# no libm; and the same with the sanitizers where the compiler has them
mkdir -p $OUT/wind
run wind-fx sh -c "$CC -O2 -ffp-contract=off -std=c99 -Wall -Wextra -Wdouble-promotion -Werror -Ifirmware/src \
    -c -o $OUT/wind/wind_fx.o firmware/src/wind/wind_fx.c && \
    $CC -O2 -ffp-contract=off -std=c99 -Wall -Wextra -Werror -Ifirmware/src -o $OUT/wind/wind_fx_test \
    tests/host/wind_fx_test.c $OUT/wind/wind_fx.o && $OUT/wind/wind_fx_test"
if echo 'int main(void){return 0;}' | $CC $SAN -x c -o $OUT/san_probe - >/dev/null 2>&1; then
    run wind-fx-sanitized sh -c "$CC -O1 -g -ffp-contract=off -std=c99 $SAN -Ifirmware/src -o $OUT/wind/wind_fx_san \
        tests/host/wind_fx_test.c firmware/src/wind/wind_fx.c && $OUT/wind/wind_fx_san"
fi
# the preset renderer (tools/presets_audition.py): the whole instrument on the host, a phrase into a WAV
run preset-render sh -c "$CC -O2 -std=c99 -Wall -Wextra -Werror -Ifirmware/src -o $OUT/preset_render host/preset_render.c \
    firmware/src/evi/evi_app.c firmware/src/evi/evi.c firmware/src/wind/wind_ctl.c firmware/src/wind/wind_fx.c && \
    printf '0.05 0x90 69 100\\n0.06 0xB0 2 90\\n1.0 0xB0 2 0\\n1.01 0x80 69 0\\n' > $OUT/pr.txt && \
    $OUT/preset_render $OUT/pr.txt $OUT/pr.wav P_RVMIX=70 P_DLMIX=60 && test \$(wc -c < $OUT/pr.wav) -gt 300000"
run wind-fx-freestanding $CC -std=c99 -Wall -Wextra -Werror -Wdouble-promotion -ffreestanding -fno-builtin -Ifirmware/src -c \
    -o $OUT/wind/wind_fx_free.o firmware/src/wind/wind_fx.c
run storage sh -c "$CC -O2 -o $OUT/storage_test tests/storage_test.c && $OUT/storage_test"
# the update path, against the firmware package (Felucca's tests; needs ./build.sh)
if [ -f build/windsynth.fwsc ]; then
    run ota-entry sh -c "$CC -o $OUT/ota_test tests/ota_test.c && $OUT/ota_test build/windsynth.fwsc"
    if [ -z "${AC79_SDK:-}" ]; then
        echo "  skip update-loader (needs AC79_SDK, as the build)"
    else
    run update-loader sh -c "head -c 100000 build/windsynth.bin > $OUT/old_app.bin && \
        python3 tools/fm1pkg_make.py $OUT/old_app.bin build/loader/ota.bin $OUT/old.fwsc >/dev/null && \
        $CC -o $OUT/ldr_test tests/ldr_test.c && $OUT/ldr_test $OUT/old.fwsc build/windsynth.fwsc"
    fi
    run installer python3 tests/install_test.py
    # the package taken apart and every CRC checked; against FoMni's own package when one is there
    # (build/fomni-ref: see BUILDING.md, "Before installing")
    REF=""
    [ -f build/fomni-ref/build/omni.fwsc ] && REF="--ref build/fomni-ref/build/omni.fwsc"
    run package sh -c "python3 tools/check_fwsc.py build/windsynth.fwsc --app build/windsynth.bin $REF"
else
    echo "  skip update-path tests (no build/windsynth.fwsc: run ./build.sh)"
fi
run host-build sh host/build_host.sh
# the browser build (Emscripten, or plain clang for wasm32 with web/emu/libc), in Node and in headless Chrome
if command -v node >/dev/null 2>&1; then
    run emu sh -c "sh web/emu/build.sh >/dev/null && node tests/host/emu_test.mjs build/emu/windsynth.wasm"
    CHROME="${CHROME:-/Applications/Google Chrome.app/Contents/MacOS/Google Chrome}"
    [ -x "$CHROME" ] || CHROME="$(command -v google-chrome || command -v chromium || true)"
    [ -n "$CHROME" ] || CHROME="$(node -e 'try{console.log(require("playwright").chromium.executablePath())}catch{}' 2>/dev/null)"
    if [ -n "$CHROME" ] && [ -x "$CHROME" ]; then
        run standalone node tests/host/standalone_test.mjs "$CHROME"
        # the project's page: its installer against a simulated FM-1
        run site sh web/site/build.sh
        [ -f build/windsynth.fwsc ] && run updater node tests/web/updater_test.mjs && run installer-page node tests/web/installer_page_test.mjs "$CHROME"
    else
        echo "  skip standalone (no Chrome)"
    fi
else
    echo "  skip emu, standalone (no node)"
fi
for s in tests/scenarios/*.scn; do
    n=$(basename "$s" .scn)
    mkdir -p "build/scenarios/$n"
    run "scenario-$n" build/host/windsynth_host "$s" "build/scenarios/$n"
done
[ $FAIL -eq 0 ] && echo "all tests passed" || echo "TESTS FAILED"
exit $FAIL
