// Runs the compiled firmwares on the simulated panel. Usage: node --test web/test/   (after web/build-wasm.sh)
// all.test.js runs these tests again on the all-in-one firmware.
import test from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { Sim, KNOBS, OUTPUTS, LIGHTS, BLOCK } from "../src/sim.js";

const at = (p) => new URL(p, import.meta.url);
const panel = JSON.parse(readFileSync(at("../../docs/images/panel.json")));
const wasm = Object.fromEntries(Object.keys(panel.firmwares).map((f) => [f, new WebAssembly.Module(readFileSync(at(`../build/${process.env.PLUTO_ALL ? "all" : f}.wasm`)))]));
// The all-in-one starts the firmware that it remembers, so let it remember each one first.
const SELECT = [128, 172], remembered = {};
if (process.env.PLUTO_ALL) Object.keys(wasm).forEach((f, i) => {
  const s = new Sim(wasm[f]); s.pad(i, 1); s.start(); for (let n = 0; n < 100; n++) s.block(); s.pad(i, 0); for (let n = 0; n < 100; n++) s.block();
  remembered[f] = s.eeprom().slice(...SELECT);
});

class Bench {
  constructor(fw, { knobs = {}, cables = [], eeprom, seed = 7, switches = [0, 0] } = {}) {
    this.s = new Sim(wasm[fw]);
    if (eeprom) this.s.eeprom().set(eeprom);
    if (remembered[fw]) this.s.eeprom().set(remembered[fw], SELECT[0]);
    for (const k in KNOBS) this.s.knob(k, 0.5);
    for (const k in knobs) this.s.knob(k, knobs[k]);
    switches.forEach((v, i) => this.s.switch(i, v));
    this.s.cables(cables);
    this.s.start(seed);
    this.rises = {}; this.last = 0; this.energy = 0; this.n = 0; this.peak = 0;
  }
  static patch(id, extra = {}) {
    const [fw] = id.split("-"), p = panel.firmwares[fw].patches.find((q) => q.id === id);
    return new Bench(fw, { ...extra, knobs: { ...p.knobs, ...extra.knobs }, cables: p.cables.filter(([o]) => o !== "EXT") });
  }
  run(seconds, each) {
    this.energy = this.n = this.peak = 0; this.rises = Object.fromEntries(Object.keys(OUTPUTS).map((o) => [o, 0]));
    for (let b = 0, end = this.s.samples + seconds * 44100; this.s.samples < end; b++) {
      const a = this.s.block();
      for (const v of a) { this.energy += v * v; this.peak = Math.max(this.peak, Math.abs(v)); }
      this.n += a.length;
      const j = this.s.x.sim_jacks();
      for (const [o, i] of Object.entries(OUTPUTS)) if (j >> i & 1 && !(this.last >> i & 1)) this.rises[o]++;
      this.last = j;
      each?.(b);
    }
    return this;
  }
  get rms() { return Math.sqrt(this.energy / this.n) / 32768; }
  status() { this.s.text(); this.s.key("s"); this.s.block(); this.s.block(); const t = this.s.text(); assert.match(t, /bad 0 /); return t; }
  sample(seconds, every, re) { const out = []; this.run(seconds, (b) => { if (b % every === 0) { const m = this.quick().match(re); out.push(m.slice(1).map((x) => (isNaN(x) ? x : +x))); } }); return out; }
  quick() { this.s.text(); this.s.key("s"); this.s.block(); this.s.block(); return this.s.text(); }
  tap(i, ms = 80) { this.s.pad(i, 1); this.run(ms / 1000); this.s.pad(i, 0); this.run(0.06); }
}
const changes = (list, k = 0) => list.filter((v, i) => i && v[k] !== list[i - 1][k]).length;
const range = (list, k = 0) => Math.max(...list.map((v) => v[k])) - Math.min(...list.map((v) => v[k]));

