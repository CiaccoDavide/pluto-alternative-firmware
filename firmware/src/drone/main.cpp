// Pluto Drone: two four-note chords, with the moons as LFOs. Manual: docs/manuals/drone.md
#include "pluto.h"
#include "drone.h"
#include "frame.h"
#include "lfo.h"

DMAMEM static Space::Memory spaceMem;
static Space space(&spaceMem);
static Chord chord[2];

void renderAudio(float *left, float *right, int n) {
  memset(left, 0, n * sizeof *left);
  memset(right, 0, n * sizeof *right);
  for (auto &c : chord) c.render(left, right, n);
  space.render(left, right, n);
}

// ---------------------------------------------------------------- fast scan
// 32000 ticks per second, one jack per tick: 4000 complete frames per second. Each frame sends one new
// bit of every moon, and reads what arrives at the jacks. Runs above the audio interrupt, so it stays even.
static MoonLfos moons;
static Streams streams;
static CableFinder finder;
static IntervalTimer scanTimer;
static volatile uint32_t panelBits = 0, scanMax = 0, frames = 0;

static void scanTick() {
  static uint8_t c = 0, sent = 0, read = 0, held = 0, skip = 0;
  static uint32_t f = 0;
  static bool detect = false;
  bool slow = false; // a knob reading outlasts the tick, so the next jack is read before the mux settles
  uint32_t t0 = ARM_DWT_CYCCNT;
  if (!digitalReadFast(JACKS)) read |= 1 << c; // selected during the previous tick; the input is inverted
  // one knob pair every 4th frame, and the volume wheel now and then
  if ((f & 3) == 1 && c == (f >> 2 & 7)) {
    acceptKnob(c, analogRead(KNOB_A), false);
    acceptKnob(c + 8, analogRead(KNOB_B), false);
    slow = true;
  } else if ((f & 255) == 2 && c == 0) {
    volume = volume + 0.2f * (analogRead(VOLUME) / 1023.0f - volume);
    slow = true;
  }
  c = (c + 1) & 7;
  if (c == 0) {
    if (detect) { // the moons were silent: only the detect signal or an outside gate can read high
      for (int j = 0; j < 8; j++) {
        bool plug = !((read >> j & 1) && !(held >> j & 1)) && j != J_SHUFFLE && j != J_DIR2;
        if (plug == (patched >> j & 1)) plugCount[j] = 0;
        else if (++plugCount[j] >= 4) { patched ^= 1 << j; plugCount[j] = 0; }
      }
      digitalWriteFast(DETECT, LOW);
    } else {
      read = (read & ~skip) | (gates & skip);
      finder.frame(sent, read, skip);
      gates = read;
      held = read; // last ordinary reading
      for (int j = 0; j < 8; j++) if (finder.source[j] >= 0) held &= ~(1 << j); // a moon is not an outside gate
    }
    read = skip = 0;
    f++;
    frames = f;
    detect = f % 64 == 0;
    if (detect) digitalWriteFast(DETECT, HIGH);
    else sent = streams.next(moons.value);
    uint32_t bits = panelBits;
    for (int i = 0; i < 5; i++)
      if (sent >> i & 1) bits |= 1u << MOON_LED[i] | (detect ? 0 : 1u << (16 + i));
    shift24(bits);
  }
  if (slow) skip |= 1 << c;
  for (int k = 0; k < 3; k++) digitalWriteFast(MUX_SEL[k], (c >> k) & 1);
  uint32_t t = ARM_DWT_CYCCNT - t0;
  if (t > scanMax) scanMax = t;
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
static ModInput mods[8];

static void instrument(float dt) {
  uint32_t now = millis();
  for (int j = 0; j < 8; j++) mods[j].tick(dt, finder.source[j], moons.value, gates >> j & 1);
  moons.tick(dt, knob[K_CLOCK], knob[K_SPREAD], knob[K_WIDTH], mods[J_SHUFFLE].out);
  if (dronePads.update(now, pads)) { dirty = true; editedAt = now; }

  static const uint8_t *KNOBS[2] = {SEQ1, SEQ2};
  static const Jack MOD[2] = {J_MOD1, J_MOD2}, LEVEL[2] = {J_LEVEL1, J_LEVEL2}, DETUNE[2] = {J_STEP1, J_STEP2};
  int scale = scaleNow();
  for (int v = 0; v < 2; v++) {
    Chord &c = chord[v];
    for (int i = 0; i < 4; i++) {
      c.hz[i] = noteHz(quantize(24 + knob[KNOBS[v][i]] * 48, scale)); // C1 to C5
      c.level[i] = dronePads.level(i);
    }
    const ModInput &m = mods[MOD[v]];
    c.timbre = clamp(knob[v ? K_VOICE2 : K_VOICE1] + (m.lfo ? 0.9f * (m.out - 0.5f) : 0.6f * m.out), 0, 1);
    c.detune = mods[DETUNE[v]].out;
    c.amp = (patched >> LEVEL[v] & 1) || mods[LEVEL[v]].lfo ? mods[LEVEL[v]].out : 1;
    c.turn = mods[J_DIR2].out;
    c.mode = voiceSwitch(v);
    dacOut(v, (int)(moons.value[v] * 4095)); // CHARON and STYX as smooth voltages, connector still unknown
  }
  space.time = knob[K_TIME];
  space.intensity = knob[K_INTENSITY];
  space.move = mods[J_DIR2].out;
  updateVolume();

  uint8_t lit[4];
  uint32_t bits = (scaleNow() + 1) & 7;
  for (int i = 0; i < 4; i++) {
    float a = dronePads.level(i);
    lit[i] = a > 1 ? 255 : a > 0 ? 70 : 0;
    if (a > 0) bits |= 1u << SEQ2_LED[i];
  }
  padLeds(lit);
  if (knob[K_TIME] < 0.48f) bits |= 1u << 3;      // TIME LED: reverb side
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
  while (usbMIDI.read()) {}
  serialCommands("DRONE", status);
}
