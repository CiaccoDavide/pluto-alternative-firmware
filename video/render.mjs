#!/usr/bin/env node
// Renders a film.  node render.mjs drone [--sample] [--voice af_heart] [--mode voice,text] [--still 12.5,40]
import { spawn } from "node:child_process";
import { mkdirSync, writeFileSync } from "node:fs";
import { plan, record, RATE, FPS, STEP } from "./timeline.mjs";
import { spectrogram } from "./spectrogram.mjs";
import { Film, chunks, W, H } from "./draw.mjs";
import { VOICE_RATE } from "./voice.mjs";
const args = process.argv.slice(2), opt = (k, d) => (args.includes(k) ? args[args.indexOf(k) + 1] : d), fw = args[0], sample = args.includes("--sample"), voice = opt("--voice", "af_heart");
const out = new URL("out/", import.meta.url).pathname; mkdirSync(out, { recursive: true });
const film = structuredCloneish((await import(`./scenes/${fw}.mjs`)).default); if (sample) film.chapters = film.chapters.filter((c) => c.sample);
function structuredCloneish(f) { return { ...f, chapters: f.chapters.map((c) => ({ ...c, beats: c.beats.map((b) => ({ ...b })) })) }; }
let clock = Date.now(); const lap = (s) => { console.log(`${((Date.now() - clock) / 1000).toFixed(1)} s  ${s}`); clock = Date.now(); };
const tl = await plan(film, voice); lap(`script and voice: ${tl.length.toFixed(1)} s of film, ${tl.beats.length} scenes`);
const rec = record(tl); lap(`simulator: ${rec.frames.length} frames`);
if (rec.failures.length) { console.error("SCENES THAT DO NOT DO WHAT THEY SAY:\n" + rec.failures.join("\n")); process.exit(1); }
const mono = rec.left.map((v, i) => (v + rec.right[i]) / 2);

// ---- sound: quiet under the voice, full in the demos, a short fade where a scene starts from new settings
const DUCK = { voice: 0.2, text: 0.5 };
function mix(mode) {
  const n = rec.left.length, synth = [new Float32Array(n), new Float32Array(n)], speech = new Float32Array(n), want = new Float32Array(rec.frames.length);
  rec.frames.forEach((f, i) => { const b = tl.beats[f.beat]; want[i] = b.say && f.t < b.talk - 0.1 ? DUCK[mode] : 1; });
  let g = want[0]; const cuts = tl.beats.filter((b) => b.setup).map((b) => Math.round(b.at * FPS) * STEP);
  let c = 0; const fade = 0.05 * RATE;
  for (let i = 0; i < n; i++) {
    g += (want[Math.floor(i / STEP)] - g) * 0.00012; while (c < cuts.length - 1 && cuts[c + 1] - i < fade) { if (i < cuts[c + 1] + fade) break; c++; }
    const d = cuts[c + 1] !== undefined ? Math.min(1, Math.abs(i - cuts[c + 1]) / fade) : 1, e = g * Math.min(1, i / fade, d);
    synth[0][i] = rec.left[i] * e; synth[1][i] = rec.right[i] * e;
  }
  for (const b of tl.beats) if (b.speech) { const o = Math.round((b.at + b.lead) * RATE), m = Math.floor(b.speech.length * RATE / VOICE_RATE) - 1; for (let i = 0; i < m && o + i < n; i++) { const p = i * VOICE_RATE / RATE, k = Math.floor(p); speech[o + i] = b.speech[k] * (1 - p + k) + b.speech[k + 1] * (p - k); } }
  return { synth, speech };
}
const loud = (l, r, use) => { let e = 0, n = 0; for (let i = 0; i < l.length; i++) if (use(i)) { e += (l[i] ** 2 + r[i] ** 2) / 2; n++; } return Math.sqrt(e / Math.max(1, n)); };
function wav(file, l, r) {
  const b = Buffer.alloc(44 + 4 * l.length); b.write("RIFF", 0); b.writeUInt32LE(36 + 4 * l.length, 4); b.write("WAVEfmt ", 8); b.writeUInt32LE(16, 16); b.writeUInt16LE(1, 20); b.writeUInt16LE(2, 22); b.writeUInt32LE(RATE, 24); b.writeUInt32LE(RATE * 4, 28); b.writeUInt16LE(4, 32); b.writeUInt16LE(16, 34); b.write("data", 36); b.writeUInt32LE(4 * l.length, 40);
  for (let i = 0; i < l.length; i++) { b.writeInt16LE(Math.round(32767 * Math.max(-1, Math.min(1, l[i]))), 44 + 4 * i); b.writeInt16LE(Math.round(32767 * Math.max(-1, Math.min(1, r[i]))), 46 + 4 * i); }
  writeFileSync(file, b);
}
const demoAt = (i) => { const f = rec.frames[Math.floor(i / STEP)], b = tl.beats[f.beat]; return !b.say || f.t >= b.talk; };
const synthGain = 0.13 / loud(rec.left, rec.right, demoAt), speechAll = tl.beats.filter((b) => b.speech), speechGain = 0.13 / Math.sqrt(speechAll.reduce((e, b) => e + b.speech.reduce((a, v) => a + v * v, 0), 0) / speechAll.reduce((n, b) => n + b.speech.length, 0));
const spec = spectrogram(mono.map((v) => v * synthGain), RATE); lap("spectrogram");
const name = `${fw}${sample ? "-sample" : ""}`;
const time = (t) => new Date(Math.round(t * 1000)).toISOString().slice(11, 23).replace(".", ",");