for (const fw of Object.keys(wasm)) {
  test(`${fw}: starts, sounds, and is much faster than real time`, () => {
    const b = new Bench(fw, { cables: fw === "plus" ? [["CHARON", "STEP1"], ["STYX", "STEP2"]] : [] }), t = performance.now();
    b.run(10);
    const speed = 10000 / (performance.now() - t);
    assert.ok(b.rms > 0.004 && b.peak < 32767, `rms ${b.rms}`);
    assert.ok(speed > 5, `only ${speed.toFixed(1)} times real time`);
    b.status();
  });
  test(`${fw}: every control reaches the firmware`, () => {
    // knob moves are counted per mux channel by the firmware itself
    const b = new Bench(fw); b.run(0.3).status();
    for (const [name, ch] of Object.entries(KNOBS)) {
      for (const v of [0, 1, 0.25]) {
        b.s.knob(name, v); b.run(name === "VOLUME" ? 1.5 : 0.3);
        const t = b.status();
        if (name === "VOLUME") assert.ok(Math.abs(+t.match(/volume ([\d.]+)/)[1] - v) < 0.06, `volume ${v}: ${t.match(/volume ([\d.]+)/)[1]}`);
        else { const m = t.match(/knob moves:([ \d]+)/)[1].trim().split(" ").map(Number); assert.ok(m[ch] >= 1, `${name} to ${v}`); assert.equal(m.filter((x) => x).length, 1, `${name} moved only itself`); }
      }
    }
    for (const v of [0, 1, 2]) for (const s of [0, 1]) { b.s.switch(s, v); assert.equal(+b.status().match(/switches (\d) (\d)/)[1 + s], v); }
    for (let i = 0; i < 4; i++) { b.s.pad(i, 1); b.run(0.05); assert.match(b.status(), new RegExp(`pads ${(1 << i).toString(16)} `)); b.s.pad(i, 0); b.run(0.05); assert.match(b.status(), /pads 0 /); }
  });
  test(`${fw}: finds cables on the six detecting jacks`, () => {
    const J = { STEP1: 1, MOD1: 2, LEVEL1: 3, MOD2: 5, STEP2: 6, LEVEL2: 7 }, b = new Bench(fw);
    const plugged = () => parseInt(b.status().match(/patched ([0-9a-f]+)/)[1], 16);
    assert.equal(b.run(0.5) && plugged(), 0);
    for (const [name, bit] of Object.entries(J)) { b.s.cables([["TOUCH", name]]); b.run(0.5); assert.equal(plugged(), 1 << bit, name); b.s.cables([]); b.run(0.5); assert.equal(plugged(), 0, `${name} unplugged`); }
  });
}

test("saving survives a restart, and never touches the stock settings", () => {
  const key = { plus: /reverse ([0-9a-f]{4})/, drone: /notes on (\w)/, techno: /mutes (\w)/, turing: /locked (\d)/ };
  for (const fw in wasm) {
    const a = new Bench(fw, { cables: fw === "plus" ? [["CHARON", "STEP1"]] : [] }); a.run(0.6);
    const before = a.status().match(key[fw])[1];
    a.tap(fw === "turing" ? 0 : 1); a.run(4);
    const after = a.status().match(key[fw])[1];
    assert.notEqual(before, after, `${fw}: tap changed nothing`);
    const e = a.s.eeprom().slice();
    assert.ok(e.every((x, i) => x === 255 || i >= 256 || (process.env.PLUTO_ALL && i >= SELECT[0] && i < SELECT[1])), `${fw} wrote below 256`);
    assert.equal(new Bench(fw, { eeprom: e }).run(0.1).status().match(key[fw])[1], after, fw);
  }
});

