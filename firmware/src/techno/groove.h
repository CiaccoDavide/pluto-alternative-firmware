// Techno clock, drum patterns and bass line. Runs inside the audio code, so timing is exact to the sample.
// No Arduino dependency.
#pragma once
#include "clock.h"
#include "dsp.h"

enum Drum { KICK, SNARE, HAT, PERC };

// Density (percent) at which each of the 16 steps starts to play. 255 = never.
static const uint8_t PATTERN[4][16] = {
    {3, 255, 88, 78, 14, 255, 92, 72, 8, 255, 66, 84, 18, 255, 60, 96}, // kick: four on the floor from 18%
    {70, 96, 88, 54, 6, 90, 62, 38, 80, 46, 86, 58, 4, 94, 72, 30},     // snare or clap: backbeat first
    {52, 74, 6, 80, 44, 84, 8, 70, 48, 78, 4, 82, 40, 88, 10, 66},      // hats: offbeats first
    {86, 48, 64, 6, 90, 56, 12, 70, 78, 24, 94, 18, 82, 36, 10, 60},    // percussion: syncopated
};

// Moon pulses are over long before the next step, so a pulse stays in force for the next n steps.
struct Hold {
  uint32_t until = 0;
  bool was = false;
  bool tick(bool in, uint32_t steps, int n) {
    if (in && !was) until = steps + n;
    was = in;
    return in || (int32_t)(until - steps) > 0;
  }
};

struct BassLine { // one bit per 16th step, plus which of the four knob notes each step plays
  uint16_t on = 0x5B6D, accent = 0x1108, slide = 0x0820, octave = 0x4004;
  uint32_t notes = 0x1B04C6E4; // 2 bits per step
  int note(int s) const { return notes >> (2 * s) & 3; }
  void randomize(Rng &r) {
    on = accent = slide = octave = 0;
    notes = 0;
    uint32_t prev = 0;
    for (int s = 0; s < 16; s++) {
      uint32_t n = s == 0 || r.uni() < 0.35f ? 0 : r.uni() < 0.3f ? prev : r.next() % 4; // the first note is home
      prev = n;
      notes |= n << (2 * s);
      if (s == 0 || r.uni() < 0.68f) on |= 1 << s;
      if (r.uni() < 0.22f) accent |= 1 << s;
      if (r.uni() < 0.2f) slide |= 1 << s;
      if (r.uni() < 0.14f) octave |= 1 << s;
    }
  }
};

struct Groove {
  // set by the control loop
  volatile float bpm = 125, density[4] = {0.3f, 0.1f, 0.2f, 0.1f}, spread = 0.5f;
  volatile bool external = false, bassExternal = false, fill = false, shift = false;
  volatile uint32_t pulses = 0, bassPulses = 0; // outside clock edges
  volatile uint8_t mutes = 0, rolls = 0;        // bit per drum
  BassLine line, previous;
  // with an outside MIDI clock; steer() is called before every block of audio
  volatile bool led = false, halted = false;
  volatile float ledHz = 8;      // steps per second
  volatile double target = 0;    // where the groove should be, in steps since the start
  volatile uint32_t starts = 0;  // changes when it begins again
  double place = 0;
  float move = 0;
  long index = -1;
  uint32_t started = 0;
  // state
  int step = -1, bassStep = -1;
  float pos = 1, halfAt = -1, since = 0;
  volatile float interval = 0.12f; // seconds per 16th, for the delay and gate lengths
  uint32_t seen = 0, bassSeen = 0;
  uint16_t flips[4] = {};
  volatile uint32_t steps = 0;
  Rng rng;

  struct Events { uint8_t hit = 0, accent = 0; bool bar = false, bass = false; int bassStep = 0; };

  bool plays(int d, int s) const {
    float den = density[d] + (fill && d != KICK ? 0.5f : 0);
    bool h = den > 0.02f && den * 100 >= PATTERN[d][s];
    if (den > 0.02f && flips[d] >> s & 1) h = !h;
    return h;
  }
  void newLine() { previous = line; line.randomize(rng); }
  void undo() { BassLine t = line; line = previous; previous = t; }

