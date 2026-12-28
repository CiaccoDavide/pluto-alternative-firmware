#!/usr/bin/env python3
"""Draws every picture in the README and manuals as SVG. Usage: python3 docs/images/generate.py

The panel is an original schematic: it shows where things are, not what they look like.
"""
import json
import math
import re
from pathlib import Path

OUT = Path(__file__).parent
ROOT = OUT.parent.parent

BG, CELL, LINE, TEXT, MUTED, AMBER = "#151821", "#1d2130", "#343a4f", "#f2f4fa", "#99a1b8", "#ffc857"
KNOB = {"o": "#ff9f43", "m": "#f0509f", "c": "#3fb8e8", "g": "#3fc380", "s": "#a5adc0"}
CABLE = ["#ffc857", "#5ad1c8", "#ff7b72", "#b794f6", "#8bd450"]
FW = {"plus": ("PLUTO+", "#ff9f43"), "drone": ("DRONE", "#7aa2ff"), "techno": ("TECHNO", "#ff5d73"), "turing": ("TURING", "#5ad1a0")}
SYNTHS = {"saudade": ("SAUDADE", "#c58af9", [1, 2]), "kometa": ("KOMETA", "#ff8a4c", [1, 3]),
          "marea": ("MAREA", "#4cc9d8", [1, 4]), "prisma": ("PRISMA", "#ff6ec7", [2, 3]), "velluto": ("VELLUTO", "#d9a05b", [2, 4]), "orbita": ("ORBITA", "#b4dc5a", [3, 4])}  # played over MIDI: title, colour, pads that start it
INFO = {**FW, **SYNTHS}
FONT = "font-family='Helvetica Neue,Helvetica,Arial,sans-serif'"
W, H, M, TOP = 118, 112, 24, 58

# id: (column, row, kind, name). Kinds: k + colour = knob, in / out = jack, pad
PANEL = {
    "CLOCK": (0, 0, "ko", "CLOCK"), "SPREAD": (1, 0, "ko", "SPREAD"), "SHUFFLE": (2, 0, "in", "SHUFFLE"),
    "CHARON": (3, 0, "out", "CHARON"), "STYX": (4, 0, "out", "STYX"), "NIX": (5, 0, "out", "NIX"),
    "KERBEROS": (6, 0, "out", "KERBEROS"), "HYDRA": (7, 0, "out", "HYDRA"), "WIDTH": (8, 0, "ko", "WIDTH"),
    "STEP1": (0, 1, "in", "SEQ 1 STEP"), "INVERT": (1, 1, "out", "STEP INVERT"), "THRESHOLD": (2, 1, "out", "THRESHOLD"),
    "TOUCH": (3, 1, "out", "TOUCH"), "LEVEL1": (4, 1, "in", "VOICE 1 LEVEL"), "STEP2": (5, 1, "in", "SEQ 2 STEP"),
    "DIR": (6, 1, "in", "DIRECTION"), "LEVEL2": (7, 1, "in", "VOICE 2 LEVEL"), "INTENSITY": (8, 1, "kg", "INTENSITY"),
    "A1": (0, 2, "km", "SEQ 1 · 1"), "A2": (1, 2, "km", "SEQ 1 · 2"), "A3": (2, 2, "km", "SEQ 1 · 3"), "A4": (3, 2, "km", "SEQ 1 · 4"),
    "MOD1": (4, 2, "in", "VOICE 1 MOD"), "B1": (5, 2, "kc", "SEQ 2 · 1"), "B2": (6, 2, "kc", "SEQ 2 · 2"),
    "MOD2": (7, 2, "in", "VOICE 2 MOD"), "TIME": (8, 2, "kg", "TIME"),
    "P1": (0, 3, "pad", "PAD 1"), "P2": (1, 3, "pad", "PAD 2"), "P3": (2, 3, "pad", "PAD 3"), "P4": (3, 3, "pad", "PAD 4"),
    "VOICE1": (4, 3, "km", "VOICE 1"), "B3": (5, 3, "kc", "SEQ 2 · 3"), "B4": (6, 3, "kc", "SEQ 2 · 4"),
    "VOICE2": (7, 3, "kc", "VOICE 2"), "SCALE": (8, 3, "ks", "SCALE"),
}
LEDS = {"CHARON", "STYX", "NIX", "KERBEROS", "HYDRA", "A1", "A2", "A3", "A4", "B1", "B2", "B3", "B4", "TIME"}


def esc(s):
    return s.replace("&", "&amp;").replace("<", "&lt;")


def text(x, y, s, size=12, fill=TEXT, anchor="middle", weight=400):
    return f"<text x='{x:.1f}' y='{y:.1f}' font-size='{size}' fill='{fill}' text-anchor='{anchor}' font-weight='{weight}'>{esc(s)}</text>"


def rect(x, y, w, h, fill, r=8, stroke="none", sw=1, extra=""):
    return f"<rect x='{x:.1f}' y='{y:.1f}' width='{w:.1f}' height='{h:.1f}' rx='{r}' fill='{fill}' stroke='{stroke}' stroke-width='{sw}' {extra}/>"


def circle(x, y, r, fill, stroke="none", sw=1, extra=""):
    return f"<circle cx='{x:.1f}' cy='{y:.1f}' r='{r}' fill='{fill}' stroke='{stroke}' stroke-width='{sw}' {extra}/>"


def save(name, w, h, body, title):
    (OUT / f"{name}.svg").write_text(
        f"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 {w} {h}' width='{w}' height='{h}' {FONT} role='img'>"
        f"<title>{esc(title)}</title>{rect(0, 0, w, h, BG, 14)}{''.join(body)}</svg>\n")


def origin(i):
    c, r, *_ = PANEL[i]
    return M + c * W, TOP + r * H


def centre(i):
    x, y = origin(i)
    return x + W / 2, y + 38


def hour_angle(v):  # "L", "N", "R" or an hour on a clock face; 2.5 is half past two
    return {"L": -135, "N": 0, "R": 135}[v] if isinstance(v, str) else (v - 12 if v > 6 else v) * 30


def hour_name(v):
    return {"L": "fully left", "N": "noon", "R": "fully right"}.get(v) or (f"{v} o'clock" if v == int(v) else f"{int(v)}:30")


def control(i, angle=0, dim=False, lit=False):
    x, y = centre(i)
    kind = PANEL[i][2]
    o = " opacity='.38'" if dim else ""
    s = f"<g{o}>"
    if kind[0] == "k":
        a = math.radians(angle)
        s += circle(x, y, 23, "#0c0e14", KNOB[kind[1]], 6)
        s += f"<line x1='{x + 5 * math.sin(a):.1f}' y1='{y - 5 * math.cos(a):.1f}' x2='{x + 19 * math.sin(a):.1f}' y2='{y - 19 * math.cos(a):.1f}' stroke='{TEXT}' stroke-width='4' stroke-linecap='round'/>"
    elif kind == "pad":
        s += rect(x - 27, y - 24, 54, 48, AMBER if lit else "#2b3044", 12, LINE)
        s += "".join(f"<line x1='{x - 15}' x2='{x + 15}' y1='{y + d}' y2='{y + d}' stroke='{BG if lit else '#4b526b'}' stroke-width='2'/>" for d in (-10, -3, 4, 11))
    else:
        s += circle(x, y, 18, "#0c0e14" if kind == "in" else "#596079", TEXT if kind == "in" else "#596079", 3) + circle(x, y, 8, "#05060a")
    if i in LEDS:
        s += circle(origin(i)[0] + 14, origin(i)[1] + 14, 4, "#e9dc6a")
    if i == "SCALE":
        s += "".join(circle(origin(i)[0] + 14, origin(i)[1] + 14 + 13 * k, 4, "#e9dc6a") for k in range(3))
    if i in ("VOICE1", "VOICE2"):
        ox, oy = origin(i)
        s += rect(ox + 9, oy + 18, 13, 38, "#0c0e14", 6, "#6b738c") + circle(ox + 15.5, oy + 25, 5, TEXT)
    return s + "</g>"


