#!/usr/bin/env node
// Renders a film.  node render.mjs drone [--sample] [--voice af_heart] [--mode voice,text] [--still 12.5,40]
import { spawn, spawnSync } from "node:child_process";
import { createHash } from "node:crypto";
import { existsSync, mkdirSync, readFileSync, renameSync, rmSync, writeFileSync } from "node:fs";
import { info, everything, plan, record, RATE, FPS, STEP } from "./timeline.mjs";
import { spectrogramFast } from "./spectrogram.mjs";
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
console.log(tl.chapters.map((c) => `${Math.floor(c.at / 60)}:${String(Math.floor(c.at % 60)).padStart(2, "0")} ${c.name}`).join(" | "));
if (args.includes("--check")) process.exit(0);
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
const quiet = mono.map((v) => v * synthGain), key = createHash("sha1").update(readFileSync(new URL("spectrogram.mjs", import.meta.url))).update(new Uint8Array(quiet.buffer)).digest("hex").slice(0, 16), kept = `${out}spec-${fw}-${key}.bin`;
if (!existsSync(kept)) writeFileSync(kept, await spectrogramFast(quiet, RATE)); // slow, so kept for the same sound
const spec = new Uint8Array(readFileSync(kept)); lap("spectrogram");
const name = `${fw}${sample ? "-sample" : ""}`;
const time = (t) => new Date(Math.round(t * 1000)).toISOString().slice(11, 23).replace(".", ",");