// ------------------------------------------------------------------ the patches in the manuals
const steps = /steps (\d+) (\d+)/;
test("plus-1: Sequence 2 runs at half the speed of Sequence 1", () => {
  const b = Bench.patch("plus-1"); b.run(1); const v = b.sample(8, 6, steps);
  assert.ok(changes(v) > 12, `${changes(v)}`); assert.ok(Math.abs(changes(v) / changes(v, 1) - 2) < 0.25, `${changes(v)} against ${changes(v, 1)}`);
});
test("plus-2: two pads, then knobs, set repeats and chance", () => {
  const p = panel.firmwares.plus.patches.find((q) => q.id === "plus-2"), b = Bench.patch("plus-2", { knobs: { A2: 0.5, A4: 0.5 } });
  b.run(0.6); b.s.pad(0, 1); b.run(0.1); b.s.pad(1, 1); b.run(0.2); b.s.knob("A2", p.knobs.A2); b.s.knob("A4", p.knobs.A4); b.run(0.3); b.s.pad(0, 0); b.s.pad(1, 0); b.run(0.2);
  const mods = b.status().match(/\n((?:\d+\/\d+ ){16})reverse/)[1].trim().split(" ").map((x) => +x.split("/")[1] / 255);
  assert.ok(mods[1] >= 0.71 && mods[1] < 0.85, `step 2: 3 repeats, got ${mods[1]}`); assert.ok(Math.abs(mods[3] / 0.44 - 0.65) < 0.08, `step 4 chance ${mods[3] / 0.44}`); assert.ok(Math.abs(mods[0] - 0.5) < 0.01);
});
test("plus-3: Sequence 2 turns around now and then", () => {
  const b = Bench.patch("plus-3"); b.run(1); const v = b.sample(20, 4, steps).map((x) => x[1]); let up = 0, down = 0;
  v.forEach((x, i) => { if (i && x !== v[i - 1]) (x - v[i - 1] + 4) % 4 === 1 ? up++ : down++; }); assert.ok(up > 2 && down > 2, `${up} forward, ${down} back`);
});
test("plus-4: STYX decides when Voice 1 sounds", () => {
  const with_ = Bench.patch("plus-4", { knobs: { INTENSITY: 0 } }); with_.run(1); const v = with_.sample(8, 6, steps); assert.ok(changes(v) > 12); assert.ok(with_.rms > 0.003, `${with_.rms}`);
  const cut = new Bench("plus", { knobs: { CLOCK: 0.39, SPREAD: 0.83, INTENSITY: 0 }, cables: [["CHARON", "STEP1"], ["TOUCH", "LEVEL1"]] }); cut.run(1.5).run(3); assert.ok(cut.rms < 0.0005, "closed LEVEL is silent");
});
test("plus-5: each touch plays the next step of Voice 2", () => {
  const b = Bench.patch("plus-5"); b.run(0.6); const s = () => +b.status().match(steps)[2], a = s(); b.tap(0); assert.equal(s(), (a + 1) % 4); b.tap(2); assert.equal(s(), (a + 2) % 4);
});

