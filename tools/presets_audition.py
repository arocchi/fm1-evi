# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Alessio Rocchi
"""Render presets through the whole instrument (build/preset_render) playing one EVI-style phrase, measure
each one's loudness (ITU-R BS.1770 K-weighted, gated) and peak, and set VOL so they all play about as loud
as the first. Prints the table, writes the WAVs and a presets.json the factory table is made from.

  python3 tools/presets_audition.py OUTDIR [--only NAME ...] [--no-level]

The phrase (10 s, then 3.5 s for the tails): a swell on A4 whose vibrato comes in from the TM pad, a legato
line, tongued staccato, and a crescendo from D4 up to D5 and down to nothing. Glide presets hold the
portamento button (CC65) as the player would press PLAY."""
import json, math, os, subprocess, sys
import numpy as np
from scipy.signal import lfilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXE = os.path.join(ROOT, "build", "preset_render")
SR = 44118

# ------------------------------------------------------------------ the presets
# The panel only, as the Crumar's synth box and instrument hold it (and the model's DRIVE), plus the effects. Waves: saw (all down),
# square (SAW up), rect (SAW and RECT up), dbl (DBL up). What a preset leaves out is the init sound's.
WAVE = {"saw": {}, "square": {"P_SW_SAW": 1}, "rect": {"P_SW_SAW": 1, "P_SW_RECT": 1}, "dbl": {"P_SW_DBL": 1}}
HALL, PLATE, ROOM, CLOUD, SHIMMER = ({"P_RVTYPE": t} for t in (1, 2, 3, 0, 4))


CAL = ("kf", "fmin", "fsvca", "vcalaw", "rest", "asym", "dblwave", "dblrate", "dbldepth")   # the model's


def P(name, wave, about, **kw):
    s = dict(WAVE[wave])
    vol = kw.pop("fixed_vol", None)     # VOL set by ear, not levelled
    for k, v in kw.items():
        if isinstance(v, dict):
            s.update(v)
        else:
            s[("EVI_CAL_" if k in CAL else "P_") + k.upper()] = v
    if vol is not None:
        return {"name": name, "about": about, "set": dict(s, P_VOL=vol), "glide": "P_PORT" in s, "vol": vol}
    return {"name": name, "about": about, "set": s, "glide": "P_PORT" in s}


