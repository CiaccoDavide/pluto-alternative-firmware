// Kometa: two unstable voices that bend each other, a dirty filter, looping envelopes, a delay that bends itself.
// Inspired by descriptions of the Polivoks and the Lyra-8; the code is our own. No Arduino dependency.
#pragma once
#include "dsp.h"
#include "midi.h"

namespace kometa {
inline float soft(float x) { return x / sqrtf(1 + x * x); } // bends towards -1 and 1
// The same curve without the aliasing of a plain one: averages the curve between two samples.
struct Soft {
  float x1 = 0, f1 = 1;
  float operator()(float x) {
    float f = sqrtf(1 + x * x), d = x - x1, y = fabsf(d) > 1e-3f ? (f - f1) / d : soft(0.5f * (x + x1));
    x1 = x;
    f1 = f;
    return y;
  }
};

// From two samples to one, for left and right. A low-pass filter whose every second weight is zero.
struct Half2 {
  static constexpr int N = 12; // pairs of weights
  float w[N], d[128] = {};
  int at = 0;
  Half2() {
    for (int k = 0; k < N; k++) {
      float m = 2 * k + 1, win = 0.42f + 0.5f * cosf(3.14159265f * m / (2 * N)) + 0.08f * cosf(2 * 3.14159265f * m / (2 * N));
      w[k] = (k & 1 ? -1 : 1) / (3.14159265f * m) * win;
    }
  }
  float operator()(float a, float b) {
    d[at] = a; d[at + 64] = a; at = (at + 1) & 63;
    d[at] = b; d[at + 64] = b; at = (at + 1) & 63;
    const float *m = d + at + 63 - (2 * N - 1); // the middle
    float y = 0.5f * m[0];
    for (int k = 0; k < N; k++) y += w[k] * (m[2 * k + 1] + m[-2 * k - 1]);
    return y;
  }
};

struct Envelope {
  enum Stage { REST, ATTACK, DECAY, RELEASE };
  int stage = REST;
  float level = 0;
  bool turned = false; // came round once more
  static float seconds(float k, float a, float z) { return a * powf(z / a, clamp(k, 0, 1)); }
  void hit() { stage = ATTACK; }
  // up, down, fall: how much of the way per sample
  float next(bool gate, bool loop, float up, float down, float sustain, float fall) {
    if (!gate && stage != REST) stage = RELEASE;
    if (stage == ATTACK) { level += up * (1.25f - level); if (level >= 1) { level = 1; stage = DECAY; } }
    else if (stage == DECAY) { level += down * (sustain - level); if (loop && level - sustain < 0.03f) { stage = ATTACK; turned = true; } }
    else if (stage == RELEASE) { level -= fall * level; if (level < 1e-5f) { level = 0; stage = REST; } }
    return level;
  }
};

// Two integrators in a loop, each with an input that saturates and an output that hits the supply rails.
// Past the point of self-oscillation the rails turn the wave square.
struct Filter {
  float low = 0, band = 0;
  void tick(float in, float g, float damp) { // twice per sample keeps the high end in place
    for (int k = 0; k < 2; k++) {
      low = clamp(low + g * band, -1, 1);
      band = clamp(band + g * soft((in - low - damp * band) * 1.5f) * 0.8f, -1, 1);
    }
  }
};

enum FilterMode { LOW_PASS, BAND_PASS, ONE_EACH }; // ONE_EACH: the first voice low, the second band

struct Play { // set by the control loop, 0..1 unless noted
  volatile float cutoff = 0.6f, resonance = 0.3f, amount = 0.7f, drive = 0.2f; // amount: 0.5 is none
  volatile float attack = 0, decay = 0.5f, sustain = 0.6f, release = 0.3f;
  volatile float shape = 0.25f, detune = 0.55f, cross = 0;                     // detune: 0.5 is none
  volatile float bend = 0, pressure = 0, octave = 0;                           // bend and octave in semitones
  volatile float sixteenth = 0; // seconds; with an outside clock the echoes keep to note values
  volatile float time = 0.5f, intensity = 0, swell = 1, balance = 0;             // balance: -1 first voice, 1 second
  volatile int mode = LOW_PASS;
  volatile bool loop = false, hold = false, scream = false, attackEach = false, drop = false;
  volatile uint32_t trigs = 0; // one more: both envelopes start again
};

// Cents on the first part of the way, then clear intervals: a fourth or fifth, an octave.
inline float detuneSemis(float k, bool intervals) {
  float d = (clamp(k, 0, 1) - 0.5f) * 2, a = fabsf(d);
  if (a < 0.04f) return 0;
  if (a >= 0.7f && intervals) return d > 0 ? (a < 0.87f ? 7 : 12) : (a < 0.87f ? -5 : -12);
  a = (a < 0.7f ? a : 0.7f) - 0.04f;
  return (d > 0 ? 0.6f : -0.6f) * a * a / 0.4356f; // up to 60 cents
}

// The filter sings at 0.77 of its setting. Moves it to the nearest octave or fifth above the note, so a scream is in tune.
inline float inTune(float hz, float note) {
  static const float STEP[] = {1, 2, 3, 4, 6, 8, 12, 16, 24, 32, 48, 64};
  float best = note;
  for (float k : STEP) if (fabsf(log2f(hz * 0.77f / (note * k))) < fabsf(log2f(hz * 0.77f / best))) best = note * k;
  return best / 0.77f;
}

struct Memory { static constexpr int N = 32000; float line[2][N]; }; // 0.73 s each

struct Instrument {
  static constexpr int STEP = 32; // samples between looks at the controls
  Outside outside, heard; // from AUDIO IN: for the whole call, and for the part at work
  Play play;
  midi::Keys keys;
  Memory *m;
  Rng rng;
  struct Side {
    float ph = 0, out = 0, note = 48, goal = 48, vel = 0.7f, drift = 0, driftGoal = 0, g = 0.1f, damp = 1, dt = 0.001f, lp = 0;
    uint32_t seen[2] = {}, driftIn = 0;
    bool gate = false;
    Envelope env;
    Filter filter;
  } side[2];
  Half2 half[2];
  Soft last[2];
  float cross = 0, shape = 0.25f, amp = 1, drive = 0.2f, down = 0, calm = 1, sing = -1, lean = 0;
  // delay
  int w = 0;
  float len[2] = {9000, 13000}, tone[2] = {}, block[2] = {}, feed = 0, wet = 0, bendy = 0, shake[2] = {}, dcIn[2] = {}, dcOut[2] = {};
  uint32_t trigsSeen = 0;

