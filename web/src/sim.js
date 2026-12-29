// One simulated Pluto: wraps a firmware compiled to WebAssembly. Used by the audio worklet and by the tests.
export const KNOBS = { A3: 0, A4: 1, A1: 2, A2: 3, CLOCK: 4, SPREAD: 5, VOICE1: 6, B3: 7, B4: 8, B2: 9, B1: 10, VOICE2: 11, WIDTH: 12, SCALE: 13, INTENSITY: 14, TIME: 15, VOLUME: 16 };
export const INPUTS = { SHUFFLE: 0, STEP1: 1, MOD1: 2, LEVEL1: 3, DIR: 4, MOD2: 5, STEP2: 6, LEVEL2: 7 };
export const OUTPUTS = { CHARON: 0, STYX: 1, NIX: 2, KERBEROS: 3, HYDRA: 4, INVERT: 5, THRESHOLD: 6, TOUCH: 7 };
export const LIGHTS = { SCALE1: 0, SCALE2: 1, SCALE3: 2, TIME: 3, KERBEROS: 4, HYDRA: 5, B4: 6, B3: 7, B1: 8, B2: 9, CHARON: 12, STYX: 13, NIX: 14, A1: 24, A2: 25, A3: 26, A4: 27 };
export const BLOCK = 128;

export class Sim {
  constructor(module) {
    const imports = {};
    for (const { module: m, name } of WebAssembly.Module.imports(module)) (imports[m] ??= {})[name] = () => 0;
    this.x = new WebAssembly.Instance(module, imports).exports;
    this.x._initialize?.();
    this.outside = new Map(); // input name -> pulses per second, 0 = held low
    this.samples = 0;
    this.started = false;
    this.want = {}; // knobs travel like under a hand: the firmware sees every position in between
    this.have = {};
    this.eeprom().fill(255);
  }
  bytes(p, n) { return new Uint8Array(this.x.memory.buffer, p, n); }
  eeprom() { return this.bytes(this.x.sim_eeprom(), 4284); }
  eepromWrites() { return this.x.sim_eeprom_writes(); }
  knob(name, v) {
    this.want[name] = Math.round(Math.min(1, Math.max(0, v)) * 1023);
    if (!this.started) this.x.sim_knob(KNOBS[name], this.have[name] = this.want[name]);
  }
  turn() {
    for (const n in this.want) {
      const d = this.want[n] - this.have[n];
      if (d) this.x.sim_knob(KNOBS[n], this.have[n] += Math.max(-16, Math.min(16, d)));
    }
  }
  switch(voice, v) { this.x.sim_switch(voice, v); }
  pad(i, on) { this.x.sim_pad(i, on ? 1 : 0); }
  cables(list) { // [[output, input], ...]
    for (const [name, i] of Object.entries(INPUTS))
      this.x.sim_cables(i, list.reduce((m, [o, n]) => (n === name && o in OUTPUTS ? m | 1 << OUTPUTS[o] : m), 0));
  }
  start(seed = 1) { this.started = true; this.x.sim_start(seed >>> 0); }
  block() { // returns Int16Array: 128 left samples, then 128 right
    let plugged = 0, high = 0;
    for (const [name, hz] of this.outside) {
      const bit = 1 << INPUTS[name], t = (this.samples / 44100) * hz % 1;
      plugged |= bit;
      if (hz && t < 0.3) high |= bit;
    }
    this.x.sim_outside(plugged, high);
    this.turn();
    this.samples += BLOCK;
    return new Int16Array(this.x.memory.buffer, this.x.sim_block(), 2 * BLOCK);
  }
  audioIn(samples) { // for the next blocks: 256 numbers, 128 left and then 128 right, or null for an empty jack
    const p = this.x.sim_audio_in(samples ? 1 : 0);
    if (samples) new Int16Array(this.x.memory.buffer, p, 2 * BLOCK).set(samples);
  }
  lights() { return new Float32Array(this.x.memory.buffer, this.x.sim_lights(), 28); }
  key(c) { this.x.sim_key(c.charCodeAt(0)); }
  midi(status, a = 0, b = 0) { this.x.sim_midi(status, a, b); } // as from a computer
  jack(bytes) { for (const b of bytes) this.x.sim_jack(b); } // MIDI IN jack
  text() { const p = this.x.sim_text(), b = new Uint8Array(this.x.memory.buffer); let s = "", i = p; while (b[i]) s += String.fromCharCode(b[i++]); return s; }
  sent() { const n = this.x.sim_note_bytes(); return this.bytes(this.x.sim_notes(), n).slice(); } // over USB: three bytes for every message, clock included
  notes() { return this.sent().filter((_, i, all) => all[i - i % 3] < 0xf0); }
  jackOut() { const n = this.x.sim_jack_out_bytes(); return this.bytes(this.x.sim_jack_out(), n).slice(); } // MIDI OUT jack
}
