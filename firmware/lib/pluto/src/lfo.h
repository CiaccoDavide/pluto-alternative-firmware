// Five LFO "moons" sent through on/off jacks as 1-bit streams, and the logic that recognises which
// moon a cable brings to which input. No Arduino dependency.
#pragma once
#include "clock.h"
#include "dsp.h"

struct MoonLfos {
  float phase[5] = {0, 0.2f, 0.4f, 0.6f, 0.8f}, master = 0;
  float rnd[5][4] = {}; // four points of each random curve
  float raw[5] = {};
  volatile float value[5] = {}; // 0..1
  Rng rng;
  static constexpr float GOLDEN[5] = {1, 1.272f, 1.618f, 2.058f, 2.618f}; // powers of the golden ratio: never line up
  const float *ratio = GOLDEN;
  MoonLfos() { for (auto &r : rnd) for (float &x : r) x = rng.uni(); }

  static float rate(float knob) { return 0.0055f * powf(2, 11.83f * knob); } // 3 minutes to 20 Hz
  // width 0: ramp, 0.5: sine, 1: soft square
  static float shape(float p, float width) {
    if (width < 0.47f) { // the rise takes longer and longer, the fall gets shorter, and both straighten
      float a = (0.47f - width) / 0.47f, r = 0.5f + 0.45f * a, q = wrap1(p + 0.25f);
      float x = q < r ? q / r : (1 - q) / (1 - r);
      float round = 0.5f - 0.5f * cosf(TAU_F * 0.5f * x);
      return round + a * (x - round);
    }
    if (width > 0.53f) {
      float k = 1 + 12 * (width - 0.53f) / 0.47f;
      return 0.5f + 0.5f * tanhf(k * sin1(p)) / tanhf(k);
    }
    return 0.5f + 0.5f * sin1(p);
  }
  // rotate 0..1 slides every moon towards its left neighbour
  void tick(float dt, float clock, float spread, float width, float rotate, const midi::Grid &grid = {}) {
    move(dt, clock, clamp((spread - 0.54f) / 0.46f, 0, 1), clamp((0.46f - spread) / 0.4f, 0, 1), width, rotate, grid);
  }
  // far 0: together, evenly spaced; 1: each at its own rate. chance 0: regular; 1: random
  // With an outside clock, `grid` replaces the clock knob, and the first moon locks to it. After Stop they swing on.
  void move(float dt, float clock, float far, float chance, float width, float rotate, const midi::Grid &grid = {}) {
    bool timed = grid.on && grid.hz > 0, locked = timed && !grid.halted;
    float hz = timed ? grid.hz : rate(clock);
    master = locked ? (float)(grid.at - floor(grid.at)) : wrap1(master + fminf(dt * hz, 0.5f));
    for (int i = 0; i < 5; i++) {
      phase[i] += fminf(dt * hz * (1 + far * (ratio[i] - 1)), 0.5f);
      if (far == 0 || (locked && i == 0)) { // glide back to an even spacing instead of jumping
        float e = wrap1(master + i * 0.2f) - phase[i];
        e -= floorf(e + 0.5f);
        phase[i] += e * fminf(1, dt * 1.5f);
      }
      if (phase[i] >= 1) {
        phase[i] -= 1;
        for (int k = 0; k < 3; k++) rnd[i][k] = rnd[i][k + 1];
        rnd[i][3] = rng.uni();
      }
      if (phase[i] < 0) phase[i] += 1;
      float t = phase[i], *r = rnd[i];
      float curve = r[1] + 0.5f * t * (r[2] - r[0] + t * (2 * r[0] - 5 * r[1] + 4 * r[2] - r[3] + t * (3 * (r[1] - r[2]) + r[3] - r[0])));
      float s = shape(phase[i], width);
      raw[i] = clamp(s + chance * (curve - s), 0, 1);
    }
    rotate = clamp(rotate, 0, 1);
    for (int i = 0; i < 5; i++) value[i] = raw[i] + rotate * (raw[(i + 4) % 5] - raw[i]);
  }
};

// Turns the LFOs into 1-bit streams. The average of a stream is LOW_END + SPAN * value: it never stops
// toggling, so a cable can always be recognised. Random dither keeps equal LFOs distinguishable.
struct Streams {
  static constexpr float LOW_END = 0.1f, SPAN = 0.8f;
  float err[5] = {};
  Rng rng;
  uint8_t next(const volatile float *v) {
    uint8_t bits = 0;
    for (int i = 0; i < 5; i++) {
      err[i] += LOW_END + SPAN * v[i];
      if (err[i] + (rng.uni() - 0.5f) >= 0.5f) { err[i] -= 1; bits |= 1 << i; }
    }
    return bits;
  }
};

// Compares what the jacks read with what the moons sent, one call per frame. Jacks in `skip` were read too
// early in this frame and are left out.
struct CableFinder {
  static constexpr int WINDOW = 200, MAX_MISSES = 2; // 50 ms at 4 kHz
  volatile int8_t source[8] = {-1, -1, -1, -1, -1, -1, -1, -1}; // moon index or -1
  int8_t candidate[8] = {-1, -1, -1, -1, -1, -1, -1, -1};
  uint8_t miss[8][5] = {}, ones[8] = {};
  int n = 0;
  void frame(uint8_t sent, uint8_t read, uint8_t skip = 0) {
    for (int j = 0; j < 8; j++) {
      if (skip >> j & 1) continue;
      bool r = read >> j & 1;
      ones[j] += r;
      for (int m = 0; m < 5; m++) miss[j][m] += r != (sent >> m & 1);
    }
    if (++n < WINDOW) return;
    n = 0;
    for (int j = 0; j < 8; j++) {
      int best = 0;
      for (int m = 1; m < 5; m++) if (miss[j][m] < miss[j][best]) best = m;
      int8_t found = miss[j][best] <= MAX_MISSES && ones[j] >= 5 && ones[j] <= WINDOW - 5 ? best : -1;
      if (found == candidate[j]) source[j] = found; // two windows must agree
      candidate[j] = found;
      ones[j] = 0;
      for (auto &x : miss[j]) x = 0;
    }
  }
};

// One modulation input: the exact LFO if a moon is patched, otherwise a slow envelope from the gate.
struct ModInput {
  float env = 0, out = 0;
  bool lfo = false;
  float tick(float dt, int source, const volatile float *moons, bool gate) {
    lfo = source >= 0;
    env += ((gate && !lfo ? 1.0f : 0.0f) - env) * fminf(1, dt * (gate ? 5 : 1.2f));
    float want = lfo ? moons[source] : env;
    out += (want - out) * fminf(1, dt * 200); // hides the switch-over when a cable is recognised
    return out;
  }
};