PRESETS = [        # similar sounds together, the most interesting first (ordered by ear)
    P("First Sound", "saw", "The owner's manual's first sound: every knob at 12, every switch down."),
    P("The Real Thing", "saw", "Fitted to a recording of a Crumar EVI: a plain saw, a little resonance, rounder when soft; its long echo.",
      sed=30, brlev=55, res=20, port=54, rvmix=40, rvdecay=34, dlmix=62, dltime=770, dlfb=35),
    P("Steiner Lead", "dbl", "DBL's rolling saw and rectangle, filter side, a tape echo under a hall: the classic lead.",
      sed=82, brlev=44, res=35, rvmix=52, dlmix=74, dltime=380, dlfb=35, dlduck=30),
    P("Two of a Kind", "dbl", "Easy Does It's steady response on DBL: the rolling pulse under the saw, a gentle chorus; a plate.",
      sed=35, brlev=48, res=24, rv=PLATE, rvmix=44, rvdecay=34),
    P("Pastorius", "dbl", "A fretless bass after Jaco Pastorius: DBL two octaves down, rolling slowly; PLAY for the slides; a plate.",
      tune=-24, brlev=34, res=22, sed=40, dblrate=245, m1src=3, m1dst=7, m1amt=100, port=46, rv=PLATE, rvmix=42, rvdecay=28),
    P("Growly Old Sax", "rect", "Growls low, and high up (A5, say) hard breath drops it to the octave below.",
      sed=0, brlev=45, res=83, drive=306, kf=258, fmin=273, fsvca=341, vcalaw=12, rest=53, asym=191,
      rv=PLATE, rvmix=52, rvdecay=34, dlmix=52, fixed_vol=43),
    P("Front Row Riot", "saw", "Darker than Bright Brass, and it breaks into the octave below on hard high notes, D#5 to G5.",
      sed=0, brlev=52, res=73, drive=370, rv=ROOM, rvmix=50, rvdecay=24),
    P("Butter Horn", "saw", "Rounder than Velvet Sax: mostly fundamental, opening a little with breath; a darker room.",
      sed=20, brlev=48, res=0, rv=ROOM, rvmix=56, rvdecay=28, rvtone=45),
    P("Velvet Sax", "saw", "Sax in Disguise without the nasal edge: no resonance, a stronger fundamental; a darker room.",
      sed=0, brlev=62, res=0, brslew=293, rv=ROOM, rvmix=54, rvdecay=26, rvtone=45),
    P("Sax in Disguise", "saw", "After a live lead, warm and sax-like: breath moves the loudness, the tone stays mid-bright; a room.",
      sed=0, brlev=65, res=20, rv=ROOM, rvmix=50, rvdecay=26),
    P("Bright Brass", "saw", "After a live solo (Winelight): open and cutting, from round at soft breath to blazing at full; a short room.",
      sed=30, brlev=70, res=15, rv=ROOM, rvmix=50, rvdecay=24),
    P("Shimmer Horn", "square", "The square into the shimmer reverb, more of it the harder you blow: the tail climbs an octave at a time.",
      sed=75, brlev=40, res=25, rv=SHIMMER, rvmix=64, rvdecay=60, rvshim=55, rvbrth=50),
    P("Cloud Swell", "square", "A dark square into Cloud's moving tail: swells that bloom and drift.",
      sed=100, brlev=18, res=30, rv=CLOUD, rvmix=72, rvdecay=70, rvmod=40),
    P("Dub Echo", "rect", "Long tape repeats that keep coming back, darker each time.",
      sed=90, brlev=30, res=50, rv=ROOM, rvmix=45, dlmix=85, dltime=600, dlfb=62, dlduck=20),
    P("Slapback", "saw", "One quick clean repeat, a small room: tight and present.",
      sed=50, brlev=60, res=20, rv=ROOM, rvmix=50, rvdecay=25, dlmode=1, dlmix=82, dltime=110, dlfb=8),
    P("Tape Echo", "saw", "A tape echo that steps back while you play (DUCK) and sings in the gaps.",
      sed=75, brlev=45, res=30, rvmix=48, dlmix=82, dltime=350, dlfb=45, dlduck=35),
    P("Push to Growl", "saw", "The same growl kept for hard breath on low notes: BR. LEV. low, clean until pushed.",
      sed=40, brlev=15, res=88, drive=305, fixed_vol=65),
    P("Growler", "rect", "A growl: DRIVE and RES. high, so the filter answers every second period; low notes, from soft breath.",
      sed=0, brlev=45, res=84, drive=305, fixed_vol=46),
    P("Soft Flute", "square", "A square with the filter nearly closed at rest: breathy, flute-soft, lots of hall.",
      sed=100, brlev=12, res=5, tmsens=40, rvmix=60, rvdecay=50, m1src=3, m1dst=0, m1amt=30, fixed_vol=65),
    P("Nasal Reed", "rect", "The narrow rectangle, filtered and resonant: oboe and double reed.",
      sed=85, brlev=40, res=45, rv=PLATE, rvmix=50, rvdecay=36),
    P("Tuba", "saw", "An octave down, the filter side, dark at rest: a soft, blown low brass.",
      tune=-12, sed=90, brlev=22, res=15, rv=ROOM, rvmix=42, rvdecay=28),
    P("Flugel", "saw", "Soft and dark, as a flugelhorn for ballads: the filter almost shut at rest, opening slowly; a room.",
      sed=92, brlev=22, res=18, rv=ROOM, rvmix=50, rvdecay=32),
    P("Mellow Brass", "saw", "After EVI-NER's MELLOW BRASS: shut at rest, resonant, opening about 50x with breath; a dry hall.",
      sed=92, brlev=24, res=62, rvmix=46, rvdecay=40),
    P("Last Call", "saw", "Easy Does It an octave darker: soft and round, still steady; a room.",
      sed=35, brlev=40, res=22, rv=ROOM, rvmix=46, rvdecay=34),
    P("Muted Horn", "square", "A square heavily filtered and a little resonant: a cup-muted trumpet in a room.",
      sed=95, brlev=28, res=55, rv=ROOM, rvmix=52, rvdecay=34),
    P("Synth Horn", "square", "A bright, hollow guitar-synth style horn lead: the square, more loudness than filter, a ducked tape echo.",
      sed=45, brlev=58, res=28, rvmix=52, dlmix=72, dltime=330, dlfb=25, dlduck=40),
    P("Easy Does It", "saw", "A simple, warm lead for playing tunes: mostly loudness, a steady tone, a little resonance; a plate.",
      sed=35, brlev=50, res=28, rv=PLATE, rvmix=44, rvdecay=34),
    P("Broad Daylight", "saw", "Easy Does It brighter and plainer still: open at rest, very little resonance; a plate.",
      sed=30, brlev=62, res=20, rv=PLATE, rvmix=44, rvdecay=34),
    P("Resonant", "saw", "Filter side with RES. well up: a vocal, whistling top on every swell.",
      sed=100, brlev=25, res=85),
    P("Wah Square", "square", "TM up: the pad moves the square's width as well as the pitch. Rock it for a wah.",
      sed=100, brlev=30, res=62, sw_tm=1, tmsens=80, rvmix=50),
    P("Hollow Promise", "square", "Easy Does It's steady response on the square: hollower, clarinet-like; a plate.",
      sed=35, brlev=50, res=24, rv=PLATE, rvmix=44, rvdecay=34),
    P("Reed", "square", "The square's hollow, odd harmonics, loudness more than filter: clarinet-like.",
      sed=58, brlev=46, res=15, rv=ROOM, rvmix=52, rvdecay=30),
    P("Snake Charmer", "rect", "Easy Does It's steady response on the narrow rectangle: reedier, near a soprano sax; a plate.",
      sed=35, brlev=46, res=24, rv=PLATE, rvmix=44, rvdecay=34),
    P("Bass Horn", "saw", "An octave down: a round brass bass in a small room.",
      tune=-12, sed=70, brlev=45, res=25, rv=ROOM, rvmix=45, rvdecay=25),
    P("Sub Bass", "square", "Two octaves down, the amp side, dry: a deep, plain bass for lines.",
      tune=-24, sed=25, brlev=30, res=10, rvmix=0),
]


