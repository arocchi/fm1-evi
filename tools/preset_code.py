#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""A preset code (the FM-1's Share page) from a photo of the screen, or as text: what is in it, or changed.
  tools/preset_code.py photo.jpg [P_RES=40 ...]
  tools/preset_code.py EVI2... [P_RES=40 ...]
  tools/preset_code.py --qr out.png EVI2...
Needs opencv for photos (pip install opencv-python-headless), segno for --qr, build/host/preset_render (tests/run_tests.sh)."""
import os, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def from_photo(path):
    import cv2
    im = cv2.imread(path)
    if im is None:
        raise SystemExit(f"can't read {path}")
    d = cv2.QRCodeDetector()
    g = cv2.cvtColor(im, cv2.COLOR_BGR2GRAY)
    for side in (1200, 800, 1800, 600, 2600):
        k = side / max(g.shape)
        h = cv2.resize(g, None, fx=k, fy=k, interpolation=cv2.INTER_AREA if k < 1 else cv2.INTER_CUBIC)
        for v in (h, cv2.GaussianBlur(h, (0, 0), 1.5), cv2.GaussianBlur(h, (0, 0), 3), cv2.createCLAHE(3).apply(h)):
            t, _, _ = d.detectAndDecode(v)
            if t.startswith("EVI"):
                return t
    raise SystemExit("no preset code found in the photo: closer, straighter, less glare; or read the text under it")


if __name__ == "__main__":
    a = sys.argv[1:]
    if not a:
        raise SystemExit(__doc__)
    if a[0] == "--qr":
        import segno
        segno.make(a[2], error="m").save(a[1], scale=8)
        raise SystemExit
    code = a[0] if a[0].upper().startswith("EVI") and not os.path.exists(a[0]) else from_photo(a[0])
    print(code)
    raise SystemExit(subprocess.call([os.path.join(ROOT, "build/host/preset_render"), "--code", code] + a[1:]))
