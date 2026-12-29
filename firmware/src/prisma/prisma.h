// Prisma: seven oscillators per voice that detune, bloom into a chord and morph one by one.
// Detune and mix follow the curves measured in Adam Szabo's "How to Emulate the Super Saw"; the code is our own. No Arduino dependency.
#pragma once
#include <string.h>
#include "dsp.h"
#include "midi.h"

namespace prisma {
inline float soft(float x) { return x / sqrtf(1 + x * x); }

enum Filter { LOW_PASS, BAND_PASS, HIGH_PASS };
constexpr int OSC = 7, WAVES = 10, LEVELS = 10, ROWS = 3, PLACES = 4, CHORDS = 8;
// Level l holds 512 >> l harmonics, in a table that is at least eight times as long.
constexpr int BITS[LEVELS] = {12, 11, 10, 9, 9, 9, 9, 9, 9, 9};
constexpr int START[LEVELS] = {0, 4097, 6146, 7171, 7684, 8197, 8710, 9223, 9736, 10249}; // one extra sample each, for the interpolation
constexpr int TABLE = 10762;
// Each row starts with the saw: 0 analog, 1 voices and glass, 2 digital
constexpr int ROW[ROWS][PLACES] = {{0, 1, 2, 3}, {0, 4, 5, 6}, {0, 7, 8, 9}};
// Where the seven go at full bloom, in semitones
constexpr float CHORD[CHORDS][OSC] = {{-24, -12, -12, 0, 12, 12, 24}, {-17, -12, -5, 0, 7, 12, 19}, {-12, -8, -5, 0, 4, 7, 12}, {-12, -9, -5, 0, 3, 7, 12},
                                      {-12, -8, -5, 0, 7, 11, 14}, {-12, -9, -5, 0, 7, 10, 14}, {-12, -7, -5, 0, 5, 7, 14}, {-12, -8, -5, 0, 6, 11, 14}};
constexpr float SPREAD[OSC] = {-0.11002313f, -0.06288439f, -0.01952356f, 0, 0.01991221f, 0.06216538f, 0.10745242f}; // measured at full detune

inline float detuneAmount(float knob) { // measured points of the detune knob
  static const float X[18] = {0, .055f, .118f, .181f, .244f, .307f, .370f, .433f, .496f, .559f, .622f, .685f, .748f, .811f, .874f, .937f, .97f, 1};
  static const float Y[18] = {0, .0097f, .022f, .034f, .0468f, .0591f, .0715f, .0839f, .0967f, .1215f, .1471f, .1935f, .2434f, .2934f, .3433f, .3928f, .62f, 1};
  knob = clamp(knob, 0, 1);
  int i = 0;
  while (i < 16 && knob > X[i + 1]) i++;
  return Y[i] + (Y[i + 1] - Y[i]) * (knob - X[i]) / (X[i + 1] - X[i]);
}
// Semitones of oscillator i. The first half of the knob detunes, the second half opens the chord.
inline float place(int i, float bloom, int chord) {
  bloom = clamp(bloom, 0, 1);
  if (bloom <= 0.5f) return 12 * log2f(1 + SPREAD[i] * detuneAmount(bloom * 2 * 0.95f));
  float u = clamp((bloom - 0.5f) / 0.42f, 0, 1), a = 12 * log2f(1 + SPREAD[i] * detuneAmount(0.95f)); // the last bit of the knob is all chord
  u = u * u * (3 - 2 * u);
  return a * (1 - 0.8f * u) + CHORD[chord][i] * u;
}

struct Play { // set by the control loop, 0..1 unless noted
  volatile float bloom = 0.3f, mix = 0.7f, wave = 0, prism = 0;
  volatile float attack = 0.1f, release = 0.4f, cutoff = 0.8f, resonance = 0.1f;
  volatile float sixteenth = 0; // seconds; with an outside clock the echoes keep to note values
  volatile float fold = 0, sync = 0, time = 0.6f, intensity = 0.2f, swell = 1, bend = 0, pressure = 0;
  volatile float moon[5] = {0.5f, 0.5f, 0.5f, 0.5f, 0.5f}; // they move the oscillators along the row of waves
  volatile int chord = 0, row = 0, filter = LOW_PASS;
  volatile bool open = false, rise = false, gate = false, freeze = false;
  volatile uint32_t trigs = 0; // one more: the envelopes start again
};

struct Memory { int16_t wave[WAVES][TABLE]; int16_t delay[2][32768]; float sine[4096], sum[4096]; };

// ---------------------------------------------------------------- the waves, built once at start-up
constexpr float FULL = 1.6f / 32767; // value of one step in the tables
inline float harmonic(int w, int k) { // strength of harmonic k
  float f = k;
  auto bump = [&](float at, float width) { float d = (f - at) / width; return expf(-d * d); };
  switch (w) {
    case 0: return 1 / f;                                                                          // saw
    case 1: return sinf(3.14159265f * f * 0.25f) / f;                                              // pulse
    case 2: return k & 1 ? 1 / f : 0;                                                              // square
    case 3: return k & 1 ? (k & 2 ? -1 : 1) / (f * f) : 0;                                         // triangle
    case 4: return (0.25f + 1.6f * bump(3, 1.6f) + 1.8f * bump(9, 2.2f) + bump(22, 4)) / f;        // "ah"
    case 5: return (0.12f + 0.8f * bump(1, 1.2f) + 2.2f * bump(15, 2.5f) + 2 * bump(24, 5)) / f;   // "ee"
    case 6: return k == 1 ? 1 : k == 4 ? .35f : k == 7 ? .3f : k == 12 ? .22f : k == 19 ? .14f : k == 31 ? .07f : 0; // glass
    case 9: return (k % 5 == 1 ? 1 : k % 5 == 3 ? -0.7f : 0) / sqrtf(f) * expf(-f / 60);           // buzzing metal
  }
  return 0;
}
inline void build(Memory &m) {
  constexpr int N = 4096, Q = N / 4;
  static const float STEPS[16] = {0, .7f, .2f, 1, -.3f, .5f, .9f, -.1f, .1f, -.8f, .4f, -1, -.2f, -.6f, -.9f, .3f};
  const float *sine = m.sine;
  for (int i = 0; i < N; i++) m.sine[i] = sinf(TAU_F * i / N);
  for (int w = 0; w < WAVES; w++) {
    float a[513] = {}, b[513] = {}, energy = 0;
    for (int k = 1; k <= 512; k++) a[k] = harmonic(w, k);
    if (w == 7 || w == 8) // a folded sine and a staircase: measure their first harmonics
      for (int k = 1; k <= 48; k++) for (int i = 0; i < N; i += 4) {
        float x = w == 7 ? sine[(int)(N + 2900 * sine[i]) & (N - 1)] : STEPS[i * 16 / N];
        a[k] += x * sine[(i * k) & (N - 1)] * (8.0f / N);
        b[k] += x * sine[(i * k + Q) & (N - 1)] * (8.0f / N);
      }
    for (int k = 1; k <= 512; k++) energy += a[k] * a[k] + b[k] * b[k];
    float gain = 0.25f / sqrtf(energy / 2) / FULL; // all equally loud
    memset(m.sum, 0, sizeof m.sum);
    for (int l = LEVELS - 1, k = 1; l >= 0; l--) { // from one harmonic to 512
      for (; k <= 512 >> l; k++) {
        if (a[k] != 0) for (int i = 0; i < N; i++) m.sum[i] += a[k] * sine[(i * k) & (N - 1)];
        if (b[k] != 0) for (int i = 0; i < N; i++) m.sum[i] += b[k] * sine[(i * k + Q) & (N - 1)];
      }
      int n = 1 << BITS[l], hop = N / n;
      for (int i = 0; i <= n; i++) m.wave[w][START[l] + i] = (int16_t)clamp(m.sum[(i * hop) & (N - 1)] * gain, -32767, 32767);
    }
  }
}

// ---------------------------------------------------------------- one oscillator
struct Osc {
  uint32_t phase = 0, step = 0;
  float gl = 0, gr = 0, gainL = 0, gainR = 0, at = 0; // at: place in the row of waves, 0..3
};
struct Svf { // state-variable filter that stays stable while it moves
  float s1 = 0, s2 = 0;
  float tick(float x, float g, float k, int type) {
    float v1 = (s1 + g * (x - s2)) / (1 + g * (g + k)), v2 = s2 + g * v1;
    s1 = 2 * v1 - s1;
    s2 = 2 * v2 - s2;
    return type == LOW_PASS ? v2 : type == BAND_PASS ? v1 * (k + 0.35f) : x - k * v1 - v2;
  }
};
struct Fold { // folds the wave back at the edges; averaged between two samples against aliasing
  float x1 = 0, f1 = 1;
  float operator()(float x) {
    float f = cosf(x), d = x - x1, y = d > 0.01f || d < -0.01f ? (f1 - f) / d : sinf(0.5f * (x + x1));
    x1 = x;
    f1 = f;
    return y;
  }
};
struct Voice {
  Osc osc[OSC];
  Svf filter[2];
  Fold folder[2];
  float hpIn[2] = {}, hpOut[2] = {}, env = 0, envWas = 0, vel = 0, cut = 0.1f, damp = 1, foldNow = 0, syncNow = 0;
  bool gate = false, rising = false;
  uint32_t seen = 0;
};

struct Instrument {
  static constexpr int STEP = 32, SIZE = 32768;
  Outside outside, heard; // from AUDIO IN: for the whole call, and for the part at work
  Play play;
  midi::Keys keys;
  Memory *m;
  Voice voice[midi::Keys::VOICES];
  Rng rng;
  float bloom = 0.3f, rise = 0, gateNow = 1, amp = 1, still[5] = {}, wave = 0, length = 12000, wet = 0, dull[2] = {}, thin[2] = {}, dcIn[2] = {}, dcOut[2] = {};
  int w = 0;
  uint32_t trigsSeen = 0;

