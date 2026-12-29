// Pluto Kometa: two unstable voices that bend each other, played over MIDI. Manual: docs/manuals/kometa.md
#include "fastscan.h"
#include "playing.h"
#include "kometa.h"

BIG_MEMORY(kometa::Memory, memory);
static kometa::Instrument inst(&memory);
static synth::Player player(&inst.keys);

void renderAudio(float *left, float *right, int n) { inst.outside = outside(); inst.render(left, right, n); }

static synth::Latch latch[4];
static synth::Rise nextNote, again, hydra;
static uint32_t restarts = 0;
static float centred(const ModInput &m) { return m.lfo ? 2 * m.out - 1 : m.out; } // a moon swings both ways, a gate goes one way

static void instrument(float dt) {
  uint32_t now = millis();
  readMods(dt);
  moons.tick(dt, value(K_CLOCK), value(K_SPREAD), value(K_WIDTH), 0, cycleGrid());
  readMidi(player, 0, dt);

  bool step = (patched >> J_STEP1 & 1) || mods[J_STEP1].lfo;
  noInterrupts();
  player.setStepping(step);
  if (nextNote(mods[J_STEP1].out) && step) player.step();
  player.idle();
  interrupts();

  auto &p = inst.play;
  p.cutoff = clamp(value(SEQ1[0]) + 0.35f * centred(mods[J_MOD1]), 0, 1);
  p.resonance = value(SEQ1[1]);
  p.amount = value(SEQ1[2]);
  p.drive = value(SEQ1[3]);
  p.attack = value(SEQ2[0]);
  p.decay = value(SEQ2[1]);
  p.sustain = value(SEQ2[2]);
  p.release = value(SEQ2[3]);
  p.shape = clamp(value(K_VOICE1) + 0.45f * centred(mods[J_MOD2]), 0, 1);
  p.detune = value(K_VOICE2);
  p.cross = clamp(value(K_SCALE) + 0.7f * mods[J_LEVEL2].out + 0.6f * player.wheel, 0, 1);
  p.mode = voiceSwitch(0);            // top: low-pass, middle: band-pass, bottom: one of each
  int envelope = voiceSwitch(1);      // top: once, middle: loops, bottom: HYDRA starts it again
  p.loop = envelope == 1;
  bool moon = hydra(moons.value[4]), jack = again(mods[J_STEP2].out);
  if (jack || (moon && envelope == 2)) { p.trigs = p.trigs + 1; restarts++; }
  p.bend = player.bend;
  p.pressure = player.pressure;
  p.balance = centred(mods[J_DIR2]);
  bool swelling = (patched >> J_LEVEL1 & 1) || mods[J_LEVEL1].lfo;
  p.swell = player.volume * player.expression * (swelling ? mods[J_LEVEL1].out : 1);
  p.time = clamp(value(K_TIME) + 0.2f * centred(mods[J_SHUFFLE]), 0, 1);
  p.intensity = value(K_INTENSITY);
  bool active[4];
  for (int i = 0; i < 4; i++) active[i] = latch[i].update(pads >> i & 1, now);
  p.hold = active[0];
  p.scream = active[1];
  p.attackEach = active[2];
  p.drop = active[3];
  p.sixteenth = sixteenth();
  updateVolume();

  uint8_t lit[4];
  for (int i = 0; i < 4; i++) lit[i] = active[i] ? 255 : 0;
  padLeds(lit);
  uint32_t bits = 1u << p.mode;                           // SCALE lights: the filter
  for (int h = 0; h < 2; h++) {
    if (inst.side[h].env.level > 0.02f) bits |= 1u << SEQ2_LED[h];                                // the voice sounds
    if (inst.side[h].env.stage == kometa::Envelope::ATTACK) bits |= 1u << SEQ2_LED[2 + h];        // its envelope rises
  }
  if (p.intensity > 0.4f) bits |= 1u << 3;                // TIME: the delay bends itself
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
  Serial.printf("midi jack %lu usb %lu strays %lu keys %d pedal %d stepping %d steps %lu frames/s %lu scan max %.1f us\n", fromJack, fromUsb, cable.strays, inst.keys.count,
                inst.keys.pedal, player.stepping, player.steps, (uint32_t)((f - lastF) * 1000ull / max(1ul, now - last)), scanMax / 600.0f);
  last = now; lastF = f; scanMax = 0;
  Serial.printf("filter cutoff %.2f resonance %.2f amount %.2f drive %.2f mode %d swell %.2f balance %.2f\n", p.cutoff, p.resonance, p.amount, p.drive, p.mode, p.swell, p.balance);
  Serial.printf("envelope attack %.2f decay %.2f sustain %.2f release %.2f loop %d restarts %lu levels %.2f %.2f\n", p.attack, p.decay, p.sustain, p.release, p.loop, restarts,
                inst.side[0].env.level, inst.side[1].env.level);
  Serial.printf("voice shape %.2f detune %.2f cross %.2f bend %.2f bright %.2f time %.2f intensity %.2f effects %d%d%d%d\n", p.shape, p.detune, p.cross, p.bend, p.pressure, p.time,
                p.intensity, p.hold, p.scream, p.attackEach, p.drop);
  Serial.print("voices");
  for (int i = 0; i < 2; i++) Serial.printf(" %d%s", inst.keys.voice[i].note, inst.keys.voice[i].gate ? "*" : "");
  Serial.print(" moons");
  for (int i = 0; i < 5; i++) Serial.printf(" %.2f", moons.value[i]);
  Serial.print(" cables");
  for (auto &s : finder.source) Serial.printf(" %d", s);
  Serial.println();
  linkStatus();
}

void setup() {
  beginPluto();
  memset(&memory, 0, sizeof memory);
  uint32_t seed = ARM_DWT_CYCCNT | 1;
  moons.rng.s ^= seed;
  streams.rng.s ^= seed * 31;
  inst.rng.s ^= seed * 7;
  Serial8.begin(31250); // MIDI jacks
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
  serialCommands("KOMETA", status);
}
