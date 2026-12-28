#!/usr/bin/env python3
"""Guided mapping of Pluto's controls. Run in a terminal:  python3 tools/probe/map.py
Progress is saved after each step, so you can stop with Ctrl-C and run it again."""
import glob, json, os, pathlib, select, sys, termios, time

OUT = pathlib.Path(os.environ.get("PLUTO_MAP", pathlib.Path(__file__).resolve().parents[2] / "docs" / "hardware-map.json"))
STEP_TIMEOUT = float(os.environ.get("PLUTO_TIMEOUT", 90))
KNOBS = ["CLOCK", "SPREAD", "WIDTH", "SEQ1 STEP 1", "SEQ1 STEP 2", "SEQ1 STEP 3", "SEQ1 STEP 4", "VOICE 1",
         "SEQ2 top left", "SEQ2 top right", "SEQ2 bottom left", "SEQ2 bottom right", "VOICE 2", "INTENSITY", "TIME", "SCALE",
         "VOLUME wheel (back)"]
ANALOG = [f"A{i}" for i in range(8)] + [f"B{i}" for i in range(8)] + ["VOL"]
IN_JACKS = ["SHUFFLE", "SEQ1 STEP", "VOICE 1 LEVEL", "VOICE 1 modulation (above the VOICE 1 knob)", "SEQ2 STEP", "SEQ2 DIRECTION",
            "VOICE 2 LEVEL", "VOICE 2 modulation (above the VOICE 2 knob)"]
OUT_JACKS = ["CHARON", "STYX", "NIX", "KERBEROS", "HYDRA", "STEP INVERT", "THRESHOLD", "TOUCH"]
OUTS = [("P", p) for p in (2, 3, 4, 5, 16)] + [("B", b) for b in range(24)]

class Skip(Exception): pass

