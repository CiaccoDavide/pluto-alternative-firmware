// Clock, notes in and notes out on the simulated Pluto. Usage: node --test web/test/   (after web/build-wasm.sh)
import test from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { Sim, KNOBS, OUTPUTS } from "../src/sim.js";
const wasm = (f) => new WebAssembly.Module(readFileSync(new URL(`../build/${f}.wasm`, import.meta.url)));
const built = {};
const near = (a, b, d, m = "") => assert.ok(Math.abs(a - b) <= d, `${m} ${a}, want ${b}`);

class Rig {
  constructor(fw, { knobs = {}, cables = [], switches = [0, 0] } = {}) {
    this.s = new Sim(built[fw] ??= wasm(fw));
    for (const k in KNOBS) this.s.knob(k, 0.5);
    for (const k in knobs) this.s.knob(k, knobs[k]);
    switches.forEach((v, i) => this.s.switch(i, v));
    this.s.cables(cables); this.s.start(7);
    this.usb = []; this.jack = []; this.rises = {}; this.last = 0; this.bpm = 0; this.next = 0; this.loop = false; this.port = "usb"; this.peak = 0;
    this.run(0.8);
  }
  get now() { return this.s.samples / 44100; }
  send(...m) { this.port === "usb" ? this.s.midi(...m) : this.s.jack(m); }
  run(seconds) {
    this.usb = []; this.jack = []; this.at = []; this.peak = 0; this.rises = Object.fromEntries(Object.keys(OUTPUTS).map((o) => [o, []]));
    for (const end = this.now + seconds; this.now < end;) {
      while (this.bpm && this.next <= this.now) { this.send(0xf8); this.next += 2.5 / this.bpm; }
      for (const v of this.s.block()) this.peak = Math.max(this.peak, Math.abs(v));
      const u = this.s.sent(), j = [...this.s.jackOut()];
      for (let i = 0; i < u.length; i += 3) this.usb.push([this.now, u[i], u[i + 1], u[i + 2]]);
      this.jack.push(...j); if (this.loop) this.s.jack(j);
      const now = this.s.x.sim_jacks(); for (const o in OUTPUTS) if (now >> OUTPUTS[o] & 1 && !(this.last >> OUTPUTS[o] & 1)) this.rises[o].push(this.now); this.last = now;
    }
    return this;
  }
  clock(bpm, start) { this.bpm = bpm; this.next = this.now; if (start) this.send(0xfa); return this; }
  status() { this.s.text(); this.s.key("s"); this.run(0.01); return this.s.text(); }
  ons(ch) { return this.usb.filter(([, s, , v]) => s === 0x8f + ch && v); }
  offs(ch) { return this.usb.filter(([, s]) => s === 0x7f + ch); }
}
const count = (list, x) => list.filter((y) => y === x).length;
const own = [["CHARON", "STEP1"], ["CHARON", "STEP2"]];

