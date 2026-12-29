// The MIDI side of the synth pages: an on-screen keyboard, the computer's keys, and MIDI keyboards connected to the computer.
const LOW = 48, COUNT = 37, CODES = ["KeyA", "KeyW", "KeyS", "KeyE", "KeyD", "KeyF", "KeyT", "KeyG", "KeyY", "KeyH", "KeyU", "KeyJ", "KeyK", "KeyO", "KeyL"];
const NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"], black = (n) => [1, 3, 6, 8, 10].includes(n % 12);
export const noteName = (n) => `${NAMES[n % 12]}${Math.floor(n / 12) - 1}`;
export const useful = ([s]) => (s >= 0x80 && s < 0xf0) || [0xf2, 0xf8, 0xfa, 0xfb, 0xfc].includes(s); // notes, controls and the clock

export class Keys {
  constructor(root, { send, info }) {
    Object.assign(this, { root, send, info, down: new Map(), shift: 0, access: null, cc: {} }); // down: who holds it -> note
    const whites = Array.from({ length: COUNT }, (_, i) => LOW + i).filter((n) => !black(n)).length;
    let w = 0;
    this.keys = Array.from({ length: COUNT }, (_, i) => {
      const n = LOW + i, e = document.createElement("div");
      e.className = black(n) ? "black" : "white"; e.dataset.key = i;
      e.style.width = `${(black(n) ? 0.62 : 1) * 100 / whites}%`; e.style.left = `${(black(n) ? w - 0.31 : w++) * 100 / whites}%`;
      return e;
    });
    root.replaceChildren(...this.keys); this.label();
    root.addEventListener("pointerdown", (e) => { e.preventDefault(); root.setPointerCapture(e.pointerId); this.touch(e); });
    root.addEventListener("pointermove", (e) => { if (this.down.has(e.pointerId)) this.touch(e); });
    for (const t of ["pointerup", "pointercancel"]) root.addEventListener(t, (e) => this.off(e.pointerId));
    addEventListener("keydown", (e) => {
      if (e.repeat || e.target.matches?.("input:not([type=range],[type=checkbox]),select,textarea") || document.querySelector("dialog[open]") || e.metaKey || e.ctrlKey || e.altKey) return;
      const i = CODES.indexOf(e.code);
      if (i >= 0) this.on(e.code, LOW + i + this.shift, 90);
      if (e.code === "KeyZ" || e.code === "KeyX") this.octave(e.code === "KeyZ" ? -1 : 1);
    });
    addEventListener("keyup", (e) => this.off(e.code));
    addEventListener("blur", () => this.release());
  }
  touch(e) {
    const key = document.elementFromPoint(e.clientX, e.clientY)?.dataset?.key;
    if (key === undefined) return;
    const n = LOW + +key + this.shift, r = this.keys[key].getBoundingClientRect();
    if (this.down.get(e.pointerId) !== n) this.on(e.pointerId, n, Math.round(45 + 75 * Math.min(1, Math.max(0, (e.clientY - r.top) / r.height)))); // lower on the key = harder
  }
  on(who, n, velocity) { this.off(who); if (n < 0 || n > 127) return; this.down.set(who, n); this.send([0x90, n, velocity]); this.draw(); }
  off(who) { const n = this.down.get(who); if (n === undefined) return; this.down.delete(who); if (![...this.down.values()].includes(n)) this.send([0x80, n, 0]); this.draw(); }
  release() { for (const who of [...this.down.keys()]) if (!String(who).startsWith("midi")) this.off(who); } // a MIDI keyboard plays on in the background
  octave(d) { const s = Math.min(36, Math.max(-36, this.shift + 12 * d)); if (s === this.shift) return; this.shift = s; this.label(); this.draw(); this.info("Keyboard.", `Lowest key: ${noteName(LOW + s)}`); }
  label() { this.keys.forEach((e, i) => { e.textContent = (LOW + i) % 12 ? "" : noteName(LOW + i + this.shift); }); }
  draw() { const held = new Set(this.down.values()); this.keys.forEach((e, i) => e.classList.toggle("on", held.has(LOW + i + this.shift))); }
  control(n, v) { this.cc[n] = v; this.send(n === "pressure" ? [0xd0, v, 0] : [0xb0, n, v]); }
  sync() { for (const n in this.cc) if (this.cc[n]) this.control(n === "pressure" ? n : +n, this.cc[n]); } // Pluto was switched on again
  receive(bytes) { // from a MIDI keyboard
    if (!useful(bytes)) return;
    const [s, a = 0, b = 0] = bytes, kind = s < 0xf0 ? s & 0xf0 : s, who = `midi ${s & 15} ${a}`;
    if (kind === 0x90 && b) { this.down.set(who, a); this.draw(); } else if (kind === 0x80 || kind === 0x90) { this.down.delete(who); this.draw(); }
    this.send([s, a, b]);
  }
  async connect() { // resolves to the names of the connected keyboards
    this.access ??= await navigator.requestMIDIAccess();
    const attach = () => { const list = [...this.access.inputs.values()]; for (const i of list) i.onmidimessage = (e) => this.receive(e.data); return list.map((i) => i.name); };
    this.access.onstatechange = attach;
    return attach();
  }
}
