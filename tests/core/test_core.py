# SPDX-License-Identifier: MIT
# Checks of the EVI voice core through the renderer: tuning, silence, S.E.D., resonance, the switch
# logic, portamento. Run: python3 tests/test_core.py  (builds build/evi_render first)
import os, subprocess, sys, math
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tests", "core"))
import midi  # noqa: E402

B = os.path.join(ROOT, "build", "core")
os.makedirs(B, exist_ok=True)
EXE = os.path.join(ROOT, "build", "evi_render")
SR = 44117.647
subprocess.check_call(["cc", "-O2", "-std=c99", "-Wall", "-Wextra", "-Werror", "-ffp-contract=off",
                       "-o", EXE, os.path.join(ROOT, "host/evi_render.c"), os.path.join(ROOT, "firmware/src/evi/evi.c")])

fails = 0


def check(name, ok, info=""):
    global fails
    print(("ok   " if ok else "FAIL ") + name + ("  (" + info + ")" if info else ""))
    if not ok:
        fails += 1


def render(name, events, *params, tail=0.3):
    mid = os.path.join(B, name + ".mid")
    wav = os.path.join(B, name + ".wav")
    csv = os.path.join(B, name + ".csv")
    midi.write(mid, events)
    subprocess.check_call([EXE, mid, wav, *params, "--csv", csv, "--tail", str(tail)])
    raw = open(wav, "rb").read()
    x = np.frombuffer(raw[44:], dtype="<f4")
    st = np.genfromtxt(csv, delimiter=",", names=True)
    return x, st


def held(n, breath, dur, extra=()):
    return [midi.note(0.0, n)] + [(0.0, (0xB0, 2, breath))] + list(extra) + [midi.note(dur, n, False),
                                                                              (dur, (0xB0, 2, 0))]


def freq(x):
    """frequency of a steady tone: FFT peak, refined with a parabola over log magnitudes"""
    w = np.hanning(len(x))
    m = np.abs(np.fft.rfft(x * w, 8 * len(x)))
    k = int(np.argmax(m[10:])) + 10
    a, b, c = np.log(m[k - 1:k + 2] + 1e-20)
    d = 0.5 * (a - c) / (a - 2 * b + c)
    return (k + d) * SR / (8 * len(x))


def harm(x, f0, h):
    w = np.hanning(len(x))
    m = np.abs(np.fft.rfft(x * w))
    k = int(round(h * f0 * len(x) / SR))
    return m[k - 3:k + 4].max()


OPEN = ["sed=1", "brlev=1", "res=0", "vol=0.6"]   # (over 0.6 VOL. has its extra range: it would clip here)

# 1. tuning: A4 is 440 Hz at the FM-1's rate, and TUNE / FINE / SCALE move it as they say
x, st = render("a4", held(69, 127, 1.5), *OPEN)
f = freq(x[int(0.5 * SR):int(1.4 * SR)])
check("A4 = 440 Hz", abs(1200 * math.log2(f / 440)) < 0.5, "%.3f Hz" % f)
x, _ = render("tune", held(69, 127, 1.5), *OPEN, "tune=12", "fine=-50")
f = freq(x[int(0.5 * SR):int(1.4 * SR)])
check("TUNE +12, fine -50 ct", abs(1200 * math.log2(f / 440) - 1150) < 0.5, "%.3f Hz" % f)
x, _ = render("scale", held(81, 127, 1.5), *OPEN, "scale=20")
f = freq(x[int(0.5 * SR):int(1.4 * SR)])
exp = 60 + (81 - 60) * (1 + 20 / 1200)
check("SCALE stretches from middle C", abs(1200 * math.log2(f / (440 * 2 ** ((exp - 69) / 12)))) < 0.5,
      "%.3f Hz" % f)

# 2. no breath, no sound: notes held, breath 0, whatever the knobs say
x, _ = render("nobreath", held(60, 0, 1.0), "sed=1", "brlev=1", "res=1", "vol=1")
check("silent without breath (filter wide open, RES. full)", np.abs(x).max() < 1e-6, "%.2g" % np.abs(x).max())
x, _ = render("zero", held(60, 3, 1.0), "brzero=0.5", *OPEN)
check("BREATH ZERO removes a little bleed-through", np.abs(x).max() < 1e-6, "%.2g" % np.abs(x).max())
x, _ = render("zero0", held(60, 3, 1.0), "brzero=0", *OPEN)
check("...which sounds with BREATH ZERO at 0", np.abs(x).max() > 1e-4, "%.2g" % np.abs(x).max())

