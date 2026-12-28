// Saudade's five voices: recordings from bank.bin, played by a small group. No Arduino dependency.
#pragma once
#include "dsp.h"
#include "midi.h"

namespace saudade {
struct Zone { float root, gain, decay; uint32_t offset, samples, loop; int16_t loopValue; uint16_t loopStep; uint32_t top; };
static_assert(sizeof(Zone) == 32, "layout of bank.bin");
struct Bank { // made by tools/make_bank.py
  const uint8_t *data = nullptr;
  uint32_t sounds() const { uint32_t n; memcpy(&n, data + 4, 4); return n; }
  uint32_t size() const { uint32_t n; memcpy(&n, data + 12, 4); return n; }
  void range(int sound, int &first, int &count) const { uint16_t v[2]; memcpy(v, data + 16 + 4 * sound, 4); first = v[0]; count = v[1]; }
  Zone zone(int i) const { Zone z; memcpy(&z, data + 16 + 4 * sounds() + 32 * i, 32); return z; }
};

// Plays one recording at any speed: decodes 4-bit ADPCM, loops, interpolates.
struct Reader {
  static inline const int16_t STEPS[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
  static inline const int8_t MOVE[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
  const uint8_t *src = nullptr;
  Zone z = {};
  uint32_t pos = 0;
  int value = 0, step = 0, wait = 0; // wait: output samples until it begins
  float frac = 0, h[4] = {}, level = 1;
  bool looping = false;

  void start(const Bank &b, const Zone &zone, int delay) {
    z = zone;
    src = b.data + z.offset;
    pos = 0;
    value = 0;
    step = src[0];
    wait = delay;
    frac = 0;
    level = 1;
    looping = false;
    h[0] = h[1] = 0;
    h[2] = decode();
    h[3] = decode();
  }
  float decode() {
    if (pos >= z.samples) { pos = z.loop; value = z.loopValue; step = z.loopStep; }
    if (pos == z.loop) looping = true;
    int n = src[1 + (pos >> 1)] >> (pos & 1 ? 4 : 0) & 15, s = STEPS[step], d = s >> 3;
    pos++;
    if (n & 4) d += s;
    if (n & 2) d += s >> 1;
    if (n & 1) d += s >> 2;
    value += n & 8 ? -d : d;
    value = value > 32767 ? 32767 : value < -32768 ? -32768 : value;
    step += MOVE[n & 7];
    step = step < 0 ? 0 : step > 88 ? 88 : step;
    return value * (1.0f / 32768);
  }
  // `rate`: recorded samples per output sample. Adds to out.
  void render(float *out, int n, float rate, float gain) {
    if (!src) return;
    if (looping && z.decay > 0) level *= expf(-z.decay * n * rate / 22050); // a string that rings away: the loop is level, this is not
    gain *= z.gain * level;
    for (int i = 0; i < n; i++) {
      if (wait > 0) { wait--; continue; }
      float c1 = 0.5f * (h[2] - h[0]), c2 = h[0] - 2.5f * h[1] + 2 * h[2] - 0.5f * h[3], c3 = 0.5f * (h[3] - h[0]) + 1.5f * (h[1] - h[2]);
      out[i] += gain * (((c3 * frac + c2) * frac + c1) * frac + h[1]);
      frac += rate;
      while (frac >= 1) { frac -= 1; h[0] = h[1]; h[1] = h[2]; h[2] = h[3]; h[3] = decode(); }
    }
  }
};

struct Filter { // two-pole state variable filter
  float g = 0.1f, k = 1.4f, a = 0, s1 = 0, s2 = 0, low = 0, band = 0, high = 0;
  void set(float hz, float damping = 1.4f) { g = tanf(3.14159265f * clamp(hz, 10, 19000) / SR); k = damping; a = 1 / (1 + g * (g + k)); }
  void run(float x) {
    high = (x - (g + k) * s1 - s2) * a;
    band = g * high + s1; s1 = g * high + band;
    low = g * band + s2; s2 = g * band + low;
  }
};

// What the panel and the MIDI controllers ask for.
struct Play {
  volatile int sound = 0;
  volatile float attack = 0, release = 0.3f, dark = 1, weight = 0.5f, company = 0, octave = 0, bend = 0, bright = 0;
};
inline float attackSeconds(float k) { return 0.002f * powf(1500, clamp(k / 0.85f, 0, 1)); }   // 2 ms to 3 s
inline float releaseSeconds(float k) { return 0.03f * powf(500, clamp(k, 0, 1)); }            // 30 ms to 15 s
inline float spinUp(float k) { return clamp((k - 0.88f) / 0.12f, 0, 1); }                     // the end of ARRIVE

struct Voice {
  static constexpr int BLOCK = 32;
  Reader one, second, third, under; // the note, two more players, an octave below
  uint32_t seen = 0;
  bool gate = false, waiting = false;
  float env = 0, spin = 0, velocity = 0, note = 60, pan = 0, detune[2] = {}, loud = 0, group = 0, sub = 0;
  Filter dark, thin;
  Rng rng;

  void begin(const Bank &b, int sound, float n, int vel, float attack) {
    note = n;
    velocity = vel / 127.0f;
    env = 0;
    spin = spinUp(attack);
    int first, count, at = 0;
    b.range(sound, first, count);
    while (at < count - 1 && b.zone(first + at).top < n) at++;
    // the others read a neighbouring recording if there is one: another player, not a copy
    int low = at > 0 ? at - 1 : at, high = at < count - 1 ? at + 1 : at, other = high != at && b.zone(first + high).root - n < 9 ? high : low;
    one.start(b, b.zone(first + at), 0);
    second.start(b, b.zone(first + other), 300 + (int)(rng.uni() * 900));
    third.start(b, b.zone(first + low), 500 + (int)(rng.uni() * 1300));
    for (at = 0; at < count - 1 && b.zone(first + at).top < n - 12;) at++;
    under.start(b, b.zone(first + at), 0);
    detune[0] = 0.5f + 0.5f * rng.uni();
    detune[1] = -0.5f - 0.5f * rng.uni();
    dark.s1 = dark.s2 = thin.s1 = thin.s2 = 0;
  }
  static float rate(const Reader &r, float note) { return fminf(exp2f((note - r.z.root) / 12) * (22050 / SR), 8); }

  // `speed` is the tape: everything recorded slows down with it. Adds to L and R.
  void render(const Bank &b, const midi::Keys::Voice &key, const Play &p, float speed, float *L, float *R) {
    if (key.starts != seen) { // a sounding voice first fades within one block, so that nothing clicks
      if (env * loud > 0.001f && !waiting) waiting = true;
      else {
        waiting = false;
        seen = key.starts;
        begin(b, p.sound, clamp(key.note + p.octave, 0, 127), key.velocity, p.attack);
      }
    }
    gate = key.gate;
    if (!gate && env < 0.0001f && !waiting) { env = 0; loud = 0; return; }
    float mono[BLOCK] = {}, a[BLOCK] = {}, c[BLOCK] = {};
    spin *= expf(-BLOCK / SR * 5);
    float n = note + p.bend - 30 * spin, company = clamp(p.company, 0, 1);
    float few = clamp(company * 2.5f, 0, 1), many = clamp(company * 2 - 0.8f, 0, 1), cents = 0.04f + 0.24f * company * company;
    float weight = clamp(p.weight, 0, 1), below = clamp((weight - 0.55f) / 0.45f, 0, 1);
    speed = fmaxf(speed, 0);
    one.render(mono, BLOCK, rate(one, n) * speed, 1);
    if (few > 0) second.render(a, BLOCK, rate(second, n + cents * detune[0]) * speed, few * 0.8f);
    if (many > 0) third.render(c, BLOCK, rate(third, n + cents * detune[1]) * speed, many * 0.8f);
    if (below > 0) under.render(mono, BLOCK, rate(under, n - 12) * speed, below * 0.9f);
    group += 0.1f * (1 / sqrtf(1 + 0.6f * (few + many)) - group);
    // DARK: fully right is open. Harder notes and aftertouch are brighter.
    float open = clamp(p.dark, 0, 1), tone = open + (velocity - 0.7f) * 0.25f * (1.1f - open) + 0.35f * p.bright;
    float cut = 90 * powf(180, clamp(tone, 0, 1.05f));
    dark.set(fminf(cut + 0.5f * noteHz(note) * open, 17000), 1.25f);
    float skinny = clamp((0.45f - weight) / 0.45f, 0, 1);
    thin.set(20 + skinny * fminf(4.5f * noteHz(note), 5000), 1.2f);
    float rise = attackSeconds(p.attack), fall = releaseSeconds(p.release);
    float up = BLOCK / (rise * SR), target = velocity <= 0 ? 0 : 0.3f + 0.7f * velocity * velocity;
    float was = env * loud, side = 0.5f * few;
    if (!was) loud = target;
    if (waiting) env = 0;
    else if (gate) env = fminf(env + up * (1.15f - 0.9f * env), 1);
    else env *= expf(-BLOCK * 4.6f / (fall * SR)); // 40 dB in the set time
    float now = env * loud;
    float l = 1 - 0.35f * clamp(pan, 0, 1), r = 1 - 0.35f * clamp(-pan, 0, 1);
    for (int i = 0; i < BLOCK; i++) {
      float e = (was + (now - was) * (i + 1) * (1.0f / BLOCK)) * group;
      dark.run(mono[i] + a[i] + c[i]);
      thin.run(dark.low);
      float s = (skinny > 0 ? dark.low + skinny * (1.6f * thin.high - dark.low) : dark.low) * e;
      float d = (a[i] - c[i]) * side * e * open;
      L[i] += (s + d) * l;
      R[i] += (s - d) * r;
    }
  }
};
} // namespace saudade