test("Pluto+: moons follow the clock, CLOCK chooses the speed", () => {
  for (const [knob, perBeat] of [[0.07, 0.5], [0.5, 4], [0.64, 6], [0.78, 8], [1, 16]]) for (const port of ["usb", "jack"]) {
    const r = new Rig("plus", { knobs: { CLOCK: knob }, cables: own }); r.port = port; r.clock(120, true).run(2); r.run(10);
    near(r.rises.CHARON.length, 20 * perBeat, 1.1, `${port} CLOCK ${knob}`); near(r.s.samples && +r.status().match(/([\d.]+) bpm/)[1], 120, 0.5);
  }
});
test("Pluto+: Start begins at step 1, Stop silences, a lost clock gives the tempo back", () => {
  const r = new Rig("plus", { knobs: { CLOCK: 0.5 }, cables: own }); r.clock(100, true).run(1.3); const steps = () => r.status().match(/steps (\d+) (\d+)/).slice(1).map(Number);
  r.send(0xfc); r.run(0.2); r.run(2); assert.equal(r.rises.CHARON.length, 0); assert.match(r.status(), /clock stopped/);
  r.send(0xfa); r.run(0.06); assert.deepEqual(steps(), [0, 0]); r.run(0.15); assert.deepEqual(steps(), [1, 1]);
  r.send(0xfc); r.bpm = 0; r.run(3); r.run(3); assert.equal(r.rises.CHARON.length, 0, "stays silent after Stop");
  r.s.knob("CLOCK", 0.6); r.run(0.5); r.run(2); assert.ok(r.rises.CHARON.length > 5, "until CLOCK is turned");
  const free = r.rises.CHARON.length; r.clock(100).run(1); r.bpm = 0; r.run(1); r.run(2); near(r.rises.CHARON.length, free, 1, "own tempo again");
});
test("Clock out: starts with Start, 24 per quarter, on both ports; a cable from OUT to IN changes nothing", () => {
  for (const fw of ["plus", "turing", "techno"]) for (const loop of [false, true]) {
    const r = new Rig(fw, { knobs: { CLOCK: 0.5 } }), first = []; r.loop = loop; r.run(10); // 16ths: Pluto+ 4 a second, Turing 4, Techno 8
    const u = count(r.usb.map((m) => m[1]), 0xf8), j = count(r.jack, 0xf8), want = { plus: 240, turing: 240, techno: 480 }[fw]; near(u, want, 7, fw); near(j, u, 1);
    const at = r.usb.filter((m) => m[1] === 0xf8).map((m) => m[0]), gaps = at.slice(1).map((t, i) => t - at[i]); assert.ok(Math.max(...gaps) < 10 / want * 1.6 + 0.003, `${fw} uneven ${Math.max(...gaps)}`);
    assert.match(r.status(), /clock own/); void first;
  }
  const s = new Sim(built.plus); for (const k in KNOBS) s.knob(k, 0.5); s.start(7); let j = []; for (let n = 0; n < 700; n++) { s.block(); j.push(...s.jackOut()); } j = j.filter((b) => b >= 0xf8); assert.equal(j[0], 0xfa); assert.equal(count(j, 0xfa), 1); assert.equal(j[1], 0xf8);
});
test("A clock is passed on to the other port only, in every firmware", () => {
  for (const fw of ["plus", "drone", "techno", "turing", "saudade", "kometa", "marea", "prisma", "velluto", "orbita"]) for (const port of ["usb", "jack"]) {
    const r = new Rig(fw); r.port = port; r.clock(120, true).run(1); r.run(5); const usb = count(r.usb.map((m) => m[1]), 0xf8), jack = count(r.jack, 0xf8);
    near(port === "usb" ? jack : usb, 240, 2, `${fw} ${port} passed on`); assert.equal(port === "usb" ? usb : jack, 0, `${fw} sends back to ${port}`);
    r.send(0xfc); r.run(0.1); assert.ok(port === "usb" ? r.jack.includes(0xfc) : r.usb.some((m) => m[1] === 0xfc), "Stop too");
  }
});
test("USB clock with a cable from OUT to IN: still in time", () => { const r = new Rig("plus", { cables: own }); r.loop = true; r.clock(130, true).run(2); r.run(10); near(r.rises.CHARON.length, 130 / 60 * 40, 1.1); assert.match(r.status(), /clock usb/); });

