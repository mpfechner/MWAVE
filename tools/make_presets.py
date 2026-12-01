#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 swtdr34mz (DROMEDAR)
"""The factory programs: INIT and ten of our own (a knob 0..127, a bipolar one -64..+63, a choice by its name, a
switch 0 / 1), made into dsp/presets.c:   python3 tools/make_presets.py > dsp/presets.c
tools/levels.json (tools/calibrate.sh) sets each program's VOICE LEVEL so they all play about as loud.
More sounds come from the users (a program file or a .syx import), not from the manufacturer's banks."""
import json, os, subprocess, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

def table():
    exe = os.path.join(tempfile.gettempdir(), "dromedar_params_dump")
    subprocess.run(["cc", "-O1", "-o", exe, os.path.join(ROOT, "tools/params_dump.c"), os.path.join(ROOT, "dsp/params.c"), "-lm"], check=True)
    return {p["id"]: p for p in json.loads(subprocess.run([exe], capture_output=True, text=True, check=True).stdout)}

T = table()
PRESETS = []

def norm(pid, v):
    p = T[pid]
    k = p["kind"]
    if k == 0: return max(0, min(127, int(v))) / 127.0
    if k == 1: return (max(-64, min(63, int(v))) + 64) / 127.0
    if k == 3: return 1.0 if v else 0.0
    if isinstance(v, str):
        if v not in p["choices"]: raise SystemExit(f"{pid}: no choice '{v}' in {p['choices']}")
        return float(p["choices"].index(v))
    return float(v)

def prog(name, cat, *parts, **kv):
    d = {}
    for part in parts:
        for k, v in part.items():
            if k == "_mods": d.setdefault("_mods", []).extend(v)
            else: d[k] = v
    d.update(kv)
    for i, (src, dst, amt) in enumerate(d.pop("_mods", [])):
        d[f"m{i+1}_src"] = src; d[f"m{i+1}_dst"] = dst; d[f"m{i+1}_amt"] = amt
    for k in d:
        if k not in T: raise SystemExit(f"{name}: no parameter '{k}'")
    PRESETS.append((name, cat, d))

def semi(n): return "0" if n == 0 else f"{n:+d}"

# ------------------------------------------------------------------------------------------- builders ---
def osc(n, waves=("Saw",), semi_=0, cents=0, fine=0, pw=64, pwm=0, **x):
    d = {f"o{n}_sqr": "Sqr" in waves, f"o{n}_saw": "Saw" in waves, f"o{n}_tri": "Tri" in waves, f"o{n}_sine": "Sine" in waves,
         f"o{n}_semi": semi(semi_), f"o{n}_cents": cents, f"o{n}_fine": fine, f"o{n}_pw": pw, f"o{n}_pwm": pwm}
    d.update({f"o{n}_{k}": v for k, v in x.items()})
    return d
def mix(o1=100, o2=100, sub1=0, sub2=0, ring=0, noise=0, color="White", fb=0):
    return {"mx_o1": o1, "mx_o2": o2, "mx_sub1": sub1, "mx_sub2": sub2, "mx_ring": ring, "mx_noise": noise, "noise_color": color, "feedback": fb}
def f1(freq=127, res=0, env=0, key=64): return {"f1_freq": freq, "f1_res": res, "f1_env": env, "f1_key": key}
def f2(freq=90, res=0, env=30, key=64, inp="Mix"): return {"f2_freq": freq, "f2_res": res, "f2_env": env, "f2_key": key, "f2_input": inp}
def post(lp=0, hp=0, bp=0, f2lp=110, pre=0, src="Osc 1 Sine", inv=0):
    return {"pf_f1lp": lp, "pf_f1hp": hp, "pf_f1bp": bp, "pf_f2lp": f2lp, "pf_pre": pre, "pf_src": src, "bp_invert": inv}
def env(n, delay=0, a=0, d1=50, d2l=127, d2=0, s=127, r1=40, r2l=0, r2=40, loop=0, dyn=0):
    return {f"e{n}_delay": delay, f"e{n}_a": a, f"e{n}_d1": d1, f"e{n}_d2l": d2l, f"e{n}_d2": d2, f"e{n}_s": s,
            f"e{n}_r1": r1, f"e{n}_r2l": r2l, f"e{n}_r2": r2, f"e{n}_loop": loop, f"e{n}_dyn": dyn}
