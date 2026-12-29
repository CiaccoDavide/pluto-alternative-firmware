// The hardware around the fake Teensy: controls, jacks, cables, lights, pads. Pin map: docs/hardware.md
#include "Arduino.h"
#include "Audio.h"
#include "EEPROM.h"

uint8_t SimEeprom::data[4284];
uint32_t SimEeprom::writes = 0;

namespace {
int knobs[16] = {}, volumeWheel = 0; // 0-1023, mux A then mux B
int switches[2] = {};                // 0 top, 1 middle, 2 bottom
bool touched[4] = {};
uint8_t cables[8] = {};              // per input jack: which of the 8 outputs are connected
uint8_t outside = 0, outsideOn = 0;  // per input jack: an outside cable is connected / is high
bool pins[64] = {};
int modes[64] = {};
uint64_t chargingSince[4] = {};
uint32_t shifting = 0, latched = 0;
uint8_t padLight[4] = {};

uint64_t lightAt = 0, lightFrom = 0;
double lightOn[28] = {}; // cycles during which each light was on

void (*timer)() = nullptr;
uint64_t timerPeriod = 0, timerDue = 0;
bool inTimer = false, locked = false;

AudioStream *source = nullptr;
int16_t sound[2][AUDIO_BLOCK_SAMPLES], heard[2 * AUDIO_BLOCK_SAMPLES]; // what comes out, and what plays into AUDIO IN
bool playing = false;
audio_block_t pool[4];
bool taken[4] = {};

char text[8192], input[64];
int textLen = 0, inputLen = 0;
uint8_t notes[3 * 256];
int noteBytes = 0;
uint8_t fromUsb[1024], fromJack[1024]; // rings: what is played on the simulated Pluto
uint8_t toJack[4096];
int toJackLen = 0;
uint32_t usbIn = 0, usbOut = 0, jackIn = 0, jackOut = 0;

const int TOUCH_PIN[4] = {30, 29, 1, 0}, PAD_LIGHT[4] = {2, 3, 4, 5}, SWITCH_PIN[4] = {15, 33, 24, 25};

int channel() { return pins[38] | pins[37] << 1 | pins[36] << 2; }
bool jack(int j) {
  bool plugged = cables[j] || outside >> j & 1;
  if (!plugged) return pins[16] && j != 0 && j != 4; // the detect line reaches empty jacks, except SHUFFLE and DIRECTION
  return (latched >> 16 & cables[j]) || (outsideOn & outside) >> j & 1;
}
void countLight() {
  double d = (double)(sim::cycles - lightAt);
  lightAt = sim::cycles;
  if (d <= 0) return;
  for (int i = 0; i < 24; i++) if (latched >> i & 1) lightOn[i] += d;
  for (int i = 0; i < 4; i++) lightOn[24 + i] += d * padLight[i] / 255;
}
} // namespace

namespace sim {
uint64_t cycles = 0;
uint32_t seed = 0;

void spend(uint32_t n) {
  uint64_t end = cycles + n;
  if (timer && !inTimer && !locked) {
    while (timerDue <= end) {
      if (timerDue > cycles) cycles = timerDue;
      timerDue += timerPeriod;
      uint64_t from = cycles;
      inTimer = true;
      timer();
      inTimer = false;
      end += cycles - from; // the interrupted code finishes later
    }
  }
  cycles = end;
}
void lock(bool on) { locked = on; }

void write(int p, bool v) {
  spend(3);
  bool was = pins[p];
  pins[p] = v;
  if (p == 32 && v && !was) shifting = shifting << 1 | pins[28];
  if (p == 31 && v && !was) {
    uint32_t out = 0;
    for (int i = 0; i < 24; i++) // i-th bit sent: low byte first, each byte from its top bit
      if (shifting >> (23 - i) & 1) out |= 1u << (8 * (i / 8) + 7 - i % 8);
    if (out != latched) { countLight(); latched = out; }
  }
}
void mode(int p, int m) {
  spend(20);
  if (m == INPUT_PULLUP && modes[p] != m)
    for (int i = 0; i < 4; i++) if (TOUCH_PIN[i] == p) chargingSince[i] = cycles;
  modes[p] = m;
}
bool read(int p) {
  spend(8);
  if (p == 39) return !jack(channel());
  for (int i = 0; i < 4; i++) {
    if (TOUCH_PIN[i] == p) return cycles - chargingSince[i] >= (touched[i] ? 720u : 340u);
    if (SWITCH_PIN[i] == p) { int s = switches[i / 2]; return (s == 0 ? 1 : s == 1 ? 3 : 2) >> (i & 1) & 1; }
  }
  return pins[p];
}
int analog(int p) {
  spend(12000); // 20 us
  return p == 41 ? knobs[channel()] : p == 27 ? knobs[8 + channel()] : p == 26 ? volumeWheel : 0;
}
void pwm(int p, int v) {
  spend(100);
  for (int i = 0; i < 4; i++) if (PAD_LIGHT[i] == p) { countLight(); padLight[i] = v; }
}
void print(const char *s) { while (*s && textLen < (int)sizeof text - 1) text[textLen++] = *s++; }
int serialWaiting() { return inputLen; }
int serialRead() {
  if (!inputLen) return -1;
  int c = input[0];
  memmove(input, input + 1, --inputLen);
  return c;
}
void midi(int s, int a, int b) {
  if (noteBytes + 3 > (int)sizeof notes) return;
  notes[noteBytes++] = s; notes[noteBytes++] = a; notes[noteBytes++] = b;
}
bool midiIn(uint8_t *m) {
  if (usbOut == usbIn) return false;
  for (int i = 0; i < 3; i++) m[i] = fromUsb[(usbOut + i) & 1023];
  usbOut += 4;
  return true;
}
int jackWaiting() { return jackIn - jackOut; }
int jackRead() { return jackIn == jackOut ? -1 : fromJack[jackOut++ & 1023]; }
void jackWrite(uint8_t b) { if (toJackLen < (int)sizeof toJack) toJack[toJackLen++] = b; }
} // namespace sim

