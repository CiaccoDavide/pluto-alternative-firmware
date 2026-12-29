// Two looping shift registers in the spirit of the Music Thing Modular Turing Machine, written from
// scratch. No Arduino dependency.
#pragma once
#include "clock.h"
#include "dsp.h"

struct Register {
  uint16_t bits = 0xACE1;
  int length = 8;
  int write = -1; // 0 or 1: forced value of the next new bit
  static int lengthOf(float knob) { return 2 + (int)clamp(knob * 15, 0, 14); }
  static float flipChance(float knob) { return knob > 0.97f ? 0 : knob < 0.03f ? 1 : 1 - (knob - 0.03f) / 0.94f; }

  void step(Rng &r, float knob, bool locked, bool backwards) {
    float p = locked ? 0 : flipChance(knob);
    bool flip = p >= 1 || (p > 0 && r.uni() < p);
    int end = length - 1;
    int bit = (backwards ? bits & 1 : bits >> end & 1) ^ flip;
    if (write >= 0) { bit = write; write = -1; }
    if (backwards) bits = ((bits >> 1) & ~(1 << end)) | bit << end;
    else bits = bits << 1 | bit;
  }
  bool at(int i) const { return bits >> (i % length) & 1; } // bit i of the loop, 0 = newest
  float value() const { // eight bits of the loop, 0..1
    int v = 0;
    for (int i = 0; i < 8; i++) v |= at(i) << (7 - i);
    return v / 255.0f;
  }
  void mutate(Rng &r) { bits ^= 1 << (r.next() % length); }
};

// What the first four moons see of register 1. HYDRA is always the plain clock.
inline uint8_t moonBits(const Register &g, float spread, Rng &r) {
  uint8_t out = 16;
  int row = spread > 0.54f ? 1 + (int)clamp((spread - 0.54f) / 0.46f * 3, 0, 2) : 0;
  float chance = clamp((0.46f - spread) / 0.46f, 0, 1) * 0.5f;
  for (int i = 0; i < 4; i++) {
    bool a = g.at(i), b = row == 1 ? a && g.at(i + 1) : row == 2 ? a != g.at(i + 2) : row == 3 ? a || g.at(i + 3) : a;
    if (chance > 0 && r.uni() < chance) b = !b;
    out |= b << i;
  }
  return out;
}

struct TuringClock { // steps for both registers; register 2 runs at half speed
  float phase = 0, hz = 1;
  uint32_t count = 0;
  midi::Stepper stepper;
  static float rate(float knob) { return 0.5f * powf(2, 6 * knob); } // 0.5 to 32 steps a second
  static float gateLength(float width, float seconds) { return clamp(fmaxf((0.05f + 0.9f * width) * seconds, 0.005f), 0, 0.95f * seconds); }
  bool tick(float dt, float knob, const midi::Grid &grid = {}) {
    hz = rate(knob);
    if (grid.halted) return false;
    if (grid.on) {
      hz = fmaxf(grid.hz, 0.01f);
      phase = (float)(grid.at - floor(grid.at));
      uint32_t starts = stepper.epoch;
      if (!stepper.tick(grid)) return false;
      count = stepper.epoch != starts ? 0 : count + 1; // register 2 plays with the first step after Start
      return true;
    }
    phase += dt * hz;
    if (phase < 1) return false;
    phase -= floorf(phase);
    count++;
    return true;
  }
};

struct Memories {
  uint16_t slot[4][2] = {};
  uint8_t used = 0;
};

// Pads: tap 1 lock, 2 write a one, 3 write a zero, 4 mutate. Hold a pad for a second and release: recall
// that memory. Hold a pad and tap another: save to the held pad's memory.
struct TuringPads {
  enum Kind { NONE, LOCK, ONE, ZERO, MUTATE, RECALL, SAVE };
  struct Action { Kind kind = NONE; int slot = 0; };
  uint8_t last = 0;
  int first = -1;
  uint32_t downAt = 0;
  bool chord = false, holding = false;
  Action update(uint32_t now, uint8_t pads) {
    Action a;
    uint8_t down = pads & ~last;
    if (pads && !last) { first = __builtin_ctz(down); downAt = now; chord = false; }
    else if (down && !chord) { chord = true; a = {SAVE, first}; }
    holding = pads && !chord && now - downAt >= 1000;
    if (!pads && last && !chord) {
      uint32_t t = now - downAt;
      if (t >= 1000) a = {RECALL, first};
      else if (t < 500) a = {(Kind)(LOCK + first), first}; // in between: changed your mind, nothing happens
    }
    last = pads;
    return a;
  }
};
