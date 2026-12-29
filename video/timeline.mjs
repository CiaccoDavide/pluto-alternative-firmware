// From a script to a finished recording: when everything happens, the sound, and the state of the panel in every frame.
import { readFileSync } from "node:fs";
import { Sim, KNOBS, OUTPUTS } from "../web/src/sim.js";
import { speak, quiet, VOICE_RATE } from "./voice.mjs";
export const RATE = 44100, FPS = 30, STEP = RATE / FPS;
const at = (p) => new URL(p, import.meta.url);
export const panel = JSON.parse(readFileSync(at("../docs/images/panel.json")));
export const everything = { ...panel.firmwares, ...panel.synths }; // the ten firmwares
const blank = Object.fromEntries(Object.keys(panel.controls).map((k) => [k, ""]));
export const info = { ...everything, overview: { title: "TEN IN ONE", colour: "#ffc857", labels: blank, patches: [] }, connected: { title: "PLUGGED IN", colour: "#ffc857", labels: blank, patches: [] } }; // a Pluto before a firmware is chosen
const wasm = {};
export const ease = (x) => x <= 0 ? 0 : x >= 1 ? 1 : x * x * (3 - 2 * x);

// Beat: { say, tip, focus: [control ids], side: {kind, ...}, setup: {knobs, cables, switches, seed, before}, do: [[time, action]],
//         demo: seconds, play: [[time after the speech, action]], check(state) }
// Played over MIDI: a song is {len, notes: [[time, note, seconds, velocity], ...]} and repeats; set it in film.song, setup.song or beat.song (null = nobody plays)
// setup.warm: {keys, for} plays these notes before the scene starts, for firmwares that learn
// Actions: {keys: [notes], for: s, vel} {midi: [status, a, b]} {song}
// In a film about several firmwares a beat names its own: {fw, base}. With setup.off Pluto is off; {power: {hold: [pads], for: s}} switches on the
// all-in-one firmware with those pads held, {off: true} switches it off. It keeps its memory during a beat. `live`: the picture follows what runs.
// Actions: {knob: {ID: value}, over: s} {plug: [out, in]} {unplug: in} {pad: n or [n], for: s} {sw: [voice, position]} {outside: [input, hz]}
// A second synth, the guest, plays next to Pluto: setup.guest = {fw, knobs, switches, cables, song, before, send, audio, mix}. It is another simulator.
// send: what its MIDI OUT gives to MIDI IN, "clock" or "all"; audio: its level at AUDIO IN; mix: how loud it is in the film by itself
// Actions: {guest: {knob, over, send, audio, mix}} {guestOff: true} (sends Stop) {guestOn: true} (starts from the beginning) {jack: [bytes]}
export async function plan(film, voice) {
  const beats = []; let t = 0;
  for (const ch of film.chapters) for (const b of ch.beats) if (b.patch) { // exactly the patch printed in the manual, on top of the settings of the film
    const p = info[b.fw ?? film.fw].patches.find((q) => q.id === b.patch); if (!p) throw new Error("no patch " + b.patch);
    b.setup = { ...b.setup, knobs: { ...(b.base ?? film.base), ...b.setup?.knobs, ...p.knobs }, cables: p.cables.filter((c) => c[0] !== "EXT") };
    b.side ??= { kind: "points", title: p.name, lines: b.lines }; b.focus ??= [...new Set([...p.cables.flat().filter((c) => c !== "EXT"), ...p.pads, ...Object.keys(p.knobs)])]; b.zoom ??= false;
  }
  for (const [ci, ch] of film.chapters.entries()) {
    ch.at = t;
    for (const b of ch.beats) {
      const speech = b.say ? await speak(b.say, voice, 1) : null;
      const lead = b.say ? 0.25 : 0, talk = speech ? lead + speech.length / VOICE_RATE + (b.demo ? 0.35 : 0.55) : 0;
      // a demo needs no more than 2.5 s after its last action, and 6.5 s in all
      const end = b.play ? Math.max(...b.play.map(([at, a]) => at + (a.knob ? a.over ?? 0.8 : a.pad ? a.for ?? 0.12 : 0))) + 2.5 : 0;
      if (b.demo && !b.full && !b.whole) b.demo = Math.min(b.demo, Math.max(6.5, end));
      const len = Math.ceil((talk + (b.demo ?? 0)) * FPS) / FPS;
      beats.push({ ...b, chapter: ci, at: t, lead, talk, len, speech }); t += len;
    }
    ch.len = t - ch.at;
  }
  await quiet();
  return { beats, length: t, chapters: film.chapters, fw: film.fw, song: film.song, switches: film.switches };
}

