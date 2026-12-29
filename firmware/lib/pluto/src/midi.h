// MIDI input for the synths: byte parser, five voices, held keys, controllers. No Arduino dependency.
#pragma once
#include <stdint.h>
#include <string.h>

namespace midi {
enum Type : uint8_t { OFF = 0x80, ON = 0x90, KEY_PRESSURE = 0xA0, CONTROL = 0xB0, PROGRAM = 0xC0, PRESSURE = 0xD0, BEND = 0xE0,
                      SONG = 0xF2, CLOCK = 0xF8, START = 0xFA, CONTINUE = 0xFB, STOP = 0xFC };
struct Message { uint8_t type = 0, channel = 0, a = 0, b = 0; }; // channel 0-15; type 0 = none; from 0xF0 no channel

// Turns the bytes of a MIDI cable into messages. Handles running status, and clock bytes in the middle of a message:
// those (0xF8 and up) are single bytes, so whoever reads the cable looks at them first.
struct Parser {
  uint8_t status = 0, first = 0;
  bool have = false;
  uint32_t strays = 0; // data bytes that belong to nothing
  bool feed(uint8_t x, Message &m) {
    if (x >= 0xF8) return false; // clock, start, stop, active sensing
    if (x >= 0x80) { status = x < 0xF0 || x == 0xF0 || x == SONG ? x : 0; have = false; return false; }
    if (status == 0xF0) return false; // system exclusive
    if (!status) { strays++; return false; }
    uint8_t type = status < 0xF0 ? status & 0xF0 : status;
    if (type != PROGRAM && type != PRESSURE && !have) { first = x; have = true; return false; }
    m.type = type;
    m.channel = type < 0xF0 ? status & 15 : 0;
    m.a = have ? first : x;
    m.b = have ? x : 0;
    have = false;
    if (type == SONG) status = 0;
    if (m.type == ON && m.b == 0) m.type = OFF;
    return true;
  }
};

// The keys that are down, in the order in which they were pressed, and the voices that play them.
struct Keys {
  static constexpr int VOICES = 5, MAX = 32;
  struct Voice { uint8_t note = 60, velocity = 0; bool gate = false; uint32_t started = 0, starts = 0; };
  Voice voice[VOICES];
  uint8_t down[MAX] = {}, downVelocity[MAX] = {};
  int count = 0;
  int voices = VOICES; // how many are used
  bool pedal = false;
  uint8_t lastVelocity = 0;
  uint32_t clock = 0;

  bool isDown(uint8_t n) const { return memchr(down, n, count) != nullptr; }
  bool sounding() const { for (auto &v : voice) if (v.gate) return true; return false; }
  // Presses a key without starting a voice. An arpeggio uses it alone.
  void press(uint8_t n, uint8_t vel) {
    lift(n);
    if (count == MAX) lift(down[0]);
    down[count] = n;
    downVelocity[count++] = vel;
    lastVelocity = vel;
  }
  void lift(uint8_t n) {
    for (int i = 0; i < count; i++)
      if (down[i] == n) {
        memmove(down + i, down + i + 1, count - i - 1);
        memmove(downVelocity + i, downVelocity + i + 1, count - i - 1);
        count--;
        return;
      }
  }
  // Same note again: same voice. Otherwise the voice released longest ago, otherwise the oldest one.
  int start(uint8_t n, uint8_t vel) {
    int best = -1;
    for (int i = 0; i < voices; i++) if (voice[i].starts && voice[i].note == n) best = i;
    if (best < 0) {
      best = 0;
      for (int i = 1; i < voices; i++) {
        const Voice &a = voice[i], &z = voice[best];
        if (a.gate != z.gate ? !a.gate : a.started < z.started) best = i;
      }
    }
    Voice &v = voice[best];
    v.note = n;
    v.velocity = vel;
    v.gate = true;
    v.started = ++clock;
    v.starts++;
    return best;
  }
  void stop(uint8_t n) { for (auto &v : voice) if (v.note == n && v.gate) { v.gate = false; v.started = ++clock; } }
  void stopAll() { for (auto &v : voice) if (v.gate) { v.gate = false; v.started = ++clock; } }
  void setPedal(bool on) {
    pedal = on;
    if (!on) for (auto &v : voice) if (v.gate && !isDown(v.note)) { v.gate = false; v.started = ++clock; }
  }
  void on(uint8_t n, uint8_t vel, bool play = true) { press(n, vel); if (play) start(n, vel); }
  void off(uint8_t n) { lift(n); if (!pedal) stop(n); }
  void panic() { count = 0; pedal = false; stopAll(); }
};
} // namespace midi
