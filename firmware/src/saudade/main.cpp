// Pluto Saudade: a five-voice sampler inside a failing tape machine, played over MIDI. Manual: docs/manuals/saudade.md
#include "fastscan.h"
#include "synth.h"
#include "saudade.h"

// The recordings, made by tools/make_bank.py. They stay in the program memory.
#ifdef __wasm__
alignas(4) static const uint8_t saudade_bank[] = {
#embed "bank.bin"
};
#else // the Teensy compiler is too old for #embed; the path is seen from firmware/, where it starts
asm(".pushsection .progmem.saudade_bank,\"a\"\n.global saudade_bank\n.balign 4\nsaudade_bank:\n.incbin \"src/saudade/bank.bin\"\n.popsection\n");
extern "C" const uint8_t saudade_bank[];
#endif

BIG_MEMORY(saudade::Memory, memory);
static saudade::Instrument inst(&memory.tape);
static Space space(&memory.space);
static synth::Player player(&inst.keys);

void renderAudio(float *left, float *right, int n) {
  inst.render(left, right, n);
  space.render(left, right, n);
}

// ---------------------------------------------------------------- MIDI
static const uint8_t CC_KNOB[16] = {K_CLOCK, K_SPREAD, K_WIDTH, 2, 3, 0, 1, K_VOICE1, 10, 9, 7, 8, K_VOICE2, K_INTENSITY, K_TIME, K_SCALE}; // CC 102-117, as the stock firmware sends them
static synth::Control control[16];
static float value(int k) { return control[k].get(knob[k]); }
static midi::Parser cable;
static uint32_t fromJack = 0, fromUsb = 0;

static void take(const midi::Message &m) {
  noInterrupts(); // the audio reads the voices
  player.take(m);
  interrupts();
  if (player.cc >= 102 && player.cc <= 117) { int k = CC_KNOB[player.cc - 102]; control[k].set(player.ccValue / 127.0f, knob[k]); }
  if (player.program >= 0) control[K_SCALE].set((player.program % 12 + 0.5f) / 12, knob[K_SCALE]);
  player.cc = player.program = -1;
}
static void readMidi() {
  midi::Message m;
  while (Serial8.available()) if (cable.feed(Serial8.read(), m)) { fromJack++; take(m); }
  while (usbMIDI.read()) {
    m.type = usbMIDI.getType();
    m.channel = usbMIDI.getChannel() - 1;
    m.a = usbMIDI.getData1();
    m.b = usbMIDI.getData2();
    if (m.type < 0x80 || m.type >= 0xF0) continue;
    if (m.type == midi::ON && !m.b) m.type = midi::OFF;
    fromUsb++;
    take(m);
  }
}

// ---------------------------------------------------------------- instrument
static synth::Latch latch[4];
static synth::Steps soundStep, machineStep;
static synth::Rise nextNote, snag;
static float centred(const ModInput &m) { return m.lfo ? 2 * m.out - 1 : m.out; } // a moon swings both ways, a gate goes one way

