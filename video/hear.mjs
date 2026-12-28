// Checks the voice: a local speech model writes down what it hears.  node hear.mjs af_heart scenes/drone.mjs
import { pipeline, env } from "@huggingface/transformers"; import { speak, quiet } from "./voice.mjs";
env.cacheDir = new URL("models/", import.meta.url).pathname;
const [voice, file, only] = process.argv.slice(2), film = (await import(`./${file}`)).default, hear = await pipeline("automatic-speech-recognition", "onnx-community/whisper-base.en", { dtype: "fp32" });
for (const c of film.chapters) for (const b of c.beats) if (b.say && (!only || c.sample)) {
  const a = await speak(b.say, voice), n = Math.floor(a.length * 2 / 3), x = Float32Array.from({ length: n }, (_, i) => { const p = i * 1.5, k = Math.floor(p); return a[k] * (1 - p + k) + (a[k + 1] ?? 0) * (p - k); });
  const h = (await hear(x, a.length > 28 * 24000 ? { chunk_length_s: 29, stride_length_s: 4 } : {})).text.trim(), words = (t) => t.toLowerCase().replace(/[^a-z0-9 ]/g, " ").split(/\s+/).filter(Boolean), said = words(b.say), got = words(h), odd = said.filter((w) => !got.includes(w)); console.log(odd.length ? `${odd.join(" ")}\n   ${h}` : "ok");
}
