#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Alessio Rocchi
"""Measure a recorded take (the browser page's Record MIDI) under different breath settings.

  tools/breath_take.py TAKE.mid ["label: id=value ..."] ...

Each quoted argument is a variant: a label, a colon, then settings that override the ones the take was
recorded with (its text event). The take as recorded always comes first. For each variant:

  wobble   how loud the VCA's rise and fall within 50 ms windows is while a note is held on a soft breath
           (CC 1-15), median and worst, in dB below full gain: lower is quieter. About -60 dB and lower is hard
           to hear under the note; -40 dB is plainly audible.
  lag      how much later the VCA reaches half its level after each note-on than the same settings with no
           smoothing, ms (median over the take's attacks): the smoothing's cost on attacks
  cuts     how often the sound falls to silence while the player is still blowing (the dead zone, or the
           controller's note flicker)

Example:
  tools/breath_take.py evi-take.mid "zero 0: brzero=0" "release 60: release=0.06" "slew 20: brslew=20"
"""
import os
import subprocess
import sys
import tempfile

import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXE = os.path.join(ROOT, "build", "evi_render")


def build():
    src = [os.path.join(ROOT, "host", "evi_render.c"), os.path.join(ROOT, "firmware", "src", "evi", "evi.c")]
    if not os.path.exists(EXE) or any(os.path.getmtime(s) > os.path.getmtime(EXE) for s in src):
        os.makedirs(os.path.dirname(EXE), exist_ok=True)
        subprocess.check_call(["cc", "-O2", "-std=c99", "-ffp-contract=off", "-o", EXE, *src])


def take_settings(path):
    """the id=value settings in the take's first text event (b'EVI id=value ...'), and its note-on times"""
    b = open(path, "rb").read()
    i = b.find(b"\xff\x01")
    if i < 0:
        return {}
    k, n = i + 2, 0
    while True:
        c = b[k]
        k += 1
        n = n << 7 | (c & 127)
        if c < 128:
            break
    words = b[k:k + n].decode(errors="replace").split()
    return dict(w.split("=", 1) for w in words if "=" in w)


def render(path, settings, tmp, name):
    wav, csv = os.path.join(tmp, name + ".wav"), os.path.join(tmp, name + ".csv")
    subprocess.check_call([EXE, path, wav, *("%s=%s" % kv for kv in settings.items()), "--csv", csv],
                          stdout=subprocess.DEVNULL)
    return np.genfromtxt(csv, delimiter=",", names=True)


def measure(st, ref):
    t, vca, br = st["t"], st["vca"], st["breath"]
    db = 20 * np.log10(np.maximum(vca, 1e-5))
    raw, gate = ref["raw"], ref["gate"] > 0.5
    soft = gate & (raw > 0.5 / 127) & (raw < 0.12)               # a held note, breath CC 1..15
    w = 34                                                      # 34 blocks of 64 frames: 50 ms
    # how loud the wobble is: the gain's rise and fall within each 50 ms window, in dB below full gain (the
    # level a loud note plays at); -60 dB and lower is hard to hear under the note
    swings = [20 * np.log10(max(vca[i:i + w].max() - vca[i:i + w].min(), 1e-6)) for i in range(0, len(db) - w, w)
              if soft[i:i + w].all()]
    # attacks: a note starting (the gate opening) with breath behind it
    on = np.flatnonzero(gate[1:] & ~gate[:-1]) + 1
    lags = []
    for i in on:
        j = min(len(t) - 1, i + 100)                            # the level ~145 ms in
        half = 0.5 * ref["vca"][j]
        if half < 1e-3:
            continue
        a = np.argmax(ref["vca"][i:j] >= half)
        b = np.argmax(vca[i:j] >= half) if (vca[i:j] >= half).any() else j - i
        lags.append((b - a) * (t[1] - t[0]) * 1000.0)
    blow = raw > 0.5 / 127                                      # the player is blowing
    cuts = int(np.sum((vca[1:] < 1e-4) & (vca[:-1] >= 1e-4) & blow[1:]))
    return (np.median(swings) if swings else float("nan"), max(swings) if swings else float("nan"),
            np.median(lags) if lags else float("nan"), len(lags), cuts, len(swings))


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    build()
    path = sys.argv[1]
    base = take_settings(path)
    variants = [("as recorded", {})]
    for v in sys.argv[2:]:
        label, _, rest = v.partition(":")
        variants.append((label.strip(), dict(w.split("=", 1) for w in rest.split())))
    with tempfile.TemporaryDirectory() as tmp:
        print("%-22s %26s %10s %6s" % ("", "wobble dB re full (med/worst)", "lag", "cuts"))
        for i, (label, over) in enumerate(variants):
            st = render(path, {**base, **over}, tmp, "v%d" % i)
            ref = render(path, {**base, **over, "brslew": "0.5", "release": "0"}, tmp, "r%d" % i)   # no smoothing
            med, worst, lag, n, cuts, nsoft = measure(st, ref)
            print("%-22s %13.1f / %5.1f dB %7.1f ms %6d" % (label, med, worst, lag, cuts))
        print("(%d soft 50 ms windows, %d attacks)" % (nsoft, n))
    return 0


if __name__ == "__main__":
    sys.exit(main())