def lfo(n, shape="Sine", rate=60, amt=0, dst="Pitch", mode="Free", sync="Off", **x):
    d = {f"l{n}_shape": shape, f"l{n}_rate": rate, f"l{n}_amt": amt, f"l{n}_dst": dst, f"l{n}_mode": mode, f"l{n}_sync": sync}
    d.update({f"l{n}_{k}": v for k, v in x.items()})
    return d
def voice(level=96, pan=0, spread=30): return {"level": level, "pan": pan, "spread": spread}
def kbd(mode="Poly", uni="4", detune=24, porta=0, ptime=40, pmode="Always"):
    return {"kbd_mode": mode, "uni_voices": uni, "uni_detune": detune, "porta_on": porta, "porta_time": ptime, "porta_mode": pmode}
def rev(mix, size=60, pre=16, dark=50, damp=50): return {"rv_mix": mix, "rv_size": size, "rv_pre": pre, "rv_dark": dark, "rv_damp": damp}
def dly(mix, sync="1/8.", fb=40, mode="Ping-Pong", time=50): return {"dl_mix": mix, "dl_sync": sync, "dl_fb": fb, "dl_ping": mode, "dl_time": time}
def cho(mix, mode="Chorus", rate=24, depth=60, fb=0): return {"ch_mix": mix, "ch_mode": mode, "ch_rate": rate, "ch_depth": depth, "ch_fb": fb}
def dist(mix, kind="Soft Rect", drive=40, tone=80, level=90): return {"dst_mix": mix, "dst_type": kind, "dst_drive": drive, "dst_tone": tone, "dst_level": level}
def arp(mode="Up", rng="1 Oct", pattern="Straight", div="1/16", gate=60): return {"arp_on": 1, "arp_mode": mode, "arp_range": rng, "arp_pattern": pattern, "arp_div": div, "arp_gate": gate}

# -------------------------------------------------------------------------------------------- the programs ---
prog("INIT PROGRAM", "INIT")

# 1  the big wide pad: both saws a few cents apart, the 4-pole opening slowly, the 2-pole's high pass for air
prog("CARAVAN AT DUSK", "PADS",
     osc(1, ("Saw",), cents=-6), osc(2, ("Saw",), cents=7), mix(o1=100, o2=96, sub1=30),
     f1(freq=96, res=10), f2(freq=52, res=22, env=26), post(hp=34, f2lp=112),
     env(2, a=88, d1=86, d2l=90, d2=96, s=70, r1=84, r2=80), env(3, a=74, d1=80, s=127, r1=84, r2=84, dyn=30),
     lfo(1, "Triangle", 44, amt=5, dst="Pitch"), lfo(3, "Sine", 18, amt=12, dst="F2 Freq", mode="Random"),
     voice(level=92, spread=70), cho(40, rate=16, depth=70), rev(22, size=78, pre=30))

# 2  poly brass: the 4-pole's envelope does the work, a breath of noise, velocity to the brightness
prog("OASIS BRASS", "BRASS",
     osc(1, ("Saw",), cents=-3), osc(2, ("Saw",), cents=4), mix(o1=110, o2=100, noise=8, color="Pink"),
     f2(freq=34, res=18, env=44, key=80), post(f2lp=118),
     env(2, a=50, d1=72, d2l=96, d2=80, s=70, r1=58, r2=60, dyn=50), env(3, a=40, d1=60, s=120, r1=60, r2=58, dyn=40),
     lfo(1, "Sine", 72, amt=4, dst="Pitch", delay=60),
     voice(level=94, spread=40), cho(20, rate=20, depth=40), rev(14, size=56))

# 3  mono bass: the square and its sub, the ladder snapping shut, portamento only when played legato
prog("DUNE BASS", "BASS",
     osc(1, ("Sqr", "Saw"), pw=58), osc(2, ("Saw",), semi_=-12, cents=6), mix(o1=110, o2=70, sub1=90),
     f2(freq=26, res=40, env=46, key=96), post(f2lp=124),
     env(2, a=0, d1=56, d2l=40, d2=70, s=18, r1=40, r2=36, dyn=40), env(3, a=0, d1=50, s=127, r1=34, r2=30, dyn=30),
     kbd("Mono", porta=1, ptime=30, pmode="Legato"), voice(level=100, spread=0), dist(18, "Soft Rect", 30, 70))