def panel(fw, heading, labels=None, knobs=None, cables=(), pads=(), ext=None, h_extra=0):
    labels, knobs = labels or {}, knobs or {}
    used = {e for c in cables for e in c[:2]} | set(knobs) | set(pads)
    w, h = 2 * M + 9 * W, TOP + 4 * H + M + h_extra
    b = [rect(M, 20, 6, 24, INFO[fw][1], 3), text(M + 16, 39, INFO[fw][0], 20, TEXT, "start", 700)]
    b += [text(M + 16 + 13.5 * len(INFO[fw][0]) + 14, 38, heading, 14, MUTED, "start")]
    lx = w - M - 180
    b += [circle(lx, 33, 7, "#0c0e14", TEXT, 2.5), text(lx + 13, 38, "input", 12, MUTED, "start"),
          circle(lx + 82, 33, 7, "#05060a", "#596079", 5), text(lx + 96, 38, "output", 12, MUTED, "start")]
    for i, (c, r, kind, name) in PANEL.items():
        x, y = origin(i)
        dim = bool(used) and i not in used
        b.append(rect(x + 2, y + 2, W - 4, H - 4, CELL, 8, INFO[fw][1] if used and not dim else "none", 1.2))
        b.append(control(i, hour_angle(knobs.get(i, "N")), dim, i in pads))
        lines = labels.get(i, "").split("|") if labels.get(i) else []
        if i in knobs:
            lines = [hour_name(knobs[i])]
        b.append(text(x + W / 2, y + 78, name, 9.5, MUTED if not dim else "#5d6479"))
        for n, l in enumerate(lines[:2]):
            b.append(text(x + W / 2, y + 91 + 13 * n, l, 11.5, AMBER if i in knobs else TEXT, weight=700))
    if ext:
        b.append(rect(ext[1] - 62, TOP - 46, 124, 26, "#2b3044", 13, AMBER) + text(ext[1], TOP - 28, ext[0], 12, AMBER, weight=700))
    for n, (a, z, *_) in enumerate(cables):
        x1, y1 = (ext[1], TOP - 20) if a == "EXT" else centre(a)
        x2, y2 = centre(z)
        col, sag = CABLE[n % len(CABLE)], 34 + abs(x2 - x1) * 0.10
        if abs(x2 - x1) < 30:  # straight down: bow to the side, past the names
            d = f"M{x1:.0f} {y1:.0f} C{x1 + 66:.0f} {y1 + 20:.0f} {x2 + 66:.0f} {y2 - 20:.0f} {x2:.0f} {y2:.0f}"
        else:
            d = f"M{x1:.0f} {y1:.0f} C{x1 + (x2 - x1) * .15:.0f} {y1 + sag:.0f} {x2 - (x2 - x1) * .15:.0f} {y2 + sag * (.6 if y2 > y1 else 1):.0f} {x2:.0f} {y2:.0f}"
        b.append(f"<path d='{d}' fill='none' stroke='{BG}' stroke-width='9' stroke-linecap='round'/><path d='{d}' fill='none' stroke='{col}' stroke-width='5' stroke-linecap='round'/>")
        for x, y in (((x2, y2),) if a == "EXT" else ((x1, y1), (x2, y2))):
            b.append(circle(x, y, 10, col, BG, 2) + circle(x, y, 3.5, BG))
    for i in sorted(used - {"EXT"}):  # names stay readable on top of the cables
        if PANEL[i][2] in ("in", "out"):
            x, y = origin(i)
            b.append(text(x + W / 2, y + 78, PANEL[i][3], 9.5, TEXT).replace("<text ", f"<text stroke='{CELL}' stroke-width='5' stroke-linejoin='round' paint-order='stroke' "))
    return w, h, b


# ------------------------------------------------------------------ what each control does
MOONS = ("CHARON", "STYX", "NIX", "KERBEROS", "HYDRA")
LABELS = {
    "plus": {"CLOCK": "speed", "SPREAD": "moon rhythms", "WIDTH": "pulse length", "SHUFFLE": "rotate moons", **{m: "clock pulses" for m in MOONS},
             "STEP1": "next step", "INVERT": "inverted STEP", "THRESHOLD": "on for high notes", "TOUCH": "on while touched", "LEVEL1": "volume gate",
             "STEP2": "next step", "DIR": "reverse", "LEVEL2": "volume gate", "INTENSITY": "effect amount", "TIME": "reverb  |  delay".replace("  |  ", " / "),
             **{f"A{n}": f"note, step {n}" for n in range(1, 5)}, **{f"B{n}": f"note, step {n}" for n in range(1, 5)}, "MOD1": "timbre", "MOD2": "timbre",
             **{f"P{n}": f"page {n}|or reverse" for n in range(1, 5)}, "VOICE1": "timbre|(length)", "VOICE2": "timbre|(length)", "SCALE": "scale"},
    "drone": {"CLOCK": "LFO speed", "SPREAD": "random / apart", "WIDTH": "LFO shape", "SHUFFLE": "blend LFOs", **{m: f"LFO {n}" for n, m in enumerate(MOONS, 1)},
              "STEP1": "detune A", "INVERT": "square wave", "THRESHOLD": "LFO 1 above 2", "TOUCH": "on while touched", "LEVEL1": "volume A",
              "STEP2": "detune B", "DIR": "stereo motion", "LEVEL2": "volume B", "INTENSITY": "effect amount", "TIME": "reverb / delay",
              **{f"A{n}": f"chord A|note {n}" for n in range(1, 5)}, **{f"B{n}": f"chord B|note {n}" for n in range(1, 5)}, "MOD1": "timbre A", "MOD2": "timbre B",
              **{f"P{n}": f"tap: note {n}|hold: swell" for n in range(1, 5)}, "VOICE1": "timbre A", "VOICE2": "timbre B", "SCALE": "scale"},
    "techno": {"CLOCK": "60-180 BPM", "SPREAD": "evolve / swing", "WIDTH": "bass length", "SHUFFLE": "shift bass", "CHARON": "kick", "STYX": "snare", "NIX": "hats",
               "KERBEROS": "percussion", "HYDRA": "bar start", "STEP1": "bass clock", "INVERT": "inverted STEP", "THRESHOLD": "bass gate",
               "TOUCH": "on while touched", "LEVEL1": "bass accent", "STEP2": "clock in", "DIR": "fill", "LEVEL2": "drum accent", "INTENSITY": "effect amount",
               "TIME": "reverb / delay", **{f"A{n}": f"bass note {n}" for n in range(1, 5)}, "B1": "kick|density", "B2": "snare|density", "B3": "hats|density",
               "B4": "percussion|density", "MOD1": "filter", "MOD2": "drum tone", "P1": "kick|mute / roll", "P2": "snare|mute / roll", "P3": "hats|mute / roll",
               "P4": "percussion|mute / roll", "VOICE1": "bass filter", "VOICE2": "drum tone", "SCALE": "scale"},
    "turing": {"CLOCK": "speed", "SPREAD": "moon logic", "WIDTH": "note length", "SHUFFLE": "rotate moons", "CHARON": "bit 1", "STYX": "bit 2", "NIX": "bit 3",
               "KERBEROS": "bit 4", "HYDRA": "clock", "STEP1": "clock loop 1", "INVERT": "inverted clock", "THRESHOLD": "loop 1 is high",
               "TOUCH": "on while touched", "LEVEL1": "volume gate", "STEP2": "clock loop 2", "DIR": "loop 2 backwards", "LEVEL2": "volume gate",
               "INTENSITY": "effect amount", "TIME": "reverb / delay", **{f"{a}{n}": f"loop {l}|{t}" for a, l in (("A", 1), ("B", 2)) for n, t in enumerate(("chance", "length", "range", "root note"), 1)},
               "MOD1": "timbre", "MOD2": "timbre", "P1": "lock|both loops", "P2": "write 1", "P3": "write 0", "P4": "change|one bit",
               "VOICE1": "timbre", "VOICE2": "timbre", "SCALE": "scale"},
}

LABELS["saudade"] = {
    "CLOCK": "LFO speed", "SPREAD": "random / apart", "WIDTH": "LFO shape", "SHUFFLE": "tape sags", **{m: f"LFO {n}" for n, m in enumerate(MOONS, 1)},
    "STEP1": "next held note", "INVERT": "no key held", "THRESHOLD": "hard note", "TOUCH": "key held", "LEVEL1": "volume swell",
    "STEP2": "tape snag", "DIR": "left / right", "LEVEL2": "failure", "INTENSITY": "effect amount", "TIME": "reverb / delay",
    "A1": "arrive|(attack)", "A2": "linger|(release)", "A3": "dark|(filter)", "A4": "weight|thin / heavy", "B1": "wow", "B2": "flutter", "B3": "saturate", "B4": "failure",
    "MOD1": "darker", "MOD2": "wow", "P1": "stop|the tape", "P2": "fail", "P3": "freeze", "P4": "half speed", "VOICE1": "company|(octave)", "VOICE2": "machine|(noise)", "SCALE": "sound"}

