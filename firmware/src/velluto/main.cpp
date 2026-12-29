// Pluto Velluto: two layers of three oscillators, ladder filter, ring modulator, ensemble and an age, played over MIDI. Manual: docs/manuals/velluto.md
#include "fastscan.h"
#include "playing.h"
#include "velluto.h"

BIG_MEMORY(velluto::Memory, memory);
static velluto::Instrument inst(&memory);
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
  p.cutoff = clamp(value(SEQ1[0]) + 0.35f * centred(mods[J_MOD1]), 0, 1);
  p.resonance = value(SEQ1[1]);
  p.amount = value(SEQ1[2]);
  p.balance = clamp(value(SEQ1[3]) + 0.5f * centred(mods[J_DIR2]), 0, 1);
  p.attack = value(SEQ2[0]);
  p.decay = value(SEQ2[1]);
  p.sustain = value(SEQ2[2]);
  p.release = value(SEQ2[3]);
  p.wave = clamp(value(K_VOICE1) + 0.5f * centred(mods[J_MOD2]), 0, 1);
  p.detune = value(K_VOICE2);
  p.age = value(K_SCALE);
  p.mode = voiceSwitch(0);            // five voices, unison, two notes
  p.ring = voiceSwitch(1);            // ring modulator: off, soft, wild
  p.ringMore = 0.8f * mods[J_LEVEL2].out;
  if (again(mods[J_STEP2].out)) { p.trigs = p.trigs + 1; restarts++; }
  p.stepping = player.stepping;
  p.bend = player.bend;
  p.vibrato = player.wheel;
  p.pressure = player.channel;
  for (int i = 0; i < velluto::VOICES; i++) p.touch[i] = player.touch[inst.keys.voice[i].note & 127];
  p.swell = player.volume * player.expression * (used(J_LEVEL1) ? mods[J_LEVEL1].out : 1);
  p.time = clamp(value(K_TIME) + 0.3f * centred(mods[J_SHUFFLE]), 0, 1);
  p.intensity = value(K_INTENSITY);
  bool active[4];
  for (int i = 0; i < 4; i++) active[i] = latch[i].update(pads >> i & 1, now);
  p.unison = active[0];
  p.glide = active[1];
  p.fast = active[2];
  p.service = active[3];
  updateVolume();

  uint8_t lit[4];
  for (int i = 0; i < 4; i++) lit[i] = active[i] ? 255 : 0;
  padLeds(lit);
  uint32_t bits = 1u << (p.unison ? (int)velluto::UNISON : p.mode); // SCALE lights: how the voices are shared
  if (p.ring) bits |= 1u << 3;                            // TIME: the ring modulator is on
  for (int i = 0; i < 4; i++) if (inst.voice[i].layer[0].env.level > 0.02f) bits |= 1u << SEQ2_LED[i]; // the voice sounds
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
  Serial.printf("cutoff %.2f resonance %.2f amount %.2f balance %.2f attack %.2f decay %.2f sustain %.2f release %.2f restarts %lu\n", p.cutoff, p.resonance, p.amount, p.balance, p.attack, p.decay,
                p.sustain, p.release, restarts);
  Serial.printf("wave %.2f detune %.2f age %.2f mode %d ring %d extra %.2f vibrato %.2f pressure %.2f swell %.2f bend %.2f time %.2f intensity %.2f effects %d%d%d%d\n", p.wave, p.detune, p.age,
                p.mode, p.ring, p.ringMore, p.vibrato, p.pressure, p.swell, p.bend, p.time, p.intensity, p.unison, p.glide, p.fast, p.service);
  Serial.printf("aged %.2f speed %.2f notes %.2f %.2f %.2f %.2f %.2f touch %.2f %.2f %.2f %.2f %.2f levels %.2f %.2f\n", inst.ageNow, inst.speed, inst.voice[0].note, inst.voice[1].note, inst.voice[2].note,
                inst.voice[3].note, inst.voice[4].note, inst.voice[0].touch, inst.voice[1].touch, inst.voice[2].touch, inst.voice[3].touch, inst.voice[4].touch, inst.voice[0].layer[0].env.level, inst.voice[1].layer[0].env.level);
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
#ifdef HW_OCOTP_MAC0
  inst.build(HW_OCOTP_MAC0); // the serial number of the chip: every Pluto ages in its own way
#endif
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
  serialCommands("VELLUTO", status);
}