const cablesOf = (b) => b.status().match(/cables((?: -?\d+){8})/)[1].trim().split(" ").map(Number);
const chords = /chord .*? timbre ([\d.]+) .*? amp ([\d.]+)\nchord .*? timbre ([\d.]+) .*? amp ([\d.]+)/;
test("drone: recognises every moon on every input", () => {
  const IN = ["SHUFFLE", "STEP1", "MOD1", "LEVEL1", "DIR", "MOD2", "STEP2", "LEVEL2"], M = ["CHARON", "STYX", "NIX", "KERBEROS", "HYDRA"], b = new Bench("drone"); b.run(0.3);
  for (let s = 0; s < 5; s++) { const list = IN.map((n, i) => [M[(i + s) % 5], n]); b.s.cables(list); b.run(0.6); assert.deepEqual(cablesOf(b), IN.map((_, i) => (i + s) % 5)); }
  b.s.cables([]); b.run(1); assert.deepEqual(cablesOf(b), Array(8).fill(-1));
});
test("drone-1: both timbres breathe, about 20 seconds per breath", () => {
  const b = Bench.patch("drone-1"); b.run(1); const v = b.sample(22, 30, chords); assert.ok(range(v, 0) > 0.7 && range(v, 2) > 0.5, `${range(v, 0)} ${range(v, 2)}`);
  const x = v.map((r) => r[0]), ups = x.filter((y, i) => i && x[i - 1] < 0.5 && y >= 0.5).length; assert.ok(ups >= 1 && ups <= 2, `${ups} breaths`);
});
test("drone-2: volumes rise and fall", () => { const b = Bench.patch("drone-2", { knobs: { CLOCK: 0.35 } }); b.run(1); const v = b.sample(14, 20, chords); assert.ok(range(v, 1) > 0.7 && range(v, 3) > 0.7, `${range(v, 1)} ${range(v, 3)}`); });
test("drone-3: random moons reach the detune inputs", () => { const b = Bench.patch("drone-3"); b.run(1); const c = cablesOf(b); assert.equal(c[1], 0); assert.equal(c[6], 3); });
test("drone-4: four cables at once", () => { const b = Bench.patch("drone-4"); b.run(1); assert.deepEqual(cablesOf(b), [-1, -1, 0, -1, 2, 1, 3, -1]); });
test("drone-5: chord A is silent until a pad is held", () => {
  const b = Bench.patch("drone-5"); b.run(6); const amp = () => +b.status().match(chords)[2]; assert.ok(amp() < 0.02, `${amp()}`); b.s.pad(1, 1); b.run(1.5); assert.ok(amp() > 0.9, `${amp()}`); b.s.pad(1, 0); b.run(5); assert.ok(amp() < 0.05); assert.match(b.status(), /notes on f/);
});
test("drone: moon lights fade", () => { const b = new Bench("drone", { knobs: { CLOCK: 0.55 } }); b.run(0.5); const v = []; b.run(8, (i) => { if (i % 6 === 0) v.push(b.s.lights()[LIGHTS.CHARON]); }); const mid = v.filter((x) => x > 0.25 && x < 0.75).length / v.length; assert.ok(Math.max(...v) > 0.85 && Math.min(...v) < 0.15 && mid > 0.2, `middle ${mid}`); });

test("techno-1: kick on each beat, snare on 2 and 4, at 120 BPM", () => {
  const b = Bench.patch("techno-1"); b.run(0.1); b.run(16); const r = b.rises; assert.ok(Math.abs(r.CHARON - 32) <= 1, `kicks ${r.CHARON}`); assert.ok(Math.abs(r.STYX - 16) <= 1, `snares ${r.STYX}`); assert.ok(Math.abs(r.NIX - 32) <= 1, `hats ${r.NIX}`); assert.ok(Math.abs(r.HYDRA - 8) <= 1, `bars ${r.HYDRA}`);
});
test("techno-2: snare and percussion change the sound", () => {
  const loud = (id, c) => { const b = Bench.patch(id, { knobs: { INTENSITY: 0, B1: 0, B2: 0.2, B3: 0, B4: 0.3 } }); if (!c) b.s.cables([]); return b.run(1).run(6).energy; }; const a = loud("techno-2", true), z = loud("techno-2", false); assert.ok(Math.abs(a / z - 1) > 0.03, `${a / z}`);
});
test("techno-3: bass moves only with percussion", () => {
  const b = Bench.patch("techno-3", { knobs: { WIDTH: 0 } }); b.run(1); let perc = -99, wrong = 0, notes = 0, was = 0; b.run(12, (i) => { const j = b.s.x.sim_jacks(); if (j >> 3 & 1) perc = i; const g = j >> 6 & 1; if (g && !was) { notes++; if (i - perc > 6) wrong++; } was = g; }); assert.ok(notes > 8 && wrong === 0, `${notes} notes, ${wrong} without percussion`);
});
test("techno-4: HYDRA adds a fill", () => { const hats = (c) => { const b = Bench.patch("techno-4"); if (!c) b.s.cables([]); b.run(0.5).run(16); return b.rises.NIX; }; const a = hats(true), z = hats(false); assert.ok(a >= z + 6, `${a} hats against ${z}`); });
test("techno-5: follows an outside clock, four pulses per beat", () => { const b = Bench.patch("techno-5"); b.s.outside.set("STEP2", 6); b.run(1); const v = b.sample(8, 4, /step \d+ steps (\d+)/); assert.ok(Math.abs(v.at(-1)[0] - v[0][0] - 48) <= 2, `${v.at(-1)[0] - v[0][0]} steps`); });