LABELS["kometa"] = {
    "CLOCK": "LFO speed", "SPREAD": "random / apart", "WIDTH": "LFO shape", "SHUFFLE": "bend delay", **{m: f"LFO {n}" for n, m in enumerate(MOONS, 1)},
    "STEP1": "next held note", "INVERT": "no key held", "THRESHOLD": "hard note", "TOUCH": "key held", "LEVEL1": "volume",
    "STEP2": "restart envelopes", "DIR": "voice 1 / 2", "LEVEL2": "cross-mod", "INTENSITY": "delay amount", "TIME": "delay time",
    "A1": "cutoff", "A2": "resonance", "A3": "envelope|amount", "A4": "drive", "B1": "attack", "B2": "decay", "B3": "sustain", "B4": "release",
    "MOD1": "cutoff", "MOD2": "shape", "P1": "hold|the drone", "P2": "scream", "P3": "voices|attack", "P4": "octave drop", "VOICE1": "shape|(filter)", "VOICE2": "detune|(envelope)", "SCALE": "cross-mod"}

LABELS["marea"] = {
    "CLOCK": "LFO speed", "SPREAD": "random / apart", "WIDTH": "LFO shape", **{m: f"LFO {n}" for n, m in enumerate(MOONS, 1)},
    "STEP1": "next held note", "INVERT": "no key held", "THRESHOLD": "hard note", "TOUCH": "key held", "LEVEL1": "volume",
    "SHUFFLE": "loop speed", "STEP2": "strike again", "DIR": "notes / loop", "LEVEL2": "into the loop", "INTENSITY": "room amount", "TIME": "room size",
    "A1": "structure", "A2": "brightness", "A3": "damping", "A4": "position", "B1": "loop length", "B2": "fading", "B3": "blur", "B4": "drift",
    "MOD1": "brightness", "MOD2": "structure", "P1": "record", "P2": "freeze", "P3": "backwards", "P4": "let|all ring", "VOICE1": "strike / bow|(material)", "VOICE2": "sympathetic|(direction)", "SCALE": "their tuning"}

LABELS["prisma"] = {
    "CLOCK": "LFO speed", "SPREAD": "random / apart", "WIDTH": "LFO shape", **{m: f"LFO {n}" for n, m in enumerate(MOONS, 1)},
    "STEP1": "next held note", "INVERT": "no key held", "THRESHOLD": "hard note", "TOUCH": "key held", "LEVEL1": "volume",
    "SHUFFLE": "echo time", "STEP2": "restart envelopes", "DIR": "centre / sides", "LEVEL2": "bloom", "INTENSITY": "echo amount", "TIME": "echo time",
    "A1": "detune,|then bloom", "A2": "mix", "A3": "wave", "A4": "prism", "B1": "attack", "B2": "release", "B3": "cutoff", "B4": "resonance",
    "MOD1": "cutoff", "MOD2": "wave", "P1": "full|bloom", "P2": "riser", "P3": "gate", "P4": "freeze|the waves", "VOICE1": "fold|(waves)", "VOICE2": "sync|(filter)", "SCALE": "chord"}

LABELS["velluto"] = {
    "CLOCK": "LFO speed", "SPREAD": "random / apart", "WIDTH": "LFO shape", **{m: f"LFO {n}" for n, m in enumerate(MOONS, 1)},
    "STEP1": "next held note", "INVERT": "no key held", "THRESHOLD": "hard note", "TOUCH": "key held", "LEVEL1": "volume",
    "SHUFFLE": "room size", "STEP2": "restart envelopes", "DIR": "layer 1 / 2", "LEVEL2": "ring mod", "INTENSITY": "ensemble", "TIME": "room size",
    "A1": "cutoff", "A2": "resonance", "A3": "envelope|amount", "A4": "layer|balance", "B1": "attack", "B2": "decay", "B3": "sustain", "B4": "release",
    "MOD1": "cutoff", "MOD2": "wave", "P1": "unison", "P2": "glide", "P3": "fast|chorus", "P4": "needs|service", "VOICE1": "wave|(voices)", "VOICE2": "detune|(ring mod)", "SCALE": "age"}

LABELS["orbita"] = {
    "CLOCK": "moon speed", "SPREAD": "random / orbits", "WIDTH": "LFO shape", **{m: f"LFO {n}" for n, m in enumerate(MOONS, 1)},
    "STEP1": "next held note", "INVERT": "no key held", "THRESHOLD": "hard note", "TOUCH": "key held", "LEVEL1": "volume",
    "SHUFFLE": "tides", "STEP2": "collision", "DIR": "left / right", "LEVEL2": "pull", "INTENSITY": "room amount", "TIME": "room size",
    "A1": "pull", "A2": "orbit", "A3": "light", "A4": "hollow", "B1": "swell", "B2": "escape", "B3": "cloud", "B4": "memory",
    "MOD1": "light", "MOD2": "orbit", "P1": "big|bang", "P2": "black|hole", "P3": "weightless", "P4": "slow|time", "VOICE1": "matter|(orbits)", "VOICE2": "tides|(sharing)", "SCALE": "tuning"}

