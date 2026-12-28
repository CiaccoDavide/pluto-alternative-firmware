// Orbita on the simulated panel, played over MIDI. Every test runs on the single and on the all-in-one firmware.
import test from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { Sim, KNOBS } from "../src/sim.js";
const load = (f) => new WebAssembly.Module(readFileSync(new URL(`../build/${f}.wasm`, import.meta.url)));
const builds = { single: load("orbita"), all: load("all") };
const QUIET = { A1: 0, A2: 0.1, A3: 0.5, A4: 0.5, B1: 0, B2: 0, B3: 0, B4: 0, VOICE1: 1, VOICE2: 0, SCALE: 0, CLOCK: 0.6, SPREAD: 0.5, WIDTH: 0.5, INTENSITY: 0, TIME: 0, VOLUME: 1 }; // everything at once, and no memory

for (const [build, module] of Object.entries(builds)) {
  const start = ({ knobs = {}, cables = [], switches = [0, 0], seed = 7, eeprom } = {}) => {
    const s = new Sim(module); if (eeprom) s.eeprom().set(eeprom);
    for (const k in KNOBS) s.knob(k, { ...QUIET, ...knobs }[k]);
    s.cables(cables); switches.forEach((v, i) => s.switch(i, v));
    if (build === "all") { s.pad(2, 1); s.pad(3, 1); }
    s.start(seed); s.run = (sec, each) => run(s, sec, each);
    s.run(build === "all" ? 0.4 : 0); s.pad(2, 0); s.pad(3, 0); s.run(1.6);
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
    const s = start(); assert.equal(s.run(1).rms, 0); chord(s, 60); s.run(0.1); const a = s.run(0.5); assert.ok(a.rms > 0.02 && a.right > 0.02, `${a.rms}`);
    assert.ok(at(a.l, hz(60)) > 5 * at(a.l, hz(61))); s.midi(0x80, 60); s.run(1.5); assert.ok(s.run(0.3).rms < 1e-4); assert.match(status(s), /ORBITA[^]*usb 2 /);
  });
  t("the MIDI IN jack plays too, five voices, a sixth replaces the oldest", () => {
    const s = start(); s.jack([0x90, 60, 0xf8, 100, 64, 100, 67, 100, 71, 100, 74, 100]); s.run(0.1); assert.match(status(s), /jack 5 usb 0 strays 0 keys 5/); const a = s.run(0.5); for (const n of [60, 64, 67, 71, 74]) assert.ok(at(a.l, hz(n)) > 0.003, `${n}`);
    s.jack([79, 100]); s.run(0.05); assert.match(status(s), /voices 79\* 64\*/); s.jack([60, 0, 64, 0, 67, 0, 71, 0, 74, 0, 79, 0]); s.run(0.1); assert.match(status(s), /keys 0/);
  });
  t("the sound starts within 10 ms of the message", () => { const s = start(); chord(s, 72); const a = s.run(0.1), pk = Math.max(...a.l.map(Math.abs)), i = a.l.findIndex((x) => Math.abs(x) > pk * 0.1); assert.ok(i / 44.1 < 10, `${i / 44.1} ms`); });
  t("velocity, pitch bend, pedal, volume and expression", () => {
    const loud = (v) => { const s = start(); s.midi(0x90, 60, v); s.run(0.1); return s.run(0.4).rms; }; assert.ok(loud(127) > 1.6 * loud(20));
    const s = start(); chord(s, 60); s.midi(0xe0, 127, 127); s.run(0.3); const a = s.run(0.6); assert.ok(at(a.l, hz(62)) > 5 * at(a.l, hz(60)), "bend"); s.midi(0xe0, 0, 64);
    s.midi(0xb0, 64, 127); s.midi(0x80, 60); s.run(1); assert.ok(s.run(0.3).rms > 0.02, "pedal holds"); for (const cc of [7, 11]) { s.midi(0xb0, cc, 0); s.run(0.3); assert.ok(s.run(0.2).rms < 1e-3, `cc ${cc}`); s.midi(0xb0, cc, 127); } s.midi(0xb0, 64, 0); s.run(1.5); assert.ok(s.run(0.2).rms < 1e-3, "pedal up");
  });
  t("every knob reaches its control, by hand and by MIDI", () => {
    const list = [["A1", 105, "pull"], ["A2", 106, "orbit"], ["A3", 107, "light"], ["A4", 108, "hollow"], ["VOICE1", 109, "matter"], ["B1", 110, "swell"], ["B2", 111, "escape"], ["B3", 112, "cloud"], ["B4", 113, "memory"], ["VOICE2", 114, "tides"], ["INTENSITY", 115, "intensity"], ["TIME", 116, "time"], ["SCALE", 117, "tuning"]];
    const s = start(); for (const [k, cc, name] of list) { s.midi(0xb0, cc, 70); s.run(0.05); assert.ok(Math.abs(get(s, name) - 70 / 127) < 0.02, `${name} by MIDI ${get(s, name)}`); for (const v of [0.2, 0.9]) { s.knob(k, v); s.run(0.4); assert.ok(Math.abs(get(s, name) - v) < 0.02, `${name} by hand ${get(s, name)}`); } }
    s.knob("A2", 0); s.run(0.4); s.midi(0xb0, 1, 127); s.run(0.05); assert.ok(get(s, "orbit") > 0.55, "mod wheel"); s.midi(0xd0, 127); s.run(0.05); assert.equal(get(s, "pressure"), 1);
  });
  t("a new chord moves the same tones, and the switches decide who gets them", () => {
    const s = start({ knobs: { A1: 0.8 } }); chord(s, 48); s.run(1); assert.match(status(s), /tones 144 of 144/); chord(s, 55, 64); s.run(1); assert.match(status(s), /tones 144 of 144/);
    for (const v of [0, 1, 2]) { const q = start({ switches: [v, v] }); assert.equal(get(q, "path"), v); assert.equal(get(q, "share"), v); chord(q, 48, 67); q.run(0.8); const a = q.run(0.7), low = at(a.l, hz(48)) + at(a.r, hz(48)), high = at(a.l, hz(67)) + at(a.r, hz(67)); if (v === 1) assert.ok(high > low, `newest ${low} ${high}`); if (v === 2) assert.ok(low > high, `lowest ${low} ${high}`); }
    const few = start({ knobs: { VOICE1: 0 } }); chord(few, 60); few.run(0.5); assert.match(status(few), /tones 8 of 8/);
  });
  t("tuning: piano, pure, and back", () => {
    const s = start(), notes = () => status(s).match(/planets ([\d. ]+) moons/)[1].split(" ").map(Number); chord(s, 48, 64); s.run(0.6); let n = notes(); assert.ok(Math.abs(n[1] - n[0] - 16) < 0.005); s.knob("SCALE", 0.5); s.run(1); n = notes(); assert.ok(Math.abs(n[1] - n[0] - 15.863) < 0.02, n.join()); s.knob("SCALE", 0); s.run(1); n = notes(); assert.ok(Math.abs(n[1] - n[0] - 16) < 0.005);
  });
  t("it learns favourite notes, saves them rarely, and forgets them when asked", () => {
    const s = start({ knobs: { B4: 1, B3: 1 } }); chord(s, 62); s.run(60); let w = +status(s).match(/favourite 62 weight ([\d.]+)/)[1]; assert.ok(w > 0.6, `${w}`); assert.equal(get(s, "saves"), 0, "not yet"); s.run(245); assert.equal(get(s, "saves"), 1, "after five minutes");
    s.midi(0x80, 62); s.run(3); assert.ok(get(s, "ghosts") > 60, `${get(s, "ghosts")} ghosts`);
    const e = s.eeprom().slice(), again = start({ knobs: { B4: 1 }, eeprom: e }); assert.match(status(again), /favourite 62 weight 0\.9/); assert.deepEqual(e.slice(48, 60), new Uint8Array(12).fill(255), "stock settings");
    for (let i = 0; i < 4; i++) again.pad(i, 1); again.run(2); assert.match(status(again), /favourite 62/); again.run(1.5); assert.match(status(again), /weight 0\.000 saves 2/); assert.match(status(again), /effects 0000/); for (let i = 0; i < 4; i++) { again.pad(i, 0); again.run(0.06); } again.run(1); assert.match(status(again), /effects 0000/, "fingers that leave one by one are not taps"); again.pad(1, 1); again.run(0.1); assert.match(status(again), /effects 0100/, "and pads work again"); again.pad(1, 0);
    assert.match(status(start({ eeprom: again.eeprom().slice() })), /weight 0\.000/);
    const off = start(); chord(off, 62); off.run(20); assert.match(status(off), /weight 0\.000/);
  });
  t("the moons keep the rhythm of Pluto's real moons, or go in step", () => {
    const turns = (spread, moon) => { const s = start({ knobs: { CLOCK: 0.72, SPREAD: spread } }); let n = 0, up = false; s.run(20, () => { const v = +status(s).match(/moons ([\d. ]+) cables/)[1].split(" ")[moon]; if (v > 0.6 && !up) { n++; up = true; } if (v < 0.4) up = false; }); return n; };
    const c = turns(0.5, 0), h = turns(0.5, 4); assert.ok(c / h > 5 && c / h < 7.5, `Charon ${c}, Hydra ${h}`); assert.ok(Math.abs(turns(1, 0) - turns(1, 4)) <= 1);
  });
  t("pads: hold for a moment, tap to keep", () => {
    for (let i = 0; i < 4; i++) { const s = start(), on = () => status(s).match(/effects (\d+)/)[1][i] === "1"; s.pad(i, 1); s.run(0.1); assert.ok(on()); s.pad(i, 0); s.run(0.1); assert.ok(on(), "tap stays"); s.pad(i, 1); s.run(0.1); s.pad(i, 0); s.run(0.1); assert.ok(!on(), "second tap"); s.pad(i, 1); s.run(0.6); assert.ok(on()); s.pad(i, 0); s.run(0.1); assert.ok(!on(), "hold ends"); }
  });
  t("a moon in SEQ 1 STEP plays the held keys one by one, one in SEQ 2 STEP makes them collide", () => {
    const s = start({ cables: [["CHARON", "STEP1"]], knobs: { CLOCK: 0.75 } }); chord(s, 60, 64, 67); const seen = []; s.run(3, () => { const v = status(s).match(/voices([^m]*)moons/)[1].split(" ").filter((x) => x.endsWith("*")); assert.ok(v.length <= 1); if (v[0] && v[0] !== seen.at(-1)) seen.push(v[0]); });
    assert.ok(seen.length >= 5, seen.join()); const order = ["60*", "64*", "67*"]; seen.forEach((v, i) => assert.equal(v, order[(order.indexOf(seen[0]) + i) % 3]));
    const q = start({ cables: [["CHARON", "STEP2"]], knobs: { CLOCK: 0.75 } }); chord(q, 60); const from = get(q, "hits"); q.run(2.5); const n = get(q, "hits") - from; assert.ok(n >= 2 && n <= 12, `${n}`);
  });
  t("every other input does what the manual says", () => {
    const swing = (cable, name, knobs = {}) => { const s = start({ cables: [["CHARON", cable]], knobs: { CLOCK: 0.75, ...knobs } }); chord(s, 60); let lo = 1e9, hi = -1e9; s.run(2.5, () => { const v = get(s, name); lo = Math.min(lo, v); hi = Math.max(hi, v); }); return [lo, hi]; };
    for (const [jack, name, lo, hi, knobs] of [["MOD1", "light", 0.25, 0.75, { A3: 0.5 }], ["MOD2", "orbit", 0.25, 0.75, { A2: 0.5 }], ["LEVEL1", "loud", 0.1, 0.9], ["LEVEL2", "pull", 0.25, 0.75, { A1: 0.5 }], ["DIR", "pan", 0.15, 0.85], ["SHUFFLE", "tides", 0.1, 0.5]]) { const [a, b] = swing(jack, name, knobs); assert.ok(a <= lo && b >= hi, `${jack}: ${a} to ${b}`); }
  });
  t("the outputs report the keys", () => {
    const s = start(), bit = (i) => { s.run(0.02); return s.x.sim_jacks() >> i & 1; }; assert.deepEqual([bit(5), bit(7)], [1, 0]); s.midi(0x90, 60, 50); assert.deepEqual([bit(5), bit(6), bit(7)], [0, 0, 1]); s.midi(0x90, 62, 110); assert.equal(bit(6), 1); s.midi(0x80, 60); s.midi(0x80, 62); assert.deepEqual([bit(5), bit(7)], [1, 0]);
  });
  t("everything at the extremes stays in range, and nothing else is written", () => {
    const s = start({ switches: [2, 1] }), before = s.eeprom().slice(200); let x = 9; const r = () => (x = (x * 16807) % 2147483647) / 2147483647; for (let i = 0; i < 25; i++) { for (const k in KNOBS) if (k !== "VOLUME") s.knob(k, r() < 0.4 ? Math.round(r()) : r()); s.pad(i & 3, r() < 0.5); s.midi(0x90, 24 + Math.floor(r() * 80), 100); s.run(0.2); } status(s); assert.deepEqual(s.eeprom().slice(200), before);
  });
}