  explicit Instrument(Memory *mem) : m(mem) {} // call build() before the first note

  void render(float *left, float *right, int n) {
    for (int i = 0; i < n; i += STEP) { heard = outside.from(i); part(left + i, right + i, n - i < STEP ? n - i : STEP); }
  }

  static int levelFor(float hz) { // the highest harmonic stays below 24 kHz: what folds back is above 20 kHz
    int l = 0;
    while (l < LEVELS - 1 && hz * (512 >> l) > 24000) l++;
    return l;
  }

  void part(float *left, float *right, int n) {
    memset(left, 0, n * sizeof(float));
    memset(right, 0, n * sizeof(float));
    float sec = n / SR;
    rise += play.rise ? sec / 9 : -fminf(rise, sec / 0.25f); // nine seconds up, a quarter of a second down
    if (rise > 1) rise = 1;
    float bloomTo = play.open ? 1 : clamp(play.bloom + 0.3f * rise, 0, 1);
    bloom += clamp(bloomTo - bloom, -sec * 3, sec * 3);
    wave += 0.05f * (clamp(play.wave, 0, 1) - wave);
    for (int i = 0; i < 5; i++) if (!play.freeze) still[i] = play.moon[i];
    float offset[OSC], prism = clamp(play.prism, 0, 1), mix = clamp(play.mix, 0, 1);
    for (int i = 0; i < OSC; i++) offset[i] = place(i, bloom, play.chord) + play.bend + 12 * rise * rise;
    float centre = 0.99785f - 0.55366f * mix, side = clamp(-0.73764f * mix * mix + 1.2841f * mix + 0.044372f, 0, 1);
    float level = 0.62f / sqrtf(centre * centre + 6 * side * side + 0.35f);
    bool again = play.trigs != trigsSeen;
    trigsSeen = play.trigs;
    float up = 1 - expf(-1 / (SR * 0.0012f * powf(2500, clamp(play.attack, 0, 1)))), down = 1 - expf(-1 / (SR * 0.004f * powf(1200, clamp(play.release, 0, 1))));
    float res = clamp(play.resonance, 0, 1), damp = 2 - 1.93f * sqrtf(res) * (0.4f + 0.6f * res), foldTo = clamp(play.fold, 0, 1), syncTo = clamp(play.sync, 0, 1);
    const int *row = ROW[play.row];
    int type = play.filter;
    for (int v = 0; v < midi::Keys::VOICES; v++) {
      Voice &o = voice[v];
      const auto &k = keys.voice[v];
      if (k.starts != o.seen || (again && k.gate)) {
        bool fresh = k.starts != o.seen;
        o.seen = k.starts;
        o.vel = k.velocity / 127.0f;
        o.rising = true;
        if (!fresh || o.env < 0.001f) o.env = fminf(o.env, 0.25f); // again: from low, but without a click below
        if (fresh && o.env < 0.001f) for (auto &q : o.osc) { q.phase = rng.next(); q.gl = q.gr = 0; } // all start somewhere else
      }
      o.gate = k.gate;
      if (!o.gate) o.rising = false;
      if (!o.gate && o.env < 0.00003f) { o.env = o.envWas = 0; continue; }
      float syncWas = o.syncNow;
      o.foldNow += 0.08f * (foldTo - o.foldNow);
      o.syncNow += 0.08f * (syncTo - o.syncNow);
      bool syncing = o.syncNow > 0.002f || syncWas > 0.002f;
      float ratio = 1 + 5 * o.syncNow, window = fminf(1, o.syncNow * 12), lowest = 1e9f;
      uint32_t ratio16 = (uint32_t)(ratio * 65536);
      float bufL[STEP] = {}, bufR[STEP] = {};
      for (int i = 0; i < OSC; i++) {
        Osc &q = o.osc[i];
        float hz = noteHz(k.note + offset[i]);
        while (hz > 9000) hz *= 0.5f;
        lowest = fminf(lowest, hz);
        q.step = (uint32_t)(hz * (4294967296.0f / SR));
        // its own place in the row of waves: spread by PRISM, moved by one of the moons
        float own = prism * (0.9f * ((i * 3) % OSC - 3) / 3.0f + 1.6f * (2 * still[i % 5] - 1) * (i & 1 ? 1 : -1));
        q.at += 0.1f * (clamp(3 * wave + own, 0, 3) - q.at);
        int a = (int)fminf(q.at, 2.999f), l = levelFor(hz * (syncing ? ratio : 1)), bits = BITS[l], shift = 32 - bits;
        float x = q.at - a, pan = 0.5f + 0.42f * (i - 3) / 3.0f * (i & 1 ? 1 : -1), g = (i == 3 ? centre : side) * level;
        float toL = g * sqrtf(1 - pan) * 1.41f, toR = g * sqrtf(pan) * 1.41f, dl = (toL - q.gl) / n, dr = (toR - q.gr) / n;
        const int16_t *A = m->wave[row[a]] + START[l], *B = m->wave[row[a + 1]] + START[l];
        uint32_t ph = q.phase, step = q.step;
        float gl = q.gl, gr = q.gr;
        for (int s = 0; s < n; s++) {
          uint32_t p = syncing ? (uint32_t)(((uint64_t)ph * ratio16) >> 16) : ph;
          int at = p >> shift;
          float f = (p << bits) * (1 / 4294967296.0f);
          float ya = A[at] + (A[at + 1] - A[at]) * f, yb = B[at] + (B[at + 1] - B[at]) * f, y = (ya + (yb - ya) * x) * FULL;
          if (syncing) { float z = (float)(int32_t)(ph - 0x80000000u) * (1 / 2147483648.0f); z *= z; z *= z; y *= 1 - window * z; } // no step where it starts again
          gl += dl;
          gr += dr;
          bufL[s] += y * gl;
          bufR[s] += y * gr;
          ph += step;
        }
        q.phase = ph;
        q.gl = toL;
        q.gr = toR;
      }
      // the filter follows the keys half-way; pressure and hard notes open it
      float c = clamp(play.cutoff + 0.3f * play.pressure + 0.12f * (o.vel - 0.7f) + 0.35f * rise, 0, 1), hz = clamp(28 * powf(640, c) * exp2f((k.note - 60) / 24.0f), 20, 17000);
      float gTo = tanf(3.14159265f * hz / SR), dg, dd = (damp - o.damp) / n;
      if (o.env < 0.001f) o.cut = gTo;
      dg = (gTo - o.cut) * 0.25f / n;
      float hp = 1 - fminf(TAU_F * lowest * 0.7f / SR, 0.5f), drive = 1 + 9 * o.foldNow * o.foldNow + 3 * o.foldNow, dry = 1 - fminf(1, o.foldNow * 4), loud = 0.35f + 0.65f * o.vel;
      for (int s = 0; s < n; s++) {
        if (o.rising) { o.env += up * (1.25f - o.env); if (o.env >= 1) { o.env = 1; o.rising = false; } }
        else if (!o.gate) o.env -= down * o.env;
        o.envWas += 0.02f * (o.env - o.envWas); // rounds the corners: no clicks
        o.cut += dg;
        o.damp += dd;
        float e = o.envWas * loud;
        for (int c2 = 0; c2 < 2; c2++) {
          float x = c2 ? bufR[s] : bufL[s], h = x - o.hpIn[c2] + hp * o.hpOut[c2]; // nothing below the note
          o.hpIn[c2] = x;
          o.hpOut[c2] = h;
          if (o.foldNow > 0.001f) { float y = o.folder[c2](h * drive * 1.6f) * 0.24f; h = y + (h - y) * dry; } else o.folder[c2] = Fold();
          (c2 ? right : left)[s] += o.filter[c2].tick(h, o.cut, o.damp, type) * e;
        }
      }
    }
    if (heard) through(left, right, n, clamp(play.cutoff + 0.3f * play.pressure + 0.35f * rise, 0, 1), damp, foldTo, type);
    finish(left, right, n);
  }

