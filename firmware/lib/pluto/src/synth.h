// What the synths played over MIDI have in common: controllers, latching pads, stepping through held keys.
// No Arduino dependency.
#pragma once
#include "dsp.h"
#include "midi.h"

namespace synth {
// A knob that MIDI can take over, until the knob is turned.
struct Control {
  float remote = -1, at = 0;
  void set(float v, float knob) { remote = v; at = knob; }
  float get(float knob) {
    if (remote >= 0 && fabsf(knob - at) > 0.03f) remote = -1;
    return remote >= 0 ? remote : knob;
  }
};
// Knob divided into positions. It has to move clearly into the next one, so it cannot flicker between two.
struct Steps {
  int at = -1;
  int get(float knob, int n) {
    float k = knob * n;
    if (at < 0 || k < at - 0.12f || k > at + 1.12f) { at = (int)k; at = at >= n ? n - 1 : at < 0 ? 0 : at; }
    return at;
  }
};
// Hold: on for that long. Tap: stays on until the next touch.
struct Latch {
  static constexpr uint32_t TAP = 300; // ms
  bool on = false, last = false, stays = false;
  uint32_t since = 0;
  bool update(bool pad, uint32_t now) {
    if (pad && !last) { if (stays) on = stays = false; else { on = true; since = now; } }
    if (!pad && last && on) { if (now - since < TAP) stays = true; else on = false; }
    last = pad;
    return on;
  }
};

// Everything that arrives over MIDI, from the jack and from USB.
struct Player {
  midi::Keys *keys;
  explicit Player(midi::Keys *k) : keys(k) {}
  float bend = 0, wheel = 0, pressure = 0, volume = 1, expression = 1; // bend in semitones
  float touch[128] = {}, channel = 0; // aftertouch of single keys, and of the whole keyboard; `pressure` is the latest of both
  int program = -1;         // asked for since last looked at
  int cc = -1, ccValue = 0; // other controllers, one at a time
  bool stepping = false;    // keys only choose the notes; step() plays them
  bool waiting[128] = {};   // let go while the pedal was down
  uint32_t messages = 0, steps = 0;
  int stepNote = -1, stepAt = 0;

  void lift(int n) { waiting[n] = false; keys->off(n); }
  void setPedal(bool on) {
    if (!on) for (int n = 0; n < 128; n++) if (waiting[n]) lift(n);
    keys->setPedal(on);
  }
  void silence() { memset(waiting, 0, sizeof waiting); keys->panic(); stepNote = -1; }
  void take(const midi::Message &m) {
    messages++;
    if (m.type == midi::ON) { waiting[m.a] = false; touch[m.a] = 0; keys->on(m.a, m.b, !stepping); }
    if (m.type == midi::OFF) {
      if (stepping && keys->pedal) waiting[m.a] = keys->isDown(m.a); // the pedal holds the chord that is stepped through
      else if (stepping) keys->lift(m.a);
      else lift(m.a);
    }
    if (m.type == midi::BEND) bend = ((m.b << 7 | m.a) - 8192) / 4096.0f;
    if (m.type == midi::PRESSURE) pressure = channel = m.a / 127.0f;
    if (m.type == midi::KEY_PRESSURE) pressure = touch[m.a] = m.b / 127.0f;
    if (m.type == midi::PROGRAM) program = m.a;
    if (m.type != midi::CONTROL) return;
    switch (m.a) {
      case 1: wheel = m.b / 127.0f; break;
      case 7: volume = m.b / 127.0f; break;
      case 11: expression = m.b / 127.0f; break;
      case 64: setPedal(m.b >= 64); break;
      case 121: bend = wheel = pressure = channel = 0; memset(touch, 0, sizeof touch); expression = 1; setPedal(false); break;
      case 120: case 123: silence(); break;
      default: cc = m.a; ccValue = m.b;
    }
  }
  // A cable in the step jack: each rise plays the next held key.
  void setStepping(bool on) {
    if (on == stepping) return;
    if (!on) for (int n = 0; n < 128; n++) if (waiting[n]) { waiting[n] = false; keys->lift(n); }
    stepping = on;
    keys->stopAll();
    stepNote = -1;
    if (!on) for (int i = 0; i < keys->count; i++) keys->start(keys->down[i], keys->downVelocity[i]);
  }
  void step() {
    if (stepNote >= 0) keys->stop(stepNote);
    stepNote = -1;
    if (!keys->count) { stepAt = 0; return; }
    stepAt %= keys->count;
    stepNote = keys->down[stepAt];
    keys->start(stepNote, keys->downVelocity[stepAt]);
    stepAt++;
    steps++;
  }
  void idle() { if (stepping && stepNote >= 0 && !keys->isDown(stepNote)) { keys->stop(stepNote); stepNote = -1; } }
};
struct Rise { // turns a smooth moon or a gate into single events
  bool high = false;
  bool operator()(float v) {
    bool was = high;
    high = v > (high ? 0.4f : 0.6f);
    return high && !was;
  }
};
} // namespace synth