# ------------------------------------------------------------------ the phrase
def phrase(glide):
    ev = []
    if glide:
        ev.append((0.0, 0xB0, 65, 127))              # the portamento button, held
    def cc(t, v): ev.append((t, 0xB0, 2, max(0, min(127, int(round(v))))))
    def on(t, n): ev.append((t, 0x90, n, 100))
    def off(t, n): ev.append((t, 0x80, n, 0))
    def bend(t, x): v = 8192 + int(x * 8191); ev.append((t, 0xE0, v & 127, v >> 7))
    # 1. a swell on A4, vibrato coming in from the pad
    on(0.05, 69)
    t = 0.05
    while t < 2.3:
        u = (t - 0.05) / 2.25
        cc(t, 105 * math.sin(math.pi * min(u, 1) * 0.5) ** 1.3 if u < 0.6 else 105 - 45 * (u - 0.6) / 0.4)
        depth = max(0.0, (u - 0.35) / 0.65) * 0.06
        bend(t, depth * math.sin(2 * math.pi * 5.4 * (t - 0.05)))
        t += 0.005
    bend(2.3, 0)
    cc(2.32, 0); off(2.33, 69)
    # 2. a legato line, breathed as one phrase
    line = [(2.6, 64), (2.95, 67), (3.3, 69), (3.65, 72), (4.2, 71), (4.55, 69), (4.9, 67)]
    for i, (tt, n) in enumerate(line):
        on(tt, n)
        if i:
            off(tt + 0.01, line[i - 1][1])
    t = 2.6
    while t < 5.45:
        u = (t - 2.6) / 2.85
        cc(t, 20 + 70 * math.sin(math.pi * u) ** 0.7)
        t += 0.005
    cc(5.45, 0); off(5.46, 67)
    # 3. tongued staccato
    for i, n in enumerate([72, 74, 76, 79, 76, 74, 72, 67]):
        t0 = 5.7 + i * 0.16
        on(t0, n)
        for k in range(24):
            tt = t0 + k * 0.005
            cc(tt, 95 * (1 - abs(k - 6) / 18) if k < 22 else 0)
        off(t0 + 0.115, n)
    # 4. a crescendo from D4 to D5, then down to nothing
    on(7.2, 62)
    t = 7.2
    while t < 10.0:
        u = (t - 7.2) / 2.8
        cc(t, 15 + 112 * min(1, u / 0.55) ** 1.6 if u < 0.62 else 127 * (1 - (u - 0.62) / 0.38) ** 1.2)
        if abs(t - 8.6) < 0.0025:
            on(8.6, 74); off(8.61, 62)
        t += 0.005
    cc(10.0, 0); off(10.01, 74)
    ev.sort(key=lambda e: e[0])
    return ev


# ------------------------------------------------------------------ loudness
def k_weight(x):
    """BS.1770's pre-filter (high shelf) and RLB high-pass, made for this rate by the bilinear transform."""
    f0, g, q = 1681.974450955533, 3.999843853973347, 0.7071752369554196
    k = math.tan(math.pi * f0 / SR); vh = 10 ** (g / 20); vb = vh ** 0.4996667741545416
    a0 = 1 + k / q + k * k
    b = [(vh + vb * k / q + k * k) / a0, 2 * (k * k - vh) / a0, (vh - vb * k / q + k * k) / a0]
    a = [1, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0]
    y = lfilter(b, a, x, axis=0)
    f0, q = 38.13547087602444, 0.5003270373238773
    k = math.tan(math.pi * f0 / SR)
    a0 = 1 + k / q + k * k
    return lfilter([1, -2, 1], [1, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0], y, axis=0)


