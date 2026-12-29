// Pluto Turing: two random looping sequencers. Manual: docs/manuals/turing.md
#include "pluto.h"
#include "frame.h"
#include "playing.h"
#include "turing.h"

BIG_MEMORY(float[Effects::N], delayMem);
static Voice voice[2];
static Effects fx(delayMem);

void renderAudio(float *left, float *right, int n) {
  voice[0].render(left, n);
  voice[1].render(right, n);
  for (int i = 0; i < n; i++) left[i] = (left[i] + right[i]) * 0.5f;
  fx.render(left, n);
  memcpy(right, left, n * sizeof *left);
}

struct TuringSave { // four memories, which are used, current registers, lock
  static constexpr int SIZE = frame::HEAD + 24 + frame::TAIL;
  static uint32_t check(const uint8_t *b) { return frame::check(b, SIZE, "TU"); }
};
static Store<TuringSave> store(1536);
static Register reg[2];
static TuringClock beat;
static TuringPads turingPads;
static Memories memories;
static Rng rng;
static bool locked = false, dirty = false;
static uint32_t editedAt = 0;
static float note[2] = {48, 48};
static int midiNote[2] = {-1, -1};
static midi::Keys keys;             // a keyboard transposes both registers
static synth::Player player(&keys);
static int transpose = 0;

static void send(int v, bool on) { // registers 1 and 2 on channels 1 and 2
  if (midiNote[v] >= 0) { sendNote(v + 1, midiNote[v], 0); midiNote[v] = -1; }
  if (on) sendNote(v + 1, midiNote[v] = (int)lroundf(note[v]), 100);
}

static void instrument(float dt) {
  static uint8_t lastGates = 0, moons = 0;
  static float left[2], moonLeft = 0, modEnv[2];
  static bool lastLevel[2], play[2], back = false;
  static int flash = -1;
  static uint32_t flashAt = 0;
  uint32_t now = millis();
  uint8_t rise = gates & ~lastGates;
  lastGates = gates;
  readPorts(dt, [](const midi::Message &m) {
    if (m.channel == 9) return; // channel 10 is for drums
    take(player, m, 0);
    if (m.type == midi::ON) transpose = m.a - 60; // stays after the key is let go
  });
  auto in = [](Jack j) { return (bool)(gates >> j & 1); };
  auto plug = [](Jack j) { return (bool)(patched >> j & 1); };

  TuringPads::Action a = turingPads.update(now, pads);
  uint16_t *mem = memories.slot[a.slot];
  switch (a.kind) {
    case TuringPads::LOCK: locked = !locked; break;
    case TuringPads::ONE: reg[0].write = reg[1].write = 1; break;
    case TuringPads::ZERO: reg[0].write = reg[1].write = 0; break;
    case TuringPads::MUTATE: for (auto &r : reg) r.mutate(rng); break;
    case TuringPads::RECALL: if (memories.used >> a.slot & 1) for (int v = 0; v < 2; v++) reg[v].bits = mem[v]; break;
    case TuringPads::SAVE: for (int v = 0; v < 2; v++) mem[v] = reg[v].bits; memories.used |= 1 << a.slot; flash = a.slot; flashAt = now; break;
    default: break;
  }
  if (a.kind != TuringPads::NONE) { dirty = true; editedAt = now; }

  static const uint8_t *KNOBS[2] = {SEQ1, SEQ2};
  static const Jack STEP[2] = {J_STEP1, J_STEP2}, LEVEL[2] = {J_LEVEL1, J_LEVEL2}, MOD[2] = {J_MOD1, J_MOD2};
  back |= in(J_DIR2); // remembered until register 2 steps: moon pulses are over by then
  bool tick = beat.tick(dt, value(K_CLOCK), stepGrid());
  leadClock(beat.count + (double)beat.phase, beat.hz);
  float width = value(K_WIDTH), seconds = 1 / beat.hz;
  for (int v = 0; v < 2; v++) {
    const uint8_t *k = KNOBS[v];
    Register &r = reg[v];
    r.length = Register::lengthOf(value(k[1]));
    bool outside = plug(STEP[v]);
    bool go = outside ? rise >> STEP[v] & 1 : tick && (v == 0 || beat.count % 2 == 0);
    if (go) {
      r.step(rng, value(k[0]), locked, v == 1 && back);
      if (v == 1) back = in(J_DIR2);
      play[v] = r.at(0); // a one plays, a zero rests
      left[v] = TuringClock::gateLength(width, seconds * (v + 1));
      if (v == 0) { moons = moonBits(r, value(K_SPREAD), rng); moonLeft = left[0]; }
    }
    left[v] -= dt;
    bool level = plug(LEVEL[v]) ? in(LEVEL[v]) : play[v] && (outside ? in(STEP[v]) : left[v] > 0);
    if (testing()) level = true;
    // root 24-60, range up to four octaves; the pitch only changes when a note starts
    bool start = (go && play[v]) || (level && !lastLevel[v]);
    if (start) note[v] = clamp(quantize(24 + 36 * value(k[3]) + 48 * value(k[2]) * r.value(), scaleNow(value(K_SCALE))) + transpose, 12, 108);
    voice[v].mode = voiceSwitch(v);
    voice[v].hz = noteHz(note[v] + player.bend);
    modEnv[v] += (in(MOD[v]) - modEnv[v]) * fminf(1, dt * (in(MOD[v]) ? 60 : 8));
    voice[v].timbre = clamp(value(v ? K_VOICE2 : K_VOICE1) + 0.6f * modEnv[v], 0, 1);
    voice[v].gate = level;
    if (level && start) { voice[v].trigs = voice[v].trigs + 1; send(v, true); }
    else if (!level && lastLevel[v]) send(v, false);
    lastLevel[v] = level;
    cvOut(v, note[v]);
  }
  // HYDRA follows the internal clock even when register 1 is clocked from outside, so it can drive a STEP input
  static float clockLeft = 0;
  if (tick) clockLeft = TuringClock::gateLength(width, seconds);
  clockLeft -= dt;
  moonLeft -= dt;
  bool open = plug(J_STEP1) ? in(J_STEP1) : moonLeft > 0;
  uint8_t show = (open ? moons & 15 : 0) | (clockLeft > 0) << 4;
  if (in(J_SHUFFLE)) show = (show << 1 | show >> 4) & 31;

  fx.intensity = value(K_INTENSITY);
  fx.time = value(K_TIME);
  fx.sixteenth = sixteenth();
  updateVolume();

  uint32_t bits = (scaleNow(value(K_SCALE)) + 1) & 7;
  uint8_t lit[4];
  for (int i = 0; i < 5; i++) if (show >> i & 1) bits |= 1u << MOON_LED[i] | 1u << (16 + i);
  for (int i = 0; i < 4; i++) {
    lit[i] = reg[0].at(i) ? 255 : locked ? 12 : 0;
    if (turingPads.holding) lit[i] = i == turingPads.first ? (now / 100 & 1 ? 255 : 0) : memories.used >> i & 1 ? 40 : 0;
    if (flash >= 0 && now - flashAt < 600) lit[i] = i == flash ? 255 : 0;
    if (reg[1].at(i)) bits |= 1u << SEQ2_LED[i];
  }
  padLeds(lit);
  if (value(K_TIME) < 0.48f) bits |= 1u << 3;     // TIME LED: reverb side
  if (!(clockLeft > 0)) bits |= 1u << 21;        // STEP INVERT: inverted clock
  if (reg[0].value() > 0.5f) bits |= 1u << 22;   // THRESHOLD: register 1 in its upper half
  if (pads) bits |= 1u << 23;                    // TOUCH
  showBits(bits);
}

