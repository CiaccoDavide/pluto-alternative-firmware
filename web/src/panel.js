// The interactive panel. Layout and labels come from panel.json, the same data as the pictures in the manuals.
import { LIGHTS } from "./sim.js";
const NS = "http://www.w3.org/2000/svg", W = 118, H = 112, M = 24, TOP = 58;
const KNOB = { o: "#ff9f43", m: "#f0509f", c: "#3fb8e8", g: "#3fc380", s: "#a5adc0" };
const WIRES = ["#ffc857", "#5ad1c8", "#ff7b72", "#b794f6", "#8bd450", "#6ea8ff"];
const SWITCHES = { VOICE1: 0, VOICE2: 1 };
export const SOUNDS = { plus: [["classic", "FM", "pluck"], ["classic", "FM", "pluck"]], drone: [["warm", "FM", "choir"], ["warm", "FM", "choir"]], techno: [["saw", "square", "distorted sub"], ["909 kit", "808 kit", "industrial kit"]], turing: [["classic", "FM", "pluck"], ["classic", "FM", "pluck"]],
  saudade: [["octave up", "as played", "octave down"], ["heavy tape noise", "mild tape noise", "no tape noise"]], kometa: [["low-pass", "band-pass", "one of each"], ["envelope once", "envelope loops", "HYDRA restarts the envelope"]],
  marea: [["string", "glass", "metal"], ["loop forwards", "loop backwards", "loop at half speed"]], prisma: [["analog waves", "voices and glass", "digital waves"], ["low-pass", "band-pass", "high-pass"]],
  velluto: [["five voices", "unison", "two notes"], ["ring modulator off", "soft ring modulator", "wild ring modulator"]], orbita: [["round orbits", "elliptic orbits", "chaotic orbits"], ["shared equally", "most to the newest key", "most to the lowest key"]] };

const el = (tag, attrs = {}, ...kids) => { const e = document.createElementNS(NS, tag); for (const k in attrs) e.setAttribute(k, attrs[k]); e.append(...kids); return e; };
export function clock(v) { // 0..1 -> "10 o'clock", as in the manuals
  if (v < 0.02) return "fully left";
  if (v > 0.98) return "fully right";
  const h = Math.round((v * 270 - 135) / 30);
  return h === 0 ? "noon" : `${h < 0 ? 12 + h : h} o'clock`;
}

