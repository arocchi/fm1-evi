# SPDX-License-Identifier: MIT
# Write small MIDI files for the renderer: a list of (seconds, bytes) into a format-0 file.
import struct


def vlq(n):
    out = [n & 0x7F]
    n >>= 7
    while n:
        out.append(0x80 | (n & 0x7F))
        n >>= 7
    return bytes(reversed(out))


def write(path, events, ppq=480, tempo=500000):
    """events: [(t_seconds, (status, d1[, d2])), ...]; 120 bpm, so 960 ticks a second."""
    tps = ppq * 1e6 / tempo
    events = sorted(events, key=lambda e: e[0])
    trk = bytearray(b"\x00\xff\x51\x03" + tempo.to_bytes(3, "big"))
    last = 0
    for t, msg in events:
        tick = int(round(t * tps))
        trk += vlq(tick - last) + bytes(msg)
        last = tick
    trk += b"\x00\xff\x2f\x00"
    with open(path, "wb") as f:
        f.write(b"MThd" + struct.pack(">IHHH", 6, 0, 1, ppq))
        f.write(b"MTrk" + struct.pack(">I", len(trk)) + trk)


def breath_ramp(t0, t1, v0, v1, step=0.005):
    ev, t = [], t0
    while t <= t1 + 1e-9:
        v = v0 + (v1 - v0) * (t - t0) / max(t1 - t0, 1e-9)
        ev.append((t, (0xB0, 2, int(round(v)))))
        t += step
    return ev


def note(t, n, on=True):
    return (t, (0x90, n, 100) if on else (0x80, n, 0))


def bend(t, x):
    v = max(0, min(16383, int(8192 + x * 8191)))
    return (t, (0xE0, v & 0x7F, v >> 7))
