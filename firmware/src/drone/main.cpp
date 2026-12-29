// Pluto Drone: two four-note chords, with the moons as LFOs. Manual: docs/manuals/drone.md
#include "pluto.h"
#include "drone.h"
#include "frame.h"
#include "fastscan.h"
#include "playing.h"

BIG_MEMORY(Space::Memory, spaceMem);
static Space space(&spaceMem);
static Chord chord[2];

void renderAudio(float *left, float *right, int n) {
  memset(left, 0, n * sizeof *left);
  memset(right, 0, n * sizeof *right);
  for (auto &c : chord) c.render(left, right, n);
  if (Outside o = outside()) for (int i = 0; i < n; i++) { left[i] += 0.9f * o.l[i]; right[i] += 0.9f * o.r[i]; }
  space.render(left, right, n);
}

// ---------------------------------------------------------------- instrument
struct DroneSave {
  static constexpr int SIZE = 16;
  static uint32_t check(const uint8_t *b) { return frame::check(b, SIZE, "DR"); }
};
static Store<DroneSave> store(512);
static DronePads dronePads;
static uint32_t editedAt = 0;
static bool dirty = false;
static midi::Keys keys;
static synth::Player player(&keys);
static HeldChord held;
static float turned[8]; // where the knobs were when keys took over

static void instrument(float dt) {
  uint32_t now = millis();
  readMods(dt);
  readPorts(dt, [](const midi::Message &m) {
    take(player, m, 0);
    if (m.type != midi::ON) return;
    held.down = keys.count - 1; // this key is already counted
    held.press(m.a);
    for (int i = 0; i < 4; i++) { turned[i] = value(SEQ1[i]); turned[4 + i] = value(SEQ2[i]); }
  });
  for (int i = 0; i < 8; i++) if (fabsf(value(i < 4 ? SEQ1[i] : SEQ2[i - 4]) - turned[i]) > 0.03f) held.active[i / 4] = false;
  moons.tick(dt, value(K_CLOCK), value(K_SPREAD), value(K_WIDTH), mods[J_SHUFFLE].out, cycleGrid());
  if (dronePads.update(now, pads)) { dirty = true; editedAt = now; }

  static const uint8_t *KNOBS[2] = {SEQ1, SEQ2};
  static const Jack MOD[2] = {J_MOD1, J_MOD2}, LEVEL[2] = {J_LEVEL1, J_LEVEL2}, DETUNE[2] = {J_STEP1, J_STEP2};
  int scale = scaleNow(value(K_SCALE));
  for (int v = 0; v < 2; v++) {
    Chord &c = chord[v];
    for (int i = 0; i < 4; i++) {
      c.hz[i] = noteHz((held.active[v] ? held.at(v, i) : quantize(24 + value(KNOBS[v][i]) * 48, scale)) + player.bend); // knobs: C1 to C5
      c.level[i] = dronePads.level(i);
    }
    const ModInput &m = mods[MOD[v]];
    c.timbre = clamp(value(v ? K_VOICE2 : K_VOICE1) + (m.lfo ? 0.9f * (m.out - 0.5f) : 0.6f * m.out), 0, 1);
    c.detune = mods[DETUNE[v]].out;
    c.amp = (patched >> LEVEL[v] & 1) || mods[LEVEL[v]].lfo ? mods[LEVEL[v]].out : 1;
    c.amp = c.amp * player.volume * player.expression;
    c.turn = mods[J_DIR2].out;
    c.mode = voiceSwitch(v);
    dacOut(v, (int)(moons.value[v] * 4095)); // CHARON and STYX as smooth voltages, connector still unknown
  }
  space.time = value(K_TIME);
  space.intensity = value(K_INTENSITY);
  space.move = mods[J_DIR2].out;
  updateVolume();

  uint8_t lit[4];
  uint32_t bits = (scaleNow(value(K_SCALE)) + 1) & 7;
  for (int i = 0; i < 4; i++) {
    float a = dronePads.level(i);
    lit[i] = a > 1 ? 255 : a > 0 ? 70 : 0;
    if (a > 0) bits |= 1u << SEQ2_LED[i];
  }
  padLeds(lit);
  if (value(K_TIME) < 0.48f) bits |= 1u << 3;      // TIME LED: reverb side
  if (moons.value[0] < 0.5f) bits |= 1u << 21;    // STEP INVERT: CHARON's LFO as an inverted square wave
  if (moons.value[0] > moons.value[1]) bits |= 1u << 22; // THRESHOLD: CHARON above STYX
  if (pads) bits |= 1u << 23;                     // TOUCH
  panelBits = bits;
}

static void savePads() {
  store.run();
  if (store.busy() || !dirty || millis() - editedAt < 3000) return;
  dirty = false;
  memset(store.image, 0, sizeof store.image);
  store.image[frame::HEAD] = dronePads.on;
  frame::seal(store.image, DroneSave::SIZE, "DR", ++store.serial);
  store.start();
}

static void status() {
  static uint32_t last = 0, lastF = 0;
  uint32_t now = millis(), f = frames;
  Serial.printf("notes on %x save %lu%s frames/s %lu scan max %.1f us\n", dronePads.on, store.serial, dirty ? " (pending)" : "",
                (uint32_t)((f - lastF) * 1000ull / max(1ul, now - last)), scanMax / 600.0f);
  last = now; lastF = f; scanMax = 0;
  Serial.print("moons");
  for (int i = 0; i < 5; i++) Serial.printf(" %.2f", moons.value[i]);
  Serial.print(" cables");
  for (auto &s : finder.source) Serial.printf(" %d", s);
  Serial.println();
  Serial.printf("keys %d chord", keys.count);
  for (int i = 0; i < held.count; i++) Serial.printf(" %d", held.note[i]);
  Serial.printf(" active %d%d bend %.2f\n", held.active[0], held.active[1], player.bend);
  linkStatus();
  for (auto &c : chord) Serial.printf("chord %.1f %.1f %.1f %.1f Hz timbre %.2f mode %d amp %.2f\n", c.hz[0], c.hz[1], c.hz[2], c.hz[3], c.timbre, c.mode, c.amp);
}

void setup() {
  beginPluto();
  memset(&spaceMem, 0, sizeof spaceMem); // DMAMEM is not cleared at boot
  uint32_t seed = ARM_DWT_CYCCNT | 1;
  moons.rng.s ^= seed;
  streams.rng.s ^= seed * 31;
  chord[1].mirror = true;
  chord[1].rng.s ^= seed;
  if (store.load()) dronePads.on = store.image[frame::HEAD] & 15;
  Serial8.begin(31250); // MIDI jacks
  beginAudio();
  scanTimer.begin(scanTick, 31.25f);
}

void loop() {
  static uint32_t last = micros(), pass = 0;
  uint32_t now = micros();
  if (now - last < 500) return; // the scan runs by itself, so 2000 updates a second are plenty
  scanPad(pass++ & 3);
  instrument((now - last) * 1e-6f);
  last = now;
  savePads();
  serialCommands("DRONE", status);
}
