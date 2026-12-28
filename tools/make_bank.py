#!/usr/bin/env python3
"""Build Saudade's sound bank from public-domain recordings (list: tools/bank_sources.py).

Usage: tools/make_bank.py FOLDER     needs numpy, scipy and ffmpeg
Downloads missing recordings to FOLDER, checks them against bank-sources.txt, and writes
firmware/src/saudade/bank.bin. Every recording becomes mono, 22050 Hz, 4-bit ADPCM, with a loop.

bank.bin, little endian: "SAUD", u32 sounds, u32 zones, u32 size; per sound u16 first zone, u16 zones;
per zone (32 bytes) f32 root note, f32 gain, f32 decay in the loop (nepers per second), u32 offset, u32 samples,
u32 loop start, i16 value and u16 step index at the loop start, u32 highest note; then the ADPCM data.
"""
import hashlib, os, struct, subprocess, sys, urllib.parse, urllib.request
from concurrent.futures import ProcessPoolExecutor, ThreadPoolExecutor
import numpy as np
from scipy import signal

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "../firmware/src/saudade")
src = {}
exec(open(os.path.join(HERE, "bank_sources.py")).read(), src)
SR = 22050
LENGTH = 3.75  # seconds kept of each recording
NOTES = "C C# D D# E F F# G G# A A# B".split()
STEPS = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767]
MOVE = [-1, -1, -1, -1, 2, 4, 6, 8]


def fetch(folder, repo, path):
    f = os.path.join(folder, repo, path)
    if not os.path.exists(f):
        os.makedirs(os.path.dirname(f), exist_ok=True)
        url = f"https://raw.githubusercontent.com/sgossner/{repo}/{src['REPOS'][repo]}/" + urllib.parse.quote(path)
        with open(f + ".part", "wb") as o: o.write(urllib.request.urlopen(url, timeout=60).read())
        os.rename(f + ".part", f)
    return hashlib.sha256(open(f, "rb").read()).hexdigest()


def level(x, ms):
    n = max(1, int(SR * ms / 1000))
    return np.sqrt(np.maximum(signal.oaconvolve(np.pad(x ** 2, n, mode="edge"), np.ones(n) / n, "same")[n:-n], 1e-14))


def measure_pitch(x, note):
    """Real pitch as a MIDI note: the files name octaves in two ways, so the octave is measured too."""
    n = len(x); w = np.hanning(n)
    a = np.fft.irfft(abs(np.fft.rfft((x - x.mean()) * w, 4 * n)) ** 2)[:n]
    a /= np.maximum(np.fft.irfft(abs(np.fft.rfft(w, 4 * n)) ** 2)[:n], 1e-3 * (w ** 2).sum())
    a /= a[0]
    for octave in (12, 0):
        p = SR / (440 * 2 ** ((note + octave - 69) / 12))
        lo, hi = int(p * 0.95), int(p * 1.05) + 2
        k = lo + int(np.argmax(a[lo:hi]))
        if a[k] > 0.5 or octave == 0:
            m = max(1, int(0.25 * SR / p))  # many periods away: much more exact than one
            for mult in range(2, m + 1):
                c = k * mult if mult == 2 else best * mult / (mult - 1)
                lo2 = max(1, int(round(c - p * 0.2))); hi2 = int(round(c + p * 0.2)) + 1
                j = lo2 + int(np.argmax(a[lo2:hi2]))
                d = a[j - 1] - 2 * a[j] + a[j + 1]
                best = j + (0.5 * (a[j - 1] - a[j + 1]) / d if d else 0)
                per = best / mult
            return 69 + 12 * np.log2(SR / (per if m >= 2 else k) / 440)