const reg = /registers (\w+)\/(\d+) (\w+)\/(\d+) locked (\d) notes [\d.]+ [\d.]+ steps (\d+)/;
const loops = (b, seconds, w) => { const out = []; b.run(seconds, () => { const m = b.quick().match(reg); if (!out.length || out.at(-1).raw !== m[w * 2 + 1] + (w ? "" : m[6])) out.push({ raw: m[w * 2 + 1] + (w ? "" : m[6]), v: parseInt(m[w * 2 + 1], 16) & ((1 << m[w * 2 + 2]) - 1), len: +m[w * 2 + 2] }); }); return out; };
test("turing-1: pad 1 locks the melody", () => { const b = Bench.patch("turing-1", { knobs: { CLOCK: 0.6 } }); b.run(0.6); b.tap(0); const v = loops(b, 6, 0), n = v[0].len; assert.ok(v.length > 2 * n + 2, `${v.length} steps, length ${n}`); for (let i = n + 1; i < v.length; i++) assert.equal(v[i].v, v[i - n].v); });
test("turing-2: loop 2 steps with CHARON", () => { const b = Bench.patch("turing-2", { knobs: { CLOCK: 0.5 } }); b.run(1); const notes = []; b.run(10, () => notes.push(...b.s.notes())); assert.ok(b.rises.CHARON > 5 && b.rises.HYDRA > b.rises.CHARON, `${b.rises.CHARON} of ${b.rises.HYDRA}`); assert.ok(notes.length > 9); });
test("turing-3: bits reach both timbres", () => { const e = (c) => { const b = Bench.patch("turing-3", { knobs: { INTENSITY: 0, A1: 1, B1: 1 } }); if (!c) b.s.cables([]); return b.run(1).run(8).energy; }; assert.ok(Math.abs(e(true) / e(false) - 1) > 0.02); });
test("turing-4: loop 2 runs both ways", () => {
  const b = Bench.patch("turing-4", { knobs: { CLOCK: 0.55, B2: 0.5 } }); b.run(1); const v = loops(b, 12, 1).map((x) => x.v), n = 9; let f = 0, r = 0; const m = (1 << n) - 1, L = (x) => ((x << 1) | (x >> (n - 1))) & m, R = (x) => (x >> 1) | ((x & 1) << (n - 1));
  v.forEach((x, i) => { if (i) { if (x === L(v[i - 1])) f++; else if (x === R(v[i - 1])) r++; } }); assert.ok(f > 2 && r > 2, `${f} forward, ${r} back of ${v.length}`);
});
test("turing-5: loop 2 follows HYDRA at full speed, and KERBEROS while the melody is high", () => {
  const go = (c) => { const b = Bench.patch("turing-5", { knobs: { CLOCK: 0.5, B1: 0.5, B2: 1 } }); b.s.cables(c); b.run(1); return loops(b, 20, 1).length; };
  const plain = go([]), hydra = go([["HYDRA", "STEP2"]]), both = go([["HYDRA", "STEP2"], ["THRESHOLD", "SHUFFLE"]]);
  assert.ok(Math.abs(hydra / plain - 2) < 0.1 && both > plain && both < hydra, `${plain} ${hydra} ${both}`);
});
