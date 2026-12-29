// What plays into the simulated AUDIO IN: a loop made by our own Techno, or a file, which never leaves the browser.
import { Sim, KNOBS, BLOCK } from "./sim.js";
import { NOTES } from "./start.js";
const RATE = 44100, MOST = 600; // seconds

export async function drumLoop(url) { // four bars at 120 BPM, straight from the firmware
  const sim = new Sim(await WebAssembly.compile(await (await fetch(url)).arrayBuffer()));
  const knobs = { ...Object.fromEntries(Object.keys(KNOBS).map((k) => [k, 0.5])), ...NOTES.techno, B1: 0.7, B2: 0.6, B3: 0.6, B4: 0.5, INTENSITY: 0.1, VOLUME: 1 };
  for (const k in knobs) sim.knob(k, knobs[k]);
  sim.start(7);
  const n = 8 * RATE, from = 5 * RATE, l = new Float32Array(n), r = new Float32Array(n);
  for (let at = 0; at < from + n; at += BLOCK) {
    const b = sim.block();
    for (let i = 0; i < BLOCK; i++) { const k = at + i - from; if (k >= 0 && k < n) { l[k] = b[i] / 20000; r[k] = b[BLOCK + i] / 20000; } }
    if (at % (BLOCK * 400) === 0) await new Promise((go) => setTimeout(go)); // let the page breathe
  }
  return { l, r };
}
export async function audioFile(file) {
  const got = await new OfflineAudioContext(2, 1, RATE).decodeAudioData(await file.arrayBuffer());
  const n = Math.min(got.length, MOST * RATE), l = got.getChannelData(0).slice(0, n), r = got.getChannelData(Math.min(1, got.numberOfChannels - 1)).slice(0, n);
  return { l, r };
}