# 3. S.E.D.: + the filter sweeps KF octaves with breath; - it sweeps FMIN of that, and the VCA follows breath
sw = [midi.note(0, 57)] + midi.breath_ramp(0, 2, 0, 127) + [midi.note(2.0, 57, False)]
_, plus = render("sed_plus", sw, "sed=1", "brlev=0.5")
_, minus = render("sed_minus", sw, "sed=0", "brlev=0.5")
top_p = math.log2(plus["cutoff"].max() / plus["cutoff"][plus["breath"] > 0].min())
top_m = math.log2(minus["cutoff"].max() / minus["cutoff"][minus["breath"] > 0].min())
check("S.E.D. +: breath sweeps the cutoff ~6 oct", 5.0 < top_p < 6.05, "%.2f oct" % top_p)
check("S.E.D. -: a small sweep (~1.5 oct)", 1.2 < top_m < 1.55, "%.2f oct" % top_m)
mid_b = np.argmin(np.abs(minus["breath"] - 0.5))
check("S.E.D. -: VCA follows breath", abs(minus["vca"][mid_b] - minus["breath"][mid_b]) < 0.02)
mid_b = np.argmin(np.abs(plus["breath"] - 0.5))
check("S.E.D. +: VCA already open at half breath", plus["vca"][mid_b] > 0.99)

# 4. BR. LEV.: + raises the resting cutoff (the manual's direction)
_, lo = render("lev_lo", held(57, 1, 0.5), "brlev=0.2", "brzero=0")
_, hi = render("lev_hi", held(57, 1, 0.5), "brlev=0.8", "brzero=0")
check("BR. LEV. + raises the cutoff", hi["cutoff"][5] > 30 * lo["cutoff"][5],
      "%.0f -> %.0f Hz" % (lo["cutoff"][5], hi["cutoff"][5]))

# 5. resonance: a peak at the cutoff; the passband drops as RES. rises (no make-up, as the datasheet's circuit)
def res_case(r):
    x, st = render("res%g" % r, held(45, 127, 1.5), "sed=0", "brlev=0.62", "fmin=0", "res=%g" % r, "vol=0.6")
    seg = x[int(0.5 * SR):int(1.4 * SR)]
    fc = st["cutoff"][int(0.9 * SR / 64)]
    return seg, fc
s0, fc = res_case(0)
s9, _ = res_case(0.9)
f0 = 440 * 2 ** ((45 - 69) / 12)
hn = round(fc / f0)
gain_fc = 20 * math.log2(harm(s9, f0, hn) / harm(s0, f0, hn)) / math.log2(10)
gain_lo = 20 * math.log2(harm(s9, f0, 1) / harm(s0, f0, 1)) / math.log2(10)
check("RES. 0.9: peak at the cutoff", gain_fc > 10, "%+.1f dB at %.0f Hz" % (gain_fc, fc))
check("RES. 0.9: the passband drops (uncompensated)", -14 < gain_lo < -6, "%+.1f dB" % gain_lo)
# self-oscillation, with the filter alone (the oscillator replaced by one impulse)
IMP = EXE + "_imp"
subprocess.check_call(["cc", "-O2", "-std=c99", "-DEVI_TEST_IMPULSE", "-ffp-contract=off", "-o", IMP,
                       os.path.join(ROOT, "host/evi_render.c"), os.path.join(ROOT, "firmware/src/evi/evi.c")])
for r, sustains in ((0.9, False), (0.96, True), (1.0, True)):
    mid = os.path.join(B, "imp.mid")
    midi.write(mid, held(45, 127, 2.0))
    wav, csv = os.path.join(B, "imp%g.wav" % r), os.path.join(B, "imp%g.csv" % r)
    subprocess.check_call([IMP, mid, wav, "sed=0", "brlev=0.6", "fmin=0", "res=%g" % r, "vol=0.6", "--csv", csv])
    x = np.frombuffer(open(wav, "rb").read()[44:], dtype="<f4")
    fc = np.genfromtxt(csv, delimiter=",", names=True)["cutoff"][int(1.5 * SR / 64)]
    seg = x[int(1.5 * SR):int(1.9 * SR)]
    rms = float(np.sqrt((seg ** 2).mean()))
    if sustains:
        f = freq(seg)
        check("RES. %g: self-oscillates near the cutoff" % r, rms > 0.1 and abs(math.log2(f / fc)) < 0.3,
              "%.0f Hz, cutoff %.0f, rms %.2f" % (f, fc, rms))
    else:
        check("RES. %g: rings, then dies away" % r, rms < 1e-4, "rms %.1g" % rms)

