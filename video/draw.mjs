// Draws one frame. Same colours, shapes and layout as docs/images/generate.py.
import { createCanvas } from "@napi-rs/canvas";
import { LIGHTS } from "../web/src/sim.js";
import { FPS, ease, panel, info, everything, num } from "./timeline.mjs";
import { ROWS, PER_SECOND, LOW, HIGH } from "./spectrogram.mjs";
export const W = 1920, H = 1080;
export const C = { bg: "#151821", cell: "#1d2130", line: "#343a4f", text: "#f2f4fa", soft: "#99a1b8", amber: "#ffc857", dark: "#0c0e14", off: "#2b3044" };
export const WIRE = ["#ffc857", "#5ad1c8", "#ff7b72", "#b794f6", "#8bd450"], MOONS = ["CHARON", "STYX", "NIX", "KERBEROS", "HYDRA"];
const KNOB = { o: "#ff9f43", m: "#f0509f", c: "#3fb8e8", g: "#3fc380", s: "#a5adc0" };
const CW = 118, CH = 112, M = 24, TOP = 58, PW = 2 * M + 9 * CW, PH = TOP + 4 * CH + M;
const VIEW = { x: 40, y: 104, w: 1330, h: 635 }, SIDE = { x: 1394, y: 104, w: 486, h: 635 }, SPEC = { x: 40, y: 876, w: 1840, h: 176 };
export const font = (g, size, weight = 400) => { g.font = `${weight} ${size}px Helvetica Neue`; };
export function text(g, s, x, y, size = 24, fill = C.text, align = "left", weight = 400) { font(g, size, weight); g.fillStyle = fill; g.textAlign = align; g.fillText(s, x, y); }
export function rect(g, x, y, w, h, fill, r = 8, stroke, sw = 1) { g.beginPath(); g.roundRect(x, y, w, h, r); if (fill) { g.fillStyle = fill; g.fill(); } if (stroke) { g.strokeStyle = stroke; g.lineWidth = sw; g.stroke(); } }
export function circle(g, x, y, r, fill, stroke, sw = 1) { g.beginPath(); g.arc(x, y, r, 0, 2 * Math.PI); if (fill) { g.fillStyle = fill; g.fill(); } if (stroke) { g.strokeStyle = stroke; g.lineWidth = sw; g.stroke(); } }
export function line(g, pts, stroke, sw = 2) { g.beginPath(); pts.forEach(([x, y], i) => (i ? g.lineTo(x, y) : g.moveTo(x, y))); g.strokeStyle = stroke; g.lineWidth = sw; g.lineJoin = g.lineCap = "round"; g.stroke(); }
export function wrap(g, s, width, size, weight = 400) {
  font(g, size, weight); const out = []; let l = "";
  for (const w of s.split(" ")) { if (l && g.measureText(l + " " + w).width > width) { out.push(l); l = w; } else l = l ? l + " " + w : w; }
  return [...out, l];
}
const alpha = (g, a, f) => { if (a <= 0) return; const o = g.globalAlpha; g.globalAlpha = o * Math.min(1, a); f(); g.globalAlpha = o; };
const cell = (id) => { const c = panel.controls[id]; return { x: M + c.col * CW, y: TOP + c.row * CH, cx: M + c.col * CW + CW / 2, cy: TOP + c.row * CH + 38, c }; };
export const tint = (hex, k) => { const v = [1, 3, 5].map((i) => parseInt(hex.slice(i, i + 2), 16)); return `rgb(${v.map((x) => Math.round(x * k)).join(",")})`; };

