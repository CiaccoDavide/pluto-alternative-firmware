// Drone voices and effects. No Arduino dependency.
#pragma once
#include "dsp.h"

struct Svf { // state variable filter, band-pass output with unity peak gain
  float a = 0, b = 0;
  float band(float x, float g, float k) {
    float h = (x - (k + g) * a - b) / (1 + g * (g + k));
    float v = a + g * h;
    a = v + g * h;
    float l = b + g * v;
    b = l + g * v;
    return v * k;
  }
};

// Four notes sounding together.
struct Chord {
  enum { WARM, FM, CHOIR };
  // set by the control loop
  volatile float hz[4] = {110, 165, 220, 330}, level[4] = {1, 1, 1, 1};
  volatile float timbre = 0.3f, detune = 0.1f, amp = 1, turn = 0; // detune and turn: 0..1
  volatile int mode = WARM;
  bool mirror = false;
  // audio state
  float f[4] = {110, 165, 220, 330}, l[4] = {}, ph[4][3] = {}, mph[4] = {}, drift[4] = {}, goal[4] = {};
  float tim = 0.3f, det = 0.1f, am = 0, fade = 1;
  int cur = WARM;
  Svf vowel[2][3];
  float dc[2] = {};
  Rng rng;

  void render(float *L, float *R, int n) { // adds to L and R
    static const float SPREAD3[3] = {0, 1, -0.87f}, PAN[4] = {-0.7f, 0.25f, -0.25f, 0.7f};
    static const float VOWEL[5][3] = {{320, 800, 2300}, {500, 1000, 2500}, {750, 1200, 2600}, {500, 1850, 2550}, {300, 2250, 3000}}; // u o a e i
    float dt[4][3], gl[4], gr[4];
    float t = tim;
    for (int i = 0; i < 4; i++) {
      if (rng.uni() < 0.004f) goal[i] = rng.uni() * 2 - 1;   // slow, independent wandering
      drift[i] += 0.002f * (goal[i] - drift[i]);
      f[i] += 0.02f * (hz[i] - f[i]);                         // about 150 ms glide
      float cents = 3 + 37 * det;
      for (int k = 0; k < 3; k++) dt[i][k] = clamp(f[i], 15, 5000) * exp2f((SPREAD3[k] * cents + 4 * drift[i]) / 1200) / SR;
      float p = clamp((mirror ? -PAN[i] : PAN[i]) * cosf(TAU_F * 0.5f * turn), -1, 1); // turn swaps the sides
      gl[i] = sqrtf(0.5f - 0.5f * p);
      gr[i] = sqrtf(0.5f + 0.5f * p);
    }
    det += 0.05f * (detune - det);
    float goalTim = clamp(timbre, 0, 1), fadeGoal = cur == mode ? 1 : 0;
    float g[2][3], q[3] = {0.12f, 0.1f, 0.08f};
    if (cur == CHOIR) {
      float v = tim * 3.999f;
      int a = (int)v;
      for (int k = 0; k < 3; k++) g[0][k] = tanf(3.14159f * (VOWEL[a][k] + (v - a) * (VOWEL[a + 1][k] - VOWEL[a][k])) / SR);
    }
    for (int s = 0; s < n; s++) {
      t += 0.0012f * (goalTim - t);
      am += 0.0015f * (amp - am);
      fade += 0.003f * (fadeGoal - fade);
      float o[2] = {0, 0};
      for (int i = 0; i < 4; i++) {
        l[i] += 0.00004f * (level[i] - l[i]); // fades over about a second
        float x = 0;
        if (cur == FM) {
          mph[i] = wrap1(mph[i] + dt[i][0] * (i & 1 ? 2.0f : 1.0f));
          float m = sin1(mph[i]) * t * 0.7f; // index in cycles
          for (int k = 0; k < 2; k++) {
            ph[i][k] = wrap1(ph[i][k] + dt[i][k]);
            float p = ph[i][k] + m;
            x += sin1(p - floorf(p));
          }
          x *= 0.6f;
        } else {
          float sq = cur == CHOIR ? 1 : fminf(1, t * 1.6f);
          for (int k = 0; k < 3; k++) {
            float p = ph[i][k] = wrap1(ph[i][k] + dt[i][k]);
            float saw = 2 * p - 1 - blep(p, dt[i][k]);
            x += sq < 1 ? -sin1(p) + sq * (saw + sin1(p)) : saw; // sine sign follows the saw's fundamental
          }
          x *= 0.45f;
        }
        x *= l[i];
        o[0] += x * gl[i];
        o[1] += x * gr[i];
      }
      if (cur == CHOIR)
        for (int c = 0; c < 2; c++) {
          float x = o[c];
          o[c] = 2.6f * vowel[c][0].band(x, g[0][0], q[0]) + 2.0f * vowel[c][1].band(x, g[0][1], q[1]) + 1.4f * vowel[c][2].band(x, g[0][2], q[2]) + 0.12f * x;
        }
      for (int c = 0; c < 2; c++) { dc[c] += 0.0008f * (o[c] - dc[c]); o[c] -= dc[c]; } // FM makes an offset
      float a = am * fade * 0.17f;
      L[s] += o[0] * a;
      R[s] += o[1] * a;
    }
    tim = t;
    if (cur != mode && fade < 0.01f) { cur = mode; for (auto &c : vowel) for (auto &v : c) v = Svf(); } // change sound while silent
  }
};

