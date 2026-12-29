// Clock, moons, sequencers and scales. No Arduino dependency.
#pragma once
#include "clock.h"
#include "dsp.h"

struct Moons {
  float phase = 0;
  uint32_t count = 0;
  uint16_t pattern[5] = {0xFFFF, 0x5555, 0x1111, 0x9249, 0x0101};
  bool gate[5] = {};
  float hz = 1;
  uint32_t epoch = 0;
  float scale = 0;
  Rng rng;

  // Knobs 0..1. SPREAD right of noon: clock divisions. Left: evolving patterns. Noon: pattern locked.
  // With an outside clock, `grid` replaces the clock knob; its Stop silences the moons.
  void tick(float dt, float clock, float spread, float width, bool shuffle, const midi::Grid &grid = {}) {
    static const uint8_t DIV[5][5] = {{1, 2, 2, 4, 4}, {1, 2, 3, 4, 6}, {1, 2, 4, 6, 8}, {1, 3, 5, 7, 9}, {2, 4, 8, 12, 16}};
    hz = 0.25f * powf(2, 8 * clock); // 0.25 to 64 Hz
    bool restart = grid.epoch != epoch;
    epoch = grid.epoch;
    if (grid.halted) { for (bool &g : gate) g = false; return; }
    if (grid.on) {
      hz = fmaxf(grid.hz, 0.01f);
      uint32_t now = (uint32_t)grid.at;
      if (restart || grid.scale != scale || now < count) count = now;
      scale = grid.scale;
      phase = (float)(grid.at - now) + (now - count); // the loop below counts what is missing
      if (restart) { for (bool &g : gate) g = false; return; } // one pass of silence, so that the first step is a new edge
    } else phase += dt * hz;
    while (phase >= 1) {
      phase -= 1;
      count++;
      if (count % 16 == 0 && spread < 0.46f)
        for (auto &p : pattern)
          if (rng.uni() < (0.46f - spread) * 2.2f) p ^= 1 << (rng.next() % 16);
    }
    bool g[5];
    for (int i = 0; i < 5; i++) {
      float amt = width > 0.5f ? (width - 0.5f) * 2 * (i + 1) / 5 : (0.5f - width) * 2 * (5 - i) / 5;
      float period = 1 / hz;
      float pos;
      bool on = true;
      if (spread > 0.54f) {
        int row = (int)clamp((spread - 0.54f) / 0.46f * 5, 0, 4), d = DIV[row][i];
        pos = (count % d + phase) / d;
        period *= d;
      } else {
        pos = phase;
        on = pattern[i] >> (count % 16) & 1;
      }
      float w = clamp(fmaxf(0.05f + 0.85f * amt, 0.003f / period), 0, 0.9f); // at least 3 ms
      g[i] = on && pos < w;
    }
    for (int i = 0; i < 5; i++) gate[i] = g[shuffle ? (i + 4) % 5 : i];
  }
};

constexpr int SCALES = 12;
// Bit n = semitone n above C. Order follows the stock SCALE knob; the last slot is chromatic.
static const uint16_t SCALE[SCALES] = {0, 0x295, 0xAB5, 0x891, 0x5AD, 0x489, 0x091, 0x884, 0x211, 0x224, 0x890, 0xFFF};

inline int scaleIndex(float knob) { return (int)clamp(knob * SCALES, 0, SCALES - 1); }
inline float quantizeTo(float note, uint16_t allowed) { // allowed: bit n = semitone n above C; 0 = everything
  if (!allowed) return note;
  int c = (int)lroundf(note);
  for (int d = 0; d < 12; d++) {
    if (allowed >> ((c + 120 - d) % 12) & 1) return c - d;
    if (allowed >> ((c + d) % 12) & 1) return c + d;
  }
  return c;
}
inline float quantize(float note, int scale) { return quantizeTo(note, SCALE[scale]); }