class Pluto:
    def __init__(self, port):
        self.port, self.drops = port, 0
        self.open()
    def open(self):
        self.fd = os.open(self.port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        a = termios.tcgetattr(self.fd)
        a[0] = a[1] = a[3] = 0
        a[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
        a[4] = a[5] = termios.B115200
        termios.tcsetattr(self.fd, termios.TCSANOW, a)
        self.buf = b""
    def ask(self, cmd):
        while True:
            try: return self.ask_once(cmd)
            except OSError: self.reconnect()
    def reconnect(self):
        """USB dropped (loose cable, power switch, reboot): wait for the probe to come back."""
        self.drops += 1
        print(f"\n   ! USB connection lost at {time.strftime('%H:%M:%S')}. Waiting for Pluto; check the cable and POWER switch...", flush=True)
        try: os.close(self.fd)
        except OSError: pass
        end = time.time() + 120
        while time.time() < end:
            time.sleep(0.5)
            try:
                self.open()
                if self.ask_once("?").startswith("PLUTO-PROBE"):
                    print("   reconnected. If the current step does not respond, start its movement again.", flush=True)
                    return
                os.close(self.fd)
            except (OSError, termios.error): pass
        raise SystemExit("Pluto did not come back. Progress is saved; reconnect it and run me again.")
    def ask_once(self, cmd):
        os.write(self.fd, cmd.encode() + b"\n")
        end = time.time() + 2
        while b"\n" not in self.buf:
            if time.time() > end: raise SystemExit("Pluto stopped answering. Is it plugged in and running the probe?")
            if select.select([self.fd], [], [], 0.1)[0]:
                got = os.read(self.fd, 4096)
                if not got: raise OSError("port closed")
                self.buf += got
        line, self.buf = self.buf.split(b"\n", 1)
        return line.decode().strip()
    def snap(self):
        v = [int(x) for x in self.ask("S").split()[1:]]
        return {"analog": v[:16] + [v[22]], "jacks": v[16], "sw": v[17], "touch": v[18:22]}
    def out(self, kind, n, on):
        self.ask(f"P {n} {int(on)}" if kind == "P" else f"B {(1 << n) if on else 0:06x}")

def watch(p):
    end = time.time() + STEP_TIMEOUT
    while time.time() < end:
        yield p.snap()
        time.sleep(0.01)
    raise Skip

def knob(p, used):
    """Follow every free channel until one has swept its full range and come to rest."""
    lo = hi = start = last = None
    visits, moved = [], time.time()
    for s in watch(p):
        a = s["analog"]
        if lo is None: lo, hi, start, last = a[:], a[:], a[:], a[:]
        lo, hi = [min(x, y) for x, y in zip(lo, a)], [max(x, y) for x, y in zip(hi, a)]
        spans = sorted(((hi[i] - lo[i], i) for i in range(17) if ANALOG[i] not in used), reverse=True)
        span, i = spans[0]
        if abs(a[i] - last[i]) > 8: last, moved = a[:], time.time()
        if span > 200:
            end = "lo" if a[i] < 60 else "hi" if a[i] > 960 else None
            if end and abs(a[i] - start[i]) > 100 or end and visits:
                if not visits or visits[-1] != end: visits.append(end)
        rest = time.time() - moved
        if span > 800 and (a[i] < 60 or a[i] > 960) and (rest > 0.6 and len(visits) >= 2 or rest > 3):
            return {"channel": ANALOG[i], "min": lo[i], "max": hi[i], "clockwise_is_high": a[i] > 500,
                    "next_biggest_move": spans[1][0] if len(spans) > 1 else 0}

def switch(p, _):
    """Collect the three stable states of whichever pin pair moves."""
    seen, cur, since = [], None, 0
    for s in watch(p):
        if s["sw"] != cur: cur, since = s["sw"], time.time()
        elif time.time() - since > 0.4 and cur not in seen: seen.append(cur)
        for pins, shift in (("15/33", 0), ("24/25", 2)):
            states = {(x >> shift) & 3 for x in seen}
            if len(states) == 3 and time.time() - since > 0.4: return {"pins": pins, "bottom_state": (cur >> shift) & 3, "states": sorted(states)}

def touch(p, _):
    base = [sorted(x)[10] for x in zip(*(p.snap()["touch"] for _ in range(20)))]
    held = 0
    for s in watch(p):
        r = [t / max(b, 1) for t, b in zip(s["touch"], base)]
        i = r.index(max(r))
        held = held + 1 if r[i] > 1.3 and s["touch"][i] - base[i] > 100 else 0
        if held >= 15: return {"pin": [30, 29, 1, 0][i], "idle_cycles": base[i], "touched_cycles": s["touch"][i]}

def patched(p, outs=None):
    """Toggle each output candidate; return (output, input-jack bit) pairs that follow it every time."""
    found = []
    # Pin 16 is the cable-detect signal: it reaches unpatched input jacks through their switch contacts.
    for kind, n in outs or [o for o in OUTS if o != ("P", 16)]:
        always = 0xFF
        for _ in range(3):
            p.out(kind, n, True); time.sleep(0.003); a = p.snap()["jacks"]
            p.out(kind, n, False); time.sleep(0.003); b = p.snap()["jacks"]
            always &= a ^ b
        for bit in range(8):
            if always >> bit & 1: found.append((f"pin {n}" if kind == "P" else f"shift bit {n}", bit))
    return found

def cable(p, _):
    end, last = time.time() + STEP_TIMEOUT, None
    while time.time() < end:
        f = patched(p)
        if len(f) == 1 and f == last: return {"output": f[0][0], "jack_mux_channel": f[0][1]}
        last = f
    raise Skip

def unplugged(p):
    end = time.time() + STEP_TIMEOUT
    print("   Now unplug that cable... ", end="", flush=True)
    while time.time() < end:
        if not patched(p): print("ok"); return
    print("still sees a connection, continuing")

def main():
    ports = [sys.argv[1]] if len(sys.argv) > 1 else glob.glob("/dev/cu.usbmodem*")
    if len(ports) != 1: raise SystemExit(f"Expected one Teensy serial port, found: {ports}")
    p = Pluto(ports[0])
    if not p.ask("?").startswith("PLUTO-PROBE"): raise SystemExit("That device is not running the probe firmware.")
    done = json.loads(OUT.read_text()) if OUT.exists() else {}
    def save():
        OUT.parent.mkdir(exist_ok=True); OUT.write_text(json.dumps(done, indent=2) + "\n")
    def step(group, name, prompt, fn):
        g = done.setdefault(group, {})
        if name in g: return False
        print(f"\n-> {prompt}", flush=True)
        try: r = fn(p, {x.get("channel") for x in g.values()})
        except Skip: print("   nothing clear detected, skipped (run me again to retry)"); return False
        g[name] = r; save(); print("   got it:", r); return True

    print("I2C devices on pins 18/19:", p.ask("I")[1:].strip() or "none")
    print("Unplug all patch cables and take your hands off the pads.")
    done["cable_detect"] = {"pin": 16, "jack_mux_channels": sorted(b for _, b in patched(p, [("P", 16)]))}
    for k in KNOBS: step("knobs", k, f"Turn {k} fully LEFT, then fully RIGHT, and leave it there.", knob)
    for i in (1, 2): step("switches", f"VOICE {i} SWITCH", f"Move the VOICE {i} switch: TOP, MIDDLE, BOTTOM. Pause a second at each, end at the BOTTOM.", switch)
    for i in range(1, 5):
        if step("pads", f"PAD {i}", f"Touch and hold pad {i} (counting from the left).", touch): time.sleep(1)
    for o in OUT_JACKS:
        if step("out_jacks", o, f"Patch {o} -> SHUFFLE.", cable): unplugged(p)
    # Any working output can drive the input jacks.
    if done.get("out_jacks"):
        src = next(iter(done["out_jacks"]))
        for j in IN_JACKS:
            if step("in_jacks", j, f"Patch {src} -> {j}.", cable): unplugged(p)
    print("\nLEDs: type what lights up (e.g. CHARON, SEQ1 2, SEQ2 top left, TIME, SCALE 1), or just Enter for nothing.")
    leds = done.setdefault("leds", {})
    for kind, n in OUTS:
        key = f"pin {n}" if kind == "P" else f"shift bit {n}"
        if key in leds: continue
        while True:
            p.out(kind, n, True)
            drops = p.drops
            answer = input(f"  {key}: ").strip()
            p.out(kind, n, False)
            if p.drops == drops: break
            print("   connection dropped during this one, showing it again")
        leds[key] = answer; save()
    missing = [k for g, names in (("knobs", KNOBS), ("out_jacks", OUT_JACKS), ("in_jacks", IN_JACKS)) for k in names if k not in done.get(g, {})]
    print("\nDone. Saved to", OUT, "\nNot detected:", ", ".join(missing) or "nothing, all found")

if __name__ == "__main__":
    try: main()
    except KeyboardInterrupt: print("\nStopped. Progress is saved.")