# name: (firmware, heading, knobs, cables, pads, external source)
PATCHES = {
    "plus-1": ("plus", "Two sequences", {"CLOCK": 11, "SPREAD": 2, "WIDTH": "N"}, [("CHARON", "STEP1"), ("STYX", "STEP2")]),
    "plus-2": ("plus", "Repeats and chance", {"CLOCK": 10, "SPREAD": 2, "A2": 2.5, "A4": 10}, [("CHARON", "STEP1")], ("P1", "P2")),
    "plus-3": ("plus", "Moving timbre", {"CLOCK": 11, "SPREAD": 2, "VOICE1": 9}, [("CHARON", "STEP1"), ("STYX", "MOD1"), ("NIX", "STEP2"), ("HYDRA", "DIR")]),
    "plus-4": ("plus", "Notes and rhythm apart", {"CLOCK": 11, "SPREAD": 3}, [("CHARON", "STEP1"), ("STYX", "LEVEL1")]),
    "plus-5": ("plus", "Play two voices at once", {}, [("TOUCH", "STEP2")], ("P1",)),
    "drone-1": ("drone", "Breathing timbre", {"CLOCK": 10, "SPREAD": "N", "WIDTH": "N", "VOICE1": "N", "VOICE2": 10}, [("CHARON", "MOD1"), ("NIX", "MOD2")]),
    "drone-2": ("drone", "Tides", {"CLOCK": 9, "SPREAD": 1, "TIME": 8, "INTENSITY": 2}, [("STYX", "LEVEL1"), ("HYDRA", "LEVEL2")]),
    "drone-3": ("drone", "Slow, uncertain tuning", {"CLOCK": 9, "SPREAD": "L"}, [("CHARON", "STEP1"), ("KERBEROS", "STEP2")]),
    "drone-4": ("drone", "Everything moves", {"CLOCK": 10, "SPREAD": 3, "TIME": 3, "INTENSITY": 1}, [("CHARON", "MOD1"), ("STYX", "MOD2"), ("NIX", "DIR"), ("KERBEROS", "STEP2")]),
    "drone-5": ("drone", "Play the swells", {"INTENSITY": 2, "TIME": 8}, [("TOUCH", "LEVEL1")], ("P2",)),
    "techno-1": ("techno", "First groove, no cables", {"CLOCK": "N", "SPREAD": "N", "WIDTH": 11, "B1": 10, "B2": 9, "B3": 9, "B4": 9, "VOICE1": 10, "VOICE2": "N", "TIME": 2, "INTENSITY": 10}, []),
    "techno-2": ("techno", "Drums move the sound", {"VOICE1": 9, "VOICE2": 10}, [("STYX", "MOD1"), ("KERBEROS", "MOD2")]),
    "techno-3": ("techno", "Bass follows the percussion", {"B4": 1}, [("KERBEROS", "STEP1")]),
    "techno-4": ("techno", "Busy first beat, accented bass", {"B1": 10, "B3": 9}, [("HYDRA", "DIR"), ("CHARON", "LEVEL1")]),
    "techno-5": ("techno", "Follow other gear", {}, [("EXT", "STEP2")], (), ("other gear: clock", M + 5 * W)),
    "turing-1": ("turing", "Catch a melody, no cables", {"CLOCK": 10, "SPREAD": "N", "A1": "N", "A2": 11, "A3": 10, "A4": "N"}, [], ("P1",)),
    "turing-2": ("turing", "Loop 1 drives loop 2", {"A1": 4, "B1": "R", "B2": 9}, [("CHARON", "STEP2")]),
    "turing-3": ("turing", "Bits shape the sound", {"VOICE1": 9, "VOICE2": 9}, [("STYX", "MOD1"), ("NIX", "MOD2")]),
    "turing-4": ("turing", "There and back", {"B1": "R"}, [("STYX", "DIR")]),
    "saudade-1": ("saudade", "Found in the attic", {"SCALE": 7.5, "A2": 1, "A3": 1, "B1": 1, "B2": 11, "B3": 11, "B4": 10, "VOICE1": 9, "VOICE2": 1, "TIME": 9, "INTENSITY": 11}, []),
    "saudade-2": ("saudade", "The moon plays your chord", {"SCALE": 2, "CLOCK": 2, "A2": 1, "VOICE2": 9, "TIME": 2, "INTENSITY": "N"}, [("CHARON", "STEP1")]),
    "saudade-3": ("saudade", "It breaks when you let go", {"SCALE": "N", "A2": 3, "B4": "L", "VOICE2": 11, "TIME": 9, "INTENSITY": 1}, [("INVERT", "LEVEL2")]),
    "saudade-4": ("saudade", "Tides", {"SCALE": 8.5, "CLOCK": 11, "A1": 11, "A2": 3, "A3": 3, "VOICE1": 2, "TIME": 8, "INTENSITY": 2}, [("CHARON", "LEVEL1"), ("NIX", "MOD1"), ("KERBEROS", "DIR")]),
    "saudade-5": ("saudade", "Dying batteries", {"SCALE": 4, "CLOCK": 11, "SPREAD": "L", "B1": 10, "VOICE2": 3, "TIME": 9, "INTENSITY": 11}, [("HYDRA", "SHUFFLE"), ("CHARON", "MOD2"), ("STYX", "STEP2")]),
    "kometa-1": ("kometa", "Cold bass", {"A1": 10, "A2": 1, "A3": 3, "A4": 1, "B2": 11, "B3": 9, "B4": 9, "VOICE1": 11, "VOICE2": 1, "INTENSITY": 9}, []),
    "kometa-2": ("kometa", "Engine room", {"A1": 10, "A3": 2, "B1": 9, "B2": "N", "B3": 9, "CLOCK": 1, "VOICE2": "R", "TIME": 2, "INTENSITY": 11}, [("HYDRA", "STEP2")], ("P1",)),
    "kometa-3": ("kometa", "The moon plays your chord", {"A1": 11, "A2": 1, "B2": 10, "B3": 9, "CLOCK": 2, "SPREAD": 3, "TIME": 2, "INTENSITY": 10}, [("CHARON", "STEP1"), ("STYX", "MOD1")]),
    "kometa-4": ("kometa", "Quarrel", {"A1": "N", "B1": 11, "B4": 1, "CLOCK": 11, "VOICE1": 9, "SCALE": 9, "TIME": 2, "INTENSITY": 11}, [("NIX", "LEVEL2"), ("KERBEROS", "DIR")]),
    "kometa-5": ("kometa", "Lost satellite", {"A1": 1, "A2": 2, "B1": "N", "B4": 2, "CLOCK": 11, "SPREAD": "L", "VOICE1": 10, "TIME": "N", "INTENSITY": 2}, [("STYX", "SHUFFLE"), ("CHARON", "MOD2")]),
    "marea-1": ("marea", "Harp by the sea", {"A1": 8, "A2": "N", "A3": 1, "A4": 10, "B1": 3, "B2": 1, "B3": 10, "B4": 9, "VOICE2": 10, "TIME": 2, "INTENSITY": 10}, []),
    "marea-2": ("marea", "The moon plays your chord", {"A2": 1, "A3": 2, "B2": 1, "CLOCK": 2, "SPREAD": 3, "VOICE2": 11, "TIME": 2, "INTENSITY": 11}, [("CHARON", "STEP1"), ("STYX", "MOD1")]),
    "marea-3": ("marea", "Slow bows", {"A2": 11, "A3": 2, "B2": 2, "B3": 1, "B4": 11, "VOICE1": "R", "CLOCK": 10, "TIME": 3, "INTENSITY": 1}, [("CHARON", "LEVEL1"), ("NIX", "MOD2")]),
    "marea-4": ("marea", "The tide turns", {"B1": 4, "B2": 3, "B3": 11, "CLOCK": 10, "SPREAD": 3, "TIME": 2, "INTENSITY": 10}, [("KERBEROS", "DIR"), ("STYX", "SHUFFLE")]),
    "marea-5": ("marea", "Only what you let go", {"A2": 1, "A3": 2, "B2": 3, "B3": 2, "TIME": 2, "INTENSITY": 11}, [("INVERT", "LEVEL2")], ("P4",)),
    "prisma-1": ("prisma", "Big chords", {"A1": 11, "A2": 2, "A3": "L", "A4": 8, "B1": 8, "B2": 11, "B3": 2, "B4": 9, "TIME": 2, "INTENSITY": 10}, []),
    "prisma-2": ("prisma", "One finger, whole chord", {"A1": "R", "A2": 3, "A3": 9, "A4": 10, "B1": 10, "B2": 1, "B3": 1, "SCALE": 1, "TIME": 2, "INTENSITY": 11}, []),
    "prisma-3": ("prisma", "Slow light", {"A1": 10, "A2": 2, "A3": "N", "A4": 3, "B1": 1, "B2": 2, "B3": 1, "CLOCK": 10, "SPREAD": 3, "TIME": 3, "INTENSITY": 1}, [("NIX", "MOD1")]),
    "prisma-4": ("prisma", "The moon opens the flower", {"A1": 10, "A2": 3, "A3": 9, "B1": 9, "B2": "N", "B3": 1, "SCALE": 11, "CLOCK": 11, "TIME": 2, "INTENSITY": 11}, [("CHARON", "LEVEL2"), ("STYX", "DIR")]),
    "prisma-5": ("prisma", "Running lights", {"A1": 10, "A2": 1, "A3": 11, "A4": 11, "B1": "L", "B2": 10, "B3": "N", "B4": 11, "CLOCK": 3, "TIME": 1, "INTENSITY": "N"}, [("CHARON", "STEP1"), ("STYX", "MOD2")]),
    "velluto-1": ("velluto", "Slow brass", {"A1": 10, "A2": 9, "A3": 3, "A4": "N", "B1": 11, "B2": 1, "B3": 1, "B4": 11, "VOICE1": 10, "VOICE2": 11, "SCALE": 11, "TIME": 1, "INTENSITY": 11}, []),
    "velluto-2": ("velluto", "Rain on the city", {"A1": 11, "A3": 1, "A4": 1, "B1": 1, "B2": 1, "B3": 2, "B4": 2, "VOICE1": 1, "VOICE2": "N", "SCALE": "N", "CLOCK": 9, "TIME": 3, "INTENSITY": 2}, [("CHARON", "MOD1"), ("NIX", "MOD2")]),
    "velluto-3": ("velluto", "Round bass", {"A1": 9, "A2": 11, "A3": 3, "A4": 10, "B1": "L", "B2": 11, "B3": 9, "B4": 8, "VOICE1": 11, "VOICE2": 1, "SCALE": 10, "TIME": 8, "INTENSITY": "L"}, [], ("P1",)),
    "velluto-4": ("velluto", "The moon plays your chord", {"A1": 11, "A2": 11, "A3": 2, "B1": "L", "B2": 11, "B3": 9, "B4": 11, "VOICE1": "N", "SCALE": 11, "CLOCK": 2, "TIME": 2, "INTENSITY": 1}, [("CHARON", "STEP1"), ("STYX", "DIR")]),
    "velluto-5": ("velluto", "Bells in an old tower", {"A1": 1, "A3": 1, "B1": "L", "B2": 1, "B3": 8, "B4": 2, "VOICE1": 9, "SCALE": 2, "CLOCK": 11, "TIME": 4, "INTENSITY": 10}, [("HYDRA", "LEVEL2")]),
    "orbita-1": ("orbita", "Chords that fly", {"A1": 11, "A2": 10, "A3": "N", "A4": "N", "B1": 8, "B2": 10, "B3": 10, "B4": 9, "VOICE1": 3, "VOICE2": "L", "SCALE": "L", "TIME": 1, "INTENSITY": 10}, []),
    "orbita-2": ("orbita", "Five moons, one ocean", {"A1": 1, "A2": 11, "A3": 1, "B1": 11, "B2": 1, "B3": 2, "VOICE1": "R", "VOICE2": 2, "CLOCK": 1, "SPREAD": "N", "TIME": 3, "INTENSITY": 1}, [("HYDRA", "MOD1")]),
    "orbita-3": ("orbita", "One moon draws a melody", {"A1": 9, "A2": 9, "A3": "N", "B2": 9, "B3": 9, "VOICE1": 2, "CLOCK": 2, "TIME": 2, "INTENSITY": 11}, [("CHARON", "STEP1"), ("STYX", "DIR")]),
    "orbita-4": ("orbita", "Bells collide", {"A1": 8, "A2": 11, "A3": 1, "A4": 3, "B1": "L", "B2": 1, "B3": 1, "VOICE1": 1, "SCALE": 3, "CLOCK": 1, "TIME": 3, "INTENSITY": "N"}, [("NIX", "STEP2")]),
    "orbita-5": ("orbita", "What it remembers", {"A1": 1, "A2": 11, "A3": 11, "B1": 11, "B2": 11, "B3": 4, "B4": "R", "VOICE1": 3, "SCALE": "N", "TIME": 3, "INTENSITY": 1}, [("TOUCH", "SHUFFLE")]),
    "turing-5": ("turing", "Rhythm follows melody", {"SPREAD": 2}, [("HYDRA", "STEP2"), ("THRESHOLD", "SHUFFLE")]),
}


