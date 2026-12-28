// Nothing may be missing: every control, patch and pad gesture of each firmware is shown in its video.
import test from "node:test"; import assert from "node:assert/strict"; import { readFileSync } from "node:fs";
const panel = JSON.parse(readFileSync(new URL("../../docs/images/panel.json", import.meta.url)));
const GESTURES = { orbita: ["Big Bang", "black hole", "weightless", "slow time", "forget", "hold a pad", "tap it"], plus: ["reverse point", "choose the page", "sequence length", "ratchets", "probability", "keyboard", "reset"], drone: ["Tap: fade", "Hold: swell"], techno: ["mute or unmute", "Hold: roll", "new line", "undo"], turing: ["lock both", "write a one", "write a zero", "change one bit", "save", "recall"], marea: ["record", "freeze", "backwards", "everything ring", "hold a pad", "tap it"], prisma: ["full bloom", "riser", "gate", "freezes the waves", "hold a pad", "tap it"], velluto: ["unison", "glide", "chorus", "service", "hold a pad", "tap it"], kometa: ["holds the drone", "scream", "attack each other", "octave drop", "hold a pad", "tap it"], saudade: ["tape stop", "failure at its maximum", "freeze", "half speed", "hold a pad", "tap it"] };
const info = { ...panel.firmwares, ...panel.synths };
for (const fw in info) test(`${fw}: every control, patch and gesture has a scene`, async () => {
  const film = (await import(`../scenes/${fw}.mjs`)).default, beats = film.chapters.flatMap((c) => c.beats), focus = new Set(beats.filter((b) => b.say).flatMap((b) => b.focus ?? [])), words = beats.map((b) => `${b.say ?? ""} ${b.tip ?? ""}`).join(" ").toLowerCase();
  assert.deepEqual(Object.keys(panel.controls).filter((id) => !focus.has(id)), [], "controls never shown");
  assert.deepEqual(info[fw].patches.map((p) => p.id).filter((id) => !beats.some((b) => b.patch === id)), [], "patches never shown");
  assert.deepEqual(GESTURES[fw].filter((g) => !words.includes(g.toLowerCase())), [], "gestures never explained");
  for (const b of beats) if (b.demo) assert.ok(b.check || /^Lights/.test(b.tip), `demo without a check: ${b.tip ?? b.line}`);
  assert.ok(film.chapters.length >= 3 && film.chapters[1].name === "Read this first" && /own risk/.test(words) && /should not brick/.test(words) && /simulator/.test(beats[1].say));
  assert.equal(new Set(film.chapters.map((c) => c.name)).size, film.chapters.length);
});
