// AUDIO IN: outside sound goes through the effects of every firmware, and an empty jack changes nothing.
import test from "node:test"; import assert from "node:assert/strict"; import { readFileSync } from "node:fs";
import { Sim, KNOBS } from "../src/sim.js"; import { NOTES, SWITCHES } from "../src/start.js";
const ALL = ["plus", "drone", "techno", "turing", "saudade", "kometa", "marea", "prisma", "velluto", "orbita"], modules = {};
const SILENT = { plus: {}, saudade: {}, kometa: {}, marea: {}, prisma: {}, velluto: {}, orbita: {} }; // these say nothing by themselves
class Rig {
  constructor(fw, knobs = {}) {
    modules[fw] ??= new WebAssembly.Module(readFileSync(new URL(`../build/${fw}.wasm`, import.meta.url)));
    const s = this.s = new Sim(modules[fw]), all = { ...Object.fromEntries(Object.keys(KNOBS).map((k) => [k, 0.5])), ...NOTES[fw], VOLUME: 1, ...knobs };
    for (const k in all) s.knob(k, all[k]);
    (SWITCHES[fw] ?? [0, 0]).forEach((v, i) => s.switch(i, v));
    s.start(3); this.t = 0; this.l = []; this.r = []; this.play(1);
  }
  play(seconds, wave = null) { // wave(time) gives left and right, -1 to 1
    const from = this.l.length;
    for (let b = 0; b < seconds * 344.53; b++) {
      let x = null;
      if (wave) { x = new Int16Array(256); for (let i = 0; i < 128; i++) { const v = wave((this.t + i) / 44100); x[i] = 32767 * (v[0] ?? v); x[128 + i] = 32767 * (v[1] ?? v); } }
      this.t += 128; this.s.audioIn(x);
      const y = this.s.block(); for (let i = 0; i < 128; i++) { this.l.push(y[i] / 32768); this.r.push(y[128 + i] / 32768); }
    }
    return { l: this.l.slice(from), r: this.r.slice(from) };
  }
}
const sine = (hz, a = 0.3) => (t) => a * Math.sin(2 * Math.PI * hz * t);
const rms = (x) => Math.sqrt(x.reduce((s, v) => s + v * v, 0) / x.length), db = (a, b) => 20 * Math.log10(a / b);
const tone = (x, hz) => { const n = Math.min(16384, x.length), y = x.slice(-n); let re = 0, im = 0; y.forEach((v, i) => { const w = 1 - Math.cos(2 * Math.PI * i / n), a = 2 * Math.PI * hz * i / 44100; re += v * w * Math.cos(a); im += v * w * Math.sin(a); }); return 2 * Math.hypot(re, im) / n; };