# ------------------------------------------------------------------ small explanatory pictures
def pads_picture(fw, rows):
    w, h = 900, 66 + 84 * len(rows)
    b = [rect(24, 20, 6, 24, INFO[fw][1], 3), text(40, 39, "Pads", 20, TEXT, "start", 700),
         circle(560, 33, 6, AMBER), text(574, 38, "press", 13, MUTED, "start")]
    if fw not in SYNTHS:
        b += [circle(630, 33, 6, "#5ad1c8"), text(644, 38, "then press while holding", 13, MUTED, "start")]
    for r, (gesture, down, second, result) in enumerate(rows):
        y = 66 + 84 * r
        b.append(rect(24, y, w - 48, 74, CELL))
        b.append(text(44, y + 42, gesture, 15, AMBER, "start", 700))
        for p in range(4):
            x = 300 + p * 58
            on = p in down or p in second
            b.append(rect(x, y + 14, 46, 46, AMBER if p in down else "#5ad1c8" if p in second else "#2b3044", 11, LINE))
            b.append(text(x + 23, y + 42, str(p + 1), 15, BG if on else MUTED, weight=700))
        for n, l in enumerate(result.split("|")):
            b.append(text(556, y + (42 if "|" not in result else 33 + 18 * n), l, 14, TEXT, "start"))
    save(f"pads-{fw}", w, h, b, f"{INFO[fw][0]} pad gestures")


ABOUT = {"plus": "16-step sequencing", "drone": "two chords, smooth moons", "techno": "drums and acid bass", "turing": "melodies that mutate",
         "saudade": "broken tape machine", "kometa": "two voices that fight", "marea": "strings, fading loop", "prisma": "supersaw that blooms", "velluto": "vintage polysynth", "orbita": "sound with gravity"}


def start_pads(f):
    return SYNTHS[f][2] if f in SYNTHS else [list(FW).index(f) + 1]


def choose_picture():
    rows, step = list(INFO), 58
    w, h = 900, 60 + step * (len(rows) + 1) + 10
    b = [rect(24, 20, 6, 24, AMBER, 3), text(40, 39, "Hold while switching on", 20, TEXT, "start", 700)]
    for r, f in enumerate([*rows, None]):
        y, on = 60 + step * r, start_pads(f) if f else []
        title, colour = INFO[f][:2] if f else ("LAST ONE USED", TEXT)
        b.append(rect(24, y, w - 48, step - 8, CELL, 12, colour if f else LINE, 1.5))
        b.append(text(44, y + 31, ("Pads " if len(on) > 1 else "Pad ") + " + ".join(map(str, on)) if f else "No pad", 15, colour, "start", 700))
        for p in range(4):
            x = 150 + p * 50
            b.append(rect(x, y + 6, 38, 38, colour if p + 1 in on else "#2b3044", 9, LINE) + text(x + 19, y + 30, str(p + 1), 14, BG if p + 1 in on else MUTED, weight=700))
        b.append(text(380, y + 31, title, 18, colour, "start", 700))
        if f:
            b.append(text(520, y + 31, ABOUT[f], 14, TEXT, "start") + icon(f, 752, y + 8, 100, 34))
    save("choose", w, h, b, "Hold while switching on: " + ", ".join(f"pad{'s' if len(start_pads(f)) > 1 else ''} {' and '.join(map(str, start_pads(f)))} for {INFO[f][0].capitalize()}" for f in rows) + ", or no pad for the last one used")


def leds_picture(fw, rows):
    """rows: (where, list of 4 brightness 0..1, meaning)"""
    w, h = 900, 66 + 58 * len(rows)
    b = [rect(24, 20, 6, 24, INFO[fw][1], 3), text(40, 39, "Lights", 20, TEXT, "start", 700)]
    for r, (where, lv, meaning) in enumerate(rows):
        y = 66 + 58 * r
        b.append(rect(24, y, w - 48, 48, CELL) + text(44, y + 30, where, 14, MUTED, "start"))
        for k, v in enumerate(lv):
            x = 310 + 44 * k
            b.append(circle(x, y + 24, 10, "#0c0e14", LINE, 2))
            if v:
                b.append(circle(x, y + 24, 9, "#ffe066", extra=f"opacity='{v}'"))
        b.append(text(500, y + 30, meaning, 14, TEXT, "start"))
    save(f"leds-{fw}", w, h, b, f"{INFO[fw][0]} light meanings")


def flow_picture(fw, boxes, arrows, h=250):
    """boxes: id: (x, y, title, subtitle)"""
    w, bw, bh = 1000, 158, 62
    b = [f"<defs><marker id='a' viewBox='0 0 8 8' refX='7' refY='4' markerWidth='7' markerHeight='7' orient='auto'><path d='M0 0L8 4L0 8z' fill='{MUTED}'/></marker></defs>",
         rect(24, 20, 6, 24, INFO[fw][1], 3), text(40, 39, "Signal flow", 20, TEXT, "start", 700)]
    for a, z in arrows:
        x1, y1, x2, y2 = boxes[a][0] + bw, boxes[a][1] + bh / 2, boxes[z][0], boxes[z][1] + bh / 2
        mid = (x1 + x2) / 2
        b.append(f"<path d='M{x1} {y1}C{mid} {y1} {mid} {y2} {x2 - 3} {y2}' fill='none' stroke='{MUTED}' stroke-width='2' marker-end='url(#a)'/>")
    for x, y, t, s in boxes.values():
        b.append(rect(x, y, bw, bh, CELL, 10, INFO[fw][1]) + text(x + bw / 2, y + 27, t, 14, weight=700) + text(x + bw / 2, y + 45, s, 11, MUTED))
    save(f"flow-{fw}", w, h, b, f"{INFO[fw][0]} signal flow")


def wave(x, y, w, h, f, col, n=160, sw=3):
    pts = " ".join(f"{x + w * i / n:.1f},{y + h * (1 - f(i / n)):.1f}" for i in range(n + 1))
    return f"<polyline points='{pts}' fill='none' stroke='{col}' stroke-width='{sw}' stroke-linejoin='round'/>"


def lfo_shape(p, width):  # same formula as MoonLfos::shape in firmware/src/drone/lfo.h
    s = math.sin(2 * math.pi * p)
    if width < 0.47:
        a = (0.47 - width) / 0.47
        r, q = 0.5 + 0.45 * a, (p + 0.25) % 1
        x = q / r if q < r else (1 - q) / (1 - r)
        soft = 0.5 - 0.5 * math.cos(math.pi * x)
        return soft + a * (x - soft)
    if width > 0.53:
        k = 1 + 12 * (width - 0.53) / 0.47
        return 0.5 + 0.5 * math.tanh(k * s) / math.tanh(k)
    return 0.5 + 0.5 * s