static void save() {
  store.run();
  if (store.busy() || !dirty || millis() - editedAt < 3000) return;
  dirty = false;
  memset(store.image, 0, sizeof store.image);
  uint8_t *p = store.image + frame::HEAD;
  uint16_t now[2] = {reg[0].bits, reg[1].bits};
  memcpy(p, memories.slot, 16);
  memcpy(p + 16, now, 4);
  p[20] = memories.used;
  p[21] = locked;
  frame::seal(store.image, TuringSave::SIZE, "TU", ++store.serial);
  store.start();
}

static void status() {
  Serial.printf("registers %04x/%d %04x/%d locked %d notes %.1f %.1f steps %lu save %lu%s\n", reg[0].bits, reg[0].length, reg[1].bits,
                reg[1].length, locked, note[0], note[1], beat.count, store.serial, dirty ? " (pending)" : "");
  Serial.printf("memories used %x:", memories.used);
  for (auto &s : memories.slot) Serial.printf(" %04x,%04x", s[0], s[1]);
  Serial.printf("\ntranspose %d keys %d bend %.2f\n", transpose, keys.count, player.bend);
  linkStatus();
}

void setup() {
  beginPluto();
  memset(delayMem, 0, sizeof delayMem); // DMAMEM is not cleared at boot
  rng.s ^= ARM_DWT_CYCCNT | 1;
  for (auto &r : reg) r.bits = rng.next() >> 8;
  if (store.load()) {
    const uint8_t *p = store.image + frame::HEAD;
    uint16_t now[2];
    memcpy(memories.slot, p, 16);
    memcpy(now, p + 16, 4);
    for (int v = 0; v < 2; v++) reg[v].bits = now[v];
    memories.used = p[20] & 15;
    locked = p[21];
  }
  Serial8.begin(31250); // MIDI jacks
  beginAudio();
}

void loop() {
  static uint32_t last = micros();
  scanInputs(false);
  uint32_t now = micros();
  instrument((now - last) * 1e-6f);
  last = now;
  save();
  serialCommands("TURING", status);
}
