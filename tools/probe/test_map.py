#!/usr/bin/env python3
"""Run map.py against a simulated Pluto with a known, shuffled wiring and check the result."""
import json, os, pty, random, re, subprocess, sys, tempfile, threading, time, tty, pathlib
import importlib.util
here = pathlib.Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("m", here / "map.py"); m = importlib.util.module_from_spec(spec); spec.loader.exec_module(m)
R = random.Random(4)
chan = dict(zip(m.KNOBS, R.sample(range(16), 16) + [16])); inv = {k: R.random() < .5 for k in m.KNOBS}
outs = dict(zip(m.OUT_JACKS, R.sample([o for o in m.OUTS if o != ("P", 16)], 8))); ins = dict(zip(m.IN_JACKS, R.sample(range(8), 8)))
st = dict(an=[R.choice([0, 300, 1023]) for _ in range(17)], sw=15, touch=[900] * 4, cable=None, on=set())
def plug():
    """Create a fresh pseudo-terminal behind the fixed port name."""
    a, b = pty.openpty(); tty.setraw(b)
    if os.path.lexists(port): os.unlink(port)
    os.symlink(os.ttyname(b), port); os.close(b)
    threading.Thread(target=fw, args=(a,), daemon=True).start()
def fw(fd):
    buf = b""
    while True:
        if st.get("drop"):
            st["drop"] = False; os.unlink(port); os.close(fd); time.sleep(1.5); plug(); return
        try: buf += os.read(fd, 1024)
        except OSError: time.sleep(.02); continue
        while b"\n" in buf:
            l, buf = buf.split(b"\n", 1); l = l.decode()
            if l == "?": r = "PLUTO-PROBE 1"
            elif l == "I": r = "I"
            elif l[0] == "P": n, v = l.split()[1:]; k = ("P", int(n)); st["on"].add(k) if v == "1" else st["on"].discard(k); r = "OK"
            elif l[0] == "B": x = int(l[2:], 16); st["on"] = {k for k in st["on"] if k[0] == "P"} | {("B", b) for b in range(24) if x >> b & 1}; r = "OK"
            else:
                a = [min(1023, max(0, v + R.randint(-3, 3))) for v in st["an"]]; c = st["cable"]; j = 255
                if c and outs[c[0]] in st["on"]: j &= ~(1 << ins[c[1]])
                for ch in (1, 2, 3, 5, 6, 7): # cable-detect signal, broken by a plugged cable
                    if ("P", 16) in st["on"] and not (c and ins[c[1]] == ch): j &= ~(1 << ch)
                r = "S " + " ".join(map(str, a[:16] + [j, st["sw"]] + [t + R.randint(-20, 20) for t in st["touch"]] + [a[16], 700, 0]))
            os.write(fd, r.encode() + b"\n")
def sweep(k):
    c = chan[k]; L, H = (1023, 0) if inv[k] else (0, 1023)
    for tgt in (L, H):
        s = st["an"][c]
        for i in range(1, 11): st["an"][c] = s + (tgt - s) * i // 10; time.sleep(.012)
        time.sleep(.15)
def user(line):
    if x := re.match(r"-> Turn (.+) fully LEFT", line): sweep(x[1])
    elif x := re.match(r"-> Move the VOICE (\d)", line):
        sh = 2 * (int(x[1]) - 1)
        if x[1] == "2": st["drop"] = True; time.sleep(3)
        for v in (2, 3, 1): st["sw"] = st["sw"] & ~(3 << sh) | v << sh; time.sleep(.6)
    elif x := re.match(r"-> Touch and hold pad (\d)", line):
        time.sleep(.5); st["touch"][int(x[1]) - 1] = 2500; time.sleep(.8); st["touch"][int(x[1]) - 1] = 900
    elif x := re.match(r"-> Patch (.+) -> (.+)\.$", line): st["cable"] = (x[1], x[2])
    elif "got it" in line and st["cable"]: time.sleep(.1); st["cable"] = None
port = os.path.join(tempfile.mkdtemp(), "port"); plug()
out = pathlib.Path(tempfile.mkdtemp()) / "docs" / "map.json"
q = subprocess.Popen([sys.executable, "-u", here / "map.py", port], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, env={**os.environ, "PLUTO_MAP": str(out), "PLUTO_TIMEOUT": "15"})
q.stdin.write("".join(f"led{i}\n" for i in range(29))); q.stdin.flush()
log = []
for l in q.stdout: log.append(l); threading.Thread(target=user, args=(l.strip(),), daemon=True).start()
r = json.loads(out.read_text()); bad = []
nm = lambda o: f"pin {o[1]}" if o[0] == "P" else f"shift bit {o[1]}"
for k in m.KNOBS:
    g = r["knobs"].get(k, {})
    if g.get("channel") != m.ANALOG[chan[k]] or g.get("clockwise_is_high") == inv[k]: bad.append((k, g, m.ANALOG[chan[k]], inv[k]))
for i, x in ((1, "15/33"), (2, "24/25")):
    if r["switches"].get(f"VOICE {i} SWITCH", {}).get("pins") != x: bad.append(("switch", i))
for i, x in enumerate((30, 29, 1, 0), 1):
    if r["pads"].get(f"PAD {i}", {}).get("pin") != x: bad.append(("pad", i))
for k in m.OUT_JACKS:
    if r["out_jacks"].get(k, {}).get("output") != nm(outs[k]): bad.append((k, r["out_jacks"].get(k)))
for k in m.IN_JACKS:
    if r["in_jacks"].get(k, {}).get("jack_mux_channel") != ins[k]: bad.append((k, r["in_jacks"].get(k)))
if r["cable_detect"]["jack_mux_channels"] != [1, 2, 3, 5, 6, 7]: bad.append("cable_detect")
if len(r["leds"]) != 29: bad.append("leds")
if not any("reconnected" in l for l in log): bad.append("no reconnect happened")
print("".join(log[-1:])); print("FAIL", bad) if bad else print("PASS")
sys.exit(bool(bad))