def lfo_picture():
    w, h = 900, 380
    b = [rect(24, 20, 6, 24, FW["drone"][1], 3), text(40, 39, "WIDTH: the shape of the LFOs", 18, TEXT, "start", 700), text(40, 215, "SPREAD: how the five moons relate", 18, TEXT, "start", 700)]
    for k, (v, name) in enumerate(((0, "left: slow rise, quick fall"), (0.5, "noon: sine"), (1, "right: soft square"))):
        x = 24 + 288 * k
        b.append(rect(x, 58, 276, 122, CELL) + wave(x + 16, 72, 244, 66, lambda t: lfo_shape(2 * t % 1, v), FW["drone"][1]) + text(x + 138, 166, name, 13, MUTED))
    rnd = [[0.2, 0.7, 0.4, 0.9, 0.3, 0.6], [0.8, 0.3, 0.5, 0.1, 0.7, 0.4], [0.5, 0.9, 0.2, 0.6, 0.8, 0.1]]

    def smooth(pts, t):
        t *= len(pts) - 1
        i = min(int(t), len(pts) - 2)
        return pts[i] + (pts[i + 1] - pts[i]) * (0.5 - 0.5 * math.cos(math.pi * (t - i)))
    for k, name in enumerate(("left: smooth random", "noon: same speed, evenly spaced", "right: speeds drift apart")):
        x = 24 + 288 * k
        b.append(rect(x, 234, 276, 122, CELL) + text(x + 138, 342, name, 13, MUTED))
        for m in range(3):
            f = (lambda t, m=m: smooth(rnd[m], t)) if k == 0 else (lambda t, m=m: lfo_shape((2 * t + 0.2 * m) % 1, 0.5)) if k == 1 else (lambda t, m=m: lfo_shape(2 * t * (1, 1.272, 1.618)[m] % 1, 0.5))
            b.append(wave(x + 16, 248, 244, 66, f, CABLE[m], sw=2.5))
    save("drone-lfos", w, h, b, "Drone LFO shapes and moon relations")


def cable_picture():
    w, h = 900, 236
    b = [rect(24, 20, 6, 24, FW["drone"][1], 3), text(40, 39, "How a moon becomes a smooth LFO", 18, TEXT, "start", 700)]
    names = ("1  The LFO inside Pluto", "2  Sent as a very fast on/off stream", "3  Recognised and applied exactly")
    f = lambda t: lfo_shape(t, 0.5)
    for k, name in enumerate(names):
        x = 24 + 288 * k
        b.append(rect(x, 58, 276, 152, CELL) + text(x + 138, 194, name, 13, MUTED))
        if k != 1:
            b.append(wave(x + 16, 76, 244, 84, f, FW["drone"][1] if k == 0 else "#5ad1a0"))
        else:
            err, d = 0, ""
            for i in range(61):
                err += 0.1 + 0.8 * f(i / 61)
                bit = err >= 1
                err -= bit
                y = 76 if bit else 160
                d += f"{'M' if not d else 'L'}{x + 16 + 4 * i} {y}H{x + 20 + 4 * i}"
            b.append(f"<path d='{d}' fill='none' stroke='{AMBER}' stroke-width='1.8'/>")
        if k:
            b.append(text(x - 6, 124, "›", 26, MUTED))
    save("drone-cable", w, h, b, "How the drone firmware turns on/off jacks into smooth LFOs")


def density_picture():
    src = (ROOT / "firmware/src/techno/groove.h").read_text()
    block = src[src.index("PATTERN[4][16]"):]
    rows = [[int(v) for v in re.findall(r"\d+", m)] for m in re.findall(r"\{([\d, ]+)\}", block[:block.index("};")])][:4]
    assert [len(r) for r in rows] == [16] * 4
    w, h = 900, 418
    b = [rect(24, 20, 6, 24, FW["techno"][1], 3), text(40, 39, "What the density knobs add", 18, TEXT, "start", 700)]
    for k, (hour, den) in enumerate(((10, 75 / 270), (12, 0.5), (2, 195 / 270))):
        x = 24 + 288 * k
        b.append(rect(x, 58, 276, 336, CELL) + text(x + 138, 84, "noon" if hour == 12 else f"{hour} o'clock", 14, AMBER, weight=700))
        for d, (name, row) in enumerate(zip(("kick", "snare", "hats", "percussion"), rows)):
            y = 104 + 72 * d
            b.append(text(x + 16, y + 10, name, 12, MUTED, "start"))
            for s, v in enumerate(row):
                on = den * 100 >= v
                b.append(rect(x + 14 + 15.6 * s, y + 20, 13, 30, FW["techno"][1] if on else "#2b3044" if s % 4 else "#3d445c", 3))
    save("techno-density", w, h, b, "Techno drum patterns at three density settings")


def register_picture():
    w, h = 900, 262
    b = [f"<defs><marker id='r' viewBox='0 0 8 8' refX='7' refY='4' markerWidth='6' markerHeight='6' orient='auto'><path d='M0 0L8 4L0 8z' fill='{AMBER}'/></marker></defs>",
         rect(24, 20, 6, 24, FW["turing"][1], 3), text(40, 39, "One loop of 8 bits", 18, TEXT, "start", 700)]
    bits = [1, 0, 1, 1, 0, 0, 1, 0]
    for i, v in enumerate(bits):
        x = 160 + 74 * i
        b.append(rect(x, 92, 62, 62, FW["turing"][1] if v else "#2b3044", 10) + text(x + 31, 131, str(v), 22, BG if v else MUTED, weight=700))
        if i < 4:
            b.append(text(x + 31, 82, ("CHARON", "STYX", "NIX", "KERBEROS")[i], 10.5, MUTED))
    b.append(f"<path d='M752 123H812V196H92V123H154' fill='none' stroke='{AMBER}' stroke-width='3' marker-end='url(#r)'/>")
    b.append(rect(330, 172, 240, 48, CELL, 10, AMBER) + text(450, 192, "chance knob", 13, AMBER, weight=700) + text(450, 209, "keep the bit, or flip it?", 12, MUTED))
    b.append(text(450, 246, "Every step, the row moves right. The last bit returns to the start. All eight bits together set the note.", 13, TEXT))
    save("turing-register", w, h, b, "How a Turing loop works")


def back_picture():
    w, h = 900, 190
    b = [text(24, 36, "Back panel", 18, TEXT, "start", 700), rect(24, 54, 852, 112, CELL, 10, LINE)]
    items = [("VOLUME", 90, "wheel"), ("AUDIO OUT", 190, "jack"), ("AUDIO IN", 285, "jack"), ("MIDI OUT", 380, "jack"), ("MIDI IN", 475, "jack"),
             ("SYNC", 570, "jack"), ("POWER", 660, "sw"), ("USB", 750, "usb"), ("PROGRAM", 832, "btn")]
    for name, x, k in items:
        hot = name in ("USB", "PROGRAM", "AUDIO OUT", "VOLUME")
        c = AMBER if hot else "#5d6479"
        b.append(text(x, 80, name, 11, c if hot else MUTED, weight=700))
        b.append({"wheel": rect(x - 32, 108, 64, 12, c, 5), "jack": circle(x, 114, 16, "#0c0e14", c, 4), "sw": rect(x - 14, 106, 28, 15, "#0c0e14", 3, c, 2),
                  "usb": rect(x - 20, 107, 40, 15, "#0c0e14", 7, c, 3), "btn": circle(x, 114, 6, c)}[k])
    b.append(text(832, 148, "press, don't hold", 11, AMBER))
    save("back-panel", w, h, b, "Back panel, with volume, audio out, USB and the program button highlighted")


def banner():
    w, h = 1200, 410
    b = [text(60, 84, "Alternative firmwares for Pluto", 42, TEXT, "start", 700), text(60, 120, "Ten new instruments for the Modern Sounds Pluto synthesizer. Unofficial, open source.", 18, MUTED, "start")]
    for row, (group, y) in enumerate(((FW, 150), (SYNTHS, 272))):
        cw = (1080 - 16 * (len(group) - 1)) / len(group)
        for k, f in enumerate(group):
            x, c = round(60 + (cw + 16) * k, 1), INFO[f][1]
            b.append(rect(x, y, round(cw, 1), 106, CELL, 12, c, 1.5) + text(x + 16, y + 31, INFO[f][0], 17, c, "start", 700) + text(x + 16, y + 90, ABOUT[f], 14 if len(group) < 5 else 13, TEXT, "start"))
            b.append(icon(f, round(x + cw - 100, 1), y + 14, 84, 44) if len(group) < 5 else icon(f, round(x + cw - 64, 1), y + 38, 52, 32))
    save("banner", w, h, b, "Alternative firmwares for Pluto: " + ", ".join(v[0].capitalize() for v in INFO.values()))


