// The all-in-one firmware: every test of the single firmwares, then the choice at start-up.
process.env.PLUTO_ALL = "1";
await import("./sim.test.js");
const { default: test } = await import("node:test");
const { default: assert } = await import("node:assert/strict");
const { readFileSync } = await import("node:fs");
const { Sim, LIGHTS } = await import("../src/sim.js");
const load = (f) => new WebAssembly.Module(readFileSync(new URL(`../build/${f}.wasm`, import.meta.url)));
const all = load("all"), NAMES = ["PLUS", "DRONE", "TECHNO", "TURING", "SAUDADE", "KOMETA", "MAREA", "PRISMA", "VELLUTO", "ORBITA"], PADS = [1, 2, 4, 8, 3, 5, 9, 6, 10, 12], FILES = ["plus", "drone", "techno", "turing"];
const run = (s, seconds) => { let e = 0; for (const end = s.samples + seconds * 44100; s.samples < end;) for (const v of s.block()) e += v * v; return e; };
const status = (s) => { s.text(); s.key("s"); s.block(); s.block(); return s.text(); };
const name = (s) => status(s).match(/^(\w+) gates/m)[1];
const boot = (pads, eeprom, { seed = 7, cables = [] } = {}) => {
  const s = new Sim(all); if (eeprom) s.eeprom().set(eeprom);
  for (const k of ["A1", "A2", "A3", "A4", "B1", "B2", "B3", "B4", "CLOCK", "SPREAD", "VOICE1", "VOICE2", "WIDTH", "SCALE", "INTENSITY", "TIME", "VOLUME"]) s.knob(k, 0.5);
  s.cables(cables); for (let i = 0; i < 4; i++) s.pad(i, pads >> i & 1); s.start(seed); return s;
};
const free = (s) => { for (let i = 0; i < 4; i++) s.pad(i, 0); run(s, 0.7); }; // setting up the audio chip takes 0.4 s
const choose = (pads, eeprom, o) => { const s = boot(pads, eeprom, o); run(s, 0.6); free(s); return s; };

