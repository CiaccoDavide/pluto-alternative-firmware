// Voices and effects. No Arduino dependency, so test_host can render them on a computer.
#pragma once
#include "clock.h"
#include <math.h>
#include <stdint.h>
#include <string.h>

constexpr float SR = 44117.647f; // Teensy audio library sample rate
constexpr float TAU_F = 6.2831853f;

struct Rng {
  uint32_t s = 0x1234567;
  uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
  float uni() { return (next() >> 8) * (1.0f / 16777216.0f); }
};

inline float clamp(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
inline float noteHz(float n) { return 440.0f * powf(2.0f, (n - 69.0f) / 12.0f); }

// Sine of a phase in cycles, 0..1. Error below 0.0002, much faster than sinf.
inline float sin1(float p) {
  float x = p - 0.5f;               // -0.5..0.5, sin(2 pi p) = -sin(2 pi x)
  float y = x > 0.25f ? 0.5f - x : x < -0.25f ? -0.5f - x : x;
  float z = y * y;
  return -y * (6.2831853f + z * (-41.341702f + z * (81.605249f - 76.705860f * z)));
}
inline float wrap1(float p) { return p >= 1 ? p - 1 : p < 0 ? p + 1 : p; }
inline float blep(float t, float dt) { // rounds off the jump of a saw or pulse, against aliasing
  if (t < dt) { t /= dt; return t + t - t * t - 1; }
  if (t > 1 - dt) { t = (t - 1) / dt; return t * t + t + t + 1; }
  return 0;
}

// Sound from the AUDIO IN jack, for one call of render(). Empty: nothing is connected or it is silent, and then nothing changes.
struct Outside {
  const float *l = nullptr, *r = nullptr;
  explicit operator bool() const { return l != nullptr; }
  Outside from(int i) const { return l ? Outside{l + i, r + i} : Outside{}; }
};
// Decides whether something plays into the jack. An empty jack has a noise of about 0.00005, with peaks of 0.0002.
struct InputGate {
  static constexpr float OPEN = 0.0015f, STAY = 0.0007f, HOLD = 1.5f; // peaks, seconds
  float gain = 0, dc[2] = {}, peak = 0;
  int hold = 0;
  bool take(const int16_t *l, const int16_t *r, float *L, float *R, int n) { // false: treat it as silence
    peak = 0;
    for (int i = 0; i < n; i++) {
      float x[2] = {l[i] * (1 / 32768.0f), r[i] * (1 / 32768.0f)};
      for (int c = 0; c < 2; c++) { dc[c] += 0.0005f * (x[c] - dc[c]); x[c] -= dc[c]; peak = fmaxf(peak, fabsf(x[c])); }
      L[i] = x[0];
      R[i] = x[1];
    }
    if (peak > (hold > 0 ? STAY : OPEN)) hold = (int)(HOLD * SR); else hold = hold > n ? hold - n : 0;
    if (!hold && gain < 0.001f) { gain = 0; return false; }
    float goal = hold ? 1 : 0, speed = hold ? 0.02f : 0.0004f;
    for (int i = 0; i < n; i++) { gain += speed * (goal - gain); L[i] *= gain; R[i] *= gain; }
    return true;
  }
};

enum VoiceMode { CLASSIC, FM, PLUCK };

struct Voice {
  // set by the control loop
  volatile float hz = 110, timbre = 0;
  volatile bool gate = false;
  volatile uint32_t trigs = 0; // increment to retrigger
  volatile int mode = CLASSIC;
  volatile float loud = 1; // velocity
  // audio state
  float level = 1;
  float ph = 0, mph = 0, env = 0, tim = 0, last = 0;
  uint32_t seen = 0;
  int cur = CLASSIC, w = 0;
  float buf[2048] = {};
  Rng rng;

  void render(float *out, int n) {
    float f = clamp(hz, 20, 6000), dt = f / SR;
    if (mode != cur) { cur = mode; env = 0; memset(buf, 0, sizeof buf); }
    bool hit = trigs != seen;
    seen = trigs;
    if (hit && cur == PLUCK) { // one period of noise; brighter with timbre
      int len = (int)(SR / f) + 1;
      float lp = 0, c = 0.15f + 0.85f * clamp(timbre, 0, 1);
      for (int i = 0; i < len; i++) {
        lp += c * (rng.uni() * 2 - 1 - lp);
        buf[(w - 1 - i) & 2047] = lp * (1.3f - 0.6f * c);
      }
    }
    float target = gate ? 1.0f : 0.0f;
    float ec = gate ? 0.012f : 0.00012f; // ~2 ms attack, ~190 ms release
    if (hit) env *= 0.5f;                // small dip so repeated notes are audible
    float ratio = 1 + floorf(clamp(timbre, 0, 1) * 4.99f) * 0.5f;
    for (int i = 0; i < n; i++) {
      env += ec * (target - env);
      tim += 0.002f * (clamp(timbre, 0, 1) - tim);
      float s;
      if (cur == PLUCK) {
        float damp = 0.5f - 0.42f * tim, d = SR / f - damp;
        int di = (int)d;
        float fr = d - di;
        float y = buf[(w - di) & 2047] * (1 - fr) + buf[(w - di - 1) & 2047] * fr;
        float v = ((1 - damp) * y + damp * last) * 0.997f;
        last = y;
        buf[w] = v;
        w = (w + 1) & 2047;
        out[i] = v * 0.9f;
        continue;
      }
      ph += dt;
      if (ph >= 1) ph -= 1;
      if (cur == FM) {
        mph += dt * ratio;
        if (mph >= 1) mph -= 1;
        s = sinf(TAU_F * ph + 6.0f * tim * env * sinf(TAU_F * mph)) * 0.8f;
      } else {
        float sine = sinf(TAU_F * ph), tri = 1 - 4 * fabsf(ph - 0.5f);
        float saw = (2 * ph - 1 - blep(ph, dt)) * 0.7f;
        // tri is a quarter period away from sine; read it shifted so the blend stays in phase
        float p2 = ph + 0.25f;
        if (p2 >= 1) p2 -= 1;
        tri = 1 - 4 * fabsf(p2 - 0.5f);
        s = tim < 0.5f ? sine + (tri - sine) * tim * 2 : tri + (saw - tri) * (tim * 2 - 1);
      }
      out[i] = s * env * 0.8f;
    }
    if (level != 1 || loud != 1) {
      if (fabsf(loud - level) < 0.001f) level = loud;
      for (int i = 0; i < n; i++) { level += 0.01f * (loud - level); out[i] *= level; }
    }
  }
};

struct Effects {
  volatile float sixteenth = 0; // seconds; with an outside clock the echoes keep to note values
  static constexpr int N = 52000; // about 1.18 s
  volatile float intensity = 0, time = 0.7f;
  float *d; // N floats supplied by the caller
  int w = 0;
  float len = 10000, lp = 0, mix = 0, rev = 0;
  float c[4][1700] = {}, cl[4] = {}, ap[2][600] = {};
  int ci[4] = {}, ai[2] = {};
  explicit Effects(float *mem) : d(mem) {}

  // The voices are in `left`. Outside sound joins them; what differs between its two sides stays outside the effects.
  void render(float *left, float *right, int n, Outside o) {
    if (o) for (int i = 0; i < n; i++) left[i] += 0.5f * (o.l[i] + o.r[i]);
    render(left, n);
    memcpy(right, left, n * sizeof *left);
    if (o) for (int i = 0; i < n; i++) { float side = 0.5f * (o.l[i] - o.r[i]); left[i] += side; right[i] -= side; }
  }
  void render(float *io, int n) {
    static const int CL[4] = {1116, 1277, 1422, 1617}, AL[2] = {556, 341};
    float t = clamp(time, 0, 1), in = clamp(intensity, 0, 1);
    float want = 600 + (N - 1000) * (t > 0.5f ? (t - 0.5f) * 2 : 0.25f);
    if (sixteenth > 0) want = midi::snapTime(want / SR, sixteenth, (N - 10) / SR) * SR;
    float revT = clamp((0.48f - t) * 4, 0, 1), fb = in * 0.92f;
    float rfb = 0.78f + 0.19f * in;
    for (int i = 0; i < n; i++) {
      len += 0.0002f * (want - len);
      mix += 0.001f * (in - mix);
      rev += 0.001f * (revT - rev);
      float x = io[i];
      float p = w - len;
      if (p < 0) p += N;
      int a = (int)p;
      float fr = p - a;
      if (a >= N) a -= N;
      float y = d[a] * (1 - fr) + d[a + 1 >= N ? 0 : a + 1] * fr;
      lp += 0.35f * (y - lp); // darker with each repeat
      d[w] = tanhf(x + lp * fb);
      if (++w >= N) w = 0;
      float r = 0;
      for (int k = 0; k < 4; k++) {
        float &z = c[k][ci[k]];
        r += z;
        cl[k] = z * 0.7f + cl[k] * 0.3f;
        z = x * 0.25f + cl[k] * rfb;
        if (++ci[k] >= CL[k]) ci[k] = 0;
      }
      for (int k = 0; k < 2; k++) {
        float &z = ap[k][ai[k]], v = z - 0.5f * r;
        z = r + 0.5f * v;
        r = v;
        if (++ai[k] >= AL[k]) ai[k] = 0;
      }
      io[i] = x + mix * (y * (1 - rev) + r * 0.9f * rev);
    }
  }
};