  // Outside sound: folded, filtered, then into the echoes with everything else.
  Fold outerFold[2];
  Svf outerFilter[2];
  float outerCut = 0.1f, outerDamp = 1, outerFolded = 0;
  void through(float *left, float *right, int n, float c, float damp, float fold, int type) {
    float g = tanf(3.14159265f * clamp(28 * powf(640, c), 20, 17000) / SR);
    for (int s = 0; s < n; s++) {
      outerCut += 0.01f * (g - outerCut);
      outerDamp += 0.01f * (damp - outerDamp);
      outerFolded += 0.002f * (fold - outerFolded);
      float drive = 1 + 9 * outerFolded * outerFolded + 3 * outerFolded, dry = 1 - fminf(1, outerFolded * 4);
      for (int k = 0; k < 2; k++) {
        float x = (k ? heard.r : heard.l)[s] * 0.85f, y = outerFold[k](x * drive * 1.6f) * 0.3f;
        (k ? right : left)[s] += outerFilter[k].tick(y + (x - y) * dry, outerCut, outerDamp, type);
      }
    }
  }

  // Pad 3 chops with the moon; then echoes that cross over and blur into a wash.
  void finish(float *left, float *right, int n) {
    float gateTo = play.gate ? (play.moon[4] > 0.5f ? 1 : 0) : 1, swell = clamp(play.swell, 0, 1), k = clamp(play.intensity, 0, 1);
    float to = 900 * powf(34, clamp(play.time, 0, 1)), fb = 0.25f + 0.62f * k;
    if (play.sixteenth > 0) to = midi::snapTime(to / SR, play.sixteenth, 30600 / SR) * SR;
    for (int i = 0; i < n; i++) {
      gateNow += 0.006f * (gateTo - gateNow);
      amp += 0.002f * (swell - amp);
      wet += 0.001f * (k - wet);
      length += 0.0002f * (to - length);
      float g = gateNow * amp, in[2] = {left[i] * g, right[i] * g}, y[2];
      for (int c = 0; c < 2; c++) {
        float s = 0;
        static const float TAP[3] = {1, 0.781f, 0.557f}, G[3] = {0.62f, 0.3f, 0.22f};
        for (int t = 0; t < 3; t++) {
          float back = length * TAP[t] * (c ? 0.971f : 1) + 2;
          int b = (int)back;
          float f = back - b;
          const int16_t *d = m->delay[(c + t) & 1];
          float a = d[(w - b) & (SIZE - 1)], z = d[(w - b - 1) & (SIZE - 1)];
          s += (a + (z - a) * f) * (t == 1 ? -G[t] : G[t]);
        }
        y[c] = s * (1 / 20000.0f);
      }
      for (int c = 0; c < 2; c++) {
        dull[c] += 0.35f * (y[1 - c] - dull[c]);
        thin[c] += 0.02f * (dull[c] - thin[c]);
        m->delay[c][w] = (int16_t)(soft(in[c] * 0.8f + (dull[c] - thin[c]) * fb) * 20000);
        float v = in[c] + y[c] * wet * 1.2f, o = v - dcIn[c] + 0.9985f * dcOut[c];
        dcIn[c] = v;
        dcOut[c] = o;
        (c ? right : left)[i] = soft(o * 0.8f);
      }
      w = (w + 1) & (SIZE - 1);
    }
  }
};
} // namespace prisma