def prepare(job):
    f, name, kind, note = job
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", f, "-ac", "1", "-ar", str(SR), "-f", "f32le", "-"], capture_output=True, check=True).stdout
    x = np.frombuffer(raw, "<f4").astype(float)
    e = level(x, 10)
    body = np.percentile(e[: int(5 * SR)], 80) if kind == "hold" else e.max()
    on = max(0, int(np.argmax(e > body * (0.25 if kind == "hold" else 0.1))) - int(0.006 * SR))
    x = x[on:]
    root = measure_pitch(x[int(0.5 * SR): int(1.5 * SR)], note)
    x = signal.sosfiltfilt(signal.butter(2, 0.55 * 440 * 2 ** ((root - 69) / 12), "high", fs=SR, output="sos"), x)
    x = signal.sosfilt(signal.butter(4, 7500, fs=SR, output="sos"), x)  # the top octave costs ADPCM much noise
    x[: int(0.004 * SR)] *= np.linspace(0, 1, int(0.004 * SR))
    # loop: the steady part, evened out so that its end fits its start
    decay = 0.0
    start0 = int(1.1 * SR)
    total = min(int(src["SECONDS"].get(name, LENGTH) * SR), len(x) - int(0.4 * SR))
    e = level(x, 180)
    t = np.arange(len(x)) / SR
    if kind == "ring":
        a, b = start0, min(total + int(0.3 * SR), len(x))
        slope, c = np.polyfit(t[a:b], np.log(e[a:b]), 1)
        decay = max(0.05, -slope)
    fade = int(0.35 * SR)
    period = SR / (440 * 2 ** ((root - 69) / 12))
    w = max(int(0.03 * SR), int(4 * period))
    flat = x * np.exp(decay * np.maximum(0, t - start0 / SR))
    if kind == "hold":  # slow swells would be heard as pumping
        g = np.median(e[start0:total]) / e
        ramp = np.clip((t - 0.3) / 0.6, 0, 1) * 0.8
        flat = x * np.clip(g, 0.25, 4) ** ramp
    best = (-2, 0, 0)
    for end in range(total - int(0.25 * SR), total, int(0.05 * SR)):
        ref = flat[end - w: end + w]
        zone = flat[start0 - w: start0 + int(0.6 * SR) + w]
        c = signal.correlate(zone, ref, "valid", "fft")
        q = np.convolve(zone ** 2, np.ones(2 * w), "valid")
        c = c / np.sqrt(np.maximum(q, 1e-12) * (ref ** 2).sum())
        k = int(np.argmax(c))
        if c[k] > best[0]: best = (float(c[k]), start0 + k, end)
    corr, start, end = best
    if kind == "ring":  # the player's decay begins at the loop start, not at start0
        flat = x * np.exp(decay * np.maximum(0, t - start / SR))
    y = flat[:end].copy()
    r = np.linspace(0, 1, fade)
    k = np.clip(corr, 0, 1)
    norm = np.sqrt(r ** 2 + (1 - r) ** 2 + 2 * k * r * (1 - r))
    y[end - fade: end] = (flat[end - fade: end] * (1 - r) + flat[start - fade: start] * r) / norm
    # equal loudness: a rough weighting, as ears hear lows less
    b, a = signal.butter(1, 400, "high", fs=SR)
    loud = np.sqrt(np.mean(signal.lfilter(b, a, y[start:end] if kind == "hold" else y[: int(0.4 * SR)]) ** 2))
    loud = max(loud, 0.35 * np.sqrt(np.mean(y[: int(SR)] ** 2)))
    peak = abs(y).max()
    y *= 0.92 / peak
    gain = src["TRIM"].get(name, 1) * 0.075 / (loud * 0.92 / peak)
    data, state, back = encode(np.round(y * 32767).astype(int), start)
    err = back / 32768 - y
    snr = 20 * np.log10(np.std(y) / np.std(err))
    j = abs(back[start] - back[-1]) / max(1, abs(np.diff(back[start:])).max())
    return dict(root=root, gain=gain, decay=decay, samples=len(y), start=start, state=state, data=data, corr=corr, snr=snr, jump=j)