// Long stereo delay, and an eight-line reverb with an octave-up path ("shimmer").
struct Space {
  static constexpr int DELAY = 64000, LINES = 8, LINE = 4096, GRAIN = 4096;
  struct Memory { int16_t delay[2][DELAY]; float line[LINES][LINE]; float grain[GRAIN]; };
  Memory *m;
  volatile float time = 0.3f, intensity = 0.4f, move = 0;
  int w = 0, gw = 0;
  uint32_t lw = 0; // the reverb lines need their own power-of-two position
  float len = 20000, mix = 0, rev = 1, damp[2] = {}, lp[LINES] = {}, gp = 0, slp = 0, hp = 0;
  explicit Space(Memory *mem) : m(mem) {}

  float tap(const int16_t *d, float back) const {
    float p = w - back;
    if (p < 0) p += DELAY;
    int a = (int)p;
    float fr = p - a;
    if (a >= DELAY) a -= DELAY;
    return (d[a] + (d[a + 1 >= DELAY ? 0 : a + 1] - d[a]) * fr) * (1.0f / 16000);
  }
  void render(float *L, float *R, int n) {
    static const int LEN[LINES] = {1931, 2213, 2473, 2767, 3049, 3343, 3659, 4001};
    float t = clamp(time, 0, 1), in = clamp(intensity, 0, 1);
    float want = 3000 + (DELAY - 6000) * (t > 0.5f ? (t - 0.5f) * 2 : 0.3f) * (1 - 0.02f * clamp(move, 0, 1));
    float revGoal = clamp((0.48f - t) * 4, 0, 1), fb = 0.92f * in, hold = 0.90f + 0.085f * in, shimmer = 0.35f * in * in;
    for (int i = 0; i < n; i++) {
      len += 0.0001f * (want - len);
      mix += 0.0005f * (in - mix);
      rev += 0.0005f * (revGoal - rev);
      // delay: each repeat changes side
      float a = tap(m->delay[0], len), b = tap(m->delay[1], len * 0.75f + 100);
      damp[0] += 0.3f * (a - damp[0]);
      damp[1] += 0.3f * (b - damp[1]);
      m->delay[0][w] = (int16_t)(tanhf(L[i] + damp[1] * fb) * 16000);
      m->delay[1][w] = (int16_t)(tanhf(R[i] + damp[0] * fb) * 16000);
      // reverb
      float o[LINES], sum = 0;
      for (int k = 0; k < LINES; k++) {
        o[k] = m->line[k][(lw - LEN[k]) & (LINE - 1)];
        lp[k] += 0.45f * (o[k] - lp[k]);
        sum += lp[k];
      }
      // octave up: two overlapping grains read at double speed
      gp += 1;
      if (gp >= GRAIN / 2) gp -= GRAIN / 2;
      float up = 0;
      for (int k = 0; k < 2; k++) {
        float p = gp + k * (GRAIN / 4);
        if (p >= GRAIN / 2) p -= GRAIN / 2;
        up += m->grain[(gw - GRAIN / 2 + (int)p) & (GRAIN - 1)] * (1 - fabsf(p / (GRAIN / 4) - 1));
      }
      slp += 0.25f * (up - slp);
      hp += 0.01f * (slp - hp); // no build-up of low frequencies
      float s = tanhf((slp - hp) * shimmer);
      m->grain[gw] = sum * 0.35f;
      gw = (gw + 1) & (GRAIN - 1);
      float mean = sum * (2.0f / LINES);
      for (int k = 0; k < LINES; k++) {
        float x = (k & 1 ? R[i] : L[i]) * 0.3f + s * 0.5f + (lp[k] - mean) * hold;
        m->line[k][lw & (LINE - 1)] = clamp(x, -4, 4);
      }
      float rl = (o[0] + o[2] + o[4] + o[6]) * 0.4f, rr = (o[1] + o[3] + o[5] + o[7]) * 0.4f;
      L[i] = L[i] * (1 - 0.4f * mix * rev) + mix * (a * (1 - rev) + rl * rev);
      R[i] = R[i] * (1 - 0.4f * mix * rev) + mix * (b * (1 - rev) + rr * rev);
      lw++;
      if (++w >= DELAY) w = 0;
    }
  }
};

// Keys that become the chords, and stay after they are let go. Up to four notes are for both chords, more go to the second.
struct HeldChord {
  uint8_t note[8] = {}, down = 0;
  int count = 0;
  bool active[2] = {false, false}; // false: the knobs choose
  void press(int n) {
    if (!down) count = 0; // a new chord
    down++;
    active[0] = active[1] = true;
    for (int i = 0; i < count; i++) if (note[i] == n) return;
    if (count < 8) note[count++] = n;
  }
  void lift() { if (down) down--; }
  float at(int chord, int i) const { // notes that are missing repeat an octave higher
    int from = chord && count > 4 ? 4 : 0, n = from ? count - 4 : count < 4 ? count : 4;
    float x = note[from + i % n] + 12 * (i / n);
    while (x > 96) x -= 12;
    return x;
  }
};

// Pads: tap switches note 1-4 of both chords on or off, holding swells it.
struct DronePads {
  uint8_t on = 15, last = 0, swell = 0;
  uint32_t downAt[4] = {};
  bool update(uint32_t now, uint8_t pads) { // true when the saved state changed
    bool changed = false;
    for (int i = 0; i < 4; i++) {
      bool d = pads >> i & 1, was = last >> i & 1;
      if (d && !was) downAt[i] = now;
      if (d && now - downAt[i] >= 300) swell |= 1 << i;
      if (!d && was) {
        if (!(swell >> i & 1)) { on ^= 1 << i; changed = true; }
        swell &= ~(1 << i);
      }
    }
    last = pads;
    return changed;
  }
  float level(int i) const { return swell >> i & 1 ? 1.8f : on >> i & 1 ? 1 : 0; }
};
