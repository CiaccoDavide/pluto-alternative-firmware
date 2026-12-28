import test from "node:test"; import assert from "node:assert/strict";
import { spectrogram, rowHz, ROWS, PER_SECOND } from "../spectrogram.mjs";
test("a tone appears at its own frequency, and only while it sounds", () => {
  for (const hz of [55, 110, 440, 1000, 3000, 9000]) {
    const s = spectrogram(Float32Array.from({ length: 44100 }, (_, i) => (i > 22050 ? 0.2 * Math.sin(2 * Math.PI * hz * i / 44100) : 0)), 44100), col = (t) => [...s.slice(Math.round(t * PER_SECOND) * ROWS, (Math.round(t * PER_SECOND) + 1) * ROWS)];
    const c = col(0.75), at = c.reduce((sum, v, r) => sum + r * v ** 4, 0) / c.reduce((sum, v) => sum + v ** 4, 0), cents = 1200 * Math.log2(rowHz(at) / hz);
    assert.ok(Math.abs(cents) < 70, `${hz} Hz shown ${cents.toFixed(0)} cents off`); assert.ok(Math.max(...col(0.3)) === 0, "silence is dark");
  }
});
test("the threaded version gives exactly the same picture", async () => {
  const { spectrogramFast } = await import("../spectrogram.mjs"), x = Float32Array.from({ length: 60000 }, (_, i) => 0.2 * Math.sin(i * i / 90000));
  assert.deepEqual(await spectrogramFast(x, 44100, 3), spectrogram(x, 44100));
});
