// Turns the script into speech with Kokoro-82M (Apache-2.0), on this computer. Results are cached in out/voice.
import { createHash } from "node:crypto";
import { existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
const at = (p) => new URL(p, import.meta.url);
const MODEL = "onnx-community/Kokoro-82M-v1.0-ONNX", REVISION = "1939ad2a8e416c0acfeecc08a694d14ef25f2231";
export const VOICE_RATE = 24000;
// written form -> how to say it
const SAY = [[/\bAUDIO IN\b/g, "audio in"], [/\bMIDI IN\b/g, "middy in"], [/\bMIDI OUT\b/g, "middy out"], [/\bOrbita\b/g, "Orbeeta"], [/\bKometa\b/g, "Kometta"], [/\bMarea\b/g, "Mah-ray-ah"], [/\bMemorymoog\b/g, "Memory Moog"], [/\bpolysynth\b/g, "poly synth"], [/\bSaudade\b/g, "Sao dahjee"], [/\bVCSL\b/g, "V C S L"], [/\bchord A\b/g, "chord eigh"], [/\bwavetable\b/g, "wave table"], [/\bXOR\b/g, "ex-or"], [/\bCHARON\b|\bCharon\b/g, "Kairon"], [/\bNIX\b|\bNix\b/g, "Nicks"], [/\bSTYX\b|\bStyx\b/g, "Sticks"], [/\bKERBEROS\b|\bKerberos\b/g, "Kerberos"], [/\bHYDRA\b/g, "Hydra"],
  [/\bLFOs\b/g, "L F Os"], [/\bLFO\b/g, "L F O"], [/\bFM\b/g, "F M"], [/\bBPM\b/g, "B P M"], [/\bUSB\b/g, "U S B"], [/\bMIDI\b/g, "middy"], [/Pluto\+/g, "Pluto Plus"], [/\b909\b/g, "nine oh nine"], [/\b808\b/g, "eight oh eight"], [/\.hex\b/g, "hex"],
  [/\bSEQ\b/g, "sequence"], [/\bMOD\b/g, "mod"], [/\bDIR\b/g, "direction"], [/\b([A-Z]{4,})\b/g, (w) => w[0] + w.slice(1).toLowerCase()]];
export const spoken = (t) => SAY.reduce((s, [a, b]) => s.replace(a, b), t);
let tts;
export async function speak(text, voice, speed = 1) {
  const say = spoken(text), key = createHash("sha1").update([say, voice, speed, REVISION].join("|")).digest("hex").slice(0, 16), f = at(`out/voice/${key}.f32`);
  if (!existsSync(f)) {
    if (!tts) {
      const { KokoroTTS } = await import("kokoro-js"), { env } = await import("@huggingface/transformers");
      env.cacheDir = at("models/").pathname;
      tts = await KokoroTTS.from_pretrained(MODEL, { dtype: "fp32", device: "cpu", revision: REVISION });
    }
    // one sentence at a time: long texts lose their ending
    const parts = [];
    for (const s of say.match(/[^.!?]+[.!?]+["”]?|[^.!?]+$/g)) {
      const a = trim((await tts.generate(s.trim(), { voice, speed })).audio);
      parts.push(a, new Float32Array(VOICE_RATE * 0.28));
    }
    parts.pop();
    const out = new Float32Array(parts.reduce((n, p) => n + p.length, 0));
    let n = 0;
    for (const p of parts) { out.set(p, n); n += p.length; }
    mkdirSync(at("out/voice/"), { recursive: true });
    writeFileSync(f, Buffer.from(out.buffer));
  }
  const b = readFileSync(f);
  return new Float32Array(b.buffer.slice(b.byteOffset, b.byteOffset + b.length));
}
export async function quiet() { await tts?.model.dispose(); tts = null; } // free the model
function trim(a) { // silence at both ends
  let i = 0, j = a.length;
  while (i < j && Math.abs(a[i]) < 0.006) i++;
  while (j > i && Math.abs(a[j - 1]) < 0.006) j--;
  return a.slice(Math.max(0, i - 600), Math.min(a.length, j + 1500));
}
