// Marea on the simulated panel, played over MIDI. Every test runs on the single and on the all-in-one firmware.
import test from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { Sim, KNOBS } from "../src/sim.js";
const load = (f) => new WebAssembly.Module(readFileSync(new URL(`../build/${f}.wasm`, import.meta.url)));
const builds = { single: load("marea"), all: load("all") };
const QUIET = { A1: 0, A2: 0.6, A3: 0.7, A4: 0.3, B1: 0.5, B2: 0.5, B3: 0, B4: 0, VOICE1: 0, VOICE2: 0, SCALE: 0, CLOCK: 0.6, SPREAD: 0.5, WIDTH: 0.5, INTENSITY: 0, TIME: 0.6, VOLUME: 1 }; // struck strings and a loop that fades

for (const [build, module] of Object.entries(builds)) {
  const start = ({ knobs = {}, cables = [], switches = [0, 0], seed = 7 } = {}) => {
    const s = new Sim(module);
    for (const k in KNOBS) s.knob(k, { ...QUIET, ...knobs }[k]);
    s.cables(cables); switches.forEach((v, i) => s.switch(i, v));
    if (build === "all") { s.pad(0, 1); s.pad(3, 1); }
    s.start(seed); s.run = (sec, each) => run(s, sec, each);
    s.run(build === "all" ? 0.4 : 0); s.pad(0, 0); s.pad(3, 0); s.run(1.6);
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

  t("silent until a key is played, in tune, and the loop answers", () => {
    const s = start(); assert.equal(s.run(1).rms, 0); chord(s, 60); const a = s.run(0.5); assert.ok(a.rms > 0.02 && a.right > 0.02, `${a.rms}`);
    assert.ok(at(a.l, hz(60)) > 5 * at(a.l, hz(61))); s.midi(0x80, 60); assert.match(status(s), /MAREA[^]*usb 2 /); let later = 0; for (let i = 0; i < 8; i++) later = Math.max(later, s.run(0.5).rms); assert.ok(later > 0.003, `loop ${later}`);
    s.knob("B2", 0); s.run(20); assert.ok(s.run(0.5).rms < 0.0005, "the loop dies away");
  });
  t("the MIDI IN jack plays too, five voices", () => {
    const s = start(); s.jack([0x90, 60, 0xf8, 100, 64, 100, 67, 100, 71, 100, 74, 100]); s.run(0.1); assert.match(status(s), /jack 5 usb 0 strays 0 keys 5/); const a = s.run(0.5); for (const n of [60, 64, 67, 71, 74]) assert.ok(at(a.l, hz(n)) > 0.003, `${n}`);
    s.jack([60, 0, 64, 0, 67, 0, 71, 0, 74, 0]); s.run(0.1); assert.match(status(s), /keys 0/);
  });
  t("the sound starts within 10 ms of the message", () => { for (const v of [0, 1, 2]) { const s = start({ switches: [v, 0] }); chord(s, 72); const a = s.run(0.1), pk = Math.max(...a.l.map(Math.abs)), i = a.l.findIndex((x) => Math.abs(x) > pk * 0.1); assert.ok(i / 44.1 < 10, `${i / 44.1} ms`); } });
  t("velocity, pitch bend, pedal, volume and expression", () => {
    const loud = (v) => { const s = start(); s.midi(0x90, 60, v); return s.run(0.4).rms; }; assert.ok(loud(127) > 1.7 * loud(30));
    const s = start({ knobs: { VOICE1: 1, A3: 0.4, B2: 0 } }); chord(s, 60); s.midi(0xe0, 127, 127); s.run(1); const a = s.run(0.6); assert.ok(at(a.l, hz(62)) > 3 * at(a.l, hz(60)), "bend"); s.midi(0xe0, 0, 64);
    s.midi(0xb0, 64, 127); s.midi(0x80, 60); s.run(1); const held = s.run(0.5).rms; assert.ok(held > 0.02, "pedal holds"); s.midi(0xb0, 64, 0); s.run(4); assert.ok(s.run(0.5).rms < held / 4, "pedal up");
    for (const cc of [7, 11]) { const q = start({ knobs: { VOICE1: 1 } }); q.midi(0xb0, cc, 0); q.run(0.3); chord(q, 60); q.run(0.5); assert.ok(q.run(0.3).rms < 2e-3, `cc ${cc}`); }
  });
  t("every knob reaches its control, by hand and by MIDI", () => {
    const list = [["A1", 105, "structure"], ["A2", 106, "bright"], ["A3", 107, "damping"], ["A4", 108, "position"], ["VOICE1", 109, "bow"], ["B1", 110, "length"], ["B2", 111, "fading"], ["B3", 112, "blur"], ["B4", 113, "drift"], ["VOICE2", 114, "sympathy"], ["INTENSITY", 115, "intensity"], ["TIME", 116, "time"]];
    const s = start(); for (const [k, cc, name] of list) { s.midi(0xb0, cc, 70); s.run(0.05); assert.ok(Math.abs(get(s, name) - 70 / 127) < 0.02, `${name} by MIDI ${get(s, name)}`); for (const v of [0.2, 0.9]) { s.knob(k, v); s.run(0.4); assert.ok(Math.abs(get(s, name) - v) < 0.02, `${name} by hand ${get(s, name)}`); } }
    s.midi(0xb0, 117, 127); s.run(0.05); assert.equal(get(s, "tuning"), 5); for (const [v, n] of [[0.5, 2], [0, 0], [1, 5]]) { s.knob("SCALE", v); s.run(0.4); assert.equal(get(s, "tuning"), n); }
    s.knob("VOICE1", 0); s.run(0.4); s.midi(0xb0, 1, 64); s.run(0.05); assert.ok(Math.abs(get(s, "bow") - 0.5) < 0.03, "mod wheel bows");
  });
  t("the switches choose what sounds and how the loop runs", () => {
    for (const v of [0, 1, 2]) { const s = start({ switches: [v, v] }); assert.equal(get(s, "body"), v); assert.equal(get(s, "direction"), v); chord(s, 60); s.run(0.5); assert.ok(Math.abs(get(s, "speed") - [1, -1, 0.5][v]) < 0.01); }
  });
  t("pads: hold for a moment, tap to keep", () => {
    for (let i = 0; i < 4; i++) { const s = start(), on = () => status(s).match(/effects (\d+)/)[1][i] === "1"; s.pad(i, 1); s.run(0.1); assert.ok(on()); s.pad(i, 0); s.run(0.1); assert.ok(on(), "tap stays"); s.pad(i, 1); s.run(0.1); s.pad(i, 0); s.run(0.1); assert.ok(!on(), "second tap"); s.pad(i, 1); s.run(0.6); assert.ok(on()); s.pad(i, 0); s.run(0.1); assert.ok(!on(), "hold ends"); }
  });
  t("freeze keeps the loop, backwards turns it, ring lets keys sound on", () => {
    const s = start({ knobs: { B2: 0.2 } }); chord(s, 60, 67); s.run(0.8); s.midi(0x80, 60); s.midi(0x80, 67); s.run(0.4); s.pad(1, 1); s.run(3); const a = s.run(4).rms; s.run(12); const b = s.run(4).rms; assert.ok(a > 0.002 && b > 0.8 * a && b < 1.2 * a, `frozen ${a} ${b}`); s.pad(1, 0); s.run(20); assert.ok(s.run(1).rms < a / 5, "melts");
    s.pad(2, 1); s.run(0.6); assert.ok(get(s, "speed") < -0.9); s.pad(2, 0); s.run(0.6); assert.ok(get(s, "speed") > 0.9);
    const ring = (on) => { const q = start({ knobs: { B2: 0, A3: 0.3 } }); q.pad(3, on); chord(q, 60); q.run(0.2); q.midi(0x80, 60); q.run(1); return q.run(0.3).rms; }; assert.ok(ring(1) > 3 * ring(0));
  });
  t("a moon in SEQ 1 STEP plays the held keys one by one, one in SEQ 2 STEP strikes again", () => {
    const s = start({ cables: [["CHARON", "STEP1"]], knobs: { CLOCK: 0.75 } }); chord(s, 60, 64, 67); const seen = []; s.run(3, () => { const v = status(s).match(/voices([^m]*)moons/)[1].split(" ").filter((x) => x.endsWith("*")); assert.ok(v.length <= 1); if (v[0] && v[0] !== seen.at(-1)) seen.push(v[0]); });
    assert.ok(seen.length >= 5, seen.join()); const order = ["60*", "64*", "67*"]; seen.forEach((v, i) => assert.equal(v, order[(order.indexOf(seen[0]) + i) % 3]));
    const q = start({ cables: [["CHARON", "STEP2"]], knobs: { CLOCK: 0.75 } }); chord(q, 60); const from = get(q, "strikes"); q.run(2.5); const n = get(q, "strikes") - from; assert.ok(n >= 2 && n <= 12, `${n}`);
  });
  t("every other input does what the manual says", () => {
    const swing = (cable, name, knobs = {}) => { const s = start({ cables: [["CHARON", cable]], knobs: { CLOCK: 0.75, ...knobs } }); chord(s, 60); let lo = 1e9, hi = -1e9; s.run(2.5, () => { const v = get(s, name); lo = Math.min(lo, v); hi = Math.max(hi, v); }); return [lo, hi]; };
    for (const [jack, name, lo, hi, knobs] of [["MOD1", "bright", 0.2, 0.8, { A2: 0.5 }], ["MOD2", "structure", 0.2, 0.8, { A1: 0.5 }], ["LEVEL1", "swell", 0.1, 0.9], ["LEVEL2", "send", 0.1, 0.9], ["DIR", "balance", -0.8, 0.8], ["SHUFFLE", "warp", -4, 4]]) { const [a, b] = swing(jack, name, knobs); assert.ok(a <= lo && b >= hi, `${jack}: ${a} to ${b}`); }
  });
  t("the outputs report the keys", () => {
    const s = start(), bit = (i) => { s.run(0.02); return s.x.sim_jacks() >> i & 1; }; assert.deepEqual([bit(5), bit(7)], [1, 0]); s.midi(0x90, 60, 50); assert.deepEqual([bit(5), bit(6), bit(7)], [0, 0, 1]); s.midi(0x90, 62, 110); assert.equal(bit(6), 1); s.midi(0x80, 60); s.midi(0x80, 62); assert.deepEqual([bit(5), bit(7)], [1, 0]);
  });
  t("everything at the extremes stays in range, and nothing is saved", () => {
    const s = start({ switches: [2, 1] }), before = s.eeprom().slice(200); let x = 9; const r = () => (x = (x * 16807) % 2147483647) / 2147483647; for (let i = 0; i < 25; i++) { for (const k in KNOBS) if (k !== "VOLUME") s.knob(k, r() < 0.4 ? Math.round(r()) : r()); s.pad(i & 3, r() < 0.5); s.midi(0x90, 24 + Math.floor(r() * 80), 100); s.run(0.2); } status(s); assert.deepEqual(s.eeprom().slice(200), before);
  });
}