  explicit Instrument(Memory *mem) : m(mem) { keys.voices = 2; }

  static float wave(float p, float dt, float s, Rng &r) { // triangle, saw, square, narrow pulse, noise at the very end
    auto pulse = [&](float width) {
      float q = wrap1(p + 1 - width);
      return (p < width ? 1.0f : -1.0f) + blep(p, dt) - blep(q, dt) - (2 * width - 1);
    };
    auto saw = [&] { return 2 * p - 1 - blep(p, dt); };
    if (s < 0.25f) { float t = 4 * fabsf(p - 0.5f) - 1, x = s * 4; return t + (saw() * 0.8f - t) * x; }
    if (s < 0.5f) { float x = (s - 0.25f) * 4, a = saw() * 0.8f; return a + (pulse(0.5f) * 0.7f - a) * x; }
    float y = pulse(s < 0.9f ? 0.5f - (s - 0.5f) * 1.1f : 0.06f) * 0.7f;
    return s < 0.9f ? y : y + (r.uni() * 1.6f - 0.8f - y) * (s - 0.9f) * 10;
  }

  void assign() { // one key: both voices. Two keys: one each. A voice left alone joins the other without a new attack.
    bool again = play.trigs != trigsSeen;
    trigsSeen = play.trigs;
    for (int h = 0; h < 2; h++) {
      Side &s = side[h];
      int v = keys.voice[h].gate ? h : keys.voice[1 - h].gate ? 1 - h : -1;
      s.gate = v >= 0;
      if (v < 0) continue;
      const auto &k = keys.voice[v];
      s.goal = k.note;
      s.vel = k.velocity / 127.0f;
      if (k.starts != s.seen[v]) { s.seen[v] = k.starts; s.env.hit(); }
    }
    if (again) for (auto &s : side) if (s.gate || play.hold) s.env.hit();
  }

  void render(float *left, float *right, int n) {
    for (int i = 0; i < n; i += STEP) { heard = outside.from(i); part(left + i, right + i, n - i < STEP ? n - i : STEP); }
  }