export function chunks(b) { return b.chunks ??= (() => { const s = b.say.match(/[^.!?]+[.!?]+["”]?|[^.!?]+$/g).map((x) => x.trim()), n = s.reduce((a, x) => a + x.length + 12, 0); let t = 0; return s.map((x) => { const at = t; t += (x.length + 12) / n * (b.talk - b.lead - 0.3); return { x, at: at + b.lead, end: t + b.lead }; }); })(); }

export class Film {
  constructor(tl, rec, spec, mode) { // mode: "voice" or "text"
    Object.assign(this, { tl, rec, spec, mode, bases: {} });
    this.canvas = createCanvas(W, H); this.g = this.canvas.getContext("2d");
    this.camera = this.cameraPath(); this.use(tl.fw); this.sheet = this.spectrumSheet();
    this.checkLayout();
  }
  fwAt(i) { const f = this.rec.frames[Math.min(i, this.rec.frames.length - 1)], b = this.tl.beats[f.beat]; return b.live ? (everything[f.runs] ? f.runs : this.tl.fw) : b.fw ?? this.tl.fw; }
  use(fw) { // the firmware in the picture
    if (fw === this.fw) return;
    Object.assign(this, { fw, colour: info[fw].colour, title: info[fw].title, labels: info[fw].labels, played: !!panel.synths[fw] }); this.base = this.bases[fw] ??= this.panelBase(2.4);
  }
  // ---------------------------------------------------------------- camera: glide towards the controls in focus
  cameraPath() {
    const out = []; let cam = { x: PW / 2, y: PH / 2, z: 1, dim: 0 };
    for (const f of this.rec.frames) {
      const b = this.tl.beats[f.beat], ids = b.zoom === false ? [] : b.focus ?? []; let want = { x: PW / 2, y: PH / 2, z: 1, dim: b.focus?.length ? 1 : 0 };
      if (ids.length) {
        const cs = ids.map(cell), x0 = Math.min(...cs.map((c) => c.x)) - 30, x1 = Math.max(...cs.map((c) => c.x)) + CW + 30, y0 = Math.min(...cs.map((c) => c.y)) - 30, y1 = Math.max(...cs.map((c) => c.y)) + CH + 30;
        const z = Math.min(1.9, Math.max(1, Math.min(PW / (x1 - x0), PH / (y1 - y0))));
        const hx = PW / z / 2, hy = PH / z / 2;
        want = { z, dim: 1, x: Math.min(PW - hx, Math.max(hx, (x0 + x1) / 2)), y: Math.min(PH - hy, Math.max(hy, (y0 + y1) / 2)) };
      }
      const k = out.length ? 0.09 : 1; cam = Object.fromEntries(Object.keys(want).map((q) => [q, cam[q] + (want[q] - cam[q]) * k])); out.push(cam);
    }
    return out;
  }
  // ---------------------------------------------------------------- the panel
  panelBase(scale) {
    const c = createCanvas(PW * scale, PH * scale), g = c.getContext("2d"); g.scale(scale, scale);
    rect(g, 0, 0, PW, PH, "#11141c", 14); rect(g, M, 20, 6, 24, this.colour, 3); text(g, this.title, M + 16, 39, 20, C.text, "left", 700);
    circle(g, PW - M - 180, 33, 7, "#05060a", C.text, 2.5); text(g, "input", PW - M - 166, 38, 12, C.soft); circle(g, PW - M - 98, 33, 7, "#05060a", "#596079", 5); text(g, "output", PW - M - 84, 38, 12, C.soft);
    for (const id in panel.controls) {
      const { x, y, cx, cy, c: k } = cell(id);
      rect(g, x + 2, y + 2, CW - 4, CH - 4, C.cell, 8); text(g, k.name, cx, y + 78, 9.5, C.soft, "center");
      this.labels[id].split("|").forEach((l, i) => text(g, l, cx, y + 91 + 13 * i, 11.5, C.text, "center", 700));
      if (k.kind[0] === "k") circle(g, cx, cy, 23, C.dark, KNOB[k.kind[1]], 6);
      if (k.kind === "in") { circle(g, cx, cy, 18, C.dark, C.text, 3); circle(g, cx, cy, 8, "#05060a"); }
      if (k.kind === "out") { circle(g, cx, cy, 18, "#596079", "#596079", 3); circle(g, cx, cy, 8, "#05060a"); }
      if (id in LIGHTS) circle(g, x + 14, y + 14, 5, C.dark, C.line);
      if (id === "SCALE") [1, 2, 3].forEach((n) => circle(g, x + 14, y + 1 + 13 * n, 5, C.dark, C.line));
      if (id === "VOICE1" || id === "VOICE2") rect(g, x + 9, y + 18, 14, 40, C.dark, 7, "#6b738c");
    }
    return c;
  }
  drawPanel(i) {
    const g = this.g, f = this.rec.frames[i], b = this.tl.beats[f.beat], cam = this.camera[i], k = VIEW.w / PW;
    g.save(); g.beginPath(); g.roundRect(VIEW.x, VIEW.y, VIEW.w, VIEW.h, 14); g.clip();
    g.translate(VIEW.x + VIEW.w / 2, VIEW.y + VIEW.h / 2); g.scale(k * cam.z, k * cam.z); g.translate(-cam.x, -cam.y);
    g.drawImage(this.base, 0, 0, PW, PH);
    for (const id in panel.controls) {
      const { x, y, cx, cy, c } = cell(id);
      if (c.kind[0] === "k") { const a = (f.knobs[id] * 270 - 135) * Math.PI / 180, s = Math.sin(a), q = -Math.cos(a); line(g, [[cx + 5 * s, cy + 5 * q], [cx + 19 * s, cy + 19 * q]], C.text, 4); }
      if (c.kind === "pad") { const on = f.pads[+id[1] - 1]; rect(g, cx - 30, cy - 26, 60, 52, on ? C.amber : C.off, 12, C.line); text(g, id[1], cx, cy + 6, 17, on ? C.bg : C.soft, "center", 700); }
      const lamp = (key, ly) => { const v = Math.sqrt(f.lights[LIGHTS[key]]); if (v > 0.02) { alpha(g, v * 0.35, () => circle(g, x + 14, ly, 9, "#ffe066")); alpha(g, v, () => circle(g, x + 14, ly, 4.5, "#ffe066")); } };
      if (id in LIGHTS) lamp(id, y + 14); if (id === "SCALE") [1, 2, 3].forEach((n) => lamp(`SCALE${n}`, y + 1 + 13 * n));
      if (id === "VOICE1" || id === "VOICE2") circle(g, x + 16, y + 25 + 13 * f.sw[id === "VOICE1" ? 0 : 1], 5.5, C.text);
    }
    if (cam.dim > 0.01) for (const id in panel.controls) if (!(b.focus ?? []).includes(id)) { const { x, y } = cell(id); alpha(g, cam.dim * 0.62, () => rect(g, x + 1, y + 1, CW - 2, CH - 2, "#11141c", 8)); }
    if (cam.dim > 0.01) for (const id of b.focus ?? []) { const { x, y } = cell(id); alpha(g, cam.dim, () => rect(g, x + 2, y + 2, CW - 4, CH - 4, null, 8, this.colour, 2)); }
    for (const c of f.cables) this.cable(c, i / FPS);
    if (b.side?.kind === "choose") { // is Pluto on?
      if (!f.on) alpha(g, 0.55, () => rect(g, 0, 0, PW, PH, "#0a0b10", 14));
      rect(g, PW / 2 - 62, 16, 124, 32, f.on ? "#5ad1a0" : C.off, 16); text(g, f.on ? "ON" : "SWITCHED OFF", PW / 2, 37, f.on ? 16 : 13, f.on ? C.bg : C.text, "center", 700);
    }
    g.restore(); rect(g, VIEW.x, VIEW.y, VIEW.w, VIEW.h, null, 14, C.line, 1.5);
  }
  cable({ o, i, t, n }, now) {
    const g = this.g, a = o === "EXT" ? { cx: M + 5 * CW, cy: 30 } : cell(o), b = cell(i), grow = ease((now - t) / 0.6), dx = b.cx - a.cx, sag = 34 + Math.abs(dx) * 0.1, col = WIRE[n % 5];
    const p = Math.abs(dx) < 30 ? [[a.cx, a.cy], [a.cx + 66, a.cy + 20], [b.cx + 66, b.cy - 20], [b.cx, b.cy]] : [[a.cx, a.cy], [a.cx + dx * 0.15, a.cy + sag], [b.cx - dx * 0.15, b.cy + sag * (b.cy > a.cy ? 0.6 : 1)], [b.cx, b.cy]];
    const at = (u) => [0, 1].map((k) => (1 - u) ** 3 * p[0][k] + 3 * (1 - u) ** 2 * u * p[1][k] + 3 * (1 - u) * u * u * p[2][k] + u ** 3 * p[3][k]);
    const pts = Array.from({ length: 41 }, (_, k) => at(k / 40 * grow));
    if (o === "EXT") { circle(g, a.cx, a.cy, 14, "#596079", C.amber, 3); text(g, "OUTSIDE CLOCK", a.cx - 24, a.cy + 4, 10, C.amber, "right"); }
    line(g, pts, C.bg, 9); alpha(g, 0.92, () => line(g, pts, col, 5));
    for (const e of [pts[0], pts[40]]) { circle(g, ...e, 10, col, C.bg, 2); circle(g, ...e, 3.5, C.bg); }
  }
  // ---------------------------------------------------------------- spectrogram
  spectrumSheet() { // the whole film as tiles of up to 4096 columns
    const cols = this.spec.length / ROWS, tiles = [], colours = {}, of = (c) => (colours[c] ??= [1, 3, 5].map((k) => parseInt(c.slice(k, k + 2), 16)));
    for (let c0 = 0; c0 < cols; c0 += 4096) {
      const w = Math.min(4096, cols - c0), c = createCanvas(w, ROWS), g = c.getContext("2d"), im = g.createImageData(w, ROWS);
      for (let x = 0; x < w; x++) { const rgb = of(info[this.fwAt(Math.floor((c0 + x) / PER_SECOND * FPS))].colour); for (let r = 0; r < ROWS; r++) {
        const v = this.spec[(c0 + x) * ROWS + r] / 255, o = 4 * ((ROWS - 1 - r) * w + x), a = Math.min(1, v * 1.5), z = Math.max(0, (v - 0.62) / 0.38); // dark -> colour -> white
        for (let k = 0; k < 3; k++) im.data[o + k] = [12, 14, 20][k] * (1 - a) + (rgb[k] * (1 - z) + 255 * z) * a;
        im.data[o + 3] = 255;
      } }
      g.putImageData(im, 0, 0); tiles.push(c);
    }
    return tiles;
  }
  drawSpectrum(i, strength) {
    const g = this.g, { x, y, w, h } = SPEC, seconds = 8, inner = w - 86, now = (i + 1) / FPS * PER_SECOND, first = now - seconds * PER_SECOND, k = inner / (seconds * PER_SECOND);
    rect(g, x, y, w, h, C.dark, 12);
    g.save(); g.beginPath(); g.roundRect(x, y, w, h, 12); g.clip();
    alpha(g, 0.3 + 0.7 * strength, () => { for (const [n, c] of this.sheet.entries()) { const a = n * 4096; if (a + c.width > first && a < now) { const s0 = Math.max(0, first - a), s1 = Math.min(c.width, now - a); if (s1 > s0) g.drawImage(c, s0, 0, s1 - s0, ROWS, x + 86 + (a + s0 - first) * k, y, (s1 - s0) * k, h); } } });
    for (const [hz, l] of [[100, "100 Hz"], [1000, "1 kHz"], [10000, "10 kHz"]]) { const ly = y + h * (1 - Math.log(hz / LOW) / Math.log(HIGH / LOW)); alpha(g, 0.25, () => line(g, [[x + 86, ly], [x + w, ly]], C.soft, 1)); text(g, l, x + 76, ly + 6, 17, C.soft, "right"); }
    g.restore(); rect(g, x, y, w, h, null, 12, strength > 0.5 ? this.colour : C.line, 1.5 + strength);
    if (strength > 0.02) alpha(g, strength, () => { rect(g, x + w - 128, y + 12, 114, 32, this.colour, 16); text(g, "LISTEN", x + w - 71, y + 34, 18, C.bg, "center", 700); });
  }
  // ---------------------------------------------------------------- words
  chunks(b) { return chunks(b); }
  caption(f, b) {
    const g = this.g, talking = b.say && f.t < b.talk, now = this.mode === "text" && talking ? this.chunks(b).findLast((c) => f.t >= c.at)?.x : null, s = now ?? (this.mode === "text" && talking ? null : b.tip);
    if (!s) return;
    const size = now ? 33 : 36, lines = wrap(g, s, 1780, size, now ? 400 : 700), y = 808 - (lines.length - 1) * 21 + 10;
    lines.forEach((l, k) => text(g, l, W / 2, y + k * 42, size, now ? C.text : this.colour, "center", now ? 400 : 700));
  }
  checkLayout() { for (const b of this.tl.beats) { if (b.say) for (const c of this.chunks(b)) if (wrap(this.g, c.x, 1780, 33).length > 2) throw new Error(`caption too long: ${c.x}`); if (b.tip && wrap(this.g, b.tip, 1780, 36, 700).length > 1) throw new Error(`tip too long: ${b.tip}`); } }
  header(i, f, b) {
    const g = this.g, ch = this.tl.chapters, c = ch[b.chapter], gap = 6, total = W - 80 - gap * (ch.length - 1); let x = 40;
    ch.forEach((q, k) => { const w = total * q.len / this.tl.length, done = Math.min(1, Math.max(0, (i / FPS - q.at) / q.len)); rect(g, x, 18, w, 6, C.off, 3); if (done > 0) rect(g, x, 18, Math.max(6, w * done), 6, this.colour, 3); x += w + gap; });
    rect(g, 40, 46, 7, 36, this.colour, 3); text(g, c.name, 62, 75, 32, C.text, "left", 700); text(g, `${this.title} · unofficial firmware for Pluto · simulator`, W - 40, 73, 21, C.soft, "right");
  }
  // ---------------------------------------------------------------- one frame
  frame(i) {
    const g = this.g, f = this.rec.frames[i], b = this.tl.beats[f.beat], demo = b.demo && f.t >= b.talk ? ease(Math.min((f.t - b.talk) / 0.3, (b.len - f.t) / 0.2)) : 0;
    this.use(this.fwAt(i)); g.fillStyle = C.bg; g.fillRect(0, 0, W, H);
    if (b.full) { FULL[b.full](this, g, i, f, b); if (b.full !== "title") this.header(i, f, b); this.caption(f, b); }
    else {
      this.header(i, f, b); this.drawPanel(i);
      rect(g, SIDE.x, SIDE.y, SIDE.w, SIDE.h, C.cell, 14, this.colour, 2);
      if (b.side) { const keys = this.played && b.side.kind !== "choose" && b.side.keys !== false; g.save(); g.beginPath(); g.roundRect(SIDE.x, SIDE.y, SIDE.w, SIDE.h, 14); g.clip(); text(g, b.side.title, SIDE.x + 28, SIDE.y + 50, 28, this.colour, "left", 700); KIND[b.side.kind](this, g, SIDE.x + 28, SIDE.y + 80, SIDE.w - 56, SIDE.h - 108 - (keys ? 104 : 0), i, f, b); if (keys) keyboard(this, g, SIDE.x + 20, SIDE.y + SIDE.h - 100, SIDE.w - 40, 80, f); g.restore(); }
      this.caption(f, b);
    }
    this.drawSpectrum(i, demo);
    const edge = Math.min(i / 12, (this.rec.frames.length - 1 - i) / 24); if (edge < 1) alpha(g, 1 - edge, () => { g.fillStyle = "#0a0b10"; g.fillRect(0, 0, W, H); });
    return this.canvas.data();
  }
}

// ------------------------------------------------------------------ icons of the banner, moving
export const padsOf = (fw) => everything[fw].pads ?? [everything[fw].pad];
export function icon(g, fw, x, y, w, h, t, col) {
  if (fw === "connected") { // two boxes and a cable: a wave travels from one to the other
    const q = h * 0.42, a = x + q, b = x + w - q, cy = y + h / 2; line(g, Array.from({ length: 80 }, (_, n) => { const u = n / 79; return [a + (b - a) * u, cy + Math.sin(u * 22 - t * 6) * h * 0.2 * Math.sin(Math.PI * u)]; }), WIRE[1], 5);
    for (const cx of [a, b]) { rect(g, cx - q, cy - q, 2 * q, 2 * q, C.dark, 18, col, 5); circle(g, cx, cy, q * 0.34, "#05060a", C.text, 5); }
  }
  if (fw === "overview") { // the four pads, choosing one firmware after the other
    const list = Object.keys(everything), k = list[Math.floor(t / 1.1) % list.length], on = t % 1.1 < 0.85, q = Math.min(w / 4.4, h * 0.6);
    for (let n = 0; n < 4; n++) { const lit = on && padsOf(k).includes(n + 1); rect(g, x + n * q * 1.12, y + (h - q) / 2, q, q, lit ? everything[k].colour : C.off, q * 0.2, C.line, 2); text(g, String(n + 1), x + n * q * 1.12 + q / 2, y + h / 2 + q * 0.13, q * 0.36, lit ? C.bg : C.soft, "center", 700); }
  }
  if (fw === "drone") for (const [k, c, sw] of [[0, col, 5], [0.35, WIRE[1], 3.5]]) line(g, Array.from({ length: 90 }, (_, n) => [x + w * n / 89, y + h / 2 - h / 2 * Math.sin(2 * Math.PI * (1.5 * n / 89 + k - t * 0.18))]), c, sw);
  if (fw === "saudade") { // two reels, the tape between them
    const r = Math.min(h * 0.46, w * 0.2), y0 = y + h / 2 - h * 0.04, a = x + w * 0.24, b = x + w * 0.76; line(g, [[a - r, y0], [a - r * 0.4, y + h], [b + r * 0.4, y + h], [b + r, y0]], WIRE[1], 3);
    for (const [cx, k] of [[a, 1], [b, 1.35]]) { circle(g, cx, y0, r, C.dark, col, 5); circle(g, cx, y0, r * 0.24, col); for (let n = 0; n < 3; n++) { const q = 2 * Math.PI * (n / 3 + (t + 0.25 * Math.sin(t * 1.7)) * 0.22 * k); circle(g, cx + r * 0.62 * Math.cos(q), y0 + r * 0.62 * Math.sin(q), r * 0.17, C.off); } }
  }
  if (fw === "kometa") { // a comet: its head shakes, two tails cross
    const hx = x + w * 0.8 + Math.sin(t * 9) * h * 0.02, hy = y + h * 0.5 + Math.sin(t * 1.3) * h * 0.08;
    for (const [k, c, sw] of [[1, WIRE[0], 3.5], [-1, col, 5]]) line(g, Array.from({ length: 70 }, (_, n) => { const u = n / 69; return [hx - u * w * 0.76, hy + k * Math.sin(u * 9 - t * 3) * u * h * 0.4]; }), c, sw);
    circle(g, hx, hy, h * 0.17, C.dark, col, 5); circle(g, hx, hy, h * 0.07, col);
  }
  if (fw === "marea") for (const [k, c, sw] of [[0, WIRE[0], 3], [1, C.soft, 3], [2, col, 5]]) line(g, Array.from({ length: 80 }, (_, n) => { const u = n / 79; return [x + w * u, y + h * (0.22 + 0.27 * k) + h * 0.13 * Math.sin(u * 7 + k * 1.4 - t * (1.1 + 0.3 * k)) * Math.sin(Math.PI * u) - h * 0.05 * Math.sin(t * 0.8)]; }), c, sw); // waves of the tide
  if (fw === "prisma") { // a prism: one ray in, seven out
    const cx = x + w * 0.45, r = h * 0.44, cy = y + h * 0.55, o = 0.55 + 0.45 * Math.sin(t * 0.9); line(g, [[x, cy + r * 0.35], [cx - r * 0.3, cy]], C.text, 4);
    for (let n = 0; n < 7; n++) line(g, [[cx + r * 0.3, cy], [x + w, cy + (n - 3) * h * 0.14 * o]], [col, WIRE[0], C.amber][n % 3], 3.5);
    line(g, [[cx - r, cy + r * 0.7], [cx, cy - r], [cx + r, cy + r * 0.7], [cx - r, cy + r * 0.7]], col, 5);
  }
  if (fw === "velluto") for (let n = 0; n < 6; n++) { // six knobs, never quite equal
    const cx = x + w * (n % 3 + 0.5) / 3, cy = y + h * (n < 3 ? 0.26 : 0.76), r = Math.min(h * 0.2, w * 0.13), q = -Math.PI / 2 + 1.1 * Math.sin(t * 0.6 + n * 0.21) + 0.1 * Math.sin(t * 2.3 + n * 2); circle(g, cx, cy, r, C.dark, n < 3 ? col : WIRE[0], 5); line(g, [[cx, cy], [cx + r * 0.8 * Math.cos(q), cy + r * 0.8 * Math.sin(q)]], C.text, 4);
  }
  if (fw === "orbita") { // a planet, two orbits, tones on their way round
    const cx = x + w / 2, cy = y + h / 2, orbit = (a, b, q, u) => { const p = 2 * Math.PI * u, X = w * a * Math.cos(p), Y = h * b * Math.sin(p); return [cx + X * Math.cos(q) - Y * Math.sin(q), cy + X * Math.sin(q) + Y * Math.cos(q)]; };
    [[0.44, 0.2, -0.22, C.soft, 0.11, 3], [0.29, 0.36, 0.2, WIRE[0], -0.19, 2]].forEach(([a, b, q, c, v, n]) => { line(g, Array.from({ length: 61 }, (_, k) => orbit(a, b, q, k / 60)), c, 3); for (let k = 0; k < n; k++) circle(g, ...orbit(a, b, q, k / n + t * v), h * 0.05, C.text); });
    circle(g, cx, cy, h * 0.15, col);
  }
  if (fw === "plus") [.4, .7, .5, 1, .3, .8, .6, .9].forEach((v, n) => { const on = Math.floor(t * 4) % 8 === n; rect(g, x + w / 8 * n, y + h - v * h, w / 8 - w / 40, v * h, on ? C.text : col, 4); });
  if (fw === "techno") [[4, 0], [8, 4], [4, 2], [3, 1]].forEach(([m, o], r) => { for (let n = 0; n < 16; n++) rect(g, x + w / 16 * n, y + h / 4 * r, w / 16 - w / 60, h / 4 - h / 16, n % m === o ? (Math.floor(t * 8) % 16 === n ? C.text : col) : C.off, 2); });
  if (fw === "turing") { const bits = [1, 0, 1, 1, 0, 0, 1, 0], s = Math.floor(t * 2.5); for (let n = 0; n < 8; n++) circle(g, x + w / 8 * (n + .5), y + h / 2, w / 22, bits[((n - s) % 8 + 8) % 8] ? col : C.off); }
}
const FULL = {
  title(S, g, i, f, b) {
    const t = f.t, whole = !everything[S.fw], a = S.played || whole ? everything : panel.firmwares, show = (d) => ease((t - d) / 0.6);
    alpha(g, show(0.2), () => { text(g, S.title, 120, 310, 150, S.colour, "left", 700); text(g, b.line, 126, 395, 42, C.text); text(g, whole ? "Unofficial firmwares for the Modern Sounds Pluto synthesizer" : "An unofficial firmware for the Modern Sounds Pluto synthesizer", 126, 452, 28, C.soft); });
    alpha(g, show(0.5), () => icon(g, S.fw, 1200, 190, 600, 270, t, S.colour));
    const every = 1712 / Object.keys(a).length, wide = every - 24;
    Object.keys(a).forEach((k, n) => alpha(g, show(0.8 + 0.12 * n), () => { const x = 120 + every * n, on = whole || k === S.fw; rect(g, x, 560, wide, 200, C.cell, 16, on ? a[k].colour : C.line, on && !whole ? 4 : 1.5); text(g, a[k].title, x + (every < 180 ? 18 : 28), 612, every < 180 ? 23 : every < 200 ? 25 : 30, on ? a[k].colour : C.soft, "left", 700); alpha(g, on ? 1 : 0.45, () => icon(g, k, x + 28, 642, wide - 56, 86, t, a[k].colour)); }));
  },
  card(S, g, i, f, b) { // a heading and up to five lines that appear in turn
    const col = b.card.warn ? C.amber : S.colour, n = b.card.lines.length;
    rect(g, 240, 120, 1440, 630, b.card.warn ? "#2b2314" : C.cell, 24, col, 3); text(g, b.card.title, 310, 212, 52, col, "left", 700);
    let y = 290; b.card.lines.forEach((l, k) => { const rows = wrap(g, l, 1240, 34); alpha(g, ease((f.t - (b.talk || b.len) * 0.85 * k / n - 0.1) / 0.5), () => { circle(g, 326, y - 11, 8, col); rows.forEach((r, q) => text(g, r, 356, y + q * 44, 34)); }); y += rows.length * 44 + 36; });
    if (y > 775) throw new Error("card too full: " + b.card.title);
  },
};
export const noteName = (hz) => { const m = Math.round(69 + 12 * Math.log2(hz / 440)); return ["C", "C♯", "D", "E♭", "E", "F", "F♯", "G", "A♭", "A", "B♭", "B"][m % 12] + (Math.floor(m / 12) - 1); };
export const KIND = {
  points(S, g, x, y, w, h, i, f, b) { let ly = y + 30; const n = b.side.lines.length; b.side.lines.forEach((l, k) => { const rows = wrap(g, l, w - 34, 26); alpha(g, ease((f.t - (b.talk || 1) * 0.8 * k / n) / 0.4), () => { circle(g, x + 8, ly - 9, 6, S.colour); rows.forEach((r, q) => text(g, r, x + 30, ly + q * 33, 26)); }); ly += rows.length * 33 + 24; }); if (ly > y + h + 30) throw new Error("side card too full: " + b.side.title); },
  chords(S, g, x, y, w, h, i, f) { // notes and level of the two drone chords
    const all = [...f.log.matchAll(/chord ([\d.]+) ([\d.]+) ([\d.]+) ([\d.]+) Hz timbre ([\d.]+) mode (\d) amp ([\d.]+)/g)].slice(-2), on = parseInt(num(f, /notes on (\w)/)?.[0] ?? "f", 16);
    all.forEach((m, v) => { const cy = y + 6 + v * 262, col = v ? KNOB.c : KNOB.m; text(g, v ? "Chord B" : "Chord A", x, cy + 26, 26, col, "left", 700); text(g, ["warm", "FM", "choir"][m[6]], x + w, cy + 26, 24, C.soft, "right");
      for (let n = 0; n < 4; n++) { const hz = +m[n + 1], cx = x + n * (w / 4), top = cy + 46, hh = 150, p = Math.log2(hz / 32.7) / 4, lit = on >> n & 1; rect(g, cx + 4, top, w / 4 - 14, hh, C.dark, 10); const by = top + hh - 14 - p * (hh - 34); alpha(g, (lit ? 1 : 0.15) * (0.25 + 0.75 * +m[7]), () => rect(g, cx + 12, by, w / 4 - 30, 12, col, 6)); text(g, noteName(hz), cx + w / 8 - 3, top + hh + 30, 22, lit ? C.text : C.soft, "center"); } });
  },
  moons(S, g, x, y, w, h, i, f, b) { // five live LFO curves, 6 seconds
    const n = 6 * FPS, rowH = h / 5, now = moonValues(f), stop = S.rec.frames.findLastIndex((q, k) => k < i && S.tl.beats[q.beat] !== S.tl.beats[f.beat] && S.tl.beats[f.beat].setup);
    MOONS.forEach((m, k) => { const cy = y + rowH * k, hh = rowH - 34; text(g, m, x, cy + 18, 18, C.soft, "left", 700); rect(g, x, cy + 26, w, hh, C.dark, 8);
      const pts = []; for (let q = Math.max(0, stop + 1, i - n + 1); q <= i; q++) { const v = moonValues(S.rec.frames[q]); if (v) pts.push([x + w - 16 - (i - q) / n * (w - 24), cy + 26 + hh - 8 - v[k] * (hh - 16)]); }
      if (pts.length > 1) line(g, pts, WIRE[k], 3.5); if (now) circle(g, x + w - 16, cy + 26 + hh - 8 - now[k] * (hh - 16), 6, C.text); });
  },
  stream(S, g, x, y, w, h, i, f) { // how a cable carries a wave
    const t = f.t * 0.12, wave = (u) => 0.5 + 0.5 * Math.sin(2 * Math.PI * (u + t)), hh = 118;
    [["1  The wave inside Pluto", S.colour], ["2  Sent as fast on/off pulses", C.amber], ["3  Recognised, applied exactly", "#5ad1a0"]].forEach(([l, col], k) => { const cy = y + 4 + k * 178; text(g, l, x, cy + 22, 23, C.text, "left", 700); rect(g, x, cy + 36, w, hh, C.dark, 10);
      if (k !== 1) line(g, Array.from({ length: 100 }, (_, n) => [x + 8 + (w - 16) * n / 99, cy + 46 + (hh - 20) * (1 - wave(n / 99))]), col, 4);
      else { let e = 0; const pts = []; const N = 72; for (let n = 0; n < N; n++) { e += 0.1 + 0.8 * wave(n / N); const on = e >= 1; if (on) e -= 1; const py = cy + (on ? 50 : 36 + hh - 14), x0 = x + 8 + (w - 16) * n / N; pts.push([x0, py], [x0 + (w - 16) / N, py]); } line(g, pts, col, 2.2); } });
  },
};
KIND.choose = (S, g, x, y, w, h, i, f, b) => { // which pads start which firmware; the row that is held or runs lights up
  const list = Object.keys(everything), rh = h / list.length, held = f.pads.flatMap((p, k) => (p ? [k + 1] : [])).join();
  list.forEach((k, n) => { const now = f.runs === "select" ? padsOf(k).join() === held : f.runs === k, cy = y + n * rh, { title, colour } = everything[k], q = 34;
    if (now) rect(g, x - 12, cy, w + 24, rh - 6, tint(colour, 0.28), 12, colour, 2);
    for (let p = 0; p < 4; p++) { const lit = padsOf(k).includes(p + 1); rect(g, x + p * (q + 6), cy + (rh - 6 - q) / 2, q, q, lit ? colour : C.off, 7); text(g, String(p + 1), x + p * (q + 6) + q / 2, cy + (rh - 6) / 2 + 7, 18, lit ? C.bg : C.soft, "center", 700); }
    text(g, title, x + 184, cy + (rh - 6) / 2 + 9, 26, now ? colour : C.text, "left", 700); });
};
export const moonValues = (f) => num(f, /moons ([\d.]+) ([\d.]+) ([\d.]+) ([\d.]+) ([\d.]+)/);

// ------------------------------------------------------------------ live diagrams of the three rhythmic firmwares
import { readFileSync } from "node:fs";
import { OUTPUTS } from "../web/src/sim.js";
const DENSITY = readFileSync(new URL("../firmware/src/techno/groove.h", import.meta.url), "utf8").match(/PATTERN\[4\]\[16\] = \{([\s\S]*?)\};/)[1].match(/\{[\d, ]+\}/g).map((r) => r.match(/\d+/g).map(Number));
if (DENSITY.length !== 4 || DENSITY.some((r) => r.length !== 16)) throw new Error("cannot read the drum patterns");
const tri = (g, x, y, r, dir, fill) => { g.beginPath(); g.moveTo(x + r * dir, y); g.lineTo(x - r * dir, y - r); g.lineTo(x - r * dir, y + r); g.fillStyle = fill; g.fill(); };
export function plusState(f) {
  const rows = [...f.log.matchAll(/((?:\d+\/\d+ ){16})reverse (\w+)/g)].map((m) => ({ steps: m[1].trim().split(" ").map((q) => q.split("/").map(Number)).map(([n, d]) => ({ note: n / 1023, mod: d / 255 })), reverse: parseInt(m[2], 16) }));
  const [a, b] = num(f, /steps (\d+) (\d+) notes/), [page, layer, la, lb] = num(f, /page (\d) layer (\d) lengths (\d+) (\d+)/);
  return { page, layer, tracks: rows.map((r, i) => ({ ...r, at: i ? b : a, length: i ? lb : la })) };
}
export const ratchets = (m) => (m <= 0.56 ? 1 : m < 0.71 ? 2 : m < 0.85 ? 3 : 4), chance = (m) => (m >= 0.44 ? 1 : m < 0.02 ? 0 : m / 0.44);
Object.assign(KIND, {
  steps(S, g, x, y, w, h, i, f) { // both sequences of Pluto+: height = note, slices = ratchets, faint = probability
    const st = plusState(f), cw = w / 16;
    st.tracks.forEach((t, v) => { const y0 = y + v * 264, col = v ? KNOB.c : KNOB.m, hh = 158, top = y0 + 40;
      text(g, `Sequence ${v + 1}`, x, y0 + 24, 24, col, "left", 700); text(g, `${t.length} steps`, x + w, y0 + 24, 22, C.soft, "right");
      for (let p = 0; p < 4; p++) { const on = p === st.page - 1; rect(g, x + p * 4 * cw, top, 4 * cw - 4, hh, C.dark, 8, on ? S.colour : null, 2); text(g, `page ${p + 1}`, x + (p * 4 + 2) * cw - 2, top + hh + 24, 18, on ? S.colour : C.soft, "center", on ? 700 : 400); }
      t.steps.forEach((s, n) => { const cx = x + n * cw + 3, bw = cw - 10, bh = 18 + s.note * (hh - 52), by = top + hh - 8 - bh, r = ratchets(s.mod), playing = n === t.at, used = n < t.length;
        alpha(g, (used ? 1 : 0.18) * (0.22 + 0.78 * chance(s.mod)), () => { for (let k = 0; k < r; k++) rect(g, cx + k * bw / r, by, bw / r - (r > 1 ? 1.5 : 0), bh, playing ? C.text : col, r > 1 ? 1 : 4); });
        if (t.reverse >> n & 1) { tri(g, cx + bw / 2 - 5, top + 12, 5, -1, C.amber); tri(g, cx + bw / 2 + 5, top + 12, 5, 1, C.amber); } }); });
  },
  gates(S, g, x, y, w, h, i, f, b) { // the outputs, last 4 seconds
    const lanes = b.side.lanes ?? MOONS, n = 4 * FPS, rh = h / lanes.length; const stop = S.rec.frames.findLastIndex((q, k) => k < i && q.beat !== f.beat && S.tl.beats[f.beat].setup);
    lanes.forEach((id, k) => { const bit = OUTPUTS[id] ?? -1, cy = y + rh * k, hh = Math.min(70, rh - 34), col = WIRE[k % 5]; if (bit < 0) throw new Error("no output " + id);
      text(g, panel.controls[id].name, x, cy + 18, 18, C.soft, "left", 700); if (b.side.notes) text(g, b.side.notes[k], x + w, cy + 18, 18, C.text, "right"); rect(g, x, cy + 26, w, hh, C.dark, 8);
      const pts = []; for (let q = Math.max(0, stop + 1, i - n + 1); q <= i; q++) { const on = S.rec.frames[q].gates >> bit & 1, py = cy + 26 + (on ? 8 : hh - 8), px = x + w - 8 - (i - q) / n * (w - 16); if (pts.length) pts.push([px, pts.at(-1)[1]]); pts.push([px, py]); }
      if (pts.length > 1) line(g, pts, col, 3); });
  },
  groove(S, g, x, y, w, h, i, f) { // Techno: drum densities and the bass line
    const den = num(f, /density ([\d.]+) ([\d.]+) ([\d.]+) ([\d.]+)/), step = num(f, /step (\d+) steps/)[0], mutes = parseInt(f.log.match(/mutes (\w+)/)[1], 16), cw = w / 16;
    ["Kick", "Snare", "Hats", "Percussion"].forEach((l, d) => { const cy = y + d * 66, mute = mutes >> d & 1; text(g, l, x, cy + 20, 20, mute ? C.soft : C.text, "left", 700); text(g, mute ? "muted" : `density ${Math.round(den[d] * 100)}%`, x + w, cy + 20, 19, mute ? C.amber : C.soft, "right");
      for (let n = 0; n < 16; n++) { const on = den[d] > 0.02 && den[d] * 100 >= DENSITY[d][n]; alpha(g, mute ? 0.3 : 1, () => rect(g, x + n * cw, cy + 28, cw - 4, 26, on ? (n === step ? C.text : S.colour) : n === step ? "#454c66" : C.off, 4)); } });
    const L = f.log.match(/line (\w+) (\w+) (\w+) (\w+) (\w+) previous/).slice(1).map((q) => parseInt(q, 16)), y0 = y + 282, hh = 190, inner = hh - 20;
    text(g, "Bass line", x, y0 + 14, 22, KNOB.m, "left", 700); text(g, "tall: accent   joined: slide", x + w, y0 + 14, 18, C.soft, "right"); rect(g, x, y0 + 26, w, hh, C.dark, 8);
    for (let n = 0; n < 16; n++) { if (!(L[0] >> n & 1)) continue; const note = (L[4] >>> (2 * n)) & 3, up = L[3] >> n & 1, acc = L[1] >> n & 1, sl = L[2] >> n & 1, lane = note + (up ? 4 : 0), by = y0 + 26 + hh - 18 - lane / 7 * (inner - 14), bh = acc ? 22 : 11; rect(g, x + n * cw + 2, by - bh / 2, sl && n < 15 ? cw + 4 : cw - 6, bh, n === step ? C.text : KNOB.m, 4); }
  },
  loops(S, g, x, y, w, h, i, f) { // Turing: the two shift registers, the melody, the memories
    const m = f.log.match(/registers (\w+)\/(\d+) (\w+)\/(\d+) locked (\d) notes ([\d.]+) ([\d.]+)/), locked = m[5] === "1", used = parseInt(f.log.match(/memories used (\w+)/)[1], 16);
    [0, 1].forEach((v) => { const bits = parseInt(m[1 + 2 * v], 16), len = +m[2 + 2 * v], cx = x + w * (0.25 + 0.5 * v), cy = y + 124, R = 78, col = v ? KNOB.c : KNOB.m; text(g, `Loop ${v + 1}`, cx, y + 20, 22, col, "center", 700);
      for (let n = 0; n < len; n++) { const a = 2 * Math.PI * n / len - Math.PI / 2, on = bits >> n & 1; circle(g, cx + R * Math.cos(a), cy + 14 + R * Math.sin(a), Math.min(13, 200 / len), on ? col : C.off, n === 0 ? C.text : null, 3); }
      text(g, noteName(440 * 2 ** ((+m[6 + v] - 69) / 12)), cx, cy + 20, 30, C.text, "center", 700); text(g, `${len} steps`, cx, cy + 44, 18, C.soft, "center"); });
    rect(g, x, y + 246, w, 40, locked ? S.colour : C.dark, 20); text(g, locked ? "LOCKED" : "FREE TO CHANGE", x + w / 2, y + 273, 20, locked ? C.bg : C.soft, "center", 700);
    const top = y + 300, hh = 140, n = 6 * FPS, stop = S.rec.frames.findLastIndex((q, k) => k < i && q.beat !== f.beat && S.tl.beats[f.beat].setup); rect(g, x, top, w, hh, C.dark, 8);
    [KNOB.m, KNOB.c].forEach((col, v) => { const pts = []; for (let q = Math.max(0, stop + 1, i - n + 1); q <= i; q++) { const k = +S.rec.frames[q].log.match(/locked \d notes ([\d.]+) ([\d.]+)/)[1 + v], px = x + w - 8 - (i - q) / n * (w - 16), py = top + hh - 10 - (k - 24) / 84 * (hh - 20); if (pts.length) pts.push([px, pts.at(-1)[1]]); pts.push([px, py]); } if (pts.length > 1) line(g, pts, col, 3); });
    text(g, "Memories", x, top + hh + 42, 20, C.soft, "left", 700); for (let k = 0; k < 4; k++) { const on = used >> k & 1; rect(g, x + 130 + k * 76, top + hh + 14, 64, 42, on ? S.colour : C.off, 10); text(g, String(k + 1), x + 162 + k * 76, top + hh + 43, 22, on ? C.bg : C.soft, "center", 700); }
  },
});

// ------------------------------------------------------------------ the synths played over MIDI
const source = (p) => readFileSync(new URL(p, import.meta.url), "utf8");
export const SOUNDS = [...source("../tools/bank_sources.py").matchAll(/^ {4}\("([^"]+)", "(?:hold|ring)"/gm)].map((m) => m[1]);
export const MACHINES = [...source("../firmware/src/saudade/tape.h").match(/MACHINES\[12\] = \{([\s\S]*?)\n\};/)[1].matchAll(/\{"([^"]+)"/g)].map((m) => m[1]);
if (SOUNDS.length !== 12 || MACHINES.length !== 12) throw new Error("cannot read the names of the sounds or machines");
export function keyboard(S, g, x, y, w, h, f) { // C2 to B6; keys that are down in colour
  const white = [0, 2, 4, 5, 7, 9, 11], lo = 36, octaves = 5, kw = w / (7 * octaves), down = new Set(f.keys), key = (n) => down.has(n);
  rect(g, x - 5, y - 5, w + 10, h + 10, C.dark, 8);
  for (let o = 0; o < octaves; o++) white.forEach((q, k) => { const n = lo + 12 * o + q; rect(g, x + (7 * o + k) * kw + 1, y, kw - 2, h, key(n) ? S.colour : "#d5d9e6", 2); });
  for (let o = 0; o < octaves; o++) [[1, 1], [3, 2], [6, 4], [8, 5], [10, 6]].forEach(([q, k]) => { const n = lo + 12 * o + q; rect(g, x + (7 * o + k) * kw - kw * 0.32, y, kw * 0.64, h * 0.6, key(n) ? S.colour : C.dark, 2, C.dark, 1.5); });
}
const level = (S, i) => { let e = 0; const n = 1470, o = i * n; for (let k = 0; k < n; k += 3) e += S.rec.left[o + k] ** 2 + S.rec.right[o + k] ** 2; return Math.sqrt(e / (2 * n / 3)); };
KIND.tape = (S, g, x, y, w, h, i, f, b) => { // sound, machine, and 6 seconds of tape speed and level
  const sound = num(f, /\nsound (\d+)/)[0], machine = num(f, /machine (\d+)/)[0], n = 6 * FPS, range = b.side.range ?? 1.5, stop = S.rec.frames.findLastIndex((q, k) => k < i && q.beat !== f.beat && S.tl.beats[f.beat].setup);
  text(g, "Sound", x, y + 22, 19, C.soft); text(g, SOUNDS[sound - 1], x + w, y + 22, 24, C.text, "right", 700); text(g, "Machine", x, y + 58, 19, C.soft); text(g, MACHINES[machine - 1], x + w, y + 58, 24, C.text, "right", 700);
  const lane = (label, note, top, hh, value, col) => { text(g, label, x, top + 18, 18, C.soft, "left", 700); text(g, note, x + w, top + 18, 18, C.soft, "right"); rect(g, x, top + 26, w, hh, C.dark, 8); const pts = []; for (let q = Math.max(0, stop + 1, i - n + 1); q <= i; q++) pts.push([x + w - 14 - (i - q) / n * (w - 22), top + 26 + hh - 7 - Math.min(1, Math.max(0, value(q))) * (hh - 14)]); if (pts.length > 1) line(g, pts, col, 3); };
  const hh = (h - 78 - 72) / 2, semis = (q) => 12 * Math.log2(Math.max(0.05, num(S.rec.frames[q], /speed (-?[\d.]+)\n/)[0]));
  lane("Tape speed", range > 12 ? "an octave and more" : `up to ${range} semitones`, y + 78, hh, (q) => (range > 3 ? 1 + semis(q) / range * 0.85 - 0.12 : 0.5 + semis(q) / range / 2), S.colour);
  lane("Level", "", y + 78 + hh + 36, hh, (q) => Math.pow(level(S, q) / 0.25, 0.6), WIRE[1]);
};
KIND.voices = (S, g, x, y, w, h, i, f, b) => { // Kometa: the envelopes of both voices, and how much they bend each other
  const mode = num(f, /mode (\d)/)[0], n = 6 * FPS, stop = S.rec.frames.findLastIndex((q, k) => k < i && q.beat !== f.beat && S.tl.beats[f.beat].setup), at = (q, re) => num(S.rec.frames[q], re), hh = (h - 48 - 3 * 34) / 3;
  text(g, "Filter", x, y + 22, 19, C.soft); text(g, ["low-pass", "band-pass", "one of each"][mode], x + w, y + 22, 24, C.text, "right", 700);
  const lane = (k, label, value, col) => { const top = y + 40 + k * (hh + 34); text(g, label, x, top + 18, 18, C.soft, "left", 700); rect(g, x, top + 26, w, hh, C.dark, 8); const pts = []; for (let q = Math.max(0, stop + 1, i - n + 1); q <= i; q++) pts.push([x + w - 14 - (i - q) / n * (w - 22), top + 26 + hh - 7 - Math.min(1, Math.max(0, value(q))) * (hh - 14)]); if (pts.length > 1) line(g, pts, col, 3); };
  lane(0, "Envelope, voice 1", (q) => at(q, /levels ([\d.]+)/)[0], S.colour); lane(1, "Envelope, voice 2", (q) => at(q, /levels [\d.]+ ([\d.]+)/)[0], WIRE[0]);
  if (b.side.scope) { const top = y + 40 + 2 * (hh + 34), o = i * 1470; text(g, "Waveform", x, top + 18, 18, C.soft, "left", 700); rect(g, x, top + 26, w, hh, C.dark, 8); let z = 0; for (let k = 1; k < 700; k++) if (S.rec.left[o + k - 1] <= 0 && S.rec.left[o + k] > 0) { z = k; break; } let pk = 0.02; for (let k = 0; k < 1470; k++) pk = Math.max(pk, Math.abs(S.rec.left[o + k])); line(g, Array.from({ length: 350 }, (_, k) => [x + 8 + (w - 16) * k / 349, top + 26 + hh / 2 - S.rec.left[o + z + 2 * k] / pk * (hh / 2 - 8)]), C.text, 2.5); }
  else lane(2, "They bend each other", (q) => at(q, /cross ([\d.]+)/)[0], C.amber);
};
// Any readings of a synth: side.head = [label, pattern, names], side.lanes = [[label, patterns, lowest, highest], ...]; "level" is the loudness. The last lane is the waveform.
KIND.lanes = (S, g, x, y, w, h, i, f, b) => {
  const { head, lanes } = b.side, n = 6 * FPS, count = lanes.length + 1, hh = (h - 48 - count * 34) / count, stop = S.rec.frames.findLastIndex((q, k) => k < i && q.beat !== f.beat && S.tl.beats[f.beat].setup), cols = [S.colour, S.fw === "marea" ? WIRE[0] : WIRE[1], C.amber];
  text(g, head[0], x, y + 22, 19, C.soft); text(g, head[2][num(f, head[1])[0]], x + w, y + 22, 24, C.text, "right", 700);
  const box = (k, label) => { const top = y + 40 + k * (hh + 34); text(g, label, x, top + 18, 18, C.soft, "left", 700); rect(g, x, top + 26, w, hh, C.dark, 8); return top + 26; };
  lanes.forEach(([label, patterns, lo, hi], k) => { const top = box(k, label); [patterns].flat().forEach((re, m) => { const pts = []; for (let q = Math.max(0, stop + 1, i - n + 1); q <= i; q++) { const v = re === "level" ? Math.pow(level(S, q) / 0.25, 0.6) : (num(S.rec.frames[q], re)[0] - lo) / (hi - lo); pts.push([x + w - 14 - (i - q) / n * (w - 22), top + hh - 7 - Math.min(1, Math.max(0, v)) * (hh - 14)]); } if (pts.length > 1) line(g, pts, cols[(k + m) % 3], 3); }); });
  const top = box(lanes.length, "Waveform"), o = i * 1470; let z = 0; for (let k = 1; k < 700; k++) if (S.rec.left[o + k - 1] <= 0 && S.rec.left[o + k] > 0) { z = k; break; }
  let pk = 0.02; for (let k = 0; k < 1470; k++) pk = Math.max(pk, Math.abs(S.rec.left[o + k])); line(g, Array.from({ length: 350 }, (_, k) => [x + 8 + (w - 16) * k / 349, top + hh / 2 - S.rec.left[o + z + 2 * k] / pk * (hh / 2 - 8)]), C.text, 2.5);
};
// Orbita: every tone where it really is. Up: pitch. Across: from the left to the right ear. Lines: the notes that are held.
const swarmOf = (f) => { const c = f.log.match(/\nswarm (\S+)/)?.[1]; return c ? Array.from({ length: c.length / 4 }, (_, k) => { const v = (n) => c.charCodeAt(4 * k + n) - 48; return { note: 12 + (v(0) * 64 + v(1)) / 32, loud: v(2) / 63, side: v(3) / 63 }; }) : []; };
KIND.swarm = (S, g, x, y, w, h, i, f, b) => {
  const [lo, hi] = b.side.range ?? [33, 117], top = y + 40, hh = h - 40, at = (n) => top + hh - 10 - (Math.min(hi, Math.max(lo, n)) - lo) / (hi - lo) * (hh - 20), [held] = num(f, /tones (\d+) of/), tones = swarmOf(f);
  text(g, held ? "Tones in orbit" : "Tones in the cloud", x, y + 22, 19, C.soft); text(g, String(held || tones.filter((q) => q.loud > 0).length), x + w, y + 22, 24, C.text, "right", 700);
  rect(g, x, top, w, hh, C.dark, 10);
  const planets = f.log.match(/planets ([\d. ]+) moons/)[1].trim().split(/\s+/).map(Number); let above = 1e9;
  [...f.log.matchAll(/voices([^p]*)planets/g)][0][1].trim().split(/\s+/).map((v, k) => v.endsWith("*") && planets[k]).filter(Boolean).sort((p, q) => p - q).forEach((n) => { alpha(g, 0.75, () => line(g, [[x + 6, at(n)], [x + w - 6, at(n)]], S.colour, 2)); if (above - at(n) > 24) { text(g, noteName(440 * 2 ** ((n - 69) / 12)), x + 12, at(n) - 7, 18, S.colour, "left", 700); above = at(n); } });
  const spot = (q, a, r) => { if (q.loud > 0 && q.note > lo - 2 && q.note < hi + 2) alpha(g, a, () => circle(g, x + 16 + q.side * (w - 32), at(q.note), r, C.text)); };
  for (let k = 5; k > 0; k--) { const old = S.rec.frames[i - k]; if (old && S.tl.beats[old.beat].at >= (S.tl.beats[f.beat].setup ? S.tl.beats[f.beat].at : 0)) swarmOf(old).forEach((q) => spot(q, 0.05 * (6 - k), 1.5 + 3 * q.loud)); }
  tones.forEach((q) => spot(q, 0.35 + 0.65 * Math.min(1, q.loud * 1.6), 1.8 + 9 * q.loud));
};

// The loudness of the last seconds, as bars around a middle line. For showing two sounds next to each other.
function bars(S, g, x, y, w, h, i, sound, col, f, b) {
  rect(g, x, y, w, h, C.dark, 8); const n = 4 * FPS, stop = b.setup ? Math.round(b.at * FPS) : 0, d = (w - 16) / n;
  for (let q = Math.max(stop, i - n + 1); q <= i; q++) { let p = 0; for (let k = 0; k < 1470; k += 2) p = Math.max(p, Math.abs(sound[q * 1470 + k])); const e = Math.min(1, Math.pow(p / 0.6, 0.7)) * (h - 12); rect(g, x + w - 8 - (i - q + 1) * d, y + h / 2 - e / 2, Math.max(1.5, d - 0.6), Math.max(2, e), col, 1); }
}
// side: {kind: "clock", guest: "Drum machine"}: the tempo that Pluto follows, the beat, and both sounds
KIND.clock = (S, g, x, y, w, h, i, f, b) => {
  const m = f.log.match(/clock (\w+) ([\d.]+) bpm at (-?[\d.]+)/), on = m && (m[1] === "jack" || m[1] === "usb"), beat = on ? Math.floor(+m[3] / 4) % 4 : -1, hh = Math.min(100, (h - 206) / 2);
  text(g, on ? Math.round(+m[2]) : m?.[1] === "stopped" ? "STOP" : "\u2013", x, y + 66, 76, on ? C.text : C.amber, "left", 700); text(g, on ? "BPM, followed" : m?.[1] === "stopped" ? "waits for Start" : "no clock", x + w, y + 60, 22, C.soft, "right");
  for (let k = 0; k < 4; k++) rect(g, x + k * w / 4, y + 88, w / 4 - 10, 18, k === beat ? S.colour : C.off, 9);
  [[b.side.guest, S.rec.outside, C.amber], [everything[S.fw]?.title ?? "PLUTO", S.rec.left, S.colour]].forEach(([l, snd, col], k) => { const top = y + 132 + k * (hh + 42); text(g, l, x, top + 18, 18, C.soft, "left", 700); bars(S, g, x, top + 28, w, hh, i, snd, col, f, b); });
};
// side: {kind: "through", guest: "Piano", steps: [[time in the demo, "what the sound goes through"], ...]}
KIND.through = (S, g, x, y, w, h, i, f, b) => {
  const hh = 112, t = f.t - b.talk, now = b.side.steps.findLast(([a]) => t >= a)?.[1] ?? b.side.steps[0][1];
  text(g, `Into AUDIO IN: ${b.side.guest}`, x, y + 20, 19, C.amber, "left", 700); bars(S, g, x, y + 32, w, hh, i, S.rec.outside, C.amber, f, b);
  g.beginPath(); g.moveTo(x + w / 2 - 14, y + 160); g.lineTo(x + w / 2 + 14, y + 160); g.lineTo(x + w / 2, y + 180); g.fillStyle = C.soft; g.fill();
  rect(g, x, y + 192, w, 92, tint(S.colour, 0.25), 12, S.colour, 2); const rows = wrap(g, now, w - 24, 24, 700); if (rows.length > 2) throw new Error("too long: " + now); rows.forEach((r, k) => text(g, r, x + w / 2, y + 246 + (k - (rows.length - 1) / 2) * 30, 24, C.text, "center", 700));
  g.beginPath(); g.moveTo(x + w / 2 - 14, y + 296); g.lineTo(x + w / 2 + 14, y + 296); g.lineTo(x + w / 2, y + 316); g.fillStyle = C.soft; g.fill();
  text(g, "Out of AUDIO OUT", x, y + 346, 19, S.colour, "left", 700); bars(S, g, x, y + 358, w, hh, i, S.rec.left, S.colour, f, b);
};
