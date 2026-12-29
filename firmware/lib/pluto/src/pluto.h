// Pluto hardware layer: controls, LEDs, jacks, CV, audio output, storage and the serial test commands.
// Include it from exactly one .cpp per firmware. Pin map: docs/hardware.md
#pragma once
#include <Arduino.h>
#include <Audio.h>
#include <CrashReport.h>
#include <EEPROM.h>
#include <SPI.h>
#include <Wire.h>
#include "version.h"
#include "seq.h"

// ---------------------------------------------------------------- controls
static const uint8_t MUX_SEL[3] = {38, 37, 36}, KNOB_A = 41, KNOB_B = 27, JACKS = 39, DETECT = 16;
static const uint8_t SWITCH[4] = {15, 33, 24, 25}, TOUCH[4] = {30, 29, 1, 0}, PAD_LED[4] = {2, 3, 4, 5};
static const uint8_t VOLUME = 26, SR_DATA = 28, SR_CLOCK = 32, SR_LATCH = 31, DAC_CS = 17;

// index into knob[]: mux A channels 0-7, then mux B channels 0-7
enum Knob { K_CLOCK = 4, K_SPREAD = 5, K_VOICE1 = 6, K_VOICE2 = 11, K_WIDTH = 12, K_SCALE = 13, K_INTENSITY = 14, K_TIME = 15 };
static const uint8_t SEQ1[4] = {2, 3, 0, 1}, SEQ2[4] = {10, 9, 7, 8}; // SEQ2: top left, top right, bottom left, bottom right
enum Jack : uint8_t { J_SHUFFLE, J_STEP1, J_MOD1, J_LEVEL1, J_DIR2, J_MOD2, J_STEP2, J_LEVEL2 };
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

// Median of 3 drops lone spikes; small changes are ignored, but both ends can always be reached.
static void acceptKnob(int k, int v, bool force) {
  static int h[16][3];
  if (force) h[k][0] = h[k][1] = v;
  h[k][2] = h[k][1]; h[k][1] = h[k][0]; h[k][0] = v;
  v = max(min(h[k][0], h[k][1]), min(max(h[k][0], h[k][1]), h[k][2]));
  bool end = (v <= 1 || v >= 1022) && abs(v - rawKnob[k]) > 1;
  if (force || end || abs(v - rawKnob[k]) > 3) { rawKnob[k] = v; knob[k] = v / 1023.0f; knobMoves[k]++; }
}

#ifdef MUTED
static uint8_t fakePads = 0; // test builds can press pads over USB
static uint32_t fakeUntil = 0;
static int fakeMode = -1; // key m steps both voice switches through 0, 1, 2
#endif
// Reads one pad and debounces it.
static void scanPad(int p) {
  static uint8_t same[4];
  padRaw[p] = padCycles(p);
  bool on = padRaw[p] > padBase[p] * ((pads >> p & 1) ? 1.35f : 1.6f);
#ifdef MUTED
  if (millis() < fakeUntil && fakePads >> p & 1) on = true;
#endif
  if (on == (pads >> p & 1)) same[p] = 0;
  else if (++same[p] >= 3) { pads ^= 1 << p; same[p] = 0; }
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
        acceptKnob(c + 8 * j, j ? b : a, all);
      }
    }
  }
  if (detect) { digitalWriteFast(DETECT, LOW); delayMicroseconds(40); }
  scanPad(pass & 3);
  if ((pass & 63) == 0) volume += 0.2f * (analogRead(VOLUME) / 1023.0f - volume);
}

// MCP4822-style DAC, 0-4095. Which connector carries the two CV outs is still unknown.
static void dacOut(int ch, int v) {
  static int last[2] = {-1, -1};
  if (v == last[ch]) return;
  last[ch] = v;
  SPI.beginTransaction(SPISettings(14000000, MSBFIRST, SPI_MODE0));
  digitalWriteFast(DAC_CS, LOW);
  SPI.transfer16(ch << 15 | 0x1000 | v);
  digitalWriteFast(DAC_CS, HIGH);
  SPI.endTransaction();
}
// Scaling is a guess until measured: 1 V per octave above C2, 1 mV per count.
[[maybe_unused]] static void cvOut(int ch, float note) { dacOut(ch, (int)clamp((note - 36) * (1000.0f / 12), 0, 4095)); }

// SCALE knob position 0-11. It has to move clearly into the next position, so it cannot flicker between two.
[[maybe_unused]] static int scaleNow(float scale) {
  static int at = -1;
  float k = scale * SCALES;
  if (at < 0 || k < at - 0.12f || k > at + 1.12f) at = scaleIndex(scale);
  return at;
}
static int voiceSwitch(int v) { // 0 top, 1 middle, 2 bottom
#ifdef MUTED
  if (fakeMode >= 0) return fakeMode;
#endif
  int s = digitalReadFast(SWITCH[v * 2]) | digitalReadFast(SWITCH[v * 2 + 1]) << 1;
  return s == 1 ? 0 : s == 3 ? 1 : 2;
}
static void padLeds(const uint8_t *level) {
  static int now[4] = {-1, -1, -1, -1};
  for (int i = 0; i < 4; i++)
    if (level[i] != now[i]) analogWrite(PAD_LED[i], now[i] = level[i]);
}
[[maybe_unused]] static void showBits(uint32_t v) { // shift register, only when something changed
  static uint32_t shown = 0xFFFFFFFF;
  if (v != shown) shift24(shown = v);
}

