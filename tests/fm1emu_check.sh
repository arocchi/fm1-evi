#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The real package in the FM-1 emulator (joakimeriksson/fm1-emu's headless runner, fm1-emu): boot it, send MIDI
# into the DIN jack (a note, breath on CC2), record the audio and a screen, and check that a note with no
# breath is silent and that breath makes it sound. Slow (the emulator interprets: about 20 s per second).
#   tests/fm1emu_check.sh FM1EMU PACKAGE.fwsc [OUTDIR]
set -eu
EMU="$1"; PKG="$2"; OUT="${3:-build/fm1emu}"
mkdir -p "$OUT/work"          # (the emulator writes its screens to work/)
# 1.5 s to boot; breath 0, note A3; breath swell to full and back; note off
KEYS="1500:midi:b00200,1520:midi:903940,1800:midi:b00240,2000:midi:b0027f,2600:midi:b00220,2800:midi:b00200,2900:midi:803900"
(cd "$OUT" && "$EMU" --fwsc "$OLDPWD/$PKG" --ms 3200 --keys "$KEYS" --wav run.wav --snap 2300 --quiet)
python3 - "$OUT/run.wav" <<'PY'
import sys, wave, numpy as np
w = wave.open(sys.argv[1]); sr = w.getframerate()
x = np.frombuffer(w.readframes(w.getnframes()), dtype="<i2").reshape(-1, w.getnchannels()) / 32768
pk = lambda a, b: float(np.abs(x[int(a * sr):int(b * sr)]).max())
# (the recording starts with the audio, about 0.25 s after the boot; after the note, the reverb's tail)
silent, full, after = pk(1.1, 1.35), pk(1.8, 2.3), pk(2.8, 2.95)
print("no breath %.4f, full breath %.3f, after %.4f" % (silent, full, after))
ok = silent < 1e-3 and full > 0.02 and after < 0.05 * full
print("ok" if ok else "FAIL"); sys.exit(0 if ok else 1)
PY
