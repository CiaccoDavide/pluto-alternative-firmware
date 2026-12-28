// Pluto hardware probe (Teensy 4.1). Answers one-line commands over USB serial.
//   ?          identify
//   S          snapshot: S a0..a7 b0..b7 jacks sw touch0..3 volume battery sync
//   B xxxxxx   24-bit shift register pattern (hex)
//   P pin v    drive one of the patch-output candidate pins
//   I          I2C scan on pins 18/19
// Only pins that the stock firmware also drives are ever driven. Nothing is stored.
#include <Arduino.h>
#include <Wire.h>

static const uint8_t MUX_SEL[3] = {38, 37, 36};        // bit 0, 1, 2
static const uint8_t KNOB_A = 41, KNOB_B = 27, JACKS = 39;
static const uint8_t SWITCH[4] = {15, 33, 24, 25};
static const uint8_t TOUCH[4] = {30, 29, 1, 0};
static const uint8_t VOLUME = 26, BATTERY = 40, SYNC_IN = 22;
static const uint8_t SR_DATA = 28, SR_CLOCK = 32, SR_LATCH = 31;
static const uint8_t OUTS[5] = {2, 3, 4, 5, 16};

static void shift24(uint32_t v) {
  digitalWrite(SR_LATCH, LOW);
  for (int i = 0; i < 24; i++) { // stock order: low byte first
    uint8_t b = v >> (8 * (i / 8));
    digitalWrite(SR_DATA, (b >> (7 - i % 8)) & 1);
    delayMicroseconds(1);
    digitalWrite(SR_CLOCK, HIGH);
    delayMicroseconds(1);
    digitalWrite(SR_CLOCK, LOW);
  }
  digitalWrite(SR_LATCH, HIGH);
}

// Discharge the pad, then time how long the pull-up takes to charge it.
static uint32_t touchCycles(uint8_t pin) {
  pinMode(pin, OUTPUT_OPENDRAIN);
  digitalWrite(pin, LOW);
  delayMicroseconds(10);
  noInterrupts();
  uint32_t t = ARM_DWT_CYCCNT;
  pinMode(pin, INPUT_PULLUP);
  while (!digitalRead(pin) && ARM_DWT_CYCCNT - t < 30000) {}
  t = ARM_DWT_CYCCNT - t;
  interrupts();
  pinMode(pin, OUTPUT_OPENDRAIN);
  digitalWrite(pin, LOW);
  return t;
}

static void snapshot() {
  int a[8], b[8];
  unsigned jacks = 0, sw = 0;
  for (int c = 0; c < 8; c++) {
    for (int k = 0; k < 3; k++) digitalWrite(MUX_SEL[k], (c >> k) & 1);
    delayMicroseconds(30);
    analogRead(KNOB_A); // discard: lets the ADC settle on the new channel
    a[c] = analogRead(KNOB_A);
    analogRead(KNOB_B);
    b[c] = analogRead(KNOB_B);
    jacks |= digitalRead(JACKS) << c;
  }
  for (int i = 0; i < 4; i++) sw |= digitalRead(SWITCH[i]) << i;
  Serial.print("S");
  for (int v : a) Serial.printf(" %d", v);
  for (int v : b) Serial.printf(" %d", v);
  Serial.printf(" %u %u", jacks, sw);
  for (uint8_t p : TOUCH) {
    uint32_t sum = 0;
    for (int i = 0; i < 4; i++) sum += touchCycles(p);
    Serial.printf(" %lu", sum / 4);
  }
  int vol = analogRead(VOLUME), bat = analogRead(BATTERY);
  Serial.printf(" %d %d %d\n", vol, bat, digitalRead(SYNC_IN));
}

static void command(char *s) {
  if (s[0] == '?') Serial.println("PLUTO-PROBE 1");
  else if (s[0] == 'S') snapshot();
  else if (s[0] == 'B') { shift24(strtoul(s + 1, nullptr, 16) & 0xFFFFFF); Serial.println("OK"); }
  else if (s[0] == 'P') {
    int pin = -1, v = 0;
    sscanf(s + 1, "%d %d", &pin, &v);
    for (uint8_t p : OUTS)
      if (p == pin) { digitalWrite(p, v ? HIGH : LOW); Serial.println("OK"); return; }
    Serial.println("ERR pin not allowed");
  } else if (s[0] == 'I') {
    Wire.begin();
    Serial.print("I");
    for (int a = 8; a < 120; a++) {
      Wire.beginTransmission(a);
      if (Wire.endTransmission() == 0) Serial.printf(" %02x", a);
    }
    Wire.end();
    Serial.println();
  } else Serial.println("ERR");
}

void setup() {
  for (uint8_t p : MUX_SEL) pinMode(p, OUTPUT);
  pinMode(JACKS, INPUT_PULLUP);
  for (uint8_t p : SWITCH) pinMode(p, INPUT_PULLUP);
  pinMode(SYNC_IN, INPUT);
  for (uint8_t p : OUTS) { pinMode(p, OUTPUT); digitalWrite(p, LOW); }
  pinMode(SR_DATA, OUTPUT); pinMode(SR_CLOCK, OUTPUT); pinMode(SR_LATCH, OUTPUT);
  shift24(0);
  Serial.begin(115200);
}

void loop() {
  static char line[32];
  static size_t n = 0;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') { line[n] = 0; if (n) command(line); n = 0; }
    else if (n < sizeof line - 1) line[n++] = c;
  }
}
