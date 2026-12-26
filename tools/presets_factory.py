# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Alessio Rocchi
"""Write firmware/src/app/factory.inc's table from the presets.json tools/presets_audition.py made (each preset
as the settings it changes from the init sound, VOL. levelled), keeping the file's head and tail.

  python3 tools/presets_factory.py OUTDIR/presets.json"""
import json, os, re, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
INC = os.path.join(ROOT, "firmware/src/app/factory.inc")


def main():
    P = json.load(open(sys.argv[1]))
    d = {}
    for line in subprocess.check_output([os.path.join(ROOT, "build/preset_render"), "--list"]).decode().splitlines():
        m = re.match(r"(\S+)\s+(-?\d+) \.\.\s+(-?\d+)\s+default (-?\d+)", line)
        d[m.group(1)] = int(m.group(4))
    order = list(d)
    ident = lambda name: "F_" + re.sub(r"[^A-Z0-9]+", "_", name.upper()).strip("_")
    src = open(INC).read()
    head, tail = src[:src.index("/* ", src.index("#define END"))], src[src.index("#define NFACTORY"):]
    body = []
    for p in P:
        assert len(p["name"]) <= 15, p["name"]
        assert "P_VOL" in p["set"], p["name"] + ": not levelled (run the audition without --only)"
        sets = sorted(((k, v) for k, v in p["set"].items() if d[k] != v), key=lambda kv: order.index(kv[0]))
        body.append("/* %s */" % p["about"])
        line = "static const fac_set_t %s[] = {%sEND};" % (ident(p["name"]), "".join("{%s, %d}, " % kv for kv in sets))
        while len(line) > 116:
            cut = line.rfind("}, ", 0, 116) + 3
            body.append(line[:cut].rstrip())
            line = "    " + line[cut:]
        body.append(line)
    body += ["", "static const factory_t FACTORY[] = {"] + ['    {"%s", %s},' % (p["name"], ident(p["name"])) for p in P] + ["};"]
    open(INC, "w").write(head + "\n".join(body) + "\n" + tail)
    print("%d presets written to %s" % (len(P), os.path.relpath(INC, ROOT)))


if __name__ == "__main__":
    main()