for (const mode of opt("--mode", "voice,text").split(",")) {
  const F = new Film(tl, rec, spec, mode), stills = opt("--still");
  if (stills) { const { writeFile } = await import("node:fs/promises"); for (const s of stills.split(",")) { F.frame(Math.min(rec.frames.length - 1, Math.round(s * FPS))); await writeFile(`${out}still-${name}-${mode}-${s}.png`, F.canvas.toBuffer("image/png")); } lap("stills"); continue; }
  const { synth, speech } = mix(mode), v = mode === "voice" ? speechGain : 0, u = synthGain * (mode === "voice" ? 1 : 1.45), L = synth[0].map((x, i) => x * u + speech[i] * v), R = synth[1].map((x, i) => x * u + speech[i] * v); // without a voice there is room for a louder synth
  const id = mode === "voice" ? `${name}-voice-${voice}` : `${name}-text`, w = `${out}${id}.wav`; wav(w, L.map((x) => x * 0.5), R.map((x) => x * 0.5));
  const ff = spawn("ffmpeg", ["-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgba", "-s", `${W}x${H}`, "-r", FPS, "-i", "-", "-i", w, "-vf", "scale=out_color_matrix=bt709:out_range=tv,format=yuv420p", "-c:v", "libx264", "-preset", "medium", "-crf", "17", "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709",
    "-af", "volume=6dB,alimiter=limit=0.84:level=false,aresample=48000", "-c:a", "aac", "-b:a", "256k", "-movflags", "+faststart", `${out}${id}.mp4`], { stdio: ["pipe", "inherit", "inherit"] });
  for (let i = 0; i < rec.frames.length; i++) if (!ff.stdin.write(Buffer.from(F.frame(i)))) await new Promise((r) => ff.stdin.once("drain", r));
  ff.stdin.end(); const code = await new Promise((r) => ff.on("close", r)); if (code) throw new Error("ffmpeg failed"); lap(`${id}.mp4`);
}
if (!opt("--still")) { let n = 0; writeFileSync(`${out}${name}.srt`, tl.beats.filter((b) => b.say).flatMap((b) => chunks(b).map((c) => `${++n}\n${time(b.at + c.at)} --> ${time(b.at + c.end)}\n${c.x}\n`)).join("\n")); }
process.exit(0);
