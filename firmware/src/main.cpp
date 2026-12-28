// Pluto+ alternative firmware. Pin map: ../docs/hardware.md, controls: ../docs/pluto-plus.md
#include <Arduino.h>
#include <Audio.h>
#include <CrashReport.h>
#include <EEPROM.h>
#include <SPI.h>
#include "plus.h"

// ---------------------------------------------------------------- hardware
static const uint8_t MUX_SEL[3] = {38, 37, 36}, KNOB_A = 41, KNOB_B = 27, JACKS = 39, DETECT = 16;
static const uint8_t SWITCH[4] = {15, 33, 24, 25}, TOUCH[4] = {30, 29, 1, 0}, PAD_LED[4] = {2, 3, 4, 5};
static const uint8_t VOLUME = 26, SR_DATA = 28, SR_CLOCK = 32, SR_LATCH = 31, DAC_CS = 17;

// index into knob[]: mux A channels 0-7, then mux B channels 0-7
enum Knob { K_CLOCK = 4, K_SPREAD = 5, K_VOICE1 = 6, K_VOICE2 = 11, K_WIDTH = 12, K_SCALE = 13, K_INTENSITY = 14, K_TIME = 15 };
static const uint8_t SEQ1[4] = {2, 3, 0, 1}, SEQ2[4] = {10, 9, 7, 8}; // SEQ2: top left, top right, bottom left, bottom right
enum Jack { J_SHUFFLE, J_STEP1, J_MOD1, J_LEVEL1, J_DIR2, J_MOD2, J_STEP2, J_LEVEL2 };
static const uint8_t MOON_LED[5] = {12, 13, 14, 4, 5}, SEQ2_LED[4] = {8, 9, 7, 6};

static float knob[16], volume;
static int rawKnob[16];
static uint32_t knobMoves[16]; // accepted changes since the last status print
static uint8_t gates = 0, patched = 0; // bit per Jack
static uint8_t plugCount[8];
static uint32_t padBase[4], padRaw[4];
static uint8_t pads = 0;

static void shift24(uint32_t v) {
  digitalWriteFast(SR_LATCH, LOW);
  for (int i = 0; i < 24; i++) {
    uint8_t b = v >> (8 * (i / 8));
    digitalWriteFast(SR_DATA, (b >> (7 - i % 8)) & 1);
    delayNanoseconds(150);
    digitalWriteFast(SR_CLOCK, HIGH);
    delayNanoseconds(150);
    digitalWriteFast(SR_CLOCK, LOW);
  }
  digitalWriteFast(SR_LATCH, HIGH);
}

static uint32_t padCycles(int i) {
  uint8_t p = TOUCH[i];
  noInterrupts();
  uint32_t t = ARM_DWT_CYCCNT;
  pinMode(p, INPUT_PULLUP);
  while (!digitalRead(p) && ARM_DWT_CYCCNT - t < 4000) {}
  t = ARM_DWT_CYCCNT - t;
  interrupts();
  pinMode(p, OUTPUT_OPENDRAIN);
  digitalWrite(p, LOW); // discharges until the next pass
  return t;
}

// One full pass over the multiplexers. Every 16th pass drives the cable-detect line instead of reading gates.
static void scanInputs(bool all) {
  static uint32_t pass = 0;
  bool detect = ++pass % 16 == 0;
  if (detect) digitalWriteFast(DETECT, HIGH);
  for (int c = 0; c < 8; c++) {
    for (int k = 0; k < 3; k++) digitalWriteFast(MUX_SEL[k], (c >> k) & 1);
    delayMicroseconds(detect ? 40 : 10);
    bool high = !digitalReadFast(JACKS); // inverted input
    if (detect) {
      // unpatched: the detect signal arrives although the last gate read was low
      bool plug = !(high && !(gates >> c & 1)) && c != J_SHUFFLE && c != J_DIR2;
      if (plug == (patched >> c & 1)) plugCount[c] = 0;
      else if (++plugCount[c] >= 4) { patched ^= 1 << c; plugCount[c] = 0; }
    } else {
      gates = (gates & ~(1 << c)) | high << c;
    }
    if (all || (pass & 7) == (uint32_t)c) {
      analogRead(KNOB_A);
      int a = analogRead(KNOB_A);
      analogRead(KNOB_B);
      int b = analogRead(KNOB_B);
      for (int j = 0; j < 2; j++) {
        static int h[16][3];
        int k = c + 8 * j, v = j ? b : a;
        if (all) h[k][0] = h[k][1] = v;
        h[k][2] = h[k][1]; h[k][1] = h[k][0]; h[k][0] = v;
        v = max(min(h[k][0], h[k][1]), min(max(h[k][0], h[k][1]), h[k][2])); // median of 3 drops lone spikes
        bool end = (v <= 1 || v >= 1022) && v != rawKnob[k] && abs(v - rawKnob[k]) > 1; // always reach both ends
        if (all || end || abs(v - rawKnob[k]) > 3) { rawKnob[k] = v; knob[k] = v / 1023.0f; knobMoves[k]++; }
      }
    }
  }
  if (detect) { digitalWriteFast(DETECT, LOW); delayMicroseconds(40); }
  int p = pass & 3;
  padRaw[p] = padCycles(p);
  static uint8_t same[4];
  bool on = padRaw[p] > padBase[p] * ((pads >> p & 1) ? 1.35f : 1.6f);
  if (on == (pads >> p & 1)) same[p] = 0;
  else if (++same[p] >= 3) { pads ^= 1 << p; same[p] = 0; }
  if ((pass & 63) == 0) volume += 0.2f * (analogRead(VOLUME) / 1023.0f - volume);
}