def icon(f, x, y, w, h):
    c = INFO[f][1]
    if f == "saudade":  # two reels, the tape between them
        r, y0 = h * .42, y + h * .44
        reels = "".join(circle(cx, y0, r, BG, c, 2.5) + circle(cx, y0, 2.5, c) + "".join(circle(round(cx + r * .55 * math.cos(q), 1), round(y0 + r * .55 * math.sin(q), 1), 2.2, MUTED) for q in (0.3, 2.4, 4.5)) for cx in (x + w * .25, x + w * .75))
        return f"<path d='M{x + w * .25} {y + h}H{x + w * .75}' stroke='{CABLE[1]}' stroke-width='2'/>" + reels
    if f == "kometa":  # a comet with two crossing tails
        tails = "".join(wave(x, y, w * .8, h, lambda u, k=k: .5 + k * .42 * (1 - u) * math.sin(9 * (1 - u)), col, sw=sw) for k, col, sw in ((1, CABLE[0], 2), (-1, c, 3)))
        return tails + circle(x + w * .84, y + h / 2, h * .19, BG, c, 3)
    if f == "marea":  # waves of the tide
        return "".join(wave(x, y, w, h, lambda u, k=k: .8 - .3 * k + .13 * math.sin(7 * u + 1.4 * k) * math.sin(math.pi * u), col, sw=sw) for k, col, sw in ((0, CABLE[0], 2), (1, MUTED, 2), (2, c, 3)))
    if f == "prisma":  # one ray in, seven out
        cx, cy, r = x + w * .42, y + h * .56, h * .46
        ray = lambda x1, y1, x2, y2, col, sw: f"<path d='M{x1:.1f} {y1:.1f}L{x2:.1f} {y2:.1f}' stroke='{col}' stroke-width='{sw}' stroke-linecap='round'/>"
        rays = ray(x, cy + r * .3, cx, cy, TEXT, 2) + "".join(ray(cx + r * .3, cy, x + w, cy + (n - 3) * h * .13, (c, CABLE[0], AMBER)[n % 3], 2) for n in range(7))
        return rays + f"<path d='M{cx - r:.1f} {cy + r * .8:.1f}L{cx:.1f} {cy - r:.1f}L{cx + r:.1f} {cy + r * .8:.1f}Z' fill='none' stroke='{c}' stroke-width='3' stroke-linejoin='round'/>"
    if f == "velluto":  # six knobs, never quite equal
        out = ""
        for n in range(6):
            cx, cy, r, q = x + w * (n % 3 + .5) / 3, y + h * (.24 if n < 3 else .76), h * .19, -1.57 + (.5, .7, .45, -.6, -.3, -.55)[n]
            out += circle(round(cx, 1), round(cy, 1), round(r, 1), BG, c if n < 3 else CABLE[0], 2.5) + f"<path d='M{cx:.1f} {cy:.1f}L{cx + r * .8 * math.cos(q):.1f} {cy + r * .8 * math.sin(q):.1f}' stroke='{TEXT}' stroke-width='2'/>"
        return out
    if f == "orbita":  # a planet, two orbits and their tones
        cx, cy = x + w / 2, y + h / 2
        out = "".join(f"<ellipse cx='{cx:.1f}' cy='{cy:.1f}' rx='{w * a:.1f}' ry='{h * b:.1f}' transform='rotate({q} {cx:.1f} {cy:.1f})' fill='none' stroke='{col}' stroke-width='2'/>" for a, b, q, col in ((.46, .2, -14, MUTED), (.3, .34, 12, CABLE[0])))
        return out + circle(round(cx, 1), round(cy, 1), round(h * .16, 1), c) + "".join(circle(round(cx + w * a, 1), round(cy + h * b, 1), 2.6, TEXT) for a, b in ((-.42, .2), (.38, -.27), (.13, .33), (-.2, -.26)))
    if f == "drone":
        return wave(x, y, w, h, lambda t: lfo_shape(1.5 * t % 1, 0.5), c) + wave(x, y, w, h, lambda t: lfo_shape((1.5 * t + 0.35) % 1, 0.5), CABLE[1], sw=2)
    if f == "plus":
        return "".join(rect(x + w / 8 * i, y + h - hh * h, w / 8 - 3, hh * h, c, 2) for i, hh in enumerate((.4, .7, .5, 1, .3, .8, .6, .9)))
    if f == "techno":
        return "".join(rect(x + w / 16 * i, y + h / 4 * r, w / 16 - 2, h / 4 - 3, c if i % m == o else "#2b3044", 1) for r, (m, o) in enumerate(((4, 2), (8, 4), (4, 0), (3, 1))) for i in range(16))
    return "".join(circle(x + w / 8 * (i + .5), y + h / 2, 5.5, c if v else "#2b3044") for i, v in enumerate((1, 0, 1, 1, 0, 0, 1, 0)))


def knob_value(v):  # knob position 0..1 for a picture's knob setting
    return round((hour_angle(v) + 135) / 270, 4)


def export():
    """panel.json: the same layout, labels and patches, for the web simulators."""
    data = {"controls": {i: {"col": c, "row": r, "kind": k, "name": n} for i, (c, r, k, n) in PANEL.items()}, "firmwares": {}}
    for f, (title, colour) in FW.items():
        data["firmwares"][f] = {"title": title, "pad": list(FW).index(f) + 1, "colour": colour, "labels": LABELS[f], "patches": [
            {"id": n, "name": h, "knobs": {i: knob_value(v) for i, v in k.items()}, "cables": [list(c[:2]) for c in cables], "pads": list(rest[0]) if rest else []}
            for n, (pf, h, k, cables, *rest) in PATCHES.items() if pf == f]}
    data["synths"] = {f: {"title": title, "pads": pads, "colour": colour, "labels": LABELS[f], "patches": [
        {"id": n, "name": h, "knobs": {i: knob_value(v) for i, v in k.items()}, "cables": [list(c[:2]) for c in cables], "pads": list(rest[0]) if rest else []}
        for n, (pf, h, k, cables, *rest) in PATCHES.items() if pf == f]} for f, (title, colour, pads) in SYNTHS.items()}
    (OUT / "panel.json").write_text(json.dumps(data, indent=1) + "\n")


def synth_pictures():
    pads = {
        "saudade": ["The tape stops, and starts again|when you let go", "Failure at its maximum, with more wow", "The last moment repeats:|play over it", "Half speed: one octave down"],
        "kometa": ["Notes go on after you let go", "Scream: the filter sings,|in tune with the note", "The voices attack each other", "One octave down"],
        "marea": ["Record: your notes go into the loop|at full level", "Freeze: the loop stops fading|and takes nothing new", "The loop plays backwards", "Everything rings, like a|piano with the pedal down"],
        "prisma": ["Full bloom: the chord opens", "Riser: nine seconds up.|Let go to drop", "Gate: HYDRA chops the sound", "Freeze the waves where they are"],
        "velluto": ["Unison: all five voices on one note", "Glide: notes slide into each other", "Fast chorus: speeds up like a motor", "Needs service: 50 years old"],
        "orbita": ["Big Bang: all tones fly apart.|Let go, and they come back", "Black hole: everything falls|into the lowest note", "Weightless: no gravity,|the tones drift on", "Slow time: the orbits|at one eighth of their speed"],
    }
    for f, what in pads.items():
        pads_picture(f, [(f"Pad {n + 1}", [n], [], w) for n, w in enumerate(what)])
    moons, effects = ("Moons", [.2, .5, .8, 1], "Fade with their LFOs"), ("Sequence 1", [0, 1, 0, 0], "Pad effects that are on (here pad 2)")
    leds_picture("saudade", [moons, effects, ("Sequence 2", [1, 1, 0, 0], "The first four voices that play"), ("SCALE", [1, 0, 1], "Change with the sound"), ("TIME", [1], "Reverb. Dark: delay")])
    leds_picture("kometa", [moons, effects, ("Sequence 2, knobs 1 and 2", [1, 1, 0, 0], "Voice 1 and voice 2 sound"), ("Sequence 2, knobs 3 and 4", [0, 0, 1, 0], "Their envelopes rise (here voice 1)"),
                            ("SCALE", [0, 1, 0], "Filter: low-pass, band-pass, one of each"), ("TIME", [1], "The delay bends itself")])
    leds_picture("marea", [moons, effects, ("Sequence 2", [0, 0, 1, 0], "Where the loop is playing"), ("SCALE", [1, 0, 0], "Material: string, glass, metal")])
    leds_picture("prisma", [moons, effects, ("Sequence 2", [1, 1, 0, 0], "The first four voices that sound"), ("SCALE", [1, 0, 0], "Waves: analog, voices and glass, digital"), ("TIME", [1], "The detune has become a chord")])
    leds_picture("velluto", [moons, effects, ("Sequence 2", [1, 1, 0, 0], "The first four voices that sound"), ("SCALE", [1, 0, 0], "Five voices, unison, two notes"), ("TIME", [1], "The ring modulator is on")])
    leds_picture("orbita", [moons, effects, ("Sequence 2", [1, 1, 0, 0], "The first four planets: notes that you hold"), ("SCALE", [1, 0, 0], "Orbits: round, elliptic, chaotic"), ("TIME", [1], "Free tones sound: the cloud")])
    keys, out = (24, 134, "MIDI notes", "keyboard or computer"), (818, 134, "Audio out", "stereo")
    flow_picture("saudade", {"k": keys, "s": (222, 134, "Sampler", "12 sounds, 5 notes"), "t": (420, 134, "Tape machine", "12 machines"), "f": (620, 134, "Space", "reverb or delay"), "o": out}, ["ks", "st", "tf", "fo"], 276)
    flow_picture("kometa", {"k": keys, "a": (290, 80, "Voice 1", "oscillator, filter"), "b": (290, 188, "Voice 2", "oscillator, filter"), "f": (556, 134, "Two delays", "then distortion"), "o": out}, ["ka", "kb", "af", "bf", "fo"], 276)
    flow_picture("marea", {"k": keys, "a": (222, 134, "Five voices", "and six strings that ring"), "l": (420, 134, "Loop", "up to 4 seconds"), "f": (620, 134, "Room", "any size"), "o": out}, ["ka", "al", "lf", "fo"], 276)
    flow_picture("prisma", {"k": keys, "a": (222, 134, "Five voices", "7 oscillators each"), "l": (420, 134, "Filter", "with envelope"), "f": (620, 134, "Echoes", "from side to side"), "o": out}, ["ka", "al", "lf", "fo"], 276)
    flow_picture("velluto", {"k": keys, "a": (222, 80, "Layer 1", "3 oscillators, ladder"), "b": (222, 188, "Layer 2", "3 oscillators, ladder"), "r": (420, 134, "Ring modulator", "off, soft, wild"), "f": (620, 134, "Ensemble", "then a room"), "o": out}, ["ka", "kb", "ar", "br", "rf", "fo"], 276)
    flow_picture("orbita", {"k": keys, "a": (222, 80, "Planets", "up to 5 held notes"), "b": (222, 188, "Memory", "your favourite notes"), "r": (420, 134, "Swarm", "144 pure tones"), "f": (620, 134, "Room", "any size"), "o": out}, ["ka", "kb", "ar", "br", "rf", "fo"], 276)


