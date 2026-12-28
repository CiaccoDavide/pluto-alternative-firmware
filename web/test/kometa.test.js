// Kometa on the simulated panel, played over MIDI. Every test runs on the single and on the all-in-one firmware.
import test from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { Sim, KNOBS } from "../src/sim.js";
const load = (f) => new WebAssembly.Module(readFileSync(new URL(`../build/${f}.wasm`, import.meta.url)));
const builds = { single: load("kometa"), all: load("all") };
const QUIET = { A1: 0.9, A2: 0.1, A3: 0.5, A4: 0.1, B1: 0, B2: 0.4, B3: 1, B4: 0.1, VOICE1: 0.25, VOICE2: 0.5, SCALE: 0, CLOCK: 0.6, SPREAD: 0.5, WIDTH: 0.5, INTENSITY: 0, TIME: 0.6, VOLUME: 1 }; // a plain saw

for (const [build, module] of Object.entries(builds)) {
  const start = ({ knobs = {}, cables = [], switches = [0, 0], seed = 7 } = {}) => {
    const s = new Sim(module);
    for (const k in KNOBS) s.knob(k, { ...QUIET, ...knobs }[k]);
    s.cables(cables); switches.forEach((v, i) => s.switch(i, v));
    if (build === "all") { s.pad(0, 1); s.pad(2, 1); }
    s.start(seed); s.run = (sec, each) => run(s, sec, each);
    s.run(build === "all" ? 0.4 : 0); s.pad(0, 0); s.pad(2, 0); s.run(1.6);
    return s;
  };
  const run = (s, seconds, each) => {
    const l = [], r = []; for (const end = s.samples + seconds * 44100; s.samples < end;) { const b = s.block(); for (let i = 0; i < 128; i++) { l.push(b[i] / 32768); r.push(b[128 + i] / 32768); } each?.(); }
    return { l, r, rms: rms(l), right: rms(r) };
  };
  const rms = (x) => Math.sqrt(x.reduce((a, v) => a + v * v, 0) / Math.max(1, x.length));
  const at = (x, hz) => { let a = 0, b = 0; x.forEach((v, i) => { const w = 0.5 - 0.5 * Math.cos(2 * Math.PI * i / x.length), p = 2 * Math.PI * hz * i / 44100; a += w * v * Math.cos(p); b += w * v * Math.sin(p); }); return Math.hypot(a, b) * 4 / x.length; };
  const hz = (n) => 440 * 2 ** ((n - 69) / 12);
  const status = (s) => { s.text(); s.key("s"); s.block(); s.block(); const t = s.text(); assert.match(t, /bad 0 /); return t; };
  const get = (s, name) => +status(s).match(new RegExp(`\\b${name} (-?[\\d.]+)`))[1];
  const t = (name, f) => test(`${build}: ${name}`, f);
  const chord = (s, ...n) => n.forEach((x) => s.midi(0x90, x, 100));

  t("silent until a key is played, in tune, and silent afterwards", () => {
    const s = start(); assert.equal(s.run(1).rms, 0); chord(s, 60); s.run(0.2); const a = s.run(0.6); assert.ok(a.rms > 0.02 && a.right > 0.02, `${a.rms}`);
    assert.ok(at(a.l, hz(60)) > 5 * at(a.l, hz(61))); s.midi(0x80, 60); s.run(1); assert.ok(s.run(0.3).rms < 1e-4); assert.match(status(s), /KOMETA.*\n[^]*usb 2 /);
  });
  t("the MIDI IN jack plays too; two keys get one voice each, a third replaces the oldest", () => {
    const s = start(); s.jack([0x90, 60, 0xf8, 100, 67, 100]); s.run(0.3); assert.match(status(s), /jack 2 usb 0 strays 0 keys 2/); assert.match(status(s), /voices 60\* 67\*/); const a = s.run(0.5); assert.ok(at(a.l, hz(60)) > 0.01 && at(a.l, hz(67)) > 0.01);
    s.jack([72, 100]); s.run(0.05); assert.match(status(s), /voices 72\* 67\*/); s.jack([60, 0, 67, 0, 72, 0]); s.run(0.1); assert.match(status(s), /keys 0/); assert.match(status(s), /voices 72 67 /);
  });
  t("the sound starts within 10 ms of the message", () => { const s = start(); chord(s, 72); const a = s.run(0.1), pk = Math.max(...a.l.map(Math.abs)), i = a.l.findIndex((v) => Math.abs(v) > pk * 0.1); assert.ok(i / 44.1 < 10, `${i / 44.1} ms`); });
  t("velocity, pitch bend, pedal, volume and expression", () => {
    const loud = (v) => { const s = start(); s.midi(0x90, 60, v); s.run(0.2); return s.run(0.4).rms; }; assert.ok(loud(127) > 1.7 * loud(20));
    const s = start(); chord(s, 60); s.midi(0xe0, 127, 127); s.run(0.3); const a = s.run(0.6); assert.ok(at(a.l, hz(62)) > 5 * at(a.l, hz(60))); s.midi(0xe0, 0, 64);
    s.midi(0xb0, 64, 127); s.midi(0x80, 60); s.run(1); assert.ok(s.run(0.3).rms > 0.02, "pedal holds"); for (const cc of [7, 11]) { s.midi(0xb0, cc, 0); s.run(0.3); assert.ok(s.run(0.2).rms < 1e-3, `cc ${cc}`); s.midi(0xb0, cc, 127); } s.midi(0xb0, 64, 0); s.run(1); assert.ok(s.run(0.2).rms < 1e-3, "pedal up");
  });
  t("every knob reaches its control, by hand and by MIDI", () => {
    const list = [["A1", 105, "cutoff"], ["A2", 106, "resonance"], ["A3", 107, "amount"], ["A4", 108, "drive"], ["VOICE1", 109, "shape"], ["B1", 110, "attack"], ["B2", 111, "decay"], ["B3", 112, "sustain"], ["B4", 113, "release"], ["VOICE2", 114, "detune"], ["INTENSITY", 115, "intensity"], ["TIME", 116, "time"], ["SCALE", 117, "cross"]];
    const s = start(); for (const [k, cc, name] of list) { s.midi(0xb0, cc, 70); s.run(0.05); assert.ok(Math.abs(get(s, name) - 70 / 127) < 0.02, `${name} by MIDI ${get(s, name)}`); for (const v of [0.2, 0.9]) { s.knob(k, v); s.run(0.4); assert.ok(Math.abs(get(s, name) - v) < 0.02, `${name} by hand ${get(s, name)}`); } }
    s.knob("SCALE", 0); s.run(0.4); s.midi(0xb0, 1, 127); s.midi(0xd0, 127); s.midi(0xc0, 4); s.run(0.05); assert.ok(get(s, "cross") > 0.55 && get(s, "cross") < 0.65, "mod wheel; a program change does nothing"); assert.equal(get(s, "bright"), 1);
  });
  t("the switches choose the filter and how the envelope repeats", () => {
    for (const v of [0, 1, 2]) { const s = start({ switches: [v, v], knobs: { B2: 0.35, B3: 0, CLOCK: 0.8 } }); assert.equal(get(s, "mode"), v); assert.equal(get(s, "loop"), v === 1 ? 1 : 0); chord(s, 60); let turns = 0, was = 0; s.run(2, () => { const l = get(s, "levels"); if (l > was + 0.2) turns++; was = l; }); if (v) assert.ok(turns >= 3, `${v}: ${turns}`); else assert.ok(turns <= 1, `once: ${turns}`); if (v === 2) assert.ok(get(s, "restarts") >= 3); }
  });
  t("pads: hold for a moment, tap to keep", () => {
    for (let i = 0; i < 4; i++) { const s = start(), on = () => status(s).match(/effects (\d+)/)[1][i] === "1"; s.pad(i, 1); s.run(0.1); assert.ok(on()); s.pad(i, 0); s.run(0.1); assert.ok(on(), "tap stays"); s.pad(i, 1); s.run(0.1); s.pad(i, 0); s.run(0.1); assert.ok(!on(), "second tap"); s.pad(i, 1); s.run(0.6); assert.ok(on()); s.pad(i, 0); s.run(0.1); assert.ok(!on(), "hold ends"); }
    const s = start(); chord(s, 60); s.run(0.3); s.pad(0, 1); s.run(0.1); s.pad(0, 0); s.midi(0x80, 60); s.run(1.5); assert.ok(s.run(0.3).rms > 0.02, "the drone goes on"); s.pad(3, 1); s.run(1); const a = s.run(0.5); assert.ok(at(a.l, hz(48)) > 5 * at(a.l, hz(60) * 1.02), "octave drop"); s.pad(3, 0); s.pad(0, 1); s.run(0.1); s.pad(0, 0); s.run(1); assert.ok(s.run(0.3).rms < 1e-3, "the drone ends");
  });
  t("a moon in SEQ 1 STEP plays the held keys one by one", () => {
    const s = start({ cables: [["CHARON", "STEP1"]], knobs: { CLOCK: 0.75 } }); chord(s, 60, 64, 67); const seen = []; s.run(3, () => { const v = status(s).match(/voices([^m]*)moons/)[1].split(" ").filter((x) => x.endsWith("*")); assert.ok(v.length <= 1); if (v[0] && v[0] !== seen.at(-1)) seen.push(v[0]); });
    assert.ok(seen.length >= 5, seen.join()); const order = ["60*", "64*", "67*"]; seen.forEach((v, i) => assert.equal(v, order[(order.indexOf(seen[0]) + i) % 3])); [60, 64, 67].forEach((n) => s.midi(0x80, n)); s.run(1); assert.ok(s.run(0.3).rms < 1e-3);
  });
  t("every other input does what the manual says", () => {
    const swing = (cable, name, knobs = {}) => { const s = start({ cables: [["CHARON", cable]], knobs: { CLOCK: 0.75, ...knobs } }); chord(s, 60); let lo = 1e9, hi = -1e9; s.run(2.5, () => { const v = get(s, name); lo = Math.min(lo, v); hi = Math.max(hi, v); }); return [lo, hi]; };
    for (const [jack, name, lo, hi, knobs] of [["MOD1", "cutoff", 0.2, 0.8, { A1: 0.5 }], ["MOD2", "shape", 0.1, 0.9, { VOICE1: 0.5 }], ["LEVEL1", "swell", 0.1, 0.9], ["LEVEL2", "cross", 0.1, 0.6], ["DIR", "balance", -0.8, 0.8], ["SHUFFLE", "time", 0.35, 0.65, { TIME: 0.5 }]]) { const [a, b] = swing(jack, name, knobs); assert.ok(a < lo && b > hi, `${jack} ${name} ${a} ${b}`); }
    const [a, b] = swing("STEP2", "restarts"); assert.ok(b - a >= 2 && b - a <= 12, `restarts ${a} ${b}`);
    const s = start({ cables: [["CHARON", "DIR"]], knobs: { CLOCK: 0.7 } }); chord(s, 60, 67); let one = 0, two = 0; for (let i = 0; i < 30; i++) { const x = s.run(0.1), k = at(x.l, hz(60)) / at(x.l, hz(67)); if (k > 6) one++; if (k < 1) two++; } assert.ok(one > 2 && two > 2, `${one} ${two}`);
  });
  t("the outputs report the keys", () => {
    const s = start(), bit = (i) => { s.run(0.02); return s.x.sim_jacks() >> i & 1; }; assert.deepEqual([bit(5), bit(7)], [1, 0]); s.midi(0x90, 60, 50); assert.deepEqual([bit(5), bit(6), bit(7)], [0, 0, 1]); s.midi(0x90, 62, 110); assert.equal(bit(6), 1); s.midi(0x80, 60); s.midi(0x80, 62); assert.deepEqual([bit(5), bit(7)], [1, 0]);
  });
  t("everything at the extremes stays in range, and nothing is saved", () => {
    const s = start({ switches: [2, 1] }), before = s.eeprom().slice(200); let x = 9; const r = () => (x = (x * 16807) % 2147483647) / 2147483647; for (let i = 0; i < 25; i++) { for (const k in KNOBS) if (k !== "VOLUME") s.knob(k, r() < 0.4 ? Math.round(r()) : r()); s.pad(i & 3, r() < 0.5); s.midi(0x90, 24 + Math.floor(r() * 80), 100); s.run(0.2); } status(s); assert.deepEqual(s.eeprom().slice(200), before);
  });
}
