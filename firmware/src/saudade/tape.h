// Saudade's tape: speed that wanders, saturation, twelve machines, noise and failures. No Arduino dependency.
#pragma once
#include "dsp.h"
#include "sampler.h"

namespace saudade {
struct Machine {
  const char *name;
  float low, high;             // Hz: what the machine cannot play
  float bump, gain;            // Hz, and how much it sticks out (or is missing, below 0)
  float drive, wow, flutter;   // what it adds by itself, 0..1
  float hiss, hum;
  float narrow;                // 0 stereo, 1 mono
  int hold;                    // samples per step of a digital recorder, 1 = none
};
static const Machine MACHINES[12] = {
  {"Clean", 15, 18000, 1000, 0, 0, 0, 0, 0.35f, 0, 0, 1},
  {"Studio reel", 32, 14500, 75, 0.45f, 0.10f, 0.02f, 0.02f, 0.5f, 0.05f, 0, 1},
  {"Home reel", 55, 10000, 130, 0.6f, 0.22f, 0.10f, 0.08f, 0.8f, 0.3f, 0.2f, 1},
  {"Cassette deck", 50, 9000, 95, 0.5f, 0.18f, 0.08f, 0.12f, 1.0f, 0.1f, 0.15f, 1},
  {"Four-track", 80, 7200, 260, 0.5f, 0.35f, 0.12f, 0.12f, 1.0f, 0.2f, 0.4f, 1},
  {"Four-track, half speed", 60, 3800, 180, 0.7f, 0.35f, 0.22f, 0.10f, 1.1f, 0.3f, 0.4f, 1},
  {"Car stereo", 110, 5200, 1500, 0.7f, 0.40f, 0.14f, 0.20f, 0.9f, 0.5f, 0.3f, 1},
  {"Pocket player", 180, 6200, 3000, 0.8f, 0.25f, 0.25f, 0.35f, 1.3f, 0, 0.1f, 1},
  {"Dictaphone", 380, 3300, 1300, 1.3f, 0.55f, 0.18f, 0.40f, 1.4f, 0.1f, 1, 1},
  {"Answering machine", 420, 2700, 1000, 1.5f, 0.60f, 0.25f, 0.20f, 0.9f, 0.8f, 1, 5},
  {"Toy recorder", 520, 4200, 2100, 2.2f, 0.80f, 0.35f, 0.45f, 1.2f, 0, 1, 3},
  {"Copy of a copy", 210, 2100, 420, 1.0f, 0.70f, 0.60f, 0.50f, 1.6f, 1.0f, 0.7f, 1},
};

struct Knobs {
  volatile float wow = 0, flutter = 0, saturate = 0, failure = 0;
  volatile int machine = 0, noise = 0; // noise 0 none, 1 mild, 2 heavy
  volatile bool stop = false, fail = false, freeze = false, half = false;
  volatile float sag = 0, drift = 0;   // SHUFFLE 0..1, DIRECTION -1 left to 1 right
  volatile uint32_t snags = 0;         // increment for one snag
};

struct Tape {
  static constexpr int BLOCK = Voice::BLOCK, FROZEN = 20000, GRAIN = 16000; // about 0.36 s
  struct Memory { int16_t loop[2][FROZEN]; };
  Memory *mem;
  explicit Tape(Memory *m) : mem(m) {}
  Rng rng;
  // speed
  float wowPhase = 0, from = 0, to = 0, flut = 0, flutLp = 0, flutPhase = 0, run = 1, slow = 1, snag = 0, snagGoal = 0, sag = 0;
  float speed = 1;              // for the voices of the next block
  float wowNow = 0, flutterNow = 0; // semitones, for the lights and tests
  // failures
  float drop[2] = {1, 1}, dropGoal[2] = {1, 1}, crackle = 0;
  int dropFor[2] = {}, crinkleFor = 0;
  uint32_t snagsSeen = 0, count[4] = {}; // drops, snags, crinkles, pops
  float pop[2] = {}, popEnv = 0;
  // sound
  Filter low[2], high[2], high2[2], bump[2];
  float memory[2] = {}, dc[2] = {}, held[2] = {}, hiss[2] = {}, drive = 1, narrow = 0, noise = 0, quiet = 0, humPhase = 0, driftNow = 0, mixFreeze = 0;
  int holdCount = 0, at = -1, w = 0;
  float grain[2] = {0, 0.5f};
  bool wasFrozen = false;
  float loud = 0;