export function record(tl) {
  const { beats } = tl, n = Math.round(tl.length * FPS), total = n * STEP;
  const left = new Float32Array(total), right = new Float32Array(total), frames = [], failures = [], midi = [], outside = new Float32Array(total); // outside: the guest
  const load = (fw) => (wasm[fw] ??= new WebAssembly.Module(readFileSync(at(`../web/build/${fw}.wasm`))));
  let gs = null, gst = null, gmoves = [];
  let s, st, rest = [], moves = [], log = "", gates = 0, memory, here = 0;
  const guestOn = (g, now) => {
    gst = { mix: 0, audio: 0, ...g, songTo: -1e-9, held: new Map(), have: { ...Object.fromEntries(Object.keys(KNOBS).map((k) => [k, 0.5])), VOLUME: 0.8, ...g.knobs } }; gmoves = [];
    gs = new Sim(load(g.fw)); for (const k in gst.have) gs.knob(k, gst.have[k]); (g.switches ?? [0, 0]).forEach((v, i) => gs.switch(i, v)); gs.cables(g.cables ?? []); gs.start(g.seed ?? 7);
  };
  const guestBlock = () => {
    if (!gs) { s.audioIn(null); return null; }
    if (gst.song) { const t = gs.samples / RATE, { len, notes } = gst.song, a = gst.songTo; gst.songTo = t;
      for (const [n, end] of [...gst.held]) if (t >= end) { gs.midi(0x80, n); gst.held.delete(n); }
      for (const [q, n, d, v = 80] of notes) if (Math.floor((t - q) / len) > Math.floor((a - q) / len) && t >= q) { gs.midi(0x90, n, v); gst.held.set(n, t + d); } }
    const g = gs.block().slice(), bytes = gs.jackOut();
    if (gst.send) s.jack(gst.send === "all" ? bytes : bytes.filter((x) => x >= 0xf8));
    s.audioIn(gst.audio ? g.map((v) => Math.max(-32767, Math.min(32767, v * gst.audio))) : null);
    return g;
  };
  const pull = (count, l, r, o) => { // samples from the simulator, across its blocks of 128
    if (!s) return; // off
    for (let i = 0; i < count; i++) {
      if (!rest.length) { const q = guestBlock(), b = s.block(); rest = [b.slice(), 0, q]; gates |= s.x.sim_jacks(); }
      const [b, k, q] = rest, m = q ? gst?.mix ?? 0 : 0; if (l) { l[o + i] = (b[k] + (m ? q[k] * m : 0)) / 32768; r[o + i] = (b[128 + k] + (m ? q[128 + k] * m : 0)) / 32768; if (q) outside[o + i] = (q[k] + q[128 + k]) / 65536; }
      if (++rest[1] === 128) rest = [];
    }
  };
  const rms = (a, z) => { let e = 0; for (let i = a; i < z; i++) e += left[i] ** 2 + right[i] ** 2; return Math.sqrt(e / 2 / Math.max(1, z - a)); };
  const act = (a, now) => {
    if (a.knob) for (const k in a.knob) { moves = moves.filter((m) => m.k !== k); moves.push({ k, from: st.knobs[k], to: a.knob[k], t: now, over: a.over ?? 0.8 }); }
    if (a.plug) { st.cables = st.cables.filter((c) => c.i !== a.plug[1]); st.cables.push({ o: a.plug[0], i: a.plug[1], t: now, n: st.wire++ }); }
    if (a.unplug) st.cables = st.cables.filter((c) => c.i !== a.unplug && c.o !== a.unplug);
    if (a.sw) { st.sw[a.sw[0]] = a.sw[1]; s.switch(...a.sw); }
    if (a.pad) for (const p of [a.pad].flat()) st.hold[p - 1] = now + (a.for ?? 0.12);
    if (a.keys) for (const n of a.keys) press(n, a.for ?? 1, a.vel ?? 90, now);
    if (a.midi) s.midi(...a.midi);
    if (a.song !== undefined) setSong(a.song, now);
    if (a.jack) s.jack(a.jack);
    if (a.guest) { const { knob = {}, over = 0.8, ...more } = a.guest; Object.assign(gst, more); for (const k in knob) gmoves.push({ k, from: gst.have[k], to: knob[k], t: now, over }); }
    if (a.guestOff) { gs = null; s.jack([0xfc]); }
    if (a.guestOn) guestOn(gst, now);
    if (a.off) { memory = s.eeprom().slice(); s = null; log = ""; st.held.clear(); st.song = null; const z = here * STEP; for (let i = 1; i <= 1323 && i <= z; i++) { left[z - i] *= (i - 1) / 1323; right[z - i] *= (i - 1) / 1323; } } // no click
    if (a.power) {
      s = new Sim(load("all")); rest = []; log = ""; if (memory) s.eeprom().set(memory);
      for (const p of a.power.hold ?? []) st.hold[p - 1] = now + (a.power.for ?? 1.1);
      for (const k in KNOBS) s.knob(k, st.knobs[k]);
      st.sw.forEach((v, i) => s.switch(i, v)); wire(now); st.hold.forEach((h, i) => s.pad(i, h > now)); s.start(a.power.seed ?? 7);
    }
    if (a.outside) { if (a.outside[1]) s.outside.set(...a.outside); else s.outside.delete(a.outside[0]); }
  };
  const off = (n) => { s.midi(0x80, n); st.held.delete(n); };
  const press = (n, seconds, vel, now) => { s.midi(0x90, n, vel); st.held.set(n, now + seconds); };
  const setSong = (song, now) => { for (const n of [...st.held.keys()]) off(n); st.song = song; st.songAt = now; st.songTo = -1e-9; };
  const sing = (now) => {
    for (const [n, end] of [...st.held]) if (now >= end) off(n);
    if (!st.song) return;
    const { len, notes } = st.song, a = st.songTo, b = now - st.songAt; st.songTo = b;
    for (const [t, n, d, v = 80] of notes) if (Math.floor((b - t) / len) > Math.floor((a - t) / len) && b >= t) press(n, d, v, now);
  };
  const wire = (now) => s?.cables(st.cables.filter((c) => c.o !== "EXT" && now - c.t >= 0.6).map((c) => [c.o, c.i]));
  const start = ({ off: dark, knobs = {}, cables = [], switches = tl.switches ?? [0, 0], seed = 7, before = 1.5, warm, eeprom, volume = 0.8, guest }, fw) => {
    const old = s?.eeprom().slice(); gs = null; s = dark ? null : new Sim(load(fw)); rest = []; moves = [];
    if (s && eeprom === "keep" && old) s.eeprom().set(old);
    st = { knobs: Object.fromEntries(Object.keys(KNOBS).map((k) => [k, k === "VOLUME" ? volume : knobs[k] ?? 0.5])), cables: cables.map(([o, i], n) => ({ o, i, t: -9, n })), wire: cables.length, sw: [...switches], hold: [0, 0, 0, 0], held: new Map(), song: null, songAt: 0, songTo: 0 };
    if (dark) { memory = undefined; log = ""; return; }
    for (const k in KNOBS) s.knob(k, st.knobs[k]);
    switches.forEach((v, i) => s.switch(i, v)); wire(0); s.start(seed);
    if (warm) { warm.keys.forEach((n) => s.midi(0x90, n, 95)); pull(warm.for * RATE); warm.keys.forEach((n) => s.midi(0x80, n)); } // played before the scene, unheard
    pull(Math.round(before * RATE)); if (guest) { guestOn(guest, 0); pull(Math.round((guest.before ?? 2) * RATE)); } s.lights(); s.text(); s.notes(); // audible state is reached before the scene starts
  };
  for (const [bi, b] of beats.entries()) {
    const first = Math.round(b.at * FPS), count = Math.round(b.len * FPS);
    if (b.setup || !s) { start(b.setup ?? {}, b.setup?.sound ?? b.fw ?? tl.fw); if (tl.song) setSong(b.setup?.song === undefined ? tl.song : b.setup.song, first / FPS); }
    if (b.song !== undefined) setSong(b.song, first / FPS);
    const midi0 = midi.length;
    const todo = [...(b.do ?? []).map(([t, a]) => [t, a]), ...(b.play ?? []).map(([t, a]) => [b.talk + t, a])].sort((x, y) => x[0] - y[0]);
    for (let f = first; f < first + count; f++) {
      const t = f / FPS - b.at, now = f / FPS;
      here = f; while (todo.length && todo[0][0] <= t + 1e-6) act(todo.shift()[1], now);
      if (tl.song) sing(now);
      for (const m of moves) { st.knobs[m.k] = m.from + (m.to - m.from) * ease((now - m.t) / m.over); s?.knob(m.k, st.knobs[m.k]); }
      moves = moves.filter((m) => now - m.t < m.over + 0.1);
      for (const m of gmoves) gs?.knob(m.k, gst.have[m.k] = m.from + (m.to - m.from) * ease((now - m.t) / m.over)); gmoves = gmoves.filter((m) => now - m.t < m.over + 0.1);
      const pads = st.hold.map((h) => h > now); pads.forEach((p, i) => s?.pad(i, p)); if (s) wire(now);
      if (s) { s.text(); s.key("s"); } gates = 0; pull(STEP, left, right, f * STEP); log = s?.text() || log;
      const mb = s?.notes() ?? []; for (let i = 0; i + 2 < mb.length; i += 3) midi.push([now, mb[i], mb[i + 1], mb[i + 2]]);
      frames.push({ beat: bi, t, knobs: { ...st.knobs }, cables: st.cables.slice(), sw: [...st.sw], pads, lights: s ? Float32Array.from(s.lights()) : new Float32Array(28), on: !!s, runs: s && log.match(/^(\w+) gates/m)?.[1].toLowerCase(), log, gates, guest: gs ? { ...gst.have, send: gst.send, audio: gst.audio } : null, keys: [...st.held.keys()] });
    }
    if (todo.length) failures.push(`beat ${bi} (${b.say?.slice(0, 40)}): ${todo.length} actions after its end`);
    if (/bad [1-9]/.test(log)) failures.push(`beat ${bi}: bad samples`);
    if (b.check) { const d = Math.round(b.talk * FPS); const r = b.check({ all: frames.slice(first), demo: frames.slice(first + d), before: frames[first - 1], num, midi: midi.slice(midi0), rms: rms((first + d) * STEP, (first + count) * STEP), RMS: (a, z) => rms(Math.round((first + d + a * FPS) * STEP), Math.round((first + d + z * FPS) * STEP)) }); if (r !== true) failures.push(`beat ${bi} "${(b.say ?? b.tip ?? "").slice(0, 60)}": ${r}`); }
  }
  // no long silence that nobody planned: a scene may start silent only if it says so
  for (let f = 0, quietFor = 0; f < n; f++) { quietFor = rms(f * STEP, (f + 1) * STEP) < 0.0005 ? quietFor + 1 : 0; if (quietFor === 6 * FPS && !beats[frames[f].beat].silent) failures.push(`silent for 6 seconds at ${(f / FPS).toFixed(0)} s, scene ${frames[f].beat}`); }
  return { left, right, outside, frames, failures, midi };
}
export const num = (frame, re) => { const m = frame.log.match(re); return m ? m.slice(1).map((x) => (isNaN(x) ? x : +x)) : null; };
