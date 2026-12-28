// A room: four delay lines that feed each other through a matrix that keeps energy, so with feedback below 1 it always dies away.
#pragma once
#include <math.h>
#include <stdint.h>

template <int N> struct Room { // N samples per line, a power of two
  int16_t (*line)[N];
  float dull[4] = {};
  int w = 0;
  explicit Room(int16_t (*memory)[N]) : line(memory) {}
  // lengths in samples, below N; tone: 1 bright, small dark
  void tick(float l, float r, const int *length, float feedback, float tone, float &outL, float &outR) {
    float sum = 0, y[4];
    for (int i = 0; i < 4; i++) {
      y[i] = line[i][(w - length[i]) & (N - 1)] * (1 / 24000.0f);
      dull[i] += tone * (y[i] - dull[i]);
      sum += dull[i];
    }
    for (int i = 0; i < 4; i++) {
      float x = 0.5f * (i & 1 ? r : l) + feedback * (dull[i] - 0.5f * sum);
      line[i][w] = (int16_t)(x / sqrtf(1 + x * x) * 24000);
    }
    w = (w + 1) & (N - 1);
    outL = y[0] - y[2];
    outR = y[1] - y[3];
  }
};
