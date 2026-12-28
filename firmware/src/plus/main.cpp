// Pluto+: 16-step sequencing for both voices. Manual: docs/manuals/plus.md
#include "pluto.h"
#include "plus.h"

DMAMEM static float delayMem[Effects::N];
static Voice voice[2];
static Effects fx(delayMem);

void renderAudio(float *left, float *right, int n) {
  voice[0].render(left, n);
  voice[1].render(right, n);
  for (int i = 0; i < n; i++) left[i] = (left[i] + right[i]) * 0.5f;
  fx.render(left, n);
  memcpy(right, left, n * sizeof *left);
}

static Moons moons;
static Plus plus;
static Rng rng;

static Store<Save> store(256);

// Saves 3 s after the last edit.
static void savePatterns() {
  store.run();
  if (store.busy() || !plus.dirty || millis() - plus.editedAt < 3000) return;
  plus.dirty = false;
  Save::encode(store.image, plus.track, ++store.serial);
  store.start();
}

static float pickNote(const Track &t) {
  float k = t.note[t.step];
  if (k > 0.99f) k = rng.uni(); // fully right: random note
  return quantize(36 + k * 48, scaleIndex(knob[K_SCALE]));
}
static void panelKnobs(float *k, float *voice) {
  for (int i = 0; i < 4; i++) { k[i] = knob[SEQ1[i]]; k[4 + i] = knob[SEQ2[i]]; }
  voice[0] = knob[K_VOICE1];
  voice[1] = knob[K_VOICE2];
}

