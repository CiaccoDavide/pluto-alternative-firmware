#include <Arduino.h>
#include "midi.h"
static midi::Parser parser;
static uint32_t bytes = 0, clocks = 0, count[2] = {};
static int idle[2]; // level of the MIDI IN pin with a weak pull down, then up: 1 1 = driven high, as an idle MIDI line should be
static void show(const char *from, const midi::Message &m) {
  Serial.printf("%lu us %s ch %d type %02x %d %d\n", micros(), from, m.channel + 1, m.type, m.a, m.b);
}
void setup() {
  Serial.begin(115200);
  pinMode(34, INPUT_PULLDOWN); delay(5); idle[0] = digitalRead(34);
  pinMode(34, INPUT_PULLUP); delay(5); idle[1] = digitalRead(34);
  Serial8.begin(31250);
  for (int p : {2, 3, 4, 5}) pinMode(p, OUTPUT);
}
void loop() {
  static uint32_t lit = 0;
  while (Serial8.available()) {
    int x = Serial8.read();
    midi::Message m;
    bytes++;
    if (x == 0xF8) clocks++;
    if (parser.feed(x, m)) { count[0]++; lit = millis(); show("JACK", m); }
  }
  while (usbMIDI.read()) {
    midi::Message m;
    m.type = usbMIDI.getType(); m.channel = usbMIDI.getChannel() - 1; m.a = usbMIDI.getData1(); m.b = usbMIDI.getData2();
    if (m.type >= 0x80 && m.type < 0xF0) { count[1]++; lit = millis(); show("USB", m); }
  }
  for (int p : {2, 3, 4, 5}) digitalWrite(p, lit && millis() - lit < 100); // the four pad lights show traffic
  if (Serial.available() && Serial.read() == 's')
    Serial.printf("MIDI PROBE bytes %lu clocks %lu strays %lu jack %lu usb %lu idle %d %d uptime %lu s\n", bytes, clocks, parser.strays, count[0], count[1], idle[0], idle[1], millis() / 1000);
}