test("Pluto+: keys play both voices, two keys play two notes", () => {
  const r = new Rig("plus", { knobs: { SCALE: 0 } }), v = () => r.status().match(/voices (-?\d+) (-?\d+)/).slice(1).map(Number); r.run(0.5); const silent = r.peak;
  r.send(0x90, 60, 100); r.run(0.3); assert.deepEqual(v(), [60, 60]); assert.ok(r.run(0.2).peak > silent + 300); r.send(0x90, 67, 100); r.run(0.1); assert.deepEqual(v(), [60, 67]);
  r.send(0x80, 60, 0); r.run(0.1); assert.deepEqual(v(), [-1, 67]); r.send(0xb0, 64, 127); r.send(0x80, 67, 0); r.run(0.1); assert.deepEqual(v(), [-1, 67], "pedal"); r.send(0xb0, 64, 0); r.run(0.1); assert.deepEqual(v(), [-1, -1]); r.run(1.5); assert.ok(r.run(0.2).peak < 40 + silent);
  assert.equal(r.usb.filter((m) => m[1] < 0xf0).length, 0, "played notes are not sent back");
});
test("Pluto+: sequences send on channels 1 and 2, and every note ends", () => {
  const r = new Rig("plus", { knobs: { CLOCK: 0.6 }, cables: own }); r.run(5); near(r.ons(1).length, r.rises.CHARON.length, 2); near(r.ons(2).length, r.rises.CHARON.length, 2); near(r.offs(1).length, r.ons(1).length, 1); const jack = r.jack.filter((b) => b < 0xf8); near(count(jack, 0x90), r.ons(1).length, 1);
  r.s.cables([]); r.run(0.5); r.run(1); assert.equal(r.ons(1).length, 0); const all = []; void all; r.send(0x90, 50, 90); r.run(0.2); assert.match(r.status(), /voices 50 50/, "free voices listen again");
});
test("Pluto+: with SCALE fully right, held keys are the scale", () => {
  const r = new Rig("plus", { knobs: { SCALE: 1, CLOCK: 0.7, A1: 0.1, A2: 0.33, A3: 0.52, A4: 0.81 }, cables: own }); r.run(2); const free = new Set(r.ons(1).map((m) => m[2] % 12)); for (const n of [60, 64, 67]) r.send(0x90, n, 90); r.run(0.2); r.run(3); assert.ok(r.ons(1).length > 8 && r.ons(1).every((m) => [0, 4, 7].includes(m[2] % 12))); for (const n of [60, 64, 67]) r.send(0x80, n, 0); r.run(0.2); r.run(3); assert.deepEqual(new Set(r.ons(1).map((m) => m[2] % 12)), free);
});
test("Drone: keys become the chords until a knob is turned", () => {
  const r = new Rig("drone", { knobs: { SCALE: 0 } }), hz = () => [...r.status().matchAll(/chord ([\d.]+) ([\d.]+) ([\d.]+) ([\d.]+) Hz/g)].map((m) => m.slice(1, 5).map(Number)); const before = hz();
  for (const n of [48, 55, 60]) r.send(0x90, n, 90); r.run(0.1); const c = hz(); for (const h of c) h.forEach((x, i) => near(x, 440 * 2 ** (([48, 55, 60, 60][i] - 69) / 12), 0.1)); for (const n of [48, 55, 60]) r.send(0x80, n, 0); r.run(1); assert.deepEqual(hz(), c, "stays");
  r.s.knob("A1", 0.7); r.run(0.3); assert.deepEqual(hz()[1], c[1]); assert.equal(hz()[0][1], before[0][1]); for (const n of [40, 45, 50, 55, 62, 65]) r.send(0x90, n, 90); r.run(0.1); near(hz()[1][0], 440 * 2 ** ((62 - 69) / 12), 0.1, "fifth key goes to the second chord"); near(hz()[0][0], 440 * 2 ** ((40 - 69) / 12), 0.1);
});
test("Techno: locks to the bar, with swing, at three speeds", () => {
  for (const [knob, steps] of [[0.1, 4], [0.5, 8], [0.95, 16]]) for (const SPREAD of [0.5, 1]) {
    const r = new Rig("techno", { knobs: { CLOCK: knob, SPREAD, B1: 0.4, B2: 0, B3: 0, B4: 0 } }); r.run(1.234); const t0 = r.now; r.clock(120, true).run(12); const kicks = r.ons(10).map((m) => m[0] - t0), beat = 4 / steps;
    near(kicks.length, 12 / beat, 1.1, `CLOCK ${knob} kicks`); kicks.slice(4).forEach((t) => near(t / beat, Math.round(t / beat), 0.012 / beat, "kick on the beat")); near(+r.status().match(/bpm at ([\d.]+)/)[1], 96, 0.3);
  }
  const r = new Rig("techno", { knobs: { B1: 0.4 } }); r.clock(125, true).run(3); r.send(0xfc); r.run(0.3); r.run(2); assert.equal(r.ons(10).length + r.ons(1).length, 0, "Stop"); near(r.offs(1).length, 0, 1); r.send(0xfa); const t0 = r.now; r.run(1); near(r.ons(10)[0][0], t0, 0.03, "first kick after Start"); assert.match(r.status(), /step [0-9]+ /);
});
test("Techno: sends drums and bass, every note ends, keys transpose the bass", () => {
  const r = new Rig("techno", { knobs: { B1: 0.4, B2: 0.3, B3: 0.6, B4: 0.4, SCALE: 0, CLOCK: 0.8 } }); r.run(8); for (const ch of [1, 10]) { assert.ok(r.ons(ch).length > 20, `channel ${ch}`); near(r.offs(ch).length, r.ons(ch).length, 4); } assert.deepEqual([...new Set(r.ons(10).map((m) => m[2]))].sort(), [36, 38, 42, 56]);
  const held = new Map(); for (const [, s, n, v] of r.usb) if (s < 0xf0) { const k = `${s & 15} ${n}`; if ((s & 0xf0) === 0x90 && v) held.set(k, (held.get(k) ?? 0) + 1); else held.set(k, 0); assert.ok((held.get(k) ?? 0) <= 1, "a note started twice"); }
  const low = Math.min(...r.ons(1).map((m) => m[2])); r.send(0x90, 65, 90); r.send(0x80, 65, 0); r.run(0.3); r.run(8); assert.equal(Math.min(...r.ons(1).map((m) => m[2])), low + 5); r.send(0x99, 40, 90); r.run(0.3); r.run(4); assert.match(r.status(), /transpose 5/, "channel 10 does not transpose");
});
test("Turing: follows, transposes, and does not listen to itself", () => {
  const r = new Rig("turing", { knobs: { A1: 1, SCALE: 0 } }); r.clock(120, true).run(2); r.run(10); near(r.rises.HYDRA.length, 80, 1.1); assert.ok(r.ons(1).length > 10); near(r.ons(1).length, r.offs(1).length, 1); const top = Math.max(...r.ons(1).map((m) => m[2]));
  r.send(0x90, 57, 90); r.send(0x80, 57, 0); r.run(0.5); r.run(10); assert.equal(Math.max(...r.ons(1).map((m) => m[2])), top - 3); r.bpm = 0; r.loop = true; r.run(5); assert.match(r.status(), /transpose -3/, "its own notes, back through a cable");
});
test("Synths and Drone: moons lock to bars", () => {
  for (const fw of ["drone", "saudade", "kometa", "marea", "prisma", "velluto", "orbita"]) {
    const r = new Rig(fw, { knobs: { CLOCK: 0.5, WIDTH: 0.5 } }); r.clock(120, true).run(8); const v = []; const m = () => +r.status().match(/moons ([\d.]+)/)[1];
    for (let i = 0; i < 40; i++) { r.run(0.09); v.push([r.now, m()]); } let best = 0, err = 9; for (let k = 0; k < 40; k++) { let e = 0; for (const [t, x] of v) e = Math.max(e, Math.abs(x - (0.5 + 0.5 * Math.sin(2 * Math.PI * (t / 2 + k / 40))))); if (e < err) { err = e; best = k; } } void best; assert.ok(err < 0.09, `${fw}: one bar per cycle, off by ${err.toFixed(3)}`);
  }
});
test("Knob controllers and bend work in the first four", () => {
  for (const fw of ["plus", "drone", "techno", "turing"]) { const r = new Rig(fw); r.send(0xe0, 0, 0x60); r.run(0.1); assert.match(r.status(), /bend 1\.00/, fw); }
  const r = new Rig("techno"); r.send(0xb0, 102, 127); r.run(0.3); near(+r.status().match(/bpm ([\d.]+)/)[1], 180, 1); r.s.knob("CLOCK", 0.3); r.run(0.5); near(+r.status().match(/bpm ([\d.]+)/)[1], 96, 1, "the knob takes over");
});

test("the web page lets notes, controls and the clock through, and nothing else", async () => {
  const { useful } = await import("../src/keys.js");
  for (const s of [0x80, 0x90, 0xb0, 0xe0, 0xf2, 0xf8, 0xfa, 0xfb, 0xfc]) assert.ok(useful([s]), s.toString(16));
  for (const s of [0x40, 0xf0, 0xf1, 0xf7, 0xfe, 0xff]) assert.ok(!useful([s]), s.toString(16));
});