static void instrument(float dt) {
  uint32_t now = millis();
  readMods(dt);
  moons.tick(dt, value(K_CLOCK), value(K_SPREAD), value(K_WIDTH), 0);
  readMidi();

  bool step = (patched >> J_STEP1 & 1) || mods[J_STEP1].lfo;
  noInterrupts();
  player.setStepping(step);
  if (nextNote(mods[J_STEP1].out) && step) player.step();
  player.idle();
  interrupts();

  auto &p = inst.play;
  auto &k = inst.knobs;
  static const int OCTAVE[3] = {12, 0, -12}; // switch: top, middle, bottom
  p.sound = soundStep.get(value(K_SCALE), 12);
  p.attack = value(SEQ1[0]);
  p.release = value(SEQ1[1]);
  p.dark = value(SEQ1[2]) * (1 - 0.8f * mods[J_MOD1].out);
  p.weight = value(SEQ1[3]);
  p.company = value(K_VOICE1);
  p.octave = OCTAVE[voiceSwitch(0)];
  p.bend = player.bend;
  p.bright = player.pressure;
  bool swelling = (patched >> J_LEVEL1 & 1) || mods[J_LEVEL1].lfo;
  inst.swell = player.volume * player.expression * (swelling ? mods[J_LEVEL1].out : 1);
  k.wow = clamp(value(SEQ2[0]) + 0.6f * mods[J_MOD2].out + 0.6f * player.wheel, 0, 1);
  k.flutter = value(SEQ2[1]);
  k.saturate = value(SEQ2[2]);
  k.failure = clamp(value(SEQ2[3]) + 0.8f * mods[J_LEVEL2].out, 0, 1);
  k.machine = machineStep.get(value(K_VOICE2), 12);
  k.noise = 2 - voiceSwitch(1); // top: heavy
  k.sag = 0.6f * mods[J_SHUFFLE].out;
  k.drift = centred(mods[J_DIR2]);
  if (snag(mods[J_STEP2].out)) k.snags = k.snags + 1;
  bool active[4];
  for (int i = 0; i < 4; i++) active[i] = latch[i].update(pads >> i & 1, now);
  k.stop = active[0];
  k.fail = active[1];
  k.freeze = active[2];
  k.half = active[3];
  space.time = value(K_TIME);
  space.intensity = value(K_INTENSITY);
  updateVolume();

  uint8_t lit[4];
  for (int i = 0; i < 4; i++) lit[i] = active[i] ? 255 : 0;
  padLeds(lit);
  uint32_t bits = (p.sound + 1) & 7;
  for (int i = 0; i < 4; i++) if (inst.keys.voice[i].gate) bits |= 1u << SEQ2_LED[i]; // the first four voices
  if (value(K_TIME) < 0.48f) bits |= 1u << 3;
  bool held = inst.keys.count > 0;
  if (!held) bits |= 1u << 21;                            // STEP INVERT: nobody plays
  if (inst.keys.lastVelocity >= 90) bits |= 1u << 22;     // THRESHOLD: the last note was a hard one
  if (held) bits |= 1u << 23;                             // TOUCH: a key is held
  panelBits = bits;
  dacOut(0, (int)(moons.value[0] * 4095));
  dacOut(1, (int)(moons.value[1] * 4095));
}

static void status() {
  static uint32_t last = 0, lastF = 0;
  uint32_t now = millis(), f = frames;
  auto &p = inst.play;
  auto &k = inst.knobs;
  Serial.printf("midi jack %lu usb %lu strays %lu keys %d pedal %d stepping %d steps %lu frames/s %lu scan max %.1f us\n", fromJack, fromUsb, cable.strays, inst.keys.count,
                inst.keys.pedal, player.stepping, player.steps, (uint32_t)((f - lastF) * 1000ull / max(1ul, now - last)), scanMax / 600.0f);
  last = now; lastF = f; scanMax = 0;
  Serial.printf("sound %d attack %.2f release %.2f dark %.2f weight %.2f company %.2f octave %.0f bend %.2f bright %.2f swell %.2f\n", p.sound + 1, p.attack, p.release, p.dark,
                p.weight, p.company, p.octave, p.bend, p.bright, inst.swell);
  Serial.printf("tape wow %.2f flutter %.2f saturate %.2f failure %.2f machine %d noise %d sag %.2f drift %.2f snags %lu effects %d%d%d%d speed %.3f\n", k.wow, k.flutter, k.saturate,
                k.failure, k.machine + 1, k.noise, k.sag, k.drift, k.snags, k.stop, k.fail, k.freeze, k.half, inst.tape.speed);
  Serial.print("voices");
  for (auto &v : inst.keys.voice) Serial.printf(" %d%s", v.note, v.gate ? "*" : "");
  Serial.print(" moons");
  for (int i = 0; i < 5; i++) Serial.printf(" %.2f", moons.value[i]);
  Serial.print(" cables");
  for (auto &s : finder.source) Serial.printf(" %d", s);
  Serial.println();
}

void setup() {
  beginPluto();
  memset(&memory, 0, sizeof memory);
  uint32_t seed = ARM_DWT_CYCCNT | 1;
  moons.rng.s ^= seed;
  streams.rng.s ^= seed * 31;
  inst.tape.rng.s ^= seed * 7;
  inst.bank.data = saudade_bank;
  Serial8.begin(31250); // MIDI IN jack
  beginAudio();
  scanTimer.begin(scanTick, 31.25f);
}

void loop() {
  static uint32_t last = micros(), pass = 0;
  uint32_t now = micros();
  if (now - last < 500) return;
  scanPad(pass++ & 3);
  instrument((now - last) * 1e-6f);
  last = now;
  serialCommands("SAUDADE", status);
}
