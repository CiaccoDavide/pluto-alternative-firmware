// MIDI from the jack and from USB, for the synths played over MIDI. Include after pluto.h.
// Knobs can be moved over MIDI too: read them with value(), not from knob[].
#pragma once
#include "pluto.h"
#include "synth.h"

static const uint8_t CC_KNOB[16] = {K_CLOCK, K_SPREAD, K_WIDTH, 2, 3, 0, 1, K_VOICE1, 10, 9, 7, 8, K_VOICE2, K_INTENSITY, K_TIME, K_SCALE}; // CC 102-117, as the stock firmware sends them
static synth::Control control[16];
static float value(int k) { return control[k].get(knob[k]); }
static midi::Parser cable;
static uint32_t fromJack = 0, fromUsb = 0;

// programs: how many sounds the SCALE knob chooses from, 0 if it does something else
static void take(synth::Player &player, const midi::Message &m, int programs) {
  noInterrupts(); // the audio reads the voices
  player.take(m);
  interrupts();
  if (player.cc >= 102 && player.cc <= 117) { int k = CC_KNOB[player.cc - 102]; control[k].set(player.ccValue / 127.0f, knob[k]); }
  if (player.program >= 0 && programs) control[K_SCALE].set((player.program % programs + 0.5f) / programs, knob[K_SCALE]);
  player.cc = player.program = -1;
}
static void readMidi(synth::Player &player, int programs) {
  midi::Message m;
  while (Serial8.available()) if (cable.feed(Serial8.read(), m)) { fromJack++; take(player, m, programs); }
  while (usbMIDI.read()) {
    m.type = usbMIDI.getType();
    m.channel = usbMIDI.getChannel() - 1;
    m.a = usbMIDI.getData1();
    m.b = usbMIDI.getData2();
    if (m.type < 0x80 || m.type >= 0xF0) continue;
    if (m.type == midi::ON && !m.b) m.type = midi::OFF;
    fromUsb++;
    take(player, m, programs);
  }
}
