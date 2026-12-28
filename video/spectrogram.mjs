// Spectrum over time with a logarithmic frequency scale. Long windows for the low notes, short ones for the attacks.
export const LOW = 30, HIGH = 16000, ROWS = 180, PER_SECOND = 120;
function fft(re, im) {
  const n = re.length;
  for (let i = 1, j = 0; i < n; i++) { let b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) { [re[i], re[j]] = [re[j], re[i]]; } }
  for (let len = 2; len <= n; len <<= 1) {
    const a = -2 * Math.PI / len, half = len >> 1;
    for (let k = 0; k < half; k++) {
      const c = Math.cos(a * k), s = Math.sin(a * k);
      for (let i = k; i < n; i += len) { const j = i + half, x = re[j] * c - im[j] * s, y = re[j] * s + im[j] * c; re[j] = re[i] - x; im[j] = im[i] - y; re[i] += x; im[i] += y; }
    }
  }
}
export const rowHz = (r) => LOW * (HIGH / LOW) ** ((r + 0.5) / ROWS);
export function spectrogram(mono, rate, from = 0, to = Math.floor(mono.length / rate * PER_SECOND)) { // -> Uint8Array, one column of ROWS levels (0..255, low to high) per 1/PER_SECOND s
  const cols = to - from, out = new Uint8Array(cols * ROWS), sizes = [8192, 2048];
  const win = sizes.map((n) => Float64Array.from({ length: n }, (_, i) => (0.5 - 0.5 * Math.cos(2 * Math.PI * i / n)) / (n / 4)));
  for (let c = 0; c < cols; c++) {
    const mid = Math.round((from + c + 0.5) / PER_SECOND * rate);
    const mag = sizes.map((n, k) => {
      const re = new Float64Array(n), im = new Float64Array(n);
      for (let i = 0; i < n; i++) re[i] = (mono[mid - n / 2 + i] ?? 0) * win[k][i];
      fft(re, im);
      return Float64Array.from({ length: n / 2 }, (_, i) => Math.hypot(re[i], im[i]));
    });
    for (let r = 0; r < ROWS; r++) {
      const level = mag.map((m, k) => { // strongest bin inside the row, or between two bins
        const a = LOW * (HIGH / LOW) ** (r / ROWS) / rate * sizes[k], b = LOW * (HIGH / LOW) ** ((r + 1) / ROWS) / rate * sizes[k];
        if (b - a < 1) { const x = (a + b) / 2, i = Math.floor(x), t = x - i; return m[i] * (1 - t) + m[i + 1] * t; }
        let v = 0; for (let i = Math.floor(a); i <= b; i++) v = Math.max(v, m[i] ?? 0); return v;
      });
      const t = Math.min(1, Math.max(0, Math.log2(rowHz(r) / 300) + 0.5)), v = level[0] * (1 - t) + level[1] * t;
      out[c * ROWS + r] = 255 * Math.min(1, Math.max(0, (20 * Math.log10(v + 1e-9) + 78) / 66)) ** 1.5; // -78 to -12 dB, contrast raised
    }
  }
  return out;
}

// The same, shared out over a few threads.
import { Worker, isMainThread, workerData, parentPort } from "node:worker_threads";
export async function spectrogramFast(mono, rate, threads = 4) {
  const shared = new Float32Array(new SharedArrayBuffer(mono.length * 4)), cols = Math.floor(mono.length / rate * PER_SECOND), out = new Uint8Array(cols * ROWS); shared.set(mono);
  await Promise.all(Array.from({ length: threads }, (_, k) => new Promise((ok, no) => { const from = Math.floor(cols * k / threads), to = Math.floor(cols * (k + 1) / threads); new Worker(new URL(import.meta.url), { workerData: { spectrum: true, shared, rate, from, to } }).on("message", (m) => { out.set(m, from * ROWS); ok(); }).on("error", no); })));
  return out;
}
if (!isMainThread && workerData?.spectrum) parentPort.postMessage(spectrogram(workerData.shared, workerData.rate, workerData.from, workerData.to));