def main():
    for old in OUT.glob("*.svg"):
        old.unlink()
    for f in INFO:
        assert set(LABELS[f]) == set(PANEL), set(PANEL) ^ set(LABELS[f])
        w, h, b = panel(f, "What each control does", LABELS[f])
        save(f"panel-{f}", w, h, b, f"{INFO[f][0]} panel: what each control does")
    for name, (f, heading, knobs, cables, *rest) in PATCHES.items():
        for a, z in cables:
            assert (a == "EXT" or PANEL[a][2] == "out") and PANEL[z][2] == "in", (name, a, z)
        w, h, b = panel(f, heading, None, knobs, cables, rest[0] if rest else (), rest[1] if len(rest) > 1 else None)
        save(f"patch-{name}", w, h, b, f"{INFO[f][0]} patch: {heading}")
    pads_picture("plus", [("Tap", [1], [], "Reverse point on that step"), ("Hold 0.3 s", [1], [], "Select page 2 (steps 5 to 8)"),
                          ("Hold, add another", [1], [0], "Second layer of page 2: repeats,|chance and length"), ("Hold all four, 3 s", [0, 1, 2, 3], [], "Reset both sequences")])
    pads_picture("drone", [("Tap", [1], [], "Fade note 2 of both chords in or out"), ("Hold", [1], [], "Swell: note 2 grows louder while held")])
    pads_picture("techno", [("Tap", [1], [], "Mute or unmute the snare"), ("Hold", [2], [], "Roll the hats, in time"),
                            ("1 and 2 together", [0, 1], [], "New bass line"), ("3 and 4 together", [2, 3], [], "Back to the previous bass line")])
    pads_picture("turing", [("Tap 1", [0], [], "Lock or unlock both loops"), ("Tap 2 or 3", [1, 2], [], "Write a 1 or a 0 at the next step"), ("Tap 4", [3], [], "Change one random bit"),
                            ("Hold 1 s, let go", [2], [], "Recall memory 3"), ("Hold, tap another", [2], [0], "Save to memory 3 (the held pad)")])
    leds_picture("plus", [("Sequence 1", [0, 1, 0, 0], "Bright: step playing on the selected page"), ("Sequence 1", [0, .4, 0, 0], "Dimmer: another page is playing"),
                          ("Sequence 1", [0, 0, .28, 0], "Faint: reverse point"), ("While setting length", [1, 1, 0, 0], "Pages in use; Sequence 2 lights: last steps"), ("While setting repeats", [1, 1, 1, 0], "That many repeats")])
    leds_picture("drone", [("Moons", [.2, .5, .8, 1], "Fade with their LFOs"), ("Sequence 1", [.4, .4, 0, .4], "Notes that are on (here 3 is off)"), ("Sequence 1", [.4, 1, .4, .4], "Bright: note swelling")])
    leds_picture("techno", [("Moons", [1, 0, 1, 0], "Flash with kick, snare, hats, percussion"), ("Sequence 1", [.25, 0, .25, .25], "Faint: playing. Dark: muted (here the snare)"), ("Sequence 1", [1, 1, 1, 1], "All flash: new bass line, or undo"), ("Sequence 2", [0, 1, 0, 0], "Beat of the bar")])
    leds_picture("turing", [("Sequence 1", [1, 0, 1, 1], "Four newest bits of loop 1"), ("Sequence 1", [1, .28, 1, 1], "Faint glow on zeros: loops are locked"), ("Sequence 2", [0, 1, 0, 0], "Four newest bits of loop 2"),
                            ("Holding a pad 1 s", [.3, 0, 1, 0], "Blinking: this memory. Dim: others in use"), ("After saving", [0, 0, 1, 0], "Steady for a moment: saved")])
    flow_picture("plus", {"m": (24, 134, "Moons", "clock pulses"), "a": (220, 80, "Sequence 1", "up to 16 steps"), "b": (220, 188, "Sequence 2", "up to 16 steps"), "v": (420, 80, "Voice 1", "classic, FM, pluck"),
                          "u": (420, 188, "Voice 2", "classic, FM, pluck"), "f": (620, 134, "Effects", "delay or reverb"), "o": (818, 134, "Audio out", "volume wheel")}, ["ma", "mb", "av", "bu", "vf", "uf", "fo"], 276)
    flow_picture("drone", {"m": (24, 134, "Moons", "five smooth LFOs"), "a": (290, 80, "Chord A", "4 notes, 3 sounds"), "b": (290, 188, "Chord B", "4 notes, 3 sounds"), "f": (556, 134, "Space", "shimmer or long delay"), "o": (818, 134, "Audio out", "stereo")}, ["ma", "mb", "af", "bf", "fo"], 276)
    flow_picture("techno", {"c": (24, 134, "Clock", "own, or STEP in"), "d": (220, 80, "Drums", "kick, snare, hats, perc"), "b": (220, 188, "Bass line", "16 steps, 4 notes"), "k": (420, 80, "Kick ducking", "makes room"), "l": (420, 188, "Acid filter", "accents and slides"),
                            "f": (620, 134, "Effects", "delay or dirty reverb"), "o": (818, 134, "Audio out", "volume wheel")}, ["cd", "cb", "dk", "bl", "kf", "lf", "fo"], 276)
    flow_picture("turing", {"c": (24, 134, "Clock", "own, or STEP in"), "a": (220, 80, "Loop 1", "2 to 16 bits"), "b": (220, 188, "Loop 2", "half speed"), "v": (420, 80, "Voice 1", "+ USB MIDI ch 1"), "u": (420, 188, "Voice 2", "+ USB MIDI ch 2"),
                            "f": (620, 134, "Effects", "delay or reverb"), "o": (818, 134, "Audio out", "volume wheel")}, ["ca", "cb", "av", "bu", "vf", "uf", "fo"], 276)
    synth_pictures()
    lfo_picture(); cable_picture(); density_picture(); register_picture(); back_picture(); choose_picture(); banner()
    export()
    print(len(list(OUT.glob("*.svg"))), "pictures")


if __name__ == "__main__":
    main()