for (const fw of ALL) test(`${fw}: outside sound comes through, noise does not, nothing runs away`, () => {
  const a = new Rig(fw), b = new Rig(fw); let seed = 1;
  const noise = () => ((seed = seed * 16807 % 2147483647) / 2147483647 - 0.5) * 0.0004; // what an empty jack was measured to give
  const x = a.play(2), y = b.play(2, noise);
  assert.ok(x.l.every((v, i) => v === y.l[i]) && x.r.every((v, i) => v === y.r[i]), "an empty jack changes nothing");
  const before = tone(x.l, 700), during = a.play(1.5, sine(700));
  for (const c of ["l", "r"]) assert.ok(tone(during[c], 700) > 0.03 + 2 * before, `heard: ${tone(during[c], 700)}`);
  if (SILENT[fw]) { const rest = a.play(14).l.slice(-4410); assert.ok(rms(rest) < (fw === "marea" ? 0.02 : 0.004), // Marea's loop fades slowly
       `quiet again: ${rms(rest)}`); }
  a.s.knob("INTENSITY", 1); a.s.knob("TIME", 0.8);
  let loud = a.play(1.5, (t) => (t * 220 % 1 < 0.5 ? 1 : -1)); assert.ok(loud.l.every((v) => Math.abs(v) < 0.65), "a square wave at full scale");
  let last = null; // a cable from AUDIO OUT to AUDIO IN, with half of the level
  for (let k = 0; k < 1700; k++) { a.s.audioIn(last); last = a.s.block().map((v) => v * 0.5); }
  assert.ok(last.every((v) => Math.abs(v) < 0.5 * 32768 * 0.65), "a cable back to itself");
  a.s.key("s"); a.s.block(); a.s.block(); assert.match(a.s.text(), /bad 0 /);
});
test("the two sides stay apart where there is no effect", () => {
  for (const fw of ["plus", "turing", "techno", "drone"]) { const r = new Rig(fw, { INTENSITY: 0, B1: 0, B2: 0, B3: 0, B4: 0 }), o = r.play(1.5, (t) => [sine(900)(t), 0]); assert.ok(tone(o.l, 900) > 10 * tone(o.r, 900), `${fw} ${tone(o.l, 900)} ${tone(o.r, 900)}`); }
});
test("Pluto+ and Turing: echo and reverb", () => {
  for (const TIME of [0.75, 0.1]) { const r = new Rig("plus", { INTENSITY: 0.7, TIME }); r.play(1, sine(500)); const tail = r.play(0.8).l.slice(4410); const d = new Rig("plus", { INTENSITY: 0, TIME }); d.play(1, sine(500)); assert.ok(rms(tail) > 0.004 && rms(d.play(0.8).l.slice(4410)) < 0.0005, `TIME ${TIME}: ${rms(tail)}`); }
});
test("Kometa: the filter closes on outside sound", () => {
  const open = new Rig("kometa", { A1: 0.9, INTENSITY: 0 }).play(1, sine(2000)), shut = new Rig("kometa", { A1: 0.25, INTENSITY: 0 }).play(1, sine(2000));
  assert.ok(db(tone(shut.l, 2000), tone(open.l, 2000)) < -20);
});
test("Prisma: folding makes new overtones", () => {
  const part = (VOICE1) => { const o = new Rig("prisma", { VOICE1, B3: 1, B4: 0, INTENSITY: 0 }).play(1.2, sine(300, 0.6)).l; return tone(o, 900) / tone(o, 300); };
  assert.ok(part(0) < 0.05 && part(0.8) > 0.3, `${part(0)} ${part(0.8)}`);
});
test("Marea: the sympathetic strings ring on", () => {
  const after = (VOICE2) => { const r = new Rig("marea", { VOICE2, B2: 0, B3: 0, INTENSITY: 0, A3: 0.9, TIME: 0, SPREAD: 0.5 }); r.play(1.5, sine(130.81)); return rms(r.play(0.5).l.slice(6000)); };
  assert.ok(after(1) > 3 * after(0), `${after(1)} ${after(0)}`);
});
test("Velluto: the ensemble moves the sound between the sides", () => {
  const apart = (INTENSITY) => { const o = new Rig("velluto", { INTENSITY, TIME: 0 }).play(1.5, sine(600)); return rms(o.l.map((v, i) => v - o.r[i])) / rms(o.l); };
  assert.ok(apart(0) < 0.02 && apart(1) > 0.2, `${apart(0)} ${apart(1)}`);
});
test("Saudade: the four pads work on outside sound", () => {
  const rig = () => new Rig("saudade", { INTENSITY: 0, B1: 0, B2: 0, B3: 0, B4: 0, VOICE2: 0 }), src = sine(800);
  let r = rig(); let o = r.play(1.5, src); const full = tone(o.l, 800); assert.ok(full > 0.05);
  r.s.pad(0, 1); r.play(1.4, src); assert.ok(rms(r.play(0.5, src).l) < 0.02 * full, "Stop"); r.s.pad(0, 0);
  r = rig(); r.play(1, src); r.s.pad(3, 1); r.play(1, src); o = r.play(1, src); assert.ok(tone(o.l, 400) > 4 * tone(o.l, 800), `half speed: ${tone(o.l, 400)} ${tone(o.l, 800)}`);
  r = rig(); r.play(1, src); r.s.pad(2, 1); r.play(0.5, src); assert.ok(rms(r.play(1).l.slice(22050)) > 0.1 * full, "Freeze");
  r = rig(); r.play(1, src); r.s.pad(1, 1); o = r.play(3, src); assert.ok(tone(o.l, 800) < 0.95 * full, "Fail");
});