  void part(float *left, float *right, int n) {
    assign();
    const float over = 2 * SR, sec = n / SR;
    float balance = clamp(play.balance, -1, 1);
    bool two = keys.voice[0].gate && keys.voice[1].gate;
    float res = play.scream ? 1 : clamp(play.resonance, 0, 1), up = 1 - expf(-1.6f / (Envelope::seconds(play.attack, 0.0015f, 5) * SR));
    float fall = 1 - expf(-4 / (Envelope::seconds(play.release, 0.012f, 12) * SR)), dec = 1 - expf(-4 / (Envelope::seconds(play.decay, 0.02f, 10) * SR));
    float x = clamp(play.cross + 0.4f * play.pressure, 0, 1);
    if (play.attackEach) x = clamp(x + 0.25f, 0.65f, 1);
    float crossTo = x * x * 5;
    float driveTo = clamp(play.drive, 0, 1), in = 1.0f + 3.5f * driveTo * driveTo;
    float tame = 1.15f - 0.65f * clamp((res - 0.45f) / 0.45f, 0, 1); // a singing filter is much louder
    if (play.scream) tame *= 0.5f; // and piercing
    float sustain = clamp(play.sustain, 0, 1), swell = clamp(play.swell, 0, 1), shapeTo = clamp(play.shape, 0, 1), gGoal[2], dampGoal[2], dtGoal[2];
    down += (1 - expf(-sec / 0.05f)) * ((play.drop ? -12.0f : 0.0f) - down);
    for (int h = 0; h < 2; h++) {
      Side &s = side[h];
      if (s.driftIn <= (uint32_t)n) { s.driftIn = (uint32_t)(SR * (0.3f + rng.uni())); s.driftGoal = (rng.uni() * 2 - 1) * 0.07f; } else s.driftIn -= n;
      s.drift += sec * 1.5f * (s.driftGoal - s.drift);
      s.note += (1 - expf(-sec / 0.006f)) * (s.goal - s.note);
      float note = s.note + play.octave + play.bend + down + s.drift + (h ? detuneSemis(play.detune, !two) : 0);
      dtGoal[h] = clamp(noteHz(note), 8, 9000) / over;
      // cutoff: 10 octaves on the knob, some of the pitch, the envelope both ways, velocity and pressure
      float o = clamp(play.cutoff, 0, 1) * 9.6f + (note - 48) / 12 * 0.4f + (clamp(play.amount, 0, 1) - 0.5f) * 13 * s.env.level * (0.5f + 0.5f * s.vel) + 1.5f * (s.vel - 0.7f) + 2.5f * play.pressure + 12 * s.drift;
      float hz = 24 * exp2f(o);
      if (play.scream) { // both voices sing the same octave or fifth above their note; it changes only when the knobs clearly move on
        float own = noteHz(s.note + play.octave + play.bend + down + s.drift);
        if (!h) { float now = log2f(hz * 0.77f / own) - 12 * s.drift; if (sing < 0 || fabsf(now - sing) > 0.45f) sing = log2f(inTune(hz * exp2f(-12 * s.drift), own) * 0.77f / own); }
        hz = own * exp2f(sing) / 0.77f;
      } else sing = -1;
      gGoal[h] = 2 * sinf(3.14159265f * clamp(hz, 18, 15000) / (2 * over));
      dampGoal[h] = 1.5f * (1 - res) * (1 - res) + 0.12f - 0.5f * clamp((res - 0.7f) / 0.3f, 0, 1);
    }
    for (int i = 0; i < n; i++) {
      cross += 0.002f * (crossTo - cross);
      shape += 0.002f * (shapeTo - shape);
      amp += 0.002f * (swell - amp);
      drive += 0.002f * (driveTo - drive);
      lean += 0.002f * (balance - lean);
      float env[2], pair[2][2];
      calm += 0.002f * (tame - calm);
      for (int h = 0; h < 2; h++) {
        Side &s = side[h];
        env[h] = s.env.next(s.gate || play.hold, play.loop, up, dec, sustain, fall);
        s.g += 0.01f * (gGoal[h] - s.g);
        s.damp += 0.01f * (dampGoal[h] - s.damp);
        s.dt += 0.05f * (dtGoal[h] - s.dt);
      }
      for (int o = 0; o < 2; o++) {
        float was[2] = {side[0].lp * env[0], side[1].lp * env[1]}; // a voice that fades bends the other one less
        for (int h = 0; h < 2; h++) {
          Side &s = side[h];
          float dt = clamp(s.dt * (1 + cross * was[1 - h]), -0.24f, 0.24f);
          s.ph += dt;
          s.ph -= floorf(s.ph);
          if (s.ph >= 1) s.ph = 0;
          float size = fabsf(dt);
          s.out = wave(s.ph, size < 1e-6f ? 1e-6f : size, shape, rng);
          s.lp += 0.35f * (s.out - s.lp);
          s.filter.tick(s.out * in * 0.5f, s.g, s.damp);
          bool band = play.mode == BAND_PASS || (play.mode == ONE_EACH && h == 1);
          pair[o][h] = (band ? s.filter.band * 0.95f : s.filter.low) * env[h] * (0.35f + 0.65f * s.vel);
        }
      }
      float a = half[0](pair[0][0], pair[1][0]), b = half[1](pair[0][1], pair[1][1]);
      a *= lean > 0 ? 1 - lean : 1;
      b *= lean < 0 ? 1 + lean : 1;
      left[i] = (a * 0.8f + b * 0.45f) * amp * calm;
      right[i] = (a * 0.45f + b * 0.8f) * amp * calm;
    }
    if (heard) through(left, right, n, gGoal[0], fmaxf(dampGoal[0], 0.06f), in); // it may ring, but not sing by itself
    echo(left, right, n);
  }

