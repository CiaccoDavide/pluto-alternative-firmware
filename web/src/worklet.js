// Runs the firmware on the audio thread. build.mjs puts sim.js in front of this file.
class PlutoProcessor extends AudioWorkletProcessor {
  constructor({ processorOptions: { module, state, eeprom, seed } }) {
    super();
    this.sim = new Sim(module);
    if (eeprom?.length === 4284) this.sim.eeprom().set(eeprom);
    this.apply(state);
    this.sim.start(seed);
    this.ratio = 44100 / sampleRate; // 1 when the browser gives the rate asked for
    this.block = new Int16Array(256);
    this.at = BLOCK; // read position in the block
    this.prev = [0, 0];
    this.writes = this.sim.eepromWrites();
    this.calls = this.busy = 0;
    this.port.onmessage = ({ data }) => (data === "stop" ? (this.stopped = true) : this.apply(data));
  }
  apply({ knobs, switches, cables, pads, clock, midi, audio, audioLevel }) {
    if (audio !== undefined) { this.audio = audio; this.audioAt = 0; if (!audio) this.sim.audioIn(null); } // what plays into AUDIO IN, round and round
    if (audioLevel !== undefined) this.audioLevel = audioLevel;
    if (midi) this.sim.midi(...midi);
    for (const k in knobs) this.sim.knob(k, knobs[k]);
    switches?.forEach((v, i) => this.sim.switch(i, v));
    pads?.forEach((v, i) => this.sim.pad(i, v));
    if (cables) { this.sim.cables(cables); this.wires = cables; }
    if (clock !== undefined) this.hz = clock;
    this.sim.outside = new Map((this.wires ?? []).filter(([o]) => o === "EXT").map(([, i]) => [i, this.hz ?? 0]));
  }
  feed() {
    const { l, r } = this.audio, x = this.heard ??= new Int16Array(2 * BLOCK), g = 32767 * (this.audioLevel ?? 0.6);
    for (let i = 0; i < BLOCK; i++) {
      x[i] = Math.max(-1, Math.min(1, l[this.audioAt])) * g; x[BLOCK + i] = Math.max(-1, Math.min(1, r[this.audioAt])) * g;
      if (++this.audioAt >= l.length) this.audioAt = 0;
    }
    this.sim.audioIn(x);
  }
  process(_, [out]) {
    if (this.stopped) return false;
    const t = Date.now(), [l, r = l] = out;
    for (let i = 0; i < l.length; i++) {
      while (this.at >= BLOCK) {
        this.prev = [this.block[BLOCK - 1], this.block[2 * BLOCK - 1]];
        if (this.audio) this.feed();
        this.block = this.sim.block().slice();
        this.at -= BLOCK;
      }
      const k = Math.floor(this.at), f = this.at - k;
      const v = (c) => { const a = k ? this.block[c * BLOCK + k - 1] : this.prev[c]; return (a + (this.block[c * BLOCK + k] - a) * f) / 32768; };
      if (this.ratio === 1) { l[i] = this.block[k] / 32768; r[i] = this.block[BLOCK + k] / 32768; } else { l[i] = v(0); r[i] = v(1); }
      this.at += this.ratio;
    }
    this.busy += Date.now() - t;
    if (++this.calls % 6 === 0) this.port.postMessage({ lights: this.sim.lights().slice() });
    if (this.calls % 344 === 0) {
      const w = this.sim.eepromWrites();
      this.port.postMessage({ load: this.busy / 1000, eeprom: w !== this.writes ? this.sim.eeprom().slice() : undefined });
      this.writes = w;
      this.busy = 0;
    }
    return true;
  }
}
registerProcessor("pluto", PlutoProcessor);