// one gain for the whole film, to -14.3 LUFS; the picture is not touched
function level(id) {
  const f = `${out}${id}.mp4`, w = `${out}${id}.wav`, lufs = +spawnSync("ffmpeg", ["-hide_banner", "-nostats", "-i", f, "-map", "0:a", "-af", "ebur128", "-f", "null", "-"]).stderr.toString().match(/Integrated loudness:\s+I:\s+(-[\d.]+)/)[1];
  for (let limit = 0.8; ; limit *= 0.8) { // compressing raises the peaks of rough sounds: lower the limit until they fit
  const r = spawnSync("ffmpeg", ["-y", "-loglevel", "error", "-i", f, "-i", w, "-map", "0:v", "-map", "1:a", "-c:v", "copy", "-af", `aresample=192000,volume=${(6 - 14.3 - lufs + 0.15).toFixed(2)}dB,alimiter=limit=${limit.toFixed(3)}:level=false:attack=2:release=80,aresample=48000`, "-c:a", "aac", "-b:a", "256k", "-movflags", "+faststart", `${out}${id}-level.mp4`]);
  if (r.status) throw new Error(r.stderr.toString());
  const peak = +spawnSync("ffmpeg", ["-hide_banner", "-nostats", "-i", `${out}${id}-level.mp4`, "-map", "0:a", "-af", "ebur128=peak=true:framelog=quiet", "-f", "null", "-"]).stderr.toString().match(/Peak:\s+(-?[\d.]+) dBFS/)[1];
  console.log(`limit ${limit.toFixed(2)}: true peak ${peak} dB`); if (peak <= -0.8 || limit < 0.4) break; }
  renameSync(`${out}${id}-level.mp4`, f); rmSync(w);
}
for (const mode of opt("--mode", "voice,text").split(",")) {
  const F = new Film(tl, rec, spec, mode), stills = opt("--still");
  if (stills) { const { writeFile } = await import("node:fs/promises"); const list = stills === "scenes" ? tl.beats.map((b) => (b.at + (b.demo ? b.talk + b.demo * 0.8 : b.talk * 0.93)).toFixed(1)) : stills.split(",");
    for (const s of list) { F.frame(Math.min(rec.frames.length - 1, Math.round(s * FPS))); await writeFile(`${out}still-${name}-${mode}-${stills === "scenes" ? String(list.indexOf(s)).padStart(2, "0") : s}.png`, F.canvas.toBuffer("image/png")); } lap("stills"); continue; }
  const { synth, speech } = mix(mode), v = mode === "voice" ? speechGain : 0, u = synthGain * (mode === "voice" ? 1 : 1.45), L = synth[0].map((x, i) => x * u + speech[i] * v), R = synth[1].map((x, i) => x * u + speech[i] * v); // without a voice there is room for a louder synth
  const id = mode === "voice" ? `${name}-voice-${voice}` : `${name}-text`, w = `${out}${id}.wav`; wav(w, L.map((x) => x * 0.5), R.map((x) => x * 0.5));
  const ff = spawn("ffmpeg", ["-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgba", "-s", `${W}x${H}`, "-r", FPS, "-i", "-", "-i", w, "-vf", "scale=out_color_matrix=bt709:out_range=tv,format=yuv420p", "-c:v", "libx264", "-preset", "medium", "-crf", "17", "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709",
    "-af", "volume=6dB,alimiter=limit=0.84:level=false,aresample=48000", "-c:a", "aac", "-b:a", "256k", "-movflags", "+faststart", `${out}${id}.mp4`], { stdio: ["pipe", "inherit", "inherit"] });
  for (let i = 0; i < rec.frames.length; i++) if (!ff.stdin.write(Buffer.from(F.frame(i)))) await new Promise((r) => ff.stdin.once("drain", r));
  ff.stdin.end(); const code = await new Promise((r) => ff.on("close", r)); if (code) throw new Error("ffmpeg failed"); level(id); lap(`${id}.mp4`);
}
if (!opt("--still")) {
  const talk = tl.beats.filter((b) => b.say), mark = (s, tenths) => `${String(Math.floor(s / 60)).padStart(2, "0")}:${tenths ? (s % 60).toFixed(1).padStart(4, "0") : String(Math.floor(s % 60)).padStart(2, "0")}`;
  let n = 0; writeFileSync(`${out}${name}.srt`, talk.flatMap((b) => chunks(b).map((c) => `${++n}\n${time(b.at + c.at)} --> ${time(b.at + c.end)}\n${c.x}\n`)).join("\n"));
  // to record another voice: what to say, when, and the synth on its own at the same level as in the voice version
  writeFileSync(`${out}${name}-script.md`, `# ${info[fw].title}: script for your own recording\n\nEach line shows the start time and the seconds available. Leave the gaps silent: that is where the synth plays.\n${tl.chapters.map((c, k) => `\n## ${mark(c.at)} ${c.name}\n${talk.filter((b) => b.chapter === k).map((b) => `- **${mark(b.at + b.lead, true)}** (${(b.talk - b.lead).toFixed(1)} s): ${b.say}`).join("\n")}\n`).join("")}`);
  const { synth } = mix("voice"); wav(`${out}${name}-synth-only.wav`, synth[0].map((x) => x * synthGain), synth[1].map((x) => x * synthGain));
  const title = { plus: "Pluto+: 16 steps, ratchets and probability", drone: "Drone: two endless chords, five LFOs and shimmer reverb", techno: "Techno: drum machine and acid bass line", turing: "Turing: generative melodies you can lock", saudade: "Saudade: old recordings in a failing tape machine", kometa: "Kometa: two unstable voices that bend each other", marea: "Marea: strings, glass and metal in a fading loop", prisma: "Prisma: one key blooms into a chord", velluto: "Velluto: a vintage polysynth that ages", orbita: "Orbita: 144 tones with gravity and memory", overview: "Ten firmwares in one: how to choose, and what each one does", connected: "MIDI, clock and audio in, for all ten firmwares" }[fw], site = "https://ciaccodavide.github.io/pluto-alternative-firmware/", repo = "https://github.com/CiaccoDavide/pluto-alternative-firmware";
  tl.chapters.forEach((c) => { if (c.len < 10) throw new Error("YouTube needs chapters of 10 seconds or more: " + c.name); });
  writeFileSync(`${out}${name}-youtube.txt`, `TITLE\n${title} | custom firmware for Modern Sounds Pluto\n\nDESCRIPTION\n${fw === "connected" ? "New in the ten free and open source firmwares for the Modern Sounds Pluto synthesizer (2023 or later): notes and clock over MIDI and USB, and outside sound through the effects of every firmware" : fw === "overview" ? "Ten free and open source firmwares for the Modern Sounds Pluto synthesizer (2023 or later), in a single install: how to choose one with the pads at start-up, and what each one does" : `All the features of ${title.split(":")[0]}, a free and open source alternative firmware for the Modern Sounds Pluto synthesizer (2023 or later)`}.\n\nTry it in your browser, no Pluto needed: ${site}${everything[fw] ? `${fw}/` : ""}\nManual${!everything[fw] ? `s: ${repo}#the-firmwares` : `: ${repo}/blob/main/docs/manuals/${fw}.md`}\nCode: ${repo}\n\nCHAPTERS\n${tl.chapters.map((c) => `${mark(c.at)} ${c.name}`).join("\n")}\n\nWARNING\nCustom firmware: use it at your own risk. This is a personal hobby project. It is not made, tested or supported by Modern Sounds. It comes with no warranty, and as far as the law allows, the author accepts no responsibility for any damage, data loss or other problem caused by installing or using it. It should not brick your Pluto, because the bootloader is in a separate chip that a firmware cannot overwrite. This makes a permanent failure unlikely, not impossible. Press the program button briefly, never hold it: about 15 seconds erases the whole memory.\n\nABOUT THIS VIDEO\nThe picture and the sound come from the browser simulator, which runs the same firmware code. This is not a filmed Pluto. The voice, where there is one, is synthetic (Kokoro-82M).\n\n${film.credits ?? ""}Pluto and Modern Sounds are names of their owner, used only to say what the software is for.\n`);
  const F = new Film(tl, rec, spec, "voice"); F.frame(Math.round((tl.beats[0].len - 0.7) * FPS)); /* the opening title, complete */ writeFileSync(`${out}${name}-thumbnail.png`, F.canvas.toBuffer("image/png"));
}
process.exit(0);