  void trigger(int kind, float hard) {
    count[kind]++;
    if (kind == 0) {
      int side = rng.next() % 3, n = (int)(SR * (0.03f + 0.28f * rng.uni() * hard));
      for (int c = 0; c < 2; c++) if (side == 2 || side == c) { dropGoal[c] = 0.25f * (1 - hard) * rng.uni(); dropFor[c] = n; }
    }
    if (kind == 1) snagGoal = (rng.next() & 3 ? -1 : 0.7f) * (0.6f + 5.5f * hard * rng.uni());
    if (kind == 2) crinkleFor = (int)(SR * (0.08f + 0.5f * rng.uni() * hard));
    if (kind == 3) { popEnv = 0.05f + 0.22f * hard * rng.uni(); pop[0] = rng.uni(); pop[1] = 1 - 0.6f * pop[0]; }
  }
  // Once per block, before the voices: sets `speed`.
  void move(const Knobs &k) {
    const Machine &m = MACHINES[k.machine];
    const float dt = BLOCK / SR;
    float wow = clamp(k.wow, 0, 1), flutter = clamp(k.flutter, 0, 1), bad = clamp(k.fail ? 1 : k.failure, 0, 1);
    wow = clamp(sqrtf(wow * wow + 0.12f * m.wow * m.wow) + (k.fail ? 0.35f : 0), 0, 1.2f);
    flutter = sqrtf(flutter * flutter + 0.10f * m.flutter * m.flutter);
    // WOW: a random curve, a new point every one to three seconds
    wowPhase += dt * (0.55f + 0.7f * wow);
    if (wowPhase >= 1) { wowPhase -= 1; from = to; float r = rng.uni() * 2 - 1; to = r * 0.7f + (from > 0 ? -0.3f : 0.3f); }
    float s = wowPhase * wowPhase * (3 - 2 * wowPhase);
    wowNow = (from + (to - from) * s) * wow * wow * 1.3f;
    // FLUTTER: fast, uneven, and it also moves the loudness
    flutPhase = wrap1(flutPhase + dt * (7.5f + 2 * flutLp));
    flut += 0.035f * ((rng.uni() * 2 - 1) - flut);
    flutLp += 0.004f * ((rng.uni() * 2 - 1) * 4 - flutLp);
    flutterNow = (3.2f * flut + 0.55f * sin1(flutPhase)) * flutter * flutter * 0.42f;
    // FAILURE: from about one event in ten seconds to six a second
    float rate = bad > 0.02f ? 0.08f * powf(75, bad) : 0;
    if (rng.uni() < rate * dt) { float r = rng.uni(); trigger(r < 0.38f ? 0 : r < 0.6f ? 1 : r < 0.85f ? 2 : 3, bad); }
    if (k.snags != snagsSeen) { snagsSeen = k.snags; trigger(1, 0.8f); }
    snag += 0.2f * (snagGoal - snag);
    snagGoal *= expf(-dt * 9);
    sag += dt * 30 * (clamp(k.sag, 0, 1) - sag);
    // STOP slows down like a motor without power, and starts faster than it stops
    run = clamp(run + (k.stop ? -dt / 0.9f : dt / 0.45f), 0, 1);
    slow += dt * 9 * ((k.half ? 0.5f : 1) - slow);
    speed = exp2f((wowNow + flutterNow + snag - 7 * sag) / 12) * slow * run * (0.4f + 0.6f * run);
  }

  static float soft(float x) { return x / sqrtf(1 + x * x); }