// MCP4822-style DAC. Scaling is a guess until measured: 1 V per octave above C2, 1 mV per count.
static void cvOut(int ch, float note) {
  static float last[2] = {-1, -1};
  if (note == last[ch]) return;
  last[ch] = note;
  int v = (int)clamp((note - 36) * (1000.0f / 12), 0, 4095);
  SPI.beginTransaction(SPISettings(14000000, MSBFIRST, SPI_MODE0));
  digitalWriteFast(DAC_CS, LOW);
  SPI.transfer16(ch << 15 | 0x1000 | v);
  digitalWriteFast(DAC_CS, HIGH);
  SPI.endTransaction();
}

// ---------------------------------------------------------------- audio
DMAMEM static float delayMem[Effects::N];
static Voice voice[2];
static Effects fx(delayMem);
static volatile float outGain = 0, peak = 0; // peak is measured before the volume control
static volatile uint32_t badSamples = 0;
static volatile bool ready = false; // audio interrupts start before setup(), when delayMem still holds garbage
static uint32_t testUntil = 0;      // muted self-test

class Engine : public AudioStream {
public:
  Engine() : AudioStream(0, nullptr) {}
  void update() override {
    if (!ready) return;
    static float mix[AUDIO_BLOCK_SAMPLES], b[AUDIO_BLOCK_SAMPLES], g = 0;
    voice[0].render(mix, AUDIO_BLOCK_SAMPLES);
    voice[1].render(b, AUDIO_BLOCK_SAMPLES);
    for (int i = 0; i < AUDIO_BLOCK_SAMPLES; i++) mix[i] = (mix[i] + b[i]) * 0.5f;
    fx.render(mix, AUDIO_BLOCK_SAMPLES);
    audio_block_t *o = allocate();
    if (!o) return;
    float pk = 0;
    for (int i = 0; i < AUDIO_BLOCK_SAMPLES; i++) {
      g += 0.0003f * (outGain - g);
      float s = tanhf(mix[i]);
      if (!isfinite(s)) { s = 0; badSamples = badSamples + 1; }
      pk = fmaxf(pk, fabsf(s));
      o->data[i] = (int16_t)(s * g * 32000);
    }
    peak = fmaxf(peak, pk);
    transmit(o, 0);
    release(o);
  }
};
static Engine engine;
static AudioOutputI2S i2s;
static AudioConnection left(engine, 0, i2s, 0), right(engine, 0, i2s, 1);

// ---------------------------------------------------------------- instrument
static Moons moons;
static Plus plus;
static Rng rng;

// EEPROM: the stock firmware uses bytes 48-59, so ours starts well away from them.
static const int SLOT[2] = {256, 256 + Save::SIZE};
static uint8_t image[Save::SIZE];
static uint32_t serial = 0;
static int writing = -1; // next byte to write, or -1