export class Panel {
  // data: controls, and the title, colour and labels of the firmware. on: { change(state part), info(title, text) }
  constructor(root, data, fw, state, on) {
    Object.assign(this, { root, fw, state, on, controls: data.controls, labels: data.labels, plain: Object.fromEntries(Object.entries(data.labels).map(([k, v]) => [k, v.replace("|", k[0] === "P" && fw === "drone" ? ", " : " ")])), items: {}, lamps: {}, held: new Map(), pick: null });
    const w = 2 * M + 9 * W, h = TOP + 4 * H + M;
    this.svg = el("svg", { viewBox: `0 0 ${w} ${h}`, class: "panel", role: "group", "aria-label": `${data.title} panel` });
    this.svg.append(el("rect", { width: w, height: h, rx: 14, fill: "#151821" }), el("rect", { x: M, y: 20, width: 6, height: 24, rx: 3, fill: data.colour }), this.text(M + 16, 39, data.title, 20, "#f2f4fa", "start", 700));
    this.ring(w - M - 180, 33, false); this.svg.append(this.text(w - M - 166, 38, "input", 12, "#99a1b8", "start"));
    this.ring(w - M - 98, 33, true); this.svg.append(this.text(w - M - 84, 38, "output", 12, "#99a1b8", "start"));
    this.addJack("EXT", M + 5 * W, 30, { kind: "out", name: "OUTSIDE CLOCK" }, 0.8);
    this.svg.append(this.text(M + 5 * W - 24, 34, "OUTSIDE CLOCK", 10, "#ffc857", "end"));
    for (const [id, c] of Object.entries(this.controls)) this.cell(id, c);
    this.wires = el("g", { "pointer-events": "none" }); this.loose = el("path", { fill: "none", stroke: "#fff", "stroke-width": 4, "stroke-dasharray": "2 8", "stroke-linecap": "round", "pointer-events": "none" });
    this.svg.append(this.wires, this.loose);
    root.replaceChildren(this.svg);
    this.svg.addEventListener("pointermove", (e) => this.drag(e));
    for (const t of ["pointerup", "pointercancel"]) this.svg.addEventListener(t, (e) => this.drop(e));
    addEventListener("keydown", (e) => this.key(e, true)); addEventListener("keyup", (e) => this.key(e, false));
    addEventListener("blur", () => { for (let i = 0; i < 4; i++) this.press(i, false); });
    this.refresh();
  }
  text(x, y, s, size, fill, anchor = "middle", weight = 400) { return el("text", { x, y, "font-size": size, fill, "text-anchor": anchor, "font-weight": weight }, s); }
  ring(x, y, out) { this.svg.append(el("circle", { cx: x, cy: y, r: out ? 7 : 7, fill: "#05060a", stroke: out ? "#596079" : "#f2f4fa", "stroke-width": out ? 5 : 2.5 })); }
  about(id) {
    const c = id === "EXT" ? { name: "OUTSIDE CLOCK", kind: "out" } : this.controls[id], s = this.state;
    let t = id === "EXT" ? "clock pulses from other gear; set the speed below" : this.plain[id];
    if (c.kind[0] === "k") t += ` · ${clock(s.knobs[id])}`;
    if (c.kind === "in" && s.cables.some(([, i]) => i === id)) t += " · click to unplug";
    else if (c.kind === "in") t += this.pick ? " · click to connect" : " · input: drag a cable here from an output";
    if (c.kind === "out") t += this.pick === id ? " · now click an input" : " · output: drag to an input, or click both";
    this.on.info(c.name, t);
  }
  watch(g, id) { g.addEventListener("pointerenter", () => this.about(id)); g.addEventListener("focus", () => this.about(id)); }
  cell(id, c) {
    const x = M + c.col * W, y = TOP + c.row * H, cx = x + W / 2, cy = y + 38;
    this.svg.append(el("rect", { x: x + 2, y: y + 2, width: W - 4, height: H - 4, rx: 8, fill: "#1d2130" }), this.text(cx, y + 78, c.name, 9.5, "#99a1b8"));
    this.labels[id].split("|").forEach((l, i) => this.svg.append(this.text(cx, y + 91 + 13 * i, l, 11.5, "#f2f4fa", "middle", 700)));
    const lamp = (key, ly) => { const e = el("circle", { cx: x + 14, cy: ly, r: 4.5, fill: "#ffe066", opacity: 0 }); this.svg.append(el("circle", { cx: x + 14, cy: ly, r: 5, fill: "#0c0e14", stroke: "#343a4f" }), e); this.lamps[key] = e; };
    if (id in LIGHTS) lamp(id, y + 14);
    if (id === "SCALE") [1, 2, 3].forEach((n) => lamp(`SCALE${n}`, y + 1 + 13 * n));
    if (c.kind[0] === "k") this.addKnob(id, cx, cy, c);
    else if (c.kind === "pad") this.addPad(+id[1] - 1, cx, cy, c);
    else this.addJack(id, cx, cy, c);
    if (id in SWITCHES) this.addSwitch(SWITCHES[id], x + 9, y + 18);
  }
  addKnob(id, x, y, c) {
    const hand = el("line", { x1: x, y1: y - 5, x2: x, y2: y - 19, stroke: "#f2f4fa", "stroke-width": 4, "stroke-linecap": "round" });
    const g = el("g", { class: "ctl knob", tabindex: 0, role: "slider", "aria-label": `${c.name}: ${this.plain[id]}`, "aria-valuemin": 0, "aria-valuemax": 100 },
      el("circle", { cx: x, cy: y, r: 30, fill: "transparent" }), el("circle", { cx: x, cy: y, r: 23, fill: "#0c0e14", stroke: KNOB[c.kind[1]], "stroke-width": 6 }), hand);
    this.items[id] = { g, x, y, draw: () => { const v = this.state.knobs[id]; hand.setAttribute("transform", `rotate(${v * 270 - 135} ${x} ${y})`); g.setAttribute("aria-valuenow", Math.round(v * 100)); g.setAttribute("aria-valuetext", clock(v)); } };
    const set = (v) => { this.state.knobs[id] = Math.min(1, Math.max(0, v)); this.items[id].draw(); this.on.change({ knobs: { [id]: this.state.knobs[id] } }); this.about(id); };
    g.addEventListener("pointerdown", (e) => { g.setPointerCapture(e.pointerId); this.held.set(e.pointerId, { y: e.clientY, x: e.clientX, v: this.state.knobs[id], set }); e.preventDefault(); g.focus({ preventScroll: true }); });
    g.addEventListener("dblclick", () => set(0.5));
    g.addEventListener("wheel", (e) => { e.preventDefault(); set(this.state.knobs[id] - Math.sign(e.deltaY) * (e.shiftKey ? 0.004 : 0.02)); }, { passive: false });
    g.addEventListener("keydown", (e) => {
      const v = this.state.knobs[id], s = e.shiftKey ? 0.004 : 0.02, k = { ArrowUp: v + s, ArrowRight: v + s, ArrowDown: v - s, ArrowLeft: v - s, PageUp: v + 0.1, PageDown: v - 0.1, Home: 0, End: 1, Enter: 0.5 }[e.key];
      if (k !== undefined) { e.preventDefault(); set(k); }
    });
    this.watch(g, id); this.svg.append(g);
  }
  addSwitch(n, x, y) {
    const names = SOUNDS[this.fw][n], dot = el("circle", { cx: x + 7, cy: y + 7, r: 5.5, fill: "#f2f4fa" });
    const g = el("g", { class: "ctl", tabindex: 0, role: "button" }, el("rect", { x: x - 6, y: y - 8, width: 24, height: 56, fill: "transparent" }), el("rect", { x, y, width: 14, height: 40, rx: 7, fill: "#0c0e14", stroke: "#6b738c" }), dot);
    const info = () => this.on.info(`VOICE ${n + 1} SWITCH`, `${names[this.state.switches[n]]} · click to change (${names.join(", ")})`);
    const next = () => { this.state.switches[n] = (this.state.switches[n] + 1) % 3; this.items[`S${n}`].draw(); this.on.change({ switches: this.state.switches }); info(); };
    this.items[`S${n}`] = { g, draw: () => { dot.setAttribute("cy", y + 7 + 13 * this.state.switches[n]); g.setAttribute("aria-label", `Voice ${n + 1} switch: ${names[this.state.switches[n]]}`); } };
    g.addEventListener("click", next);
    g.addEventListener("keydown", (e) => { if (e.key === "Enter" || e.key === " ") { e.preventDefault(); next(); } });
    g.addEventListener("pointerenter", info); g.addEventListener("focus", info); this.svg.append(g);
  }
  addPad(i, x, y, c) {
    const face = el("rect", { x: x - 30, y: y - 26, width: 60, height: 52, rx: 12, fill: "#2b3044", stroke: "#343a4f" });
    const g = el("g", { class: "ctl pad", tabindex: 0, role: "button", "aria-label": `Pad ${i + 1}, key ${i + 1}: ${this.plain[`P${i + 1}`]}`, "aria-pressed": false }, face, this.text(x, y + 6, String(i + 1), 17, "#99a1b8", "middle", 700));
    this.items[`P${i + 1}`] = { g, draw: () => { const on = this.state.pads[i]; face.setAttribute("fill", on ? "#ffc857" : "#2b3044"); g.setAttribute("aria-pressed", !!on); } };
    g.addEventListener("pointerdown", (e) => { g.setPointerCapture(e.pointerId); this.held.set(e.pointerId, { pad: i }); this.press(i, true); e.preventDefault(); });
    this.watch(g, `P${i + 1}`); this.svg.append(g);
  }
  addJack(id, x, y, c, scale = 1) {
    const out = c.kind === "out";
    const g = el("g", { class: "ctl jack", tabindex: 0, role: "button", "data-jack": id }, el("circle", { cx: x, cy: y, r: 28 * scale, fill: "transparent" }),
      el("circle", { class: "rim", cx: x, cy: y, r: 18 * scale, fill: out ? "#596079" : "#0c0e14", stroke: out ? (id === "EXT" ? "#ffc857" : "#596079") : "#f2f4fa", "stroke-width": 3 }), el("circle", { cx: x, cy: y, r: 8 * scale, fill: "#05060a" }));
    this.items[id] = { g, x, y, draw: () => { const to = this.state.cables.filter(([o, i]) => o === id || i === id).map(([o, i]) => this.controls[o === id ? i : o]?.name ?? "OUTSIDE CLOCK"); g.setAttribute("aria-label", `${c.name}, ${out ? "output" : "input"}${to.length ? `, connected to ${to.join(" and ")}` : ""}`); g.classList.toggle("picked", this.pick === id); } };
    g.addEventListener("pointerdown", (e) => { this.held.set(e.pointerId, { jack: id, x: e.clientX, y: e.clientY }); this.svg.setPointerCapture(e.pointerId); e.preventDefault(); g.focus({ preventScroll: true }); });
    g.addEventListener("keydown", (e) => { if (e.key === "Enter" || e.key === " ") { e.preventDefault(); this.tapJack(id); } });
    this.watch(g, id); this.svg.append(g);
  }
  kind(id) { return id === "EXT" ? "out" : this.controls[id].kind; }
  tapJack(id) {
    if (this.kind(id) === "out") this.pick = this.pick === id ? null : id;
    else if (this.pick) { this.connect(this.pick, id); this.pick = null; }
    else if (this.state.cables.some(([, i]) => i === id)) this.setCables(this.state.cables.filter(([, i]) => i !== id));
    this.refresh(); this.about(id);
  }
  connect(o, i) { this.setCables([...this.state.cables.filter(([, n]) => n !== i), [o, i]]); }
  setCables(c) { this.state.cables = c; this.refresh(); this.on.change({ cables: c }); }
  press(i, on) { if (!!this.state.pads[i] === on) return; this.state.pads[i] = on; this.items[`P${i + 1}`].draw(); this.on.change({ pads: this.state.pads }); }
  point(e) { return new DOMPoint(e.clientX, e.clientY).matrixTransform(this.svg.getScreenCTM().inverse()); }
  drag(e) {
    const h = this.held.get(e.pointerId);
    if (!h) return;
    if (h.set) h.set(h.v + (h.y - e.clientY + (e.clientX - h.x)) / (e.shiftKey ? 1000 : 200));
    if (h.jack && this.kind(h.jack) === "out" && (h.moved ||= Math.hypot(e.clientX - h.x, e.clientY - h.y) > 8)) {
      const p = this.point(e), a = this.items[h.jack];
      this.loose.setAttribute("d", `M${a.x} ${a.y}Q${(a.x + p.x) / 2} ${Math.max(a.y, p.y) + 40} ${p.x} ${p.y}`);
    }
  }
  drop(e) {
    const h = this.held.get(e.pointerId);
    if (!h) return;
    this.held.delete(e.pointerId);
    if (h.pad !== undefined) this.press(h.pad, false);
    if (!h.jack) return;
    this.loose.removeAttribute("d");
    if (e.type === "pointercancel") return;
    if (!h.moved) return this.tapJack(h.jack);
    const p = this.point(e), near = Object.keys(this.items).find((id) => this.controls[id]?.kind === "in" && Math.hypot(this.items[id].x - p.x, this.items[id].y - p.y) < 36);
    if (near) { this.pick = null; this.connect(h.jack, near); this.about(near); }
  }
  key(e, down) {
    if (e.target.matches?.("input,select,textarea") || document.querySelector("dialog[open]") || e.metaKey || e.ctrlKey || e.altKey) return;
    if (down && e.key === "Escape") { this.pick = null; this.refresh(); }
    const pad = e.code.match(/^(?:Digit|Numpad)([1-4])$/)?.[1] ?? ((e.key === " " || e.key === "Enter") && document.activeElement?.classList.contains("pad") ? document.activeElement.getAttribute("aria-label")[4] : null);
    if (pad) { e.preventDefault(); if (!e.repeat) this.press(pad - 1, down); }
  }
  refresh() {
    for (const i of Object.values(this.items)) i.draw();
    this.wires.replaceChildren(...this.state.cables.flatMap(([o, i], n) => {
      const a = this.items[o], b = this.items[i], dx = b.x - a.x, sag = 34 + Math.abs(dx) * 0.1, colour = WIRES[n % WIRES.length];
      const d = Math.abs(dx) < 30 ? `M${a.x} ${a.y}C${a.x + 66} ${a.y + 20} ${b.x + 66} ${b.y - 20} ${b.x} ${b.y}` : `M${a.x} ${a.y}C${a.x + dx * 0.15} ${a.y + sag} ${b.x - dx * 0.15} ${b.y + sag * (b.y > a.y ? 0.6 : 1)} ${b.x} ${b.y}`;
      return [el("path", { d, fill: "none", stroke: "#151821", "stroke-width": 9, "stroke-linecap": "round" }), el("path", { d, fill: "none", stroke: colour, "stroke-width": 5, "stroke-linecap": "round", opacity: 0.92 }),
        ...[a, b].flatMap((p) => [el("circle", { cx: p.x, cy: p.y, r: 10, fill: colour, stroke: "#151821", "stroke-width": 2 }), el("circle", { cx: p.x, cy: p.y, r: 3.5, fill: "#151821" })])];
    }));
  }
  lights(v) { for (const k in this.lamps) this.lamps[k].setAttribute("opacity", v ? Math.sqrt(v[LIGHTS[k]]).toFixed(2) : 0); }
}