  // Outside sound: the filter of the first voice, open or closed by its envelope, then distortion and echoes with everything else.
  Filter outer[2];
  float outerG = 0.1f, outerDamp = 1;
  void through(float *left, float *right, int n, float g, float damp, float push) {
    for (int i = 0; i < n; i++) {
      outerG += 0.01f * (g - outerG);
      outerDamp += 0.01f * (damp - outerDamp);
      for (int c = 0; c < 2; c++) {
        Filter &f = outer[c];
        float x = (c ? heard.r : heard.l)[i] * push * 0.6f, y = 0;
        for (int k = 0; k < 2; k++) { f.tick(x, outerG, outerDamp); y += 0.5f * (play.mode == BAND_PASS || (play.mode == ONE_EACH && c == 1) ? f.band : f.low); }
        (c ? right : left)[i] += y * amp * calm * 1.1f;
      }
    }
  }

  // Two delays that feed each other. What comes out changes their length, and distortion ends the chain.
  void echo(float *left, float *right, int n) {
    float k = clamp(play.intensity, 0, 1), t = SR * 0.012f * powf(50, clamp(play.time, 0, 1)); // 12 ms to 0.6 s
    if (play.sixteenth > 0) t = midi::snapTime(t / SR, play.sixteenth, 0.6f) * SR;
    float wetTo = clamp(k * 2.2f, 0, 1) * 0.75f, feedTo = clamp(k * 1.25f, 0, 1.06f), bendTo = clamp((k - 0.4f) / 0.6f, 0, 1);
    static const float RATIO[2] = {1, 0.7236f};
    float gain = 0.9f + 5 * drive * drive, level = 0.5f / soft(gain * 0.75f);
    for (int i = 0; i < n; i++) {
      wet += 0.001f * (wetTo - wet);
      feed += 0.001f * (feedTo - feed);
      bendy += 0.001f * (bendTo * bendTo - bendy);
      float dry[2] = {left[i], right[i]}, y[2];
      for (int c = 0; c < 2; c++) {
        len[c] += 0.0002f * (t * RATIO[c] - len[c]);
        shake[c] += 0.0015f * (block[1 - c] - shake[c]); // the slow part of the other delay
        float d = clamp(len[c] * (1 + 0.45f * bendy * shake[c] * 3), 8, Memory::N - 4), p = w - d;
        if (p < 0) p += Memory::N;
        int q = (int)p;
        float f = p - q;
        if (q >= Memory::N) q -= Memory::N;
        y[c] = m->line[c][q] * (1 - f) + m->line[c][q + 1 >= Memory::N ? 0 : q + 1] * f;
        tone[c] += 0.4f * (y[c] - tone[c]);
      }
      for (int c = 0; c < 2; c++) {
        block[c] = y[c];
        float v = soft(dry[c] + tone[1 - c] * feed); // each into the other; the curve keeps it from running away
        dcOut[c] = v - dcIn[c] + 0.998f * dcOut[c];
        dcIn[c] = v;
        m->line[c][w] = dcOut[c];
        float out = last[c]((dry[c] + y[c] * wet) * gain) * level;
        (c ? right : left)[i] = out;
      }
      if (++w >= Memory::N) w = 0;
    }
  }
};
} // namespace kometa