# 6. the switches (MANUAL): 3 down saw (even harmonics); 3 up square; 3 + 2 up rectangle; DBL both, PWM
def h2(*sw):
    x, st = render("sw" + "".join(s.replace("=", "") for s in sw), held(57, 127, 1.5), *OPEN, *sw)
    seg = x[int(0.5 * SR):int(1.4 * SR)]
    f0 = 220.0
    return harm(seg, f0, 2) / harm(seg, f0, 1), st
r_saw, _ = h2()
r_sq, _ = h2("saw=1")
r_rect, st_rect = h2("saw=1", "rect=1")
r_sq2, _ = h2("saw=0", "rect=1")
_, st_dbl = h2("dbl=1")
check("switch 3 down: sawtooth (2nd harmonic ~ -6 dB)", 0.4 < r_saw < 0.6, "%.2f" % r_saw)
check("switch 3 up: square (no 2nd harmonic)", r_sq < 0.02, "%.3f" % r_sq)
check("switches 3 + 2 up: rectangle (2nd harmonic back)", r_rect > 0.3, "%.2f" % r_rect)
check("switch 2 alone does nothing (still saw)", abs(r_sq2 - r_saw) < 0.01)
check("rectangle duty 0.25", abs(st_rect["duty"][-1] - 0.25) < 1e-3)
d = st_dbl["duty"]
check("DBL: the duty cycle moves on its own", d.max() - d.min() > 0.5, "%.2f..%.2f" % (d.min(), d.max()))