def loudness(x):
    """Integrated loudness (LUFS) with the absolute (-70) and relative (-10) gates, 400 ms blocks."""
    y = k_weight(x)
    n, hop = int(0.4 * SR), int(0.1 * SR)
    z = np.array([np.mean(y[i:i + n] ** 2, axis=0).sum() for i in range(0, len(y) - n, hop)])
    lk = -0.691 + 10 * np.log10(z + 1e-20)
    z1 = z[lk > -70]
    rel = -0.691 + 10 * np.log10(z1.mean() + 1e-20) - 10
    z2 = z1[(-0.691 + 10 * np.log10(z1 + 1e-20)) > rel]
    return -0.691 + 10 * math.log10(z2.mean() + 1e-20)


def render(ev_path, wav, settings, tail=3.5):
    args = [EXE, ev_path, wav, "--tail", str(tail)] + ["%s=%d" % kv for kv in settings.items()]
    subprocess.check_call(args)
    raw = open(wav, "rb").read()
    return np.frombuffer(raw[44:], dtype="<i2").reshape(-1, 2).astype(np.float64) / 32768.0


def vol_gain(v):                                    # the voice's VOL. law (evi_vol_gain)
    v /= 100.0
    return 0.5 * (v + v * v) * (4.0 ** ((v - 0.6) * 2.5 * 0.9966) if v > 0.6 else 1.0)


def vol_for(g):                                     # ...the other way
    return min(range(101), key=lambda v: abs(vol_gain(v) - g))


def slug(name):
    return "".join(c if c.isalnum() else "_" for c in name).strip("_")


def main():
    out = sys.argv[1]
    only = sys.argv[sys.argv.index("--only") + 1:] if "--only" in sys.argv else None
    level = "--no-level" not in sys.argv
    os.makedirs(out, exist_ok=True)
    subprocess.check_call(["cc", "-O2", "-std=c99", "-Wall", "-Wextra", "-Werror", "-I" + os.path.join(ROOT, "firmware/src"),
                           "-o", EXE, os.path.join(ROOT, "host/preset_render.c")] +
                          [os.path.join(ROOT, "firmware/src", f) for f in
                           ("evi/evi_app.c", "evi/evi.c", "wind/wind_ctl.c", "wind/wind_fx.c")])
    paths = {}
    for glide in (False, True):
        paths[glide] = os.path.join(out, "phrase%s.txt" % ("_glide" if glide else ""))
        with open(paths[glide], "w") as f:
            for t, st, d1, d2 in phrase(glide):
                f.write("%.4f %d %d %d\n" % (t, st, d1, d2))
    ref = None
    rows = []
    for i, p in enumerate(PRESETS):
        if only and p["name"] not in only and i:
            continue
        s = dict(p["set"])
        s.setdefault("P_VOL", 50)
        wav = os.path.join(out, "%02d_%s.wav" % (i + 1, slug(p["name"])))
        x = render(paths[p["glide"]], wav, s)
        lu = loudness(x[: int(10.2 * SR)])
        if ref is None:
            ref = lu
        if level and i and "vol" not in p and abs(lu - ref) > 0.4:      # VOL to meet the first's loudness (twice: the law bends)
            for _ in range(3):
                g = vol_gain(s["P_VOL"]) * 10 ** ((ref - lu) / 20)
                s["P_VOL"] = int(round(max(5, min(100, vol_for(g)))))
                x = render(paths[p["glide"]], wav, s)
                lu = loudness(x[: int(10.2 * SR)])
                if abs(lu - ref) < 0.4:
                    break
        pk = 20 * math.log10(np.abs(x).max() + 1e-9)
        tail_db = 20 * math.log10(np.sqrt(np.mean(x[int(10.5 * SR):int(12.5 * SR)] ** 2)) + 1e-9)
        p["set"] = s
        rows.append((i + 1, p["name"], s["P_VOL"], lu, pk, tail_db))
        print("%2d %-14s VOL %3d  %6.1f LUFS  peak %5.1f dBFS  tail %6.1f dB" % rows[-1], flush=True)
    with open(os.path.join(out, "presets.json"), "w") as f:
        json.dump(PRESETS, f, indent=1)


if __name__ == "__main__":
    main()