# 4  plucked keys: FILTER 1's band pass and FILTER 2's low pass side by side, a tri and a sine underneath
prog("MIRAGE KEYS", "KEYS",
     osc(1, ("Tri", "Sine")), osc(2, ("Saw",), semi_=12, cents=5), mix(o1=110, o2=60),
     f1(freq=58, res=46, env=30, key=100), f2(freq=40, res=10, env=40, key=90), post(bp=86, f2lp=100),
     env(2, a=0, d1=64, d2l=30, d2=82, s=10, r1=60, r2=60, dyn=50), env(3, a=0, d1=72, d2l=90, d2=90, s=40, r1=66, r2=66, dyn=55),
     voice(level=96, spread=55), dly(18, "1/8.", fb=36), rev(16, size=60))

# 5  the lead: four voices a key, OSC 1 hard-synced and swept by ENV 1, a little dirt
prog("SANDSTORM LEAD", "LEADS",
     osc(1, ("Saw",), semi_=12), osc(2, ("Saw",), cents=4, env1=26), mix(o1=110, o2=70),
     f2(freq=64, res=24, env=24, key=80), post(f2lp=120),
     env(1, a=0, d1=70, d2l=0, s=0, r1=40), env(2, a=10, d1=70, d2l=80, d2=80, s=70, r1=50, r2=50, dyn=30),
     env(3, a=4, d1=60, s=127, r1=50, r2=50, dyn=20),
     kbd("Unison", uni="4", detune=30, porta=1, ptime=26, pmode="Legato"), lfo(1, "Sine", 74, amt=6, dst="Pitch", delay=70),
     voice(level=90, spread=60), dist(30, "Soft Rect", 44, 76), dly(16, "1/4", fb=34), rev(10, size=50),
     sync="Hard", env1_dest="Osc 1",
     _mods=[("Mod Wheel", "Osc 1 Pitch", 26)])

# 6  an arpeggio in the host's tempo: a short resonant 2-pole, the delay answering
prog("CAMEL WALK", "ARP",
     osc(1, ("Saw",)), osc(2, ("Sqr",), semi_=-12, pw=40), mix(o1=110, o2=60, sub1=20),
     f1(freq=48, res=70, env=44, key=90), post(lp=118, f2lp=0),
     env(2, a=0, d1=52, d2l=10, d2=50, s=0, r1=40, r2=40, dyn=40), env(3, a=0, d1=56, d2l=40, d2=60, s=0, r1=40, r2=40, dyn=40),
     arp("Up&Down", "2 Oct", "Accent 3", "1/16", 54), voice(level=96, spread=50), dly(26, "1/8.", fb=46), rev(10, size=50),
     _mods=[("Mod Wheel", "F1 Freq", 40)])

# 7  a bell: OSC 2 into OSC 1 (FM), the ring, FILTER 1's band pass turned over
prog("NIGHT BAZAAR", "BELLS",
     osc(1, ("Sine",), fm=56), osc(2, ("Sine",), semi_=7, cents=3), mix(o1=100, o2=30, ring=70),
     f1(freq=88, res=20, env=20, key=100), f2(freq=90, res=0, env=10), post(bp=70, inv=1, f2lp=90),
     env(2, a=0, d1=80, d2l=50, d2=92, s=0, r1=80, r2=80, dyn=50), env(3, a=0, d1=84, d2l=60, d2=96, s=0, r1=86, r2=86, dyn=60),
     voice(level=96, spread=60), cho(16), dly(14, "1/4.", fb=30), rev(20, size=70, pre=24))

# 8  a moving texture: soft sync swept by LFO 2, the filter envelope looping while the key is held
prog("HEAT SHIMMER", "TEXTURES",
     osc(1, ("Saw", "Tri"), semi_=12), osc(2, ("Saw",), cents=-5), mix(o1=100, o2=90, noise=10, color="Red"),
     f1(freq=70, res=36, env=24), f2(freq=54, res=20, env=20), post(lp=70, hp=50, f2lp=90),
     env(2, a=70, d1=74, d2l=40, d2=74, s=60, r1=80, r2=80, loop=1), env(3, a=70, d1=80, s=127, r1=88, r2=88, dyn=20),
     lfo(2, "Triangle", 36, amt=0, dst="Off"), lfo(3, "Smooth Rnd", 40, amt=18, dst="F1 Freq", mode="Random"),
     voice(level=90, spread=80), cho(30, "Flanger", 12, 50, 20), rev(26, size=84, pre=36), sync="Soft",
     _mods=[("LFO 2", "Osc 1 Pitch", 14), ("Mod Wheel", "Feedback", 30)])