static bool loadPatterns() {
  uint8_t b[2][Save::SIZE];
  uint32_t s[2];
  for (int i = 0; i < 2; i++) {
    for (int j = 0; j < Save::SIZE; j++) b[i][j] = EEPROM.read(SLOT[i] + j);
    s[i] = Save::check(b[i]);
  }
  if (!s[0] && !s[1]) return false;
  int n = s[1] > s[0];
  Save::decode(b[n], plus.track);
  serial = s[n];
  return true;
}
// Saves 3 s after the last edit, one byte per loop pass so the instrument keeps running.
static void savePatterns() {
  if (writing < 0) {
    if (!plus.dirty || millis() - plus.editedAt < 3000) return;
    plus.dirty = false;
    Save::encode(image, plus.track, ++serial);
    writing = 0;
  }
  EEPROM.update(SLOT[serial & 1] + writing, image[writing]);
  if (++writing == Save::SIZE) writing = -1;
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

static int voiceMode(int v) {
  int s = digitalReadFast(SWITCH[v * 2]) | digitalReadFast(SWITCH[v * 2 + 1]) << 1;
  return s == 1 ? CLASSIC : s == 3 ? FM : PLUCK; // top, middle, bottom (from the VOICE 1 mapping)
}

static void instrument(float dt) {
  static uint8_t lastGates = 0, lastPads = 0;
  static bool lastLevel[2];
  static float note[2] = {36, 36}, modEnv[2];
  static uint32_t shown = 0;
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
  bool testing = millis() < testUntil;
  if (testing) level[0] = level[1] = true;
  const Jack mod[2] = {J_MOD1, J_MOD2};
  const bool levelPlug[2] = {(bool)plug(J_LEVEL1), (bool)plug(J_LEVEL2)};
  for (int v = 0; v < 2; v++) {
    // a muted step keeps the previous pitch, so the last note can ring out
    if (sound[v] || (!tr[v].muted && tr[v].note[tr[v].step] <= 0.99f)) note[v] = pickNote(tr[v]);
    voice[v].mode = voiceMode(v);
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
  outGain = millis() < 700 || testing ? 0 : volume * volume * 0.6f; // silent start, then fades in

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
  if (sr != shown) { shift24(sr); shown = sr; }
  static int litNow[4] = {-1, -1, -1, -1};
  for (int i = 0; i < 4; i++)
    if (lit1[i] != litNow[i]) analogWrite(PAD_LED[i], litNow[i] = lit1[i]);
}

static void status() {
  Serial.printf("gates %02x patched %02x pads %x switches %d%d%d%d volume %.2f\n", gates, patched, pads, digitalRead(15),
                digitalRead(33), digitalRead(24), digitalRead(25), volume);
  Serial.printf("pads raw %lu %lu %lu %lu base %lu %lu %lu %lu\n", padRaw[0], padRaw[1], padRaw[2], padRaw[3], padBase[0],
                padBase[1], padBase[2], padBase[3]);
  Serial.printf("steps %d %d notes %.1f %.1f Hz modes %d %d peak %.3f bad %lu clock %lu\n", plus.track[0].step, plus.track[1].step, voice[0].hz,
                voice[1].hz, voice[0].mode, voice[1].mode, peak, badSamples, moons.count);
  Serial.printf("cpu max %.1f%% blocks max %d uptime %lu s\n", AudioProcessorUsageMax(), AudioMemoryUsageMax(), millis() / 1000);
  Serial.printf("page %d layer %d lengths %d %d save %lu%s\n", plus.page + 1, plus.layer2 + 1, plus.track[0].length,
                plus.track[1].length, serial, plus.dirty || writing >= 0 ? " (pending)" : "");
  for (const Track &t : plus.track) {
    for (int i = 0; i < 16; i++) Serial.printf("%d/%d ", (int)lroundf(t.note[i] * 1023), (int)lroundf(t.mod[i] * 255));
    Serial.printf("reverse %04x\n", t.reverseAt);
  }
  Serial.print("knob moves:");
  for (auto &m : knobMoves) { Serial.printf(" %lu", m); m = 0; }
  Serial.println();
  Serial.print("stock settings bytes 48-59:");
  for (int i = 48; i < 60; i++) Serial.printf(" %d", EEPROM.read(i));
  Serial.println();
  if (CrashReport) Serial.print(CrashReport);
  peak = 0;
}

void setup() {
  for (uint8_t p : MUX_SEL) pinMode(p, OUTPUT);
  pinMode(JACKS, INPUT_PULLUP);
  for (uint8_t p : SWITCH) pinMode(p, INPUT_PULLUP);
  for (uint8_t p : PAD_LED) { pinMode(p, OUTPUT); analogWriteFrequency(p, 375000); } // as stock: keeps PWM out of the knob readings
  pinMode(DETECT, OUTPUT);
  pinMode(SR_DATA, OUTPUT); pinMode(SR_CLOCK, OUTPUT); pinMode(SR_LATCH, OUTPUT);
  shift24(0);
  pinMode(DAC_CS, OUTPUT); digitalWrite(DAC_CS, HIGH);
  SPI.begin();
  Serial.begin(115200);
  memset(delayMem, 0, sizeof delayMem); // DMAMEM is not cleared at boot
  rng.s ^= ARM_DWT_CYCCNT | 1;
  for (int i = 0; i < 4; i++) { pinMode(TOUCH[i], OUTPUT_OPENDRAIN); digitalWrite(TOUCH[i], LOW); padBase[i] = 0; }
  delay(5);
  for (int n = 0; n < 32; n++) // do not touch the pads while switching on
    for (int i = 0; i < 4; i++) { padBase[i] += padCycles(i); delayMicroseconds(50); }
  for (auto &b : padBase) b /= 32;
  volume = analogRead(VOLUME) / 1023.0f;
  scanInputs(true);
  float k[8], vk[2];
  panelKnobs(k, vk);
  plus.begin(k, vk, loadPatterns());
  AudioMemory(12);
  ready = true;
}

void loop() {
  static uint32_t last = micros();
  scanInputs(false);
  uint32_t now = micros();
  instrument((now - last) * 1e-6f);
  last = now;
  savePatterns();
  while (usbMIDI.read()) {}
  if (Serial.available()) {
    int c = Serial.read();
    if (c == 's') status();
    if (c == 't') testUntil = millis() + 800; // plays both voices with the output muted
  }
}
