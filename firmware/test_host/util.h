#pragma once
#include <algorithm>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)
static int finish() { puts(fails ? "HOST TESTS FAILED" : "HOST TESTS PASS"); return fails != 0; }

struct Audio { std::vector<float> l, r; };
struct Stats { float peak = 0, rms = 0, dc = 0, jump = 0; bool finite = true; };
[[maybe_unused]] static Stats measure(const std::vector<float> &x, size_t from = 0, size_t to = SIZE_MAX) {
  Stats s; double sq = 0, sum = 0; to = std::min(to, x.size());
  for (size_t i = from; i < to; i++) {
    if (!std::isfinite(x[i])) { s.finite = false; return s; }
    s.peak = std::max(s.peak, fabsf(x[i])); sq += x[i] * x[i]; sum += x[i];
    if (i > from) s.jump = std::max(s.jump, fabsf(x[i] - x[i - 1]));
  }
  size_t n = std::max<size_t>(1, to - from); s.rms = sqrt(sq / n); s.dc = sum / n; return s;
}
[[maybe_unused]] static float power(const std::vector<float> &x, float hz, float sr, size_t from, size_t n) { // amplitude at one frequency, Hann window
  double re = 0, im = 0;
  for (size_t i = 0; i < n && from + i < x.size(); i++) { double w = .5 - .5 * cos(2 * M_PI * i / n), a = 2 * M_PI * hz * i / sr; re += w * x[from + i] * cos(a); im += w * x[from + i] * sin(a); }
  return 4 * sqrt(re * re + im * im) / n;
}
// Written only when WAV names a folder: soft-clipped like the firmware, 16-bit stereo.
[[maybe_unused]] static void wav(const char *name, const Audio &a) {
  const char *d = getenv("WAV"); if (!d) return;
  FILE *f = fopen((std::string(d) + "/" + name + ".wav").c_str(), "wb"); if (!f) return;
  uint32_t n = a.l.size() * 4, sr = 44118; auto u4 = [&](uint32_t v) { fwrite(&v, 4, 1, f); }; auto u2 = [&](uint16_t v) { fwrite(&v, 2, 1, f); };
  fwrite("RIFF", 4, 1, f); u4(36 + n); fwrite("WAVEfmt ", 8, 1, f); u4(16); u2(1); u2(2); u4(sr); u4(sr * 4); u2(4); u2(16); fwrite("data", 4, 1, f); u4(n);
  for (size_t i = 0; i < a.l.size(); i++) { u2((int16_t)(tanhf(a.l[i]) * 32000)); u2((int16_t)(tanhf(a.r[i]) * 32000)); }
  fclose(f);
}
