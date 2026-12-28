// Saudade on the simulated panel, played over MIDI. Every test runs on the single and on the all-in-one firmware.
import test from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { Sim, KNOBS } from "../src/sim.js";
const load = (f) => new WebAssembly.Module(readFileSync(new URL(`../build/${f}.wasm`, import.meta.url)));
const builds = { single: load("saudade"), all: load("all") };
const QUIET = { A1: 0, A2: 0.3, A3: 1, A4: 0.5, B1: 0, B2: 0, B3: 0, B4: 0, VOICE1: 0, VOICE2: 0, SCALE: 0.45, CLOCK: 0.6, SPREAD: 0.5, WIDTH: 0.5, INTENSITY: 0, TIME: 0.3, VOLUME: 1 }; // organ, clean

for (const [build, module] of Object.entries(builds)) {
  const start = ({ knobs = {}, cables = [], switches = [1, 2], seed = 7 } = {}) => {
    const s = new Sim(module);
    for (const k in KNOBS) s.knob(k, { ...QUIET, ...knobs }[k]);
    s.cables(cables); switches.forEach((v, i) => s.switch(i, v));
    if (build === "all") { s.pad(0, 1); s.pad(1, 1); }
    s.start(seed); s.run = (sec, each) => run(s, sec, each);
    s.run(build === "all" ? 0.4 : 0); s.pad(0, 0); s.pad(1, 0); s.run(1.6);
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
    const s = start(); assert.equal(s.run(1).rms, 0); chord(s, 60); s.run(0.3); const a = s.run(0.6); assert.ok(a.rms > 0.01, `${a.rms}`);
    assert.ok(at(a.l, hz(60)) > 5 * at(a.l, hz(61))); s.midi(0x80, 60); s.run(2.5); assert.ok(s.run(0.3).rms < 1e-4); assert.match(status(s), /SAUDADE.*\n[^]*usb 2 /);
  });
  t("the MIDI IN jack plays too, with running status and clock in between", () => {
    const s = start(); s.jack([0x90, 60, 0xf8, 100, 64, 100]); s.run(0.3); assert.match(status(s), /jack 2 usb 0 strays 0 keys 2/); const a = s.run(0.5); assert.ok(at(a.l, hz(60)) > 0.004 && at(a.l, hz(64)) > 0.004); s.jack([60, 0, 64, 0]); s.run(0.1); assert.match(status(s), /keys 0/);
  });
  t("the sound starts within 10 ms of the message", () => {
    const s = start({ knobs: { SCALE: 0.04 } }); chord(s, 84); const a = s.run(0.1), pk = Math.max(...a.l.map(Math.abs)), i = a.l.findIndex((v) => Math.abs(v) > pk * 0.1); assert.ok(i / 44.1 < 10, `${i / 44.1} ms`);
  });
  t("velocity, pitch bend, pedal, volume and expression", () => {
    const loud = (v) => { const s = start(); s.midi(0x90, 60, v); s.run(0.2); return s.run(0.4).rms; }; assert.ok(loud(127) > 2 * loud(30));
    const s = start(); chord(s, 60); s.midi(0xe0, 127, 127); s.run(0.3); let a = s.run(0.6); assert.ok(at(a.l, hz(62)) > 5 * at(a.l, hz(60))); s.midi(0xe0, 0, 64);
    s.midi(0xb0, 64, 127); s.midi(0x80, 60); s.run(1.5); assert.ok(s.run(0.3).rms > 0.01, "pedal holds"); s.midi(0xb0, 7, 0); s.run(0.3); assert.ok(s.run(0.2).rms < 1e-3, "volume 0"); s.midi(0xb0, 7, 127); s.midi(0xb0, 11, 0); s.run(0.3); assert.ok(s.run(0.2).rms < 1e-3, "expression 0"); s.midi(0xb0, 11, 127); s.midi(0xb0, 64, 0); s.run(2.5); assert.ok(s.run(0.2).rms < 1e-3, "pedal up");
  });
  t("every knob reaches its control, by hand and by MIDI", () => {
    const list = [["CLOCK", 102], ["SPREAD", 103], ["WIDTH", 104], ["A1", 105, "attack"], ["A2", 106, "release"], ["A3", 107, "dark"], ["A4", 108, "weight"], ["VOICE1", 109, "company"], ["B1", 110, "wow"], ["B2", 111, "flutter"], ["B3", 112, "saturate"], ["B4", 113, "failure"], ["VOICE2", 114, "machine"], ["SCALE", 117, "sound"]];
    const s = start(); for (const [k, cc, name] of list) { if (!name) continue; const step = /machine|sound/.test(name), want = (v) => step ? Math.min(12, Math.floor(v * 12) + 1) : v; s.midi(0xb0, cc, 70); s.run(0.05); assert.ok(Math.abs(get(s, name) - want(70 / 127)) < 0.02, `${name} by MIDI ${get(s, name)}`); s.knob(k, 0.2); s.run(0.4); assert.ok(Math.abs(get(s, name) - want(0.2)) < 0.02, `${name} by hand ${get(s, name)}`); s.knob(k, 0.9); s.run(0.4); assert.ok(Math.abs(get(s, name) - want(0.9)) < 0.02, name); }
    s.midi(0xc0, 4); s.run(0.05); assert.equal(get(s, "sound"), 5, "program change"); s.midi(0xb0, 1, 127); s.knob("B1", 0); s.run(0.4); assert.ok(get(s, "wow") > 0.55, "mod wheel"); s.midi(0xd0, 127); s.run(0.05); assert.equal(get(s, "bright"), 1);
  });
  t("the switches choose the octave and the noise", () => {
    for (const [v, o, n] of [[0, 12, 2], [1, 0, 1], [2, -12, 0]]) { const s = start({ switches: [v, v] }); assert.equal(get(s, "octave"), o); assert.equal(get(s, "noise"), n); chord(s, 60); s.run(0.4); const a = s.run(0.6); assert.ok(at(a.l, hz(60 + o)) > 0.01, `octave ${o}`); }
  });
  t("pads: hold for a moment, tap to keep", () => {
    for (let i = 0; i < 4; i++) { const s = start(), on = () => status(s).match(/effects (\d+)/)[1][i] === "1"; s.pad(i, 1); s.run(0.1); assert.ok(on()); s.pad(i, 0); s.run(0.1); assert.ok(on(), "tap stays"); s.pad(i, 1); s.run(0.1); s.pad(i, 0); s.run(0.1); assert.ok(!on(), "second tap"); s.pad(i, 1); s.run(0.6); assert.ok(on()); s.pad(i, 0); s.run(0.1); assert.ok(!on(), "hold ends"); }
    const s = start(); chord(s, 60); s.run(0.5); s.pad(0, 1); s.run(1.4); assert.ok(s.run(0.2).rms < 1e-3, "stopped"); s.pad(0, 0); s.run(1); assert.ok(s.run(0.2).rms > 0.01); s.pad(2, 1); s.run(0.3); s.midi(0x80, 60); s.run(2.5); assert.ok(s.run(0.3).rms > 0.005, "frozen"); s.pad(2, 0); s.run(0.5); assert.ok(s.run(0.2).rms < 1e-3);
  });
  t("a moon in SEQ 1 STEP plays the held keys one by one", () => {
    const s = start({ cables: [["CHARON", "STEP1"]], knobs: { CLOCK: 0.75 } }); chord(s, 60, 64, 67); const seen = []; s.run(3, () => { const v = status(s).match(/voices([^m]*)moons/)[1].split(" ").filter((x) => x.endsWith("*")); assert.ok(v.length <= 1); if (v[0] && v[0] !== seen.at(-1)) seen.push(v[0]); });
    assert.ok(seen.length >= 5, seen.join()); const order = ["60*", "64*", "67*"]; seen.forEach((v, i) => assert.equal(v, order[(order.indexOf(seen[0]) + i) % 3])); [60, 64, 67].forEach((n) => s.midi(0x80, n)); s.run(2.5); assert.ok(s.run(0.3).rms < 1e-3);
  });
  t("every other input does what the manual says", () => {
    const swing = (cable, name, knobs = {}) => { const s = start({ cables: [["CHARON", cable]], knobs: { CLOCK: 0.75, ...knobs } }); chord(s, 60); let lo = 1e9, hi = -1e9; s.run(2.5, () => { const v = get(s, name); lo = Math.min(lo, v); hi = Math.max(hi, v); }); return [lo, hi]; };
    let [a, b] = swing("MOD1", "dark"); assert.ok(a < 0.3 && b > 0.9, `dark ${a} ${b}`); [a, b] = swing("LEVEL1", "swell"); assert.ok(a < 0.1 && b > 0.9, `swell ${a} ${b}`); [a, b] = swing("MOD2", "wow"); assert.ok(a < 0.1 && b > 0.5, `wow ${a} ${b}`); [a, b] = swing("LEVEL2", "failure"); assert.ok(a < 0.1 && b > 0.7, `failure ${a} ${b}`); [a, b] = swing("SHUFFLE", "speed"); assert.ok(a < 0.85 && b > 0.98, `speed ${a} ${b}`); [a, b] = swing("DIR", "drift"); assert.ok(a < -0.8 && b > 0.8, `drift ${a} ${b}`); [a, b] = swing("STEP2", "snags"); assert.ok(b - a >= 2 && b - a <= 12, `snags ${a} ${b}`);
    const s = start({ cables: [["CHARON", "DIR"]], knobs: { CLOCK: 0.7 } }); chord(s, 60); let left = 0, right = 0; for (let i = 0; i < 30; i++) { const x = s.run(0.1); if (x.rms > 2 * x.right) left++; if (x.right > 2 * x.rms) right++; } assert.ok(left > 2 && right > 2, `${left} ${right}`);
  });
  t("the outputs report the keys", () => {
    const s = start(), bit = (i) => { s.run(0.02); return s.x.sim_jacks() >> i & 1; }; assert.deepEqual([bit(5), bit(7)], [1, 0]); s.midi(0x90, 60, 50); assert.deepEqual([bit(5), bit(6), bit(7)], [0, 0, 1]); s.midi(0x90, 62, 110); assert.equal(bit(6), 1); s.midi(0x80, 60); s.midi(0x80, 62); assert.deepEqual([bit(5), bit(7)], [1, 0]);
    const fail = start({ cables: [["INVERT", "LEVEL2"]] }); fail.run(1.5); assert.ok(get(fail, "failure") > 0.7, "fails in the gaps"); chord(fail, 60); fail.run(4); assert.ok(get(fail, "failure") < 0.05, "and not while playing");
  });
  t("all twelve sounds and machines are heard, nothing is saved", () => {
    const s = start({ knobs: { INTENSITY: 0.5 } }), before = s.eeprom().slice(200); for (let i = 0; i < 12; i++) { s.midi(0xc0, i); s.midi(0xb0, 114, Math.round((i + 0.5) / 12 * 127)); s.run(0.05); chord(s, 55, 62); s.run(0.4); assert.equal(get(s, "machine"), i + 1); assert.ok(s.run(0.3).rms > 0.004, `sound ${i + 1}`); s.midi(0x80, 55); s.midi(0x80, 62); s.run(0.2); } assert.deepEqual(s.eeprom().slice(200), before);
  });
}
