#!/bin/sh
# Every factory program about as loud as the others: plays them all (tests/demo.c) at PROGRAM LEVEL 100, writes the
# correction each needs to tools/levels.json (in dB; a level step is 0.5 dB), makes dsp/presets.c again.
set -e
cd "$(dirname "$0")/.."
DR_NOLEVELS=1 python3 tools/make_presets.py > dsp/presets.c
mkdir -p tests/out
cc -O2 -o tests/demo tests/demo.c dsp/[a-z]*.c -lm
(cd tests && ./demo --levels) | python3 -c '
import sys, json, math
target_rms, top = -19.0, 0.8
out = {}
for line in sys.stdin:
    if not line.startswith("LEVEL\t"): continue
    _, name, rms, peak = line.rstrip("\n").split("\t")
    rms, peak = float(rms), float(peak)
    db = target_rms - rms
    lin_peak = peak * 10 ** (db / 20)
    if lin_peak > top: db -= 20 * math.log10(lin_peak / top)
    out[name] = round(max(-24.0, min(13.0, db)), 2)
json.dump(out, open("tools/levels.json", "w"), indent=1, sort_keys=True)
print(json.dumps(out))
'
python3 tools/make_presets.py > dsp/presets.c
