// Pluto Marea: strings, glass and metal that fall into a slowly fading loop, played over MIDI. Manual: docs/manuals/marea.md
#include "fastscan.h"
#include "playing.h"
#include "marea.h"

BIG_MEMORY(marea::Memory, memory);
static marea::Instrument inst(&memory);
static synth::Player player(&inst.keys);

void renderAudio(float *left, float *right, int n) { inst.outside = outside(); inst.render(left, right, n); }

static synth::Latch latch[4];
static synth::Rise nextNote, again;
static uint32_t strikes = 0;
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
  p.structure = clamp(value(SEQ1[0]) + 0.4f * centred(mods[J_MOD2]), 0, 1);
  p.bright = clamp(value(SEQ1[1]) + 0.4f * centred(mods[J_MOD1]), 0, 1);
  p.damping = value(SEQ1[2]);
  p.position = value(SEQ1[3]);
  p.length = value(SEQ2[0]);
  p.fading = value(SEQ2[1]);
  p.blur = value(SEQ2[2]);
  p.drift = value(SEQ2[3]);
  p.bow = clamp(value(K_VOICE1) + player.wheel, 0, 1);
  p.sympathy = value(K_VOICE2);
  p.tuning = (int)(value(K_SCALE) * 5.99f);
  p.body = voiceSwitch(0);            // string, glass, metal
  p.direction = voiceSwitch(1);       // the loop: forwards, backwards, half speed
  if (again(mods[J_STEP2].out)) { p.strikes = p.strikes + 1; strikes++; }
  p.bend = player.bend;
  p.pressure = player.pressure;
  p.swell = player.volume * player.expression * (used(J_LEVEL1) ? mods[J_LEVEL1].out : 1);
  p.send = used(J_LEVEL2) ? mods[J_LEVEL2].out : 0.7f; // how much falls into the loop
  p.balance = centred(mods[J_DIR2]);                   // the notes or the loop
  p.warp = 5 * centred(mods[J_SHUFFLE]);               // the speed of the loop, in semitones
  p.time = value(K_TIME);
  p.intensity = value(K_INTENSITY);
  bool active[4];
  for (int i = 0; i < 4; i++) active[i] = latch[i].update(pads >> i & 1, now);
  p.record = active[0];
  p.freeze = active[1];
  p.back = active[2];
  p.ring = active[3];
  p.sixteenth = sixteenth();
  updateVolume();

  uint8_t lit[4];
  for (int i = 0; i < 4; i++) lit[i] = active[i] ? 255 : 0;
  padLeds(lit);
  uint32_t bits = 1u << p.body;                           // SCALE lights: what sounds
  int quarter = (int)(4 * inst.head / fmaxf(inst.size, 1));
  bits |= 1u << SEQ2_LED[quarter < 0 ? 0 : quarter > 3 ? 3 : quarter]; // where the loop plays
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
  Serial.printf("body %d structure %.2f bright %.2f damping %.2f position %.2f bow %.2f sympathy %.2f tuning %.0f strikes %lu swell %.2f bend %.2f\n", p.body, p.structure, p.bright, p.damping,
                p.position, p.bow, p.sympathy, p.tuning, strikes, p.swell, p.bend);
  Serial.printf("loop length %.2f fading %.2f blur %.2f drift %.2f direction %d send %.2f balance %.2f warp %.2f speed %.3f size %.0f time %.2f intensity %.2f effects %d%d%d%d\n", p.length, p.fading,
                p.blur, p.drift, p.direction, p.send, p.balance, p.warp, inst.speed, inst.size, p.time, p.intensity, p.record, p.freeze, p.back, p.ring);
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
  serialCommands("MAREA", status);
}