// ---------------------------------------------------------------- large effects memory
// Does not fit in the fast memory, and is not cleared at start. In the all-in-one firmware all share one block.
template <class T> using Same = T;
#ifdef PLUTO_ALL
#define BIG_MEMORY(type, name) \
  static_assert(sizeof(Same<type>) <= sizeof bigMemory, "bigMemory is too small"); \
  static Same<type> &name = reinterpret_cast<Same<type> &>(bigMemory)
#else
#define BIG_MEMORY(type, name) DMAMEM static Same<type> name
#endif

// ---------------------------------------------------------------- audio
// Each firmware provides this. It runs in the audio interrupt.
void renderAudio(float *left, float *right, int n);

static volatile float outGain = 0, peak = 0; // peak is measured before the volume control
static volatile uint32_t badSamples = 0;
static volatile bool ready = false; // audio interrupts start before setup()
static uint32_t testUntil = 0;      // muted self-test
static bool testing() { return millis() < testUntil; }

static float audioIn[2][AUDIO_BLOCK_SAMPLES]; // AUDIO IN jack
static InputGate inputGate;
static bool hearing = false; // something plays into the jack
static volatile float inPeak = 0;
static Outside outside() { return hearing ? Outside{audioIn[0], audioIn[1]} : Outside{}; } // call it in renderAudio()

static AudioInputI2S lineIn; // before the engine: the library runs them in this order
static audio_block_t *inQueue[2];
class Engine : public AudioStream {
public:
  Engine() : AudioStream(2, inQueue) {}
  void update() override {
    audio_block_t *in[2] = {receiveReadOnly(0), receiveReadOnly(1)};
    if (ready) {
      static const int16_t none[AUDIO_BLOCK_SAMPLES] = {};
      hearing = inputGate.take(in[0] ? in[0]->data : none, in[1] ? in[1]->data : none, audioIn[0], audioIn[1], AUDIO_BLOCK_SAMPLES);
      inPeak = fmaxf(inPeak, inputGate.peak);
    }
    for (auto b : in) if (b) release(b);
    if (!ready) return;
    static float ch[2][AUDIO_BLOCK_SAMPLES], g = 0;
    renderAudio(ch[0], ch[1], AUDIO_BLOCK_SAMPLES);
    audio_block_t *o[2] = {allocate(), allocate()};
    float pk = 0;
    for (int i = 0; i < AUDIO_BLOCK_SAMPLES; i++) {
      g += 0.0003f * (outGain - g);
      for (int c = 0; c < 2; c++) {
        float s = tanhf(ch[c][i]);
        if (!isfinite(s)) { s = 0; badSamples = badSamples + 1; }
        pk = fmaxf(pk, fabsf(s));
        if (o[c]) o[c]->data[i] = (int16_t)(s * g * 32000);
      }
    }
    peak = fmaxf(peak, pk);
    for (int c = 0; c < 2; c++)
      if (o[c]) { transmit(o[c], c); release(o[c]); }
  }
};
static Engine engine;
static AudioOutputI2S i2s;
static AudioConnection leftIn(lineIn, 0, engine, 0), rightIn(lineIn, 1, engine, 1), leftOut(engine, 0, i2s, 0), rightOut(engine, 1, i2s, 1);

// Silent start, then fade in. The self-test always stays muted.
// Building with -D MUTED keeps the output silent for good, for unattended checks (tools/check.sh).
static uint32_t silentUntil = 700;
static void updateVolume() {
#ifdef MUTED
  outGain = 0;
#else
  outGain = millis() < silentUntil || testing() ? 0 : volume * volume * 0.6f;
#endif
}

// ---------------------------------------------------------------- storage
// Two slots written alternately, one byte per loop pass. Codec supplies SIZE and check(). The stock
// firmware uses EEPROM bytes 48-59. Ours: Plus 256, Drone 512, Techno 1024, Turing 1536, Orbita 2048.
template <class Codec> struct Store {
  int base;
  uint32_t serial = 0;
  int writing = -1;
  uint8_t image[Codec::SIZE];
  explicit Store(int b) : base(b) {}
  bool load() { // leaves the newest valid image in `image`
    uint32_t best = 0;
    uint8_t b[Codec::SIZE];
    for (int s = 0; s < 2; s++) {
      for (int j = 0; j < Codec::SIZE; j++) b[j] = EEPROM.read(base + s * Codec::SIZE + j);
      uint32_t n = Codec::check(b);
      if (n > best) { best = n; memcpy(image, b, Codec::SIZE); }
    }
    serial = best;
    return best != 0;
  }
  bool busy() const { return writing >= 0; }
  void start() { writing = 0; } // call after filling `image` with serial `++serial`
  void run() {
    if (writing < 0) return;
    EEPROM.update(base + (serial & 1) * Codec::SIZE + writing, image[writing]);
    if (++writing == Codec::SIZE) writing = -1;
  }
};