static void instrument(float dt) {
  static uint8_t lastGates = 0, lastPads = 0;
  static bool lastLevel[2];
  static float note[2] = {36, 36}, modEnv[2];
  uint8_t rise = gates & ~lastGates, padRise = pads & ~lastPads;
  lastGates = gates;
  lastPads = pads;
  auto in = [](Jack j) { return gates >> j & 1; };
  auto plug = [](Jack j) { return patched >> j & 1; };

  moons.tick(dt, knob[K_CLOCK], knob[K_SPREAD], knob[K_WIDTH], in(J_SHUFFLE));

  float k[8], vk[2];
  panelKnobs(k, vk);
  plus.update(millis(), pads, plug(J_STEP1), k, vk);
  Track *tr = plus.track;

  // Sequence 1: STEP input, or the pads as a small keyboard. Sequence 2: STEP input;
  // DIRECTION reverses it, or picks random steps when STEP is unpatched.
  bool sound[2] = {false, false}, retrig[2] = {false, false};
  const bool seqOn[2] = {(bool)plug(J_STEP1), (bool)plug(J_STEP2)};
  if (!seqOn[0] && padRise) { tr[0].step = __builtin_ctz(padRise); tr[0].dir = 1; sound[0] = true; }
  if (seqOn[1]) tr[1].dir = in(J_DIR2) ? -1 : 1;
  else if (rise >> J_DIR2 & 1) { tr[1].step = rng.next() % tr[1].length; sound[1] = true; }
  for (int v = 0; v < 2; v++) {
    if (seqOn[v]) {
      if (rise >> (v ? J_STEP2 : J_STEP1) & 1) sound[v] = tr[v].advance(rng);
      else retrig[v] = tr[v].tick(dt);
    } else {
      tr[v].muted = false;
      tr[v].ratchets = 1;
      tr[v].fresh = true;
    }
  }

  bool level[2] = {plug(J_LEVEL1) ? in(J_LEVEL1) && !tr[0].muted : seqOn[0] ? tr[0].gate(in(J_STEP1)) : pads != 0,
                   plug(J_LEVEL2) ? in(J_LEVEL2) && !tr[1].muted : seqOn[1] && tr[1].gate(in(J_STEP2))};
  if (testing()) level[0] = level[1] = true;
  const Jack mod[2] = {J_MOD1, J_MOD2};
  const bool levelPlug[2] = {(bool)plug(J_LEVEL1), (bool)plug(J_LEVEL2)};
  for (int v = 0; v < 2; v++) {
    // a muted step keeps the previous pitch, so the last note can ring out
    if (sound[v] || (!tr[v].muted && tr[v].note[tr[v].step] <= 0.99f)) note[v] = pickNote(tr[v]);
    voice[v].mode = voiceSwitch(v);
    voice[v].hz = noteHz(note[v]);
    modEnv[v] += (in(mod[v]) - modEnv[v]) * fminf(1, dt * (in(mod[v]) ? 60 : 8));
    voice[v].timbre = clamp(plus.timbre[v] + 0.6f * modEnv[v], 0, 1);
    voice[v].gate = level[v];
    bool padNote = v == 0 && !seqOn[0] && !levelPlug[0] && padRise;
    bool again = !levelPlug[v] && (retrig[v] || (seqOn[v] && sound[v]));
    if ((level[v] && !lastLevel[v]) || padNote || again) voice[v].trigs = voice[v].trigs + 1;
    lastLevel[v] = level[v];
    cvOut(v, note[v]);
  }
  fx.intensity = knob[K_INTENSITY];
  fx.time = knob[K_TIME];
  updateVolume();

  uint32_t sr = 0;
  for (int i = 0; i < 5; i++)
    if (moons.gate[i]) sr |= 1u << MOON_LED[i] | 1u << (16 + i);
  if (!in(J_STEP1)) sr |= 1u << 21;                          // STEP INVERT
  if (tr[0].note[tr[0].step] > 0.5f) sr |= 1u << 22;        // THRESHOLD
  if (pads) sr |= 1u << 23;                                  // TOUCH
  // LEDs under the sequence knobs: steps, or a readout while editing
  uint8_t lit1[4], lit2 = 1 << (tr[1].step & 3);
  bool here = tr[0].step / 4 == plus.page, blink = millis() / 125 & 1;
  for (int i = 0; i < 4; i++) {
    lit1[i] = i == (tr[0].step & 3) ? (here ? 255 : 90) : (tr[0].reverseAt >> (plus.page * 4 + i) & 1) ? 12 : 0;
    if (pads && seqOn[0]) lit1[i] = i == plus.page && (!plus.layer2 || blink) ? 255 : 0;
  }
  if (plus.show == Plus::LENGTH) {
    int n = plus.showValue;
    for (int i = 0; i < 4; i++) lit1[i] = i <= (n - 1) / 4 ? 255 : 0;
    lit2 = (1 << ((n - 1) % 4 + 1)) - 1;
  } else if (plus.show == Plus::MOD) {
    int n = modRatchets(plus.showValue);
    float c = modChance(plus.showValue);
    for (int i = 0; i < 4; i++) lit1[i] = n > 1 ? (i < n ? 255 : 0) : (i < c * 4 ? 25 : 0);
  } else if (plus.show == Plus::RESET) {
    for (auto &l : lit1) l = blink ? 255 : 0;
    lit2 = blink ? 15 : 0;
  }
  for (int i = 0; i < 4; i++)
    if (lit2 >> i & 1) sr |= 1u << SEQ2_LED[i];
  sr |= ((scaleIndex(knob[K_SCALE]) + 1) & 7);               // SCALE LEDs: binary
  if (knob[K_TIME] < 0.48f) sr |= 1u << 3;                   // TIME LED: reverb side
  showBits(sr);
  padLeds(lit1);
}

static void status() {
  Serial.printf("steps %d %d notes %.1f %.1f Hz clock %lu\n", plus.track[0].step, plus.track[1].step, voice[0].hz, voice[1].hz,
                moons.count);
  Serial.printf("page %d layer %d lengths %d %d save %lu%s\n", plus.page + 1, plus.layer2 + 1, plus.track[0].length,
                plus.track[1].length, store.serial, plus.dirty || store.busy() ? " (pending)" : "");
  for (const Track &t : plus.track) {
    for (int i = 0; i < 16; i++) Serial.printf("%d/%d ", (int)lroundf(t.note[i] * 1023), (int)lroundf(t.mod[i] * 255));
    Serial.printf("reverse %04x\n", t.reverseAt);
  }
}

void setup() {
  beginPluto();
  memset(delayMem, 0, sizeof delayMem); // DMAMEM is not cleared at boot
  rng.s ^= ARM_DWT_CYCCNT | 1;
  float k[8], vk[2];
  panelKnobs(k, vk);
  bool loaded = store.load();
  if (loaded) Save::decode(store.image, plus.track);
  plus.begin(k, vk, loaded);
  beginAudio();
}

void loop() {
  static uint32_t last = micros();
  scanInputs(false);
  uint32_t now = micros();
  instrument((now - last) * 1e-6f);
  last = now;
  savePatterns();
  while (usbMIDI.read()) {}
  serialCommands("PLUS", status);
}
