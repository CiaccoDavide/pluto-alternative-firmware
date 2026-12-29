// A keyboard on either MIDI connection, for everything that is played with keys. Include after pluto.h.
#pragma once
#include "link.h"

// programs: how many sounds the SCALE knob chooses from, 0 if it does something else
static void take(synth::Player &player, const midi::Message &m, int programs) {
  noInterrupts(); // the audio reads the voices
  player.take(m);
  interrupts();
  if (player.cc >= 102 && player.cc <= 117) { int k = CC_KNOB[player.cc - 102]; control[k].set(player.ccValue / 127.0f, knob[k]); }
  if (player.program >= 0 && programs) control[K_SCALE].set((player.program % programs + 0.5f) / programs, knob[K_SCALE]);
  player.cc = player.program = -1;
}
[[maybe_unused]] static void readMidi(synth::Player &player, int programs, double dt) {
  readPorts(dt, [&](const midi::Message &m) { take(player, m, programs); });
}