# DBL's LFO, A2 (110 Hz) through an open filter: each harmonic of saw + pulse is the saw's times 2 - exp(-i 2 pi n width)
def swing(*sw):
    x, st = render("dbl" + "".join(s.replace("=", "").replace(".", "") for s in sw), held(45, 127, 5.0), *OPEN, "dbl=1", "dblrate=1", *sw)
    r = [harm(x[int(t * SR):int((t + 0.1) * SR)], 110.0, 2) / harm(x[int(t * SR):int((t + 0.1) * SR)], 110.0, 1)
         for t in np.arange(1.0, 4.8, 0.05)]
    return 20 * math.log10(max(r) / min(r)), st["duty"][len(st["duty"]) // 5:-len(st["duty"]) // 10]
s_tri, d_tri = swing("dblwave=1"); s_saw, d_saw = swing("dblwave=2")
check("DBL TRI: they roll", s_tri > 4, "%.1f dB" % s_tri)
check("DBL SAW: they roll", s_saw > 4, "%.1f dB" % s_saw)
up = lambda d: float(np.mean(np.diff(d) > 0))
check("DBL TRI: the width goes back and forth", 0.35 < up(d_tri) < 0.65, "rising %.0f %% of the time" % (100 * up(d_tri)))
check("DBL SAW: the width goes one way", up(d_saw) > 0.98, "rising %.0f %% of the time" % (100 * up(d_saw)))
_, d_w = swing("dblwave=1", "dbldepth=1")
check("DBL DPTH 100 %: the width goes right round", d_w.min() < 0.03 and d_w.max() > 0.97, "%.2f..%.2f" % (d_w.min(), d_w.max()))
def turns(note, trk):
    _, st = render("trk%d%s" % (note, trk), held(note, 127, 6.0), *OPEN, "dbl=1", "dblrate=1", "dblwave=2", "dbltrack=%s" % trk)
    d = st["duty"]; d = d[int(len(d) * 1 / 6.5):int(len(d) * 5 / 6.5)]
    return int((np.diff(d) < -0.5).sum())
n0, n1, f1 = turns(60, 1), turns(72, 1), turns(72, 0)
check("DBL TRK 100 %: twice the rate an octave up; at 0 the same", abs(n1 - 2 * n0) <= 1 and abs(f1 - n0) <= 1, "%d, %d; %d" % (n0, n1, f1))

# 7. TM: bend moves the pitch by TM SENS x range; with the TM switch up it also moves the duty cycle
ev = held(57, 127, 1.0, [midi.bend(0.2, 1.0)])
_, st = render("tm", ev, *OPEN, "saw=1", "tm=1", "tmsens=1")
check("TM bends +2 st at full", abs(st["pitch"][-1] - 59) < 0.01, "%.3f" % st["pitch"][-1])
check("TM switch: duty 0.5 + 0.3", abs(st["duty"][-1] - 0.8) < 1e-3, "%.3f" % st["duty"][-1])
_, st = render("tmhp", ev, *OPEN, "tmhp=0.2", "tmsens=1")
check("change-sensitive TM returns to centre", abs(st["pitch"][-1] - 57) < 0.1, "%.3f" % st["pitch"][-1])

# 8. portamento: off, the pitch jumps; on (CC65), it glides with PORT's time
ev = [midi.note(0, 57), (0, (0xB0, 2, 100)), midi.note(0.5, 69), midi.note(0.5, 57, False),
      midi.note(1.5, 69, False), (1.5, (0xB0, 2, 0))]
_, off = render("port_off", ev)
_, on = render("port_on", [(0, (0xB0, 65, 127))] + ev, "port=0.5")
i = int(0.55 * SR / 64)
check("no portamento: jumps", abs(off["pitch"][i] - 69) < 1e-3)
check("portamento: glides", 58 < on["pitch"][i] < 68.5, "%.2f st 50 ms in" % on["pitch"][i])
_g = on["pitch"][(on["pitch"] > 57.6) & (on["pitch"] < 68.4)]
_d = np.diff(_g[:int(np.argmax(_g)) + 1])
check("portamento: linear, at a constant rate", len(_d) > 4 and _d.max() < 1.05 * _d.min(), "%.3f to %.3f st a block" % (_d.min(), _d.max()))

# 9. bounded output, no NaN, across a busy phrase with everything up
ev = [midi.note(0, 48)] + midi.breath_ramp(0, 1, 0, 127) + [midi.note(1.0, 72), midi.bend(1.2, -1),
      midi.bend(1.4, 1)] + midi.breath_ramp(1.5, 2.0, 127, 0) + [midi.note(2.0, 72, False), midi.note(2.0, 48, False)]
x, _ = render("busy", ev, "res=1", "vol=1", "out=2", "drive=4", "dbl=1", "tm=1")
check("output bounded, finite", np.isfinite(x).all() and np.abs(x).max() <= 1.0, "%.3f" % np.abs(x).max())

# 10. the knee: on at CC 25 to start; below it the breath fades in on a smoothstep, above it nothing changes
def held_breath(cc, *params):
    _, st = render("knee_%d_%d" % (cc, len(params)), held(60, cc, 0.6), "brzero=0", *params)
    return st["breath"][int(0.5 * SR / 64)]
t = 12 / 25
r = held_breath(12) / held_breath(12, "knee=0")
check("KNEE CC 25 by default: CC 12 softened", abs(r - t * t * (3 - 2 * t)) < 0.01, "x%.3f" % r)
check("...CC 40 untouched", abs(held_breath(40) - held_breath(40, "knee=0")) < 1e-6)
r = held_breath(40, "knee=%.6f" % (50 / 127)) / held_breath(40, "knee=0")
t = 40 / 50
check("KNEE reaches CC 50", abs(r - t * t * (3 - 2 * t)) < 0.01, "x%.3f" % r)

# 11. VOL.: up to 0.6 between linear and square; above, 12 dB more by the end
def at_vol(v):
    x, _ = render("vol%g" % v, held(60, 60, 0.8), "sed=0.5", "brlev=0.2", "vol=%g" % v)
    return np.sqrt(np.mean(x[int(0.4 * SR):int(0.7 * SR)] ** 2))
v3, v6, v10 = at_vol(0.3), at_vol(0.6), at_vol(1.0)
check("VOL. 0.6 over 0.3: +7.8 dB", abs(20 * np.log10(v6 / v3) - 7.82) < 0.3, "%.1f dB" % (20 * np.log10(v6 / v3)))
check("VOL. 1 over 0.6: +18.4 dB", abs(20 * np.log10(v10 / v6) - 18.4) < 0.4, "%.1f dB" % (20 * np.log10(v10 / v6)))

print("%d failed" % fails if fails else "all passed")
sys.exit(1 if fails else 0)