  void render(float *L, float *R, const Knobs &k) { // one block, in place
    if (k.machine != at) {
      at = k.machine;
      const Machine &m = MACHINES[at];
      for (int c = 0; c < 2; c++) { low[c].set(m.low, 1.3f); high[c].set(m.high, 1.0f); high2[c].set(m.high * 1.25f, 1.6f); bump[c].set(m.bump, m.bump < 300 ? 1.2f : 0.55f); }
    }
    const Machine &m = MACHINES[at];
    const float dt = BLOCK / SR;
    float *ch[2] = {L, R};
    // FREEZE: the last moment goes round and round, under whatever is played now
    bool freeze = k.freeze;
    if (freeze && !wasFrozen) { grain[0] = 0; grain[1] = 0.5f; }
    wasFrozen = freeze;
    float mixGoal = freeze ? 1 : 0;
    if (freeze || mixFreeze > 0.001f) {
      for (int i = 0; i < BLOCK; i++) {
        mixFreeze += 0.0008f * (mixGoal - mixFreeze);
        float add[2] = {};
        for (float &g : grain) {
          float win = 1 - fabsf(2 * g - 1), p = g * GRAIN;
          int a = (int)p;
          float fr = p - a;
          for (int c = 0; c < 2; c++) {
            const int16_t *d = mem->loop[c];
            int q = (w - GRAIN - 2 + a + 2 * FROZEN) % FROZEN, q1 = q + 1 == FROZEN ? 0 : q + 1;
            add[c] += win * (d[q] + (d[q1] - d[q]) * fr) * (1.0f / 12000);
          }
          g = wrap1(g + speed / GRAIN);
        }
        L[i] += add[0] * mixFreeze * 1.2f;
        R[i] += add[1] * mixFreeze * 1.2f;
      }
    } else mixFreeze = 0;
    if (!freeze && mixFreeze == 0) for (int i = 0; i < BLOCK; i++) { // not while the frozen sound still fades
      for (int c = 0; c < 2; c++) mem->loop[c][w] = (int16_t)(clamp(ch[c][i], -2.7f, 2.7f) * 12000);
      if (++w == FROZEN) w = 0;
    }

    float sat = clamp(k.saturate, 0, 1), want = 1 + 1.5f * m.drive + 24 * sat * sat * sat + 4 * sat;
    float level = 1 / powf(want, 0.88f), blend = clamp(sat * 8 + m.drive * 4, 0, 1), wide = m.narrow;
    float shake = fabsf(flutterNow) * 0.9f;
    float gone = (1 - 0.85f * snag * snag / (snag * snag + 12)) * fminf(1, run * 8); // silent once it stands still
    driftNow += dt * 25 * (clamp(k.drift, -1, 1) - driftNow);
    float side[2] = {1 - 0.85f * fmaxf(0, driftNow), 1 - 0.85f * fmaxf(0, -driftNow)};
    static const float NOISE[3] = {0, 0.0035f, 0.014f};
    float peak = 0;
    for (int i = 0; i < BLOCK; i++) peak = fmaxf(peak, fmaxf(fabsf(L[i]), fabsf(R[i])));
    loud = fmaxf(peak, loud * 0.99f);
    quiet = loud > 0.002f ? 0 : quiet + dt;
    float noiseGoal = quiet > 8 ? 0 : NOISE[k.noise]; // the machine is switched off some seconds after the last note
    noiseGoal *= 0.15f + 0.85f * run;
    for (int i = 0; i < BLOCK; i++) {
      drive += 0.002f * (want - drive);
      narrow += 0.002f * (wide - narrow);
      noise += 0.0002f * (noiseGoal - noise);
      float mid = 0.5f * (L[i] + R[i]) * narrow, hum = 0;
      humPhase = wrap1(humPhase + 50 / SR);
      if (m.hum > 0) hum = (sin1(humPhase) + 0.6f * sin1(wrap1(humPhase * 2)) + 0.35f * sin1(wrap1(wrap1(humPhase * 2) * 1.5f))) * m.hum * noise * 1.6f;
      if (crinkleFor > 0) { crinkleFor--; if (rng.next() % 90 == 0) crackle = (rng.uni() * 2 - 1) * 0.5f; }
      crackle *= 0.93f;
      bool step = ++holdCount >= m.hold;
      if (step) holdCount = 0;
      popEnv *= 0.9985f;
      for (int c = 0; c < 2; c++) {
        float x = ch[c][i] * (1 - narrow) + mid;
        // SATURATE: the tape remembers a little of what it held, highs give in first
        float h = soft(drive * (x + 0.10f * memory[c]) + 0.06f * blend);
        memory[c] += 0.25f * (h - memory[c]);
        dc[c] += 0.0006f * (h - dc[c]);
        x += blend * ((h - dc[c]) * level * 1.15f - x);
        x += crackle * (crinkleFor > 0 ? 0.35f + fabsf(x) : 0.0f) * 0.5f;
        if (crinkleFor > 0) x *= 0.75f;
        hiss[c] += 0.6f * ((rng.uni() * 2 - 1) - hiss[c]);
        x += hiss[c] * noise * m.hiss + hum;
        x += popEnv * pop[c] * sin1(wrap1(popEnv * 23 - floorf(popEnv * 23)));
        if (step) held[c] = x;
        low[c].run(held[c]);
        high[c].run(low[c].high);
        high2[c].run(high[c].low);
        bump[c].run(high2[c].low);
        x = high2[c].low + m.gain * bump[c].k * bump[c].band * 0.6f;
        if (dropFor[c] > 0 && --dropFor[c] == 0) dropGoal[c] = 1;
        drop[c] += 0.004f * (dropGoal[c] - drop[c]);
        ch[c][i] = x * drop[c] * gone * side[c] * (1 - shake * (c ? 0.6f : 1.0f));
      }
    }
  }
};

// Outside sound on a short piece of tape that runs at the speed of the machine: wow, flutter and STOP bend it like the voices.
// The play head may fall back or catch up. When it comes too close to an end of the piece, it moves over to another place.
struct Strip {
  static constexpr int N = 4096, JUMP = 1800, FADE = 700; // 93 ms
  int16_t d[2][N] = {};
  int w = 0, fade = 0;
  float back = 500, other = 500; // samples behind the recording head
  float at(int c, float b) const {
    int i = (int)b;
    float f = b - i, a = d[c][(w - i) & (N - 1)], z = d[c][(w - i - 1) & (N - 1)];
    return (a + (z - a) * f) * (1 / 24000.0f);
  }
  void clear() { memset(d, 0, sizeof d); back = 500; fade = 0; }
  void add(const float *l, const float *r, float speed, float gain, float *L, float *R, int n) {
    for (int i = 0; i < n; i++) {
      w = (w + 1) & (N - 1);
      d[0][w] = (int16_t)(clamp(l[i], -1.3f, 1.3f) * 24000);
      d[1][w] = (int16_t)(clamp(r[i], -1.3f, 1.3f) * 24000);
      back += 1 - speed;
      other += 1 - speed;
      if (!fade && (back > 2900 || back < 120)) { other = back; back += back > 2000 ? -JUMP : JUMP; fade = FADE; }
      back = clamp(back, 2, N - 3);
      other = clamp(other, 2, N - 3);
      float x = fade ? (float)fade-- / FADE : 0, in = 1 - x * x * (3 - 2 * x);
      L[i] += gain * (at(0, back) * in + (fade ? at(0, other) * (1 - in) : 0));
      R[i] += gain * (at(1, back) * in + (fade ? at(1, other) * (1 - in) : 0));
    }
  }
};

// Voices and tape together. BLOCK samples at a time.
struct Instrument {
  Bank bank;
  midi::Keys keys;
  Play play;
  Knobs knobs;
  Voice voice[midi::Keys::VOICES];
  Tape tape;
  volatile float swell = 1; // LEVEL 1, MIDI volume and expression
  float swellNow = 1;
  Outside outside; // from AUDIO IN
  Strip strip;
  bool wasHeard = false;
  explicit Instrument(Tape::Memory *m) : tape(m) {
    static const float PAN[5] = {-0.2f, 0.35f, -0.6f, 0.7f, 0};
    for (int i = 0; i < 5; i++) { voice[i].pan = PAN[i]; voice[i].rng.s += 7919 * i; }
  }
  void render(float *L, float *R, int n) {
    for (int at = 0; at < n; at += Voice::BLOCK, L += Voice::BLOCK, R += Voice::BLOCK) {
      memset(L, 0, Voice::BLOCK * sizeof *L);
      memset(R, 0, Voice::BLOCK * sizeof *R);
      tape.move(knobs);
      for (int i = 0; i < midi::Keys::VOICES; i++) voice[i].render(bank, keys.voice[i], play, tape.speed, L, R);
      for (int i = 0; i < Voice::BLOCK; i++) { swellNow += 0.002f * (swell - swellNow); L[i] *= swellNow; R[i] *= swellNow; }
      if (Outside o = outside.from(at)) { if (!wasHeard) strip.clear(); strip.add(o.l, o.r, tape.speed, 0.9f, L, R, Voice::BLOCK); }
      wasHeard = (bool)outside;
      tape.render(L, R, knobs);
    }
  }
};
} // namespace saudade