// ---------------------------------------------------------------- start-up and serial commands
static void beginPins() {
  static bool done = false;
  if (done) return; // the all-in-one firmware comes here first
  done = true;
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
  for (int i = 0; i < 4; i++) { pinMode(TOUCH[i], OUTPUT_OPENDRAIN); digitalWrite(TOUCH[i], LOW); }
}
static void beginPluto() {
  beginPins();
  for (auto &b : padBase) b = 0;
  delay(5);
  for (int n = 0; n < 32; n++) // the pads must be free here
    for (int i = 0; i < 4; i++) { padBase[i] += padCycles(i); delayMicroseconds(50); }
  for (auto &b : padBase) b /= 32;
  volume = analogRead(VOLUME) / 1023.0f;
  scanInputs(true);
}
// The SGTL5000 audio chip forgets its settings whenever it loses power, so every start must configure it.
// Its headphone level stays at the stock firmware's maximum (0.8); the volume wheel works on the samples.
struct Codec : AudioControlSGTL5000 {
  uint16_t before = 0, after = 0; // power register: 7060 = just powered up, 40ff = running
  void begin() {
    Wire.begin();
    delay(5);
    before = read(0x30);
    for (int i = 0; i < 3 && after != 0x40FF; i++)
      if (enable()) after = read(0x30);
    inputSelect(AUDIO_INPUT_LINEIN);
    lineInLevel(0); // the least sensitive: full scale at 3.1 V peak to peak, so a phone at full volume fits
#ifndef MUTED
    volume(0.8f);
#endif
  }
};
static Codec codec;

static void beginAudio() { // last step of setup(), once everything the audio code uses is initialised
  AudioMemory(20);
  codec.begin();
  ready = true;
}

static uint32_t loops = 0;
static void (*statusHook)() = nullptr; // the all-in-one firmware adds a line
#ifdef MUTED
static void (*restartHook)(int) = nullptr; // keys A-J: start another firmware
#endif
// s = status, t = muted self-test for 0.8 s, T = for 4 s. `extra` prints what is specific to the firmware.
static void serialCommands(const char *name, void (*extra)()) {
  loops++;
  if (!Serial.available()) return;
  int c = Serial.read();
  if (c == 't') testUntil = millis() + 800;
  if (c == 'T') testUntil = millis() + 4000;
#ifdef MUTED // 1-4 tap a pad, 5-8 hold it for 1.5 s, 9 presses pads 1+2, 0 presses pads 3+4, a holds all four for 3.5 s
  if (c >= '1' && c <= '8') { fakePads = 1 << ((c - '1') & 3); fakeUntil = millis() + (c >= '5' ? 1500 : 100); }
  if (c == 'm') fakeMode = (fakeMode + 1) % 3;
  if (c >= 'A' && c <= 'J' && restartHook) restartHook(c - 'A');
  if (c == '9' || c == '0') { fakePads = c == '9' ? 3 : 12; fakeUntil = millis() + 100; }
  if (c == 'a') { fakePads = 15; fakeUntil = millis() + 3500; }
#endif
  if (c != 's') return;
  static uint32_t since = 0;
  uint32_t now = millis();
#ifdef MUTED
  Serial.printf("[MUTED BUILD] sound %d ", fakeMode);
#endif
  Serial.printf("%s gates %02x patched %02x pads %x switches %d %d volume %.2f\n", name, gates, patched, pads, voiceSwitch(0),
                voiceSwitch(1), volume);
  Serial.println("version " PLUTO_VERSION);
  Serial.printf("pads raw %lu %lu %lu %lu base %lu %lu %lu %lu\n", padRaw[0], padRaw[1], padRaw[2], padRaw[3], padBase[0],
                padBase[1], padBase[2], padBase[3]);
  Serial.printf("audio in %s peak %.4f\n", hearing ? "on" : "off", inPeak);
  inPeak = 0;
  Serial.printf("cpu max %.1f%% loops/s %lu peak %.3f bad %lu uptime %lu s\n", AudioProcessorUsageMax(),
                (uint32_t)(loops * 1000ull / max(1ul, now - since)), peak, badSamples, now / 1000);
  Serial.printf("audio chip %04x at start, %04x now\n", codec.before, codec.after);
  if (statusHook) statusHook();
  extra();
  Serial.print("knob moves:");
  for (auto &m : knobMoves) { Serial.printf(" %lu", m); m = 0; }
  Serial.print("\nstock settings bytes 48-59:");
  for (int i = 48; i < 60; i++) Serial.printf(" %d", EEPROM.read(i));
  Serial.println();
  if (CrashReport) Serial.print(CrashReport);
  AudioProcessorUsageMaxReset();
  loops = 0;
  since = now;
  peak = 0;
}