bool IntervalTimer::begin(void (*f)(), float us) {
  timer = f;
  timerPeriod = (uint64_t)(us * 600);
  timerDue = sim::cycles + timerPeriod;
  return true;
}
AudioStream::AudioStream(int, audio_block_t **) { source = this; }
audio_block_t *AudioStream::allocate() {
  for (int i = 0; i < 4; i++) if (!taken[i]) { taken[i] = true; return &pool[i]; }
  return nullptr;
}
audio_block_t *AudioStream::receiveReadOnly(unsigned int c) { // nothing at all: the firmware takes it as an empty jack
  audio_block_t *b = playing ? allocate() : nullptr;
  if (b) memcpy(b->data, heard + c * AUDIO_BLOCK_SAMPLES, sizeof b->data);
  return b;
}
void AudioStream::transmit(audio_block_t *b, int c) { memcpy(sound[c], b->data, sizeof sound[c]); }
void AudioStream::release(audio_block_t *b) { taken[b - pool] = false; }

// ---------------------------------------------------------------- called from JavaScript
#define API(name) extern "C" __attribute__((export_name(#name), used))
API(sim_knob) void sim_knob(int i, int v) { (i == 16 ? volumeWheel : knobs[i]) = v; }
API(sim_switch) void sim_switch(int i, int v) { switches[i] = v; }
API(sim_pad) void sim_pad(int i, int on) { touched[i] = on; }
API(sim_cables) void sim_cables(int in, int outputs) { cables[in] = outputs; }
API(sim_outside) void sim_outside(int plugged, int high) { outside = plugged; outsideOn = high; }
API(sim_eeprom) uint8_t *sim_eeprom() { return SimEeprom::data; }
API(sim_eeprom_writes) uint32_t sim_eeprom_writes() { return SimEeprom::writes; }
API(sim_key) void sim_key(int c) { if (inputLen < (int)sizeof input) input[inputLen++] = c; }
API(sim_midi) void sim_midi(int s, int a, int b) {
  if (usbIn - usbOut >= 1024) return;
  uint8_t m[3] = {(uint8_t)s, (uint8_t)a, (uint8_t)b};
  for (int i = 0; i < 3; i++) fromUsb[(usbIn + i) & 1023] = m[i];
  usbIn += 4;
}
API(sim_jack) void sim_jack(int b) { if (jackIn - jackOut < 1024) fromJack[jackIn++ & 1023] = b; }
API(sim_text) char *sim_text() { text[textLen] = 0; textLen = 0; return text; }
API(sim_notes) uint8_t *sim_notes() { return notes; }
API(sim_note_bytes) int sim_note_bytes() { int n = noteBytes; noteBytes = 0; return n; }
API(sim_jack_out) uint8_t *sim_jack_out() { return toJack; }
API(sim_jack_out_bytes) int sim_jack_out_bytes() { int n = toJackLen; toJackLen = 0; return n; }
API(sim_jacks) int sim_jacks() { return latched >> 16; }
API(sim_start) void sim_start(uint32_t seed) { // fill the EEPROM and set the controls first
  sim::seed = seed;
  setup();
  lightFrom = lightAt = sim::cycles;
}
API(sim_audio_in) int16_t *sim_audio_in(int on) { playing = on; return heard; } // 128 left samples, then 128 right, for the next block
static double blockEnd = 0;
API(sim_block) int16_t *sim_block() { // 128 stereo samples: 128 left, then 128 right
  if (!blockEnd) blockEnd = (double)sim::cycles;
  blockEnd += 600e6 * AUDIO_BLOCK_SAMPLES / 44100;
  while (sim::cycles < blockEnd) { loop(); sim::spend(3000); }
  if (source) source->update();
  return sound[0];
}
static float lights[28];
API(sim_lights) float *sim_lights() { // average brightness since the last call: 24 shift register bits, 4 pad lights
  countLight();
  double d = (double)(sim::cycles - lightFrom);
  for (int i = 0; i < 28; i++) { lights[i] = d > 0 ? (float)(lightOn[i] / d) : 0; lightOn[i] = 0; }
  lightFrom = sim::cycles;
  return lights;
}
