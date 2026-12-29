// Pluto Prisma: seven oscillators per voice that detune, bloom into chords and morph one by one, played over MIDI. Manual: docs/manuals/prisma.md
#include "fastscan.h"
#include "playing.h"
#include "prisma.h"

BIG_MEMORY(prisma::Memory, memory);
static prisma::Instrument inst(&memory);
static synth::Player player(&inst.keys);

void renderAudio(float *left, float *right, int n) { inst.outside = outside(); inst.render(left, right, n); }

static synth::Latch latch[4];
static synth::Rise nextNote, again;
static uint32_t restarts = 0;
static float centred(const ModInput &m) { return m.lfo ? 2 * m.out - 1 : m.out; } // a moon swings both ways, a gate goes one way
static bool used(int jack) { return (patched >> jack & 1) || mods[jack].lfo; }

static void instrument(float dt) {
  uint32_t now = millis();
  readMods(dt);
  moons.tick(dt, value(K_CLOCK), value(K_SPREAD), value(K_WIDTH), 0, cycleGrid());
  readMidi(player, 0, dt);

  bool step = used(J_STEP1);
  noInterrupts();
  player.setStepping(step);
  if (nextNote(mods[J_STEP1].out) && step) player.step();
  player.idle();
  interrupts();

  auto &p = inst.play;
  p.bloom = clamp(value(SEQ1[0]) + 0.6f * mods[J_LEVEL2].out + player.wheel, 0, 1);
  p.mix = clamp(value(SEQ1[1]) + 0.5f * centred(mods[J_DIR2]), 0, 1);
  p.wave = clamp(value(SEQ1[2]) + 0.5f * centred(mods[J_MOD2]), 0, 1);
  p.prism = value(SEQ1[3]);
  p.attack = value(SEQ2[0]);
  p.release = value(SEQ2[1]);
  p.cutoff = clamp(value(SEQ2[2]) + 0.35f * centred(mods[J_MOD1]), 0, 1);
  p.resonance = value(SEQ2[3]);
  p.fold = value(K_VOICE1);
  p.sync = value(K_VOICE2);
  p.chord = (int)(value(K_SCALE) * (prisma::CHORDS - 0.01f));
  p.row = voiceSwitch(0);             // analog, voices and glass, digital
  p.filter = voiceSwitch(1);          // low-pass, band-pass, high-pass
  if (again(mods[J_STEP2].out)) { p.trigs = p.trigs + 1; restarts++; }
  for (int i = 0; i < 5; i++) p.moon[i] = moons.value[i];
  p.bend = player.bend;
  p.pressure = player.pressure;
  p.swell = player.volume * player.expression * (used(J_LEVEL1) ? mods[J_LEVEL1].out : 1);
  p.time = clamp(value(K_TIME) + 0.2f * centred(mods[J_SHUFFLE]), 0, 1);
  p.intensity = value(K_INTENSITY);
  bool active[4];
  for (int i = 0; i < 4; i++) active[i] = latch[i].update(pads >> i & 1, now);
  p.open = active[0];
  p.rise = active[1];
  p.gate = active[2];
  p.freeze = active[3];
  p.sixteenth = sixteenth();
  updateVolume();

  uint8_t lit[4];
  for (int i = 0; i < 4; i++) lit[i] = active[i] ? 255 : 0;
  padLeds(lit);
  uint32_t bits = 1u << p.row;                            // SCALE lights: the row of waves
  if (inst.bloom > 0.5f) bits |= 1u << 3;                 // TIME: the detune turns into a chord
  for (int i = 0; i < 4; i++) if (inst.voice[i].env > 0.02f) bits |= 1u << SEQ2_LED[i]; // the voice sounds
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
  Serial.printf("bloom %.2f mix %.2f wave %.2f prism %.2f fold %.2f sync %.2f chord %d row %d opened %.2f rise %.2f restarts %lu\n", p.bloom, p.mix, p.wave, p.prism, p.fold, p.sync, p.chord, p.row,
                inst.bloom, inst.rise, restarts);
  Serial.printf("attack %.2f release %.2f cutoff %.2f resonance %.2f filter %d swell %.2f bend %.2f bright %.2f time %.2f intensity %.2f effects %d%d%d%d places %.2f %.2f %.2f\n", p.attack, p.release,
                p.cutoff, p.resonance, p.filter, p.swell, p.bend, p.pressure, p.time, p.intensity, p.open, p.rise, p.gate, p.freeze, inst.voice[0].osc[0].at, inst.voice[0].osc[1].at, inst.voice[0].osc[2].at);
  Serial.print("voices");
  for (int i = 0; i < 5; i++) Serial.printf(" %d%s", inst.keys.voice[i].note, inst.keys.voice[i].gate ? "*" : "");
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
  prisma::build(memory);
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
  serialCommands("PRISMA", status);
}
