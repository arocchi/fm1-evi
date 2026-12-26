#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""firmware/latest.json for the page's installer, beside the package it names.
  tools/site_latest.py VERSION DIR      (DIR holds evi-fm1-VERSION.fwsc)"""
import json, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from fm1_install import product_of

version, d = sys.argv[1], Path(sys.argv[2])
f = d / f"evi-fm1-{version}.fwsc"
meta = {"version": version, "product": product_of(f.read_bytes()), "file": f.name}
(d / "latest.json").write_text(json.dumps(meta))
print("installer:", meta)