# 9  a growling bass: the voice's own output fed back, FILTER 2 fed by FILTER 1's notch
prog("FEEDBACK GROWL", "BASS",
     osc(1, ("Saw",)), osc(2, ("Sqr",), cents=8, pw=30), mix(o1=110, o2=90, sub2=70, fb=58),
     f1(freq=66, res=30, env=20), f2(freq=30, res=48, env=40, key=90, inp="Notch"), post(lp=110, hp=40, f2lp=124),
     env(2, a=0, d1=60, d2l=40, d2=70, s=30, r1=40, r2=40, dyn=40), env(3, a=0, d1=60, s=127, r1=36, r2=36, dyn=30),
     kbd("Mono", porta=1, ptime=22, pmode="Legato"), lfo(3, "Sine", 64, amt=0, dst="F2 Freq"), voice(level=96, spread=0),
     _mods=[("Mod Wheel", "F2 Freq", 34), ("Pressure", "Feedback", 30)])

# 10 strings: two pulses breathing (PWM from LFO 2), a slow rise, the chorus
prog("STARFIELD STRINGS", "STRINGS",
     osc(1, ("Sqr",), pw=50, pwm=52), osc(2, ("Sqr",), cents=6, pw=60, pwm=48), mix(o1=100, o2=100),
     f1(freq=110, res=0), f2(freq=60, res=10, env=18), post(hp=40, f2lp=116),
     env(2, a=80, d1=80, d2l=90, d2=90, s=90, r1=80, r2=80), env(3, a=80, d1=80, s=127, r1=82, r2=82, dyn=25),
     lfo(2, "Triangle", 46, amt=0, dst="Off"), lfo(1, "Sine", 60, amt=4, dst="Pitch", delay=80),
     voice(level=92, spread=75), cho(44, rate=14, depth=80), rev(20, size=74, pre=24))

# ---------------------------------------------------------------------------------------------- output ---
def main():
    levels = {}
    lp = os.path.join(ROOT, "tools/levels.json")
    if os.path.exists(lp) and not os.environ.get("DR_NOLEVELS"):
        levels = json.load(open(lp))
    out = ["/* SPDX-License-Identifier: MPL-2.0", " * Copyright (C) 2026 swtdr34mz (DROMEDAR) */",
           "/* Made by tools/make_presets.py - not to be edited by hand. */", '#include "presets.h"', "#include <string.h>", "",
           "typedef struct { const char *id; float v; } kv_t;", ""]
    for i, (name, cat, d) in enumerate(PRESETS):
        if name in levels:
            d["level"] = int(round(max(20, min(127, d.get("level", 96) + levels[name] / 0.5))))
        out.append(f"static const kv_t P{i}[] = {{")
        for k, v in d.items():
            out.append(f'    {{ "{k}", {norm(k, v):.6f}f }},')
        out.append("    { 0, 0 } };")
    out.append("")
    out.append("const dr_preset_t DR_PRESETS[] = {")
    for name, cat, d in PRESETS:
        out.append(f'    {{ "{name}", "{cat}" }},')
    out.append("};")
    out.append(f"const int DR_NPRESETS = {len(PRESETS)};")
    out.append("static const kv_t *const ALL[] = { " + ", ".join(f"P{i}" for i in range(len(PRESETS))) + " };")
    out.append("")
    out.append("void dr_preset_values(int i, float *v)")
    out.append("{")
    out.append("    for (int p = 0; p < DR_NPARAM; p++) v[p] = dr_param_info(p)->def;")
    out.append("    if (i < 0 || i >= DR_NPRESETS) return;")
    out.append("    for (const kv_t *k = ALL[i]; k->id; k++) { int p = dr_param_find(k->id); if (p >= 0) v[p] = k->v; }")
    out.append("}")
    print("\n".join(out))

main()