test("nothing held on a new Pluto starts Pluto+", () => assert.equal(name(boot(0)), "PLUS"));
test("each choice starts its firmware, silently until then, and it is remembered", () => {
  let e = null;
  for (let i = 0; i < NAMES.length; i++) {
    const s = boot(PADS[i], e); assert.equal(run(s, 0.6), 0, "silent while choosing"); assert.equal(name(s), "SELECT");
    free(s); assert.equal(name(s), NAMES[i]); assert.match(status(s), /pads 0 /); e = s.eeprom().slice();
    const again = boot(0, e); assert.equal(name(again), NAMES[i], "after switching off"); assert.equal(again.eepromWrites(), 0, "nothing to save");
  }
});
test("the lights blink on the chosen pads, and all flicker for a free combination", () => {
  for (let p = 1; p < 16; p++) {
    const s = boot(p), seen = [0, 0, 0, 0], dark = [0, 0, 0, 0]; run(s, 0.05); s.lights();
    for (let i = 0; i < 300; i++) { s.block(); const l = s.lights(); for (let k = 0; k < 4; k++) { if (l[LIGHTS.A1 + k] > 0.9) seen[k]++; if (l[LIGHTS.A1 + k] < 0.1) dark[k]++; } }
    const known = PADS.includes(p);
    for (let k = 0; k < 4; k++) { assert.equal(seen[k] > 50, !known || !!(p >> k & 1), `pads ${p}, light ${k}`); assert.ok(dark[k] > 50); }
  }
});
test("a free combination starts the last one used, even if the pads are let go one by one", () => {
  const e = choose(4).eeprom().slice();
  for (const p of [...Array(16).keys()].filter((q) => q && !PADS.includes(q))) {
    const s = boot(p, e); run(s, 0.4); for (let i = 0; i < 4; i++) { s.pad(i, 0); run(s, 0.05); } run(s, 0.6); assert.equal(name(s), "TECHNO", `pads ${p}`);
  }
});
test("a pad that seems stuck cannot block Pluto", () => {
  const e = choose(2).eeprom().slice(), s = boot(8, e); run(s, 9.5); assert.equal(name(s), "SELECT"); run(s, 1.2); assert.equal(name(s), "DRONE");
  free(s); const next = boot(0, s.eeprom().slice()); assert.equal(name(next), "DRONE"); // it learns the free pads again
  assert.equal(name(choose(8, next.eeprom().slice())), "TURING");
});
test("the touch that chooses does nothing else", () => {
  const same = { plus: /reverse \w+/g, drone: /notes on \w+/g, techno: /mutes \w/g, turing: /locked \d/g };
  FILES.forEach((f, i) => { const s = choose(1 << i, null, { cables: [["CHARON", "STEP1"]] }); run(s, 1); const a = status(s).match(same[f]); const t = boot(0, s.eeprom().slice(), { cables: [["CHARON", "STEP1"]] }); run(t, 1); assert.deepEqual(a, status(t).match(same[f]), f); assert.match(a.join(), /0000|on f|mutes 0|locked 0/); run(s, 4); const u = boot(0, choose(1 << i).eeprom().slice(), { cables: [["CHARON", "STEP1"]] }); run(u, 5); assert.deepEqual(s.eeprom().slice(256), u.eeprom().slice(256), `${f}: nothing was edited`); });
});
test("pads work normally right after choosing", () => { const s = choose(8); const t = () => +status(s).match(/locked (\d)/)[1], a = t(); s.pad(0, 1); run(s, 0.1); s.pad(0, 0); run(s, 0.1); assert.equal(t(), 1 - a); });
test("the patterns of all four survive changing between them", () => {
  const key = { plus: /reverse \w+/g, drone: /notes on \w+/g, techno: /mutes \w/g, turing: /locked \d/g }, kept = {}; let e = null;
  FILES.forEach((f, i) => { const s = choose(1 << i, e, { cables: [["CHARON", "STEP1"]] }); run(s, 0.4); const k = f === "turing" ? 0 : 1; s.pad(k, 1); run(s, 0.08); s.pad(k, 0); run(s, 4); kept[f] = status(s).match(key[f]).join(); e = s.eeprom().slice(); });
  assert.doesNotMatch(Object.values(kept).join(), /0000,reverse 0000|on f|mutes 0|locked 0/);
  for (const round of [1, 2]) FILES.forEach((f, i) => { const s = choose(1 << i, e, { cables: [["CHARON", "STEP1"]] }); assert.equal(status(s).match(key[f]).join(), kept[f], `${f}, round ${round}`); e = s.eeprom().slice(); });
});
test("each firmware sounds as loud as its single version", () => {
  FILES.forEach((f, i) => {
    const cables = f === "plus" ? [["CHARON", "STEP1"], ["STYX", "STEP2"]] : [], level = (s) => { run(s, 1); return Math.sqrt(run(s, 12)); };
    const mean = (g) => [1, 2, 3, 4, 5, 6, 7, 8].reduce((a, n) => a + level(g(n)) / 8, 0), e = choose(1 << i).eeprom().slice(128, 172);
    const one = load(f), a = mean((seed) => { const s = new Sim(one); for (const k of ["A1", "A2", "A3", "A4", "B1", "B2", "B3", "B4", "CLOCK", "SPREAD", "VOICE1", "VOICE2", "WIDTH", "SCALE", "INTENSITY", "TIME", "VOLUME"]) s.knob(k, 0.5); s.cables(cables); s.start(seed); return s; });
    const b = mean((seed) => { const full = new Uint8Array(4284).fill(255); full.set(e, 128); return boot(0, full, { seed, cables }); });
    assert.ok(Math.abs(b / a - 1) < 0.15, `${f}: ${(b / a).toFixed(3)}`);
  });
});