  float swing() const { return clamp((spread - 0.54f) / 0.46f, 0, 1) * 0.33f; } // up to a triplet feel
  // Swing makes every even step longer and every odd one shorter. Step and progress for a place on the straight grid, and back.
  static long warp(double place, float sw, float &progress) {
    double pair = floor(place / 2), u = place - 2 * pair;
    bool odd = u >= 1 + sw;
    progress = (float)(odd ? (u - 1 - sw) / (1 - sw) : u / (1 + sw));
    return (long)pair * 2 + odd;
  }
  double straight() const { // position for the clock that we send
    if (step < 0) return 0;
    float sw = swing();
    return (double)(steps - 1 - (step & 1)) + (step & 1 ? 1 + sw + pos * (1 - sw) : pos * (1 + sw));
  }
  // Follows the outside clock by running slightly faster or slower, so timing inside a block stays exact.
  void steer(int n) {
    if (!led || halted) return;
    float hz = fmaxf(ledHz, 0.1f), p;
    double off = target - place;
    bool again = starts != started;
    if (again || off > 0.5 || off < -0.5) {
      started = starts;
      place = target;
      index = warp(place, swing(), p) - (again ? 1 : 0);
      off = 0;
    }
    move = hz / SR * (1 + clamp((float)off * SR / hz / n * 0.08f, -0.4f, 0.4f));
  }

  // One sample. dt in seconds.
  Events tick(float dt) {
    Events e;
    bool go = false;
    if (halted) { seen = pulses; bassSeen = bassPulses; halfAt = -1; return e; }
    since += dt;
    if (external) {
      if (pulses != seen) {
        seen = pulses;
        go = true;
        if (since > 0.02f && since < 2) interval = since;
      }
    } else if (led) {
      seen = pulses;
      interval = 1 / fmaxf(ledHz, 0.1f);
      place += move;
      long now = warp(place, swing(), pos);
      if (now > index) { index = now; go = true; step = (int)((now - 1) & 15); }
    } else {
      seen = pulses;
      float base = 15.0f / bpm;
      interval = base;
      float sw = swing();
      pos += dt / (base * (step & 1 ? 1 - sw : 1 + sw));
      if (pos >= 1) { pos -= 1; go = true; }
    }
    if (go) {
      step = (step + 1) & 15;
      steps = steps + 1;
      since = 0;
      halfAt = interval * 0.5f;
      if (step == 0) {
        e.bar = true;
        if (spread > 0.54f) for (auto &f : flips) f = 0;
        float amt = clamp((0.46f - spread) / 0.46f, 0, 1);
        for (int d = 0; d < 4; d++)
          if (rng.uni() < amt * 0.8f) {
            int s = rng.next() % 16;
            if (d != KICK || s & 3) flips[d] ^= 1 << s; // never move the main beats of the kick
          }
      }
      for (int d = 0; d < 4; d++)
        if (plays(d, step) || rolls >> d & 1) e.hit |= 1 << d;
      if ((step & 3) == 0) e.accent = 15;
      if (!bassExternal) { bassStep = step; e.bass = true; }
    } else if (rolls && halfAt > 0 && since >= halfAt) {
      halfAt = -1;
      e.hit |= rolls & ~(1 << KICK); // 32nds, but the kick stays on 16ths
    }
    if (bassExternal && bassPulses != bassSeen) { bassStep = (bassStep + 1) & 15; e.bass = true; }
    bassSeen = bassPulses;
    e.hit &= ~mutes;
    e.bassStep = (bassStep + (shift ? 2 : 0)) & 15;
    return e;
  }
};

// Pads: tap = mute, hold = roll, 1+2 = new bass line, 3+4 = undo.
struct TechnoPads {
  uint8_t mutes = 0, rolls = 0, last = 0, chord = 0;
  uint32_t downAt[4] = {};
  enum Action { NONE, MUTE, NEW_LINE, UNDO };
  Action update(uint32_t now, uint8_t pads) {
    Action a = NONE;
    uint8_t down = pads & ~last, up = last & ~pads;
    if (down && ((pads & 3) == 3 || (pads & 12) == 12) && !(chord & pads)) {
      a = (pads & 3) == 3 ? NEW_LINE : UNDO;
      chord |= (pads & 3) == 3 ? 3 : 12;
    }
    for (int i = 0; i < 4; i++) {
      uint8_t b = 1 << i;
      if (down & b) downAt[i] = now;
      if (pads & b && !(chord & b) && now - downAt[i] >= 300) rolls |= b;
      if (up & b) {
        if (!(chord & b) && !(rolls & b)) { mutes ^= b; if (a == NONE) a = MUTE; }
        rolls &= ~b;
      }
    }
    if (chord) rolls &= ~chord;
    if (!pads) chord = 0;
    last = pads;
    return a;
  }
};