def encode(x, loop):
    """IMA ADPCM. Every nibble is chosen by looking one sample ahead. Returns data, state at `loop`, decoded samples."""
    def step(v, i, n):
        s = STEPS[i]
        d = s >> 3
        if n & 4: d += s
        if n & 2: d += s >> 1
        if n & 1: d += s >> 2
        return max(-32768, min(32767, v - d if n & 8 else v + d)), max(0, min(88, i + MOVE[n & 7]))
    def nearest(v, i, want):
        d = want - v; s = STEPS[i]
        return (8 if d < 0 else 0) | min(7, abs(d) * 4 // s)
    x = [int(v) for v in x]
    v, i, out, back, state = 0, 0, [], [], (0, 0)
    first = np.abs(np.diff(x[:200])).max()
    i = int(np.searchsorted(STEPS, max(7, first / 4)))
    start_index = i
    for k, want in enumerate(x):
        if k == loop: state = (v, i)
        n = nearest(v, i, want)
        nxt = x[k + 1] if k + 1 < len(x) else x[loop]
        best = None
        for c in {n, min(n & 7, 6) + 1 | n & 8, max(n & 7, 1) - 1 | n & 8}:
            v1, i1 = step(v, i, c)
            v2, _ = step(v1, i1, nearest(v1, i1, nxt))
            cost = (v1 - want) ** 2 + 0.6 * (v2 - nxt) ** 2
            if best is None or cost < best[0]: best = (cost, c, v1, i1)
        _, c, v, i = best
        out.append(c); back.append(v)
    if len(out) & 1: out.append(0)
    data = bytes([start_index]) + bytes(a | b << 4 for a, b in zip(out[::2], out[1::2]))
    return data + bytes(-len(data) % 4), state, np.array(back)


def main():
    folder = sys.argv[1]
    jobs, listing = [], []
    for name, kind, repo, path, notes in src["SOUNDS"]:
        for n in notes.split():
            p = path.format(n); s = n.split("_")[0]
            jobs.append((repo, p, name, kind, NOTES.index(s[:-1]) + 12 * int(s[-1]) + 12))
    with ThreadPoolExecutor(8) as ex: sums = list(ex.map(lambda j: fetch(folder, j[0], j[1]), jobs))
    listing = [f"{h}  {j[0]}/{j[1]}" for h, j in zip(sums, jobs)]
    known = os.path.join(OUT, "bank-sources.txt")
    if os.path.exists(known):
        old = {l.split("  ", 1)[1]: l.split("  ", 1)[0] for l in open(known).read().splitlines() if l and l[0] != "#"}
        for l in listing:
            h, p = l.split("  ", 1)
            if old.get(p, h) != h: sys.exit(f"{p} is not the recording used before")
    with ProcessPoolExecutor(6) as ex:
        zones = list(ex.map(prepare, [(os.path.join(folder, j[0], j[1]), j[2], j[3], j[4]) for j in jobs]))
    sounds, table, blob, at = [], [], b"", 0
    for name, kind, *_ , notes in src["SOUNDS"]:
        n = len(notes.split()); mine = zones[at: at + n]
        assert all(a["root"] < b["root"] for a, b in zip(mine, mine[1:])), name
        sounds.append((at, n))
        print(f"{name:14s}" + "  ".join(f"{z['root']:.2f}" for z in mine), f"| loop fit {min(z['corr'] for z in mine):.2f}  noise {-min(z['snr'] for z in mine):.0f} dB  gain {min(z['gain'] for z in mine):.2f}-{max(z['gain'] for z in mine):.2f}  step at loop {max(z['jump'] for z in mine):.2f}")
        for a, z in enumerate(mine): # a recording is better played lower than higher
            z["top"] = 127 if a == n - 1 else int(z["root"] + 0.4 * (mine[a + 1]["root"] - z["root"]))
        at += n
    head = 16 + 4 * len(sounds) + 32 * len(zones)
    for z in zones:
        table.append(struct.pack("<fffIIIhHI", z["root"], z["gain"], z["decay"], head + len(blob), z["samples"], z["start"], z["state"][0], z["state"][1], z["top"]))
        blob += z["data"]
    size = head + len(blob)
    os.makedirs(OUT, exist_ok=True)
    with open(os.path.join(OUT, "bank.bin"), "wb") as f:
        f.write(b"SAUD" + struct.pack("<III", len(sounds), len(zones), size) + b"".join(struct.pack("<HH", *s) for s in sounds) + b"".join(table) + blob)
    with open(known, "w") as f:
        f.write("# SHA-256 and path of every recording in bank.bin. All are CC0 1.0 (public domain), by Versilian Studios.\n")
        for r, c in src["REPOS"].items(): f.write(f"# {r}: https://github.com/sgossner/{r} at {c}\n")
        f.write("\n".join(listing) + "\n")
    print(f"{len(zones)} recordings, {size / 1e6:.2f} MB")


if __name__ == "__main__": main()
