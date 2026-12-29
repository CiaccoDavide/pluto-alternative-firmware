// Techno sound: drum synthesis, acid bass, ducking and effects. No samples, no Arduino dependency.
#pragma once
#include "groove.h"

struct Decay { // exponential envelope
  float v = 0, k = 0;
  void hit(float level, float seconds) { v = level; k = expf(-1 / (seconds * SR)); }
  float next() { return v *= k; }
};
struct Filter { // state variable filter; returns all three outputs
  float a = 0, b = 0, lp = 0, bp = 0, hp = 0;
  void run(float x, float g, float k) {
    hp = (x - (k + g) * a - b) / (1 + g * (g + k));
    bp = a + g * hp;
    a = bp + g * hp;
    lp = b + g * bp;
    b = lp + g * bp;
  }
};
inline float cut(float hz) { return tanf(3.14159265f * clamp(hz, 10, 18000) / SR); }

struct Kit {
  enum { K909, K808, INDUSTRIAL };
  volatile int kit = K909;
  volatile float tone = 0.5f;
  Decay kAmp, kPitch, kClick, sAmp, sTone, hAmp, pAmp, pPitch;
  float kp = 0, sp[2] = {}, hp[6] = {}, pp[2] = {}, clap = 0;
  int kKit = 0, sKit = 0, pKit = 0, claps = 0;
  bool open = false;
  Filter sF, hF, pF;
  Rng rng;

  void hit(Drum d, float level, bool openHat) {
    float len = 0.5f * powf(4, tone); // 0.5 to 2 times
    switch (d) {
      case KICK:
        kKit = kit;
        kp = 0;
        kAmp.hit(level, len * (kKit == K909 ? 0.16f : kKit == K808 ? 0.34f : 0.13f));
        kPitch.hit(1, kKit == K909 ? 0.022f : kKit == K808 ? 0.016f : 0.03f);
        kClick.hit(level, 0.0015f);
        break;
      case SNARE:
        sKit = kit;
        sAmp.hit(level, len * (sKit == K808 ? 0.09f : sKit == K909 ? 0.075f : 0.11f));
        sTone.hit(level, 0.035f);
        claps = sKit == K808 ? 3 : 0;
        clap = 0;
        break;
      case HAT:
        open = openHat;
        hAmp.hit(level, len * (open ? 0.13f : 0.022f));
        break;
      case PERC:
        pKit = kit;
        pp[0] = pp[1] = 0;
        pAmp.hit(level, len * (pKit == K909 ? 0.06f : pKit == K808 ? 0.09f : 0.08f));
        pPitch.hit(1, 0.02f);
        break;
    }
  }
  // kick separately: it is not sent to the effects
  void next(float &kick, float &rest) {
    static const float HAT_HZ[6] = {2054, 3073, 3687, 4153, 5402, 8031};
    float shift = powTone, noise = rng.uni() * 2 - 1;
    { // kick
      static const float BASE[3] = {49, 43, 52}, RANGE[3] = {260, 110, 480}, DRIVE[3] = {1.6f, 1.1f, 5};
      float hz = BASE[kKit] + RANGE[kKit] * kPitch.next();
      kp = wrap1(kp + hz / SR);
      float x = sin1(kp) * kAmp.next() + noise * kClick.next() * (kKit == K808 ? 0.15f : 0.4f);
      kick = tanhf(x * DRIVE[kKit]) * (kKit == INDUSTRIAL ? 0.75f : 0.95f);
    }
    float s;
    { // snare, clap or metal snare
      static const float HZ[3][2] = {{186, 332}, {0, 0}, {241, 587}};
      if (claps > 0 && (clap += 1 / SR) > 0.011f) { clap = 0; claps--; sAmp.v = fmaxf(sAmp.v, 0.8f * sTone.v + 0.2f); }
      float t = sTone.next(), a = sAmp.next();
      for (int i = 0; i < 2; i++) sp[i] = wrap1(sp[i] + HZ[sKit][i] * shift / SR);
      sF.run(noise, sKit == K808 ? gClap : gSnare, sKit == K808 ? 0.7f : 1.1f);
      s = sF.bp * a * (sKit == K808 ? 1.3f : 0.9f);
      if (sKit != K808) s += (sin1(sp[0]) + 0.6f * sin1(sp[1])) * t * 0.5f;
      if (sKit == INDUSTRIAL) s = tanhf(3 * s) * 0.6f;
    }
    float h = 0;
    { // hats: six clashing square waves and noise, only the top kept
      float a = hAmp.next();
      if (a > 0.0002f) {
        for (int i = 0; i < 6; i++) { hp[i] = wrap1(hp[i] + HAT_HZ[i] * shift / SR); h += hp[i] < 0.5f ? 0.14f : -0.14f; }
        hF.run(h + noise * 0.5f, gHat, 0.9f);
        h = hF.hp * a * 0.8f;
      }
    }
    float p;
    { // rim, cowbell or metal
      float a = pAmp.next(), pe = pPitch.next();
      if (pKit == K909) {
        pp[0] = wrap1(pp[0] + (320 + 260 * pe) * shift / SR);
        p = tanhf(2 * sin1(pp[0])) * a * 0.5f;
      } else if (pKit == K808) {
        pp[0] = wrap1(pp[0] + 540 * shift / SR);
        pp[1] = wrap1(pp[1] + 800 * shift / SR);
        pF.run((pp[0] < 0.5f ? 0.5f : -0.5f) + (pp[1] < 0.5f ? 0.5f : -0.5f), gBell, 0.8f);
        p = pF.bp * a * 0.6f;
      } else {
        pp[1] = wrap1(pp[1] + 1370 * shift / SR);
        float q = pp[0] = wrap1(pp[0] + 410 * shift / SR);
        q += sin1(pp[1]) * (0.3f + pe);
        p = sin1(q - floorf(q)) * a * 0.5f;
      }
    }
    rest = 0.7f * s + 0.6f * h + 0.7f * p;
  }
  float powTone = 1, gClap = 0, gSnare = 0, gHat = 0, gBell = 0;
  void prepare() { // once per block
    powTone = powf(2, (tone - 0.5f) * 0.8f);
    gClap = cut(1150 * powTone);
    gSnare = cut(2400 * powTone);
    gHat = cut(7000);
    gBell = cut(900 * powTone);
  }
};

// Monophonic bass through a resonant four-pole low-pass with a filter envelope, accents and slides.
struct Acid {
  enum { SAW, SQUARE, SUB };
  volatile int wave = SAW;
  volatile float cutoff = 0.4f, resonance = 0.8f;
  float hz = 55, target = 55, ph = 0, sub = 0, amp = 0, env = 0, acc = 0, c = 0.4f, z[4] = {}, gateLeft = 0, dc = 0;
  bool sliding = false, accented = false;

  void play(float newHz, float gate, bool accent, bool slide) {
    target = newHz;
    if (!sliding || gateLeft <= 0) { hz = newHz; env = 1; } // a slide keeps the envelope and glides
    accented = accent;
    if (accent) acc = fminf(acc + 0.7f, 1.2f); // accents in a row build up
    sliding = slide;
    gateLeft = gate;
  }
  void render(float *out, int n) {
    float g0 = 0;
    for (int i = 0; i < n; i++) {
      gateLeft -= 1 / SR;
      hz += 0.0006f * (target - hz);
      amp += (gateLeft > 0 ? 0.01f : 0.004f) * ((gateLeft > 0 ? 1.0f : 0.0f) - amp);
      env *= accented ? 0.99972f : 0.99988f;
      acc *= 0.9999f;
      c += 0.001f * (clamp(cutoff, 0, 1) - c);
      if ((i & 7) == 0) {
        float f = 60 * powf(2, 6.2f * c + env * (1.2f + 1.6f * acc));
        g0 = 1 - expf(-TAU_F * clamp(f, 40, 9000) / SR);
      }
      float dt = hz / SR;
      ph = wrap1(ph + dt);
      sub = wrap1(sub + dt * 0.5f);
      float x;
      if (wave == SAW) x = 2 * ph - 1 - blep(ph, dt);
      else if (wave == SQUARE) x = (ph < 0.5f ? 1 : -1) + blep(ph, dt) - blep(wrap1(ph + 0.5f), dt);
      else x = tanhf(4 * (sin1(sub) + 0.4f * (2 * ph - 1 - blep(ph, dt))));
      float k = 3.6f * clamp(resonance, 0, 1) * (1 + 0.08f * acc);
      float y = tanhf(x * 0.9f - k * z[3]);
      for (float &s : z) y = s += g0 * (y - s);
      float o = z[3] * (1 + 0.5f * k) * amp * (0.75f + 0.45f * acc);
      dc += 0.001f * (o - dc);
      out[i] = tanhf((o - dc) * (wave == SUB ? 1.6f : 1.1f));
    }
  }
};

// Tempo-synced delay and a short, dirty reverb. The kick pushes both down.
struct DubSpace {
  static constexpr int N = 66000; // 1.5 s
  float *d;
  volatile float time = 0.7f, intensity = 0.3f, beat = 0.12f;
  int w = 0;
  float len = 12000, mix = 0, rev = 0, hp = 0, lp = 0, c[4][1700] = {}, cl[4] = {}, crush = 0;
  int ci[4] = {}, hold = 0;
  explicit DubSpace(float *mem) : d(mem) {}
  static float sixteenths(float t) { // delay lengths to the right of noon
    static const float L[6] = {1, 2, 3, 4, 6, 8};
    return t <= 0.5f ? 3 : L[(int)clamp((t - 0.5f) * 12, 0, 5)];
  }
  void next(float in, float duck, float &l, float &r) {
    static const int CL[4] = {887, 1013, 1201, 1361};
    len += 0.0004f * (clamp(sixteenths(time) * beat * SR, 100, N - 10) - len);
    mix += 0.0005f * (intensity - mix);
    rev += 0.0005f * (clamp((0.48f - time) * 4, 0, 1) - rev);
    float p = w - len;
    if (p < 0) p += N;
    int a = (int)p;
    float fr = p - a, y = d[a >= N ? 0 : a] * (1 - fr) + d[a + 1 >= N ? 0 : a + 1] * fr;
    lp += 0.25f * (y - lp);  // repeats get darker
    hp += 0.03f * (lp - hp); // and thinner
    d[w] = tanhf(in + (lp - hp) * 0.95f * mix);
    if (++w >= N) w = 0;
    if (++hold >= 3) { hold = 0; crush = in; } // rough edge for the reverb
    float s[2] = {0, 0};
    for (int k = 0; k < 4; k++) {
      float &z = c[k][ci[k]];
      s[k & 1] += z;
      cl[k] += 0.5f * (z - cl[k]);
      z = tanhf(crush * 0.5f + cl[k] * (0.72f + 0.2f * mix));
      if (++ci[k] >= CL[k]) ci[k] = 0;
    }
    float e = mix * duck;
    l = e * (y * (1 - rev) * 0.8f + s[0] * rev * 0.55f);
    r = e * (lp * (1 - rev) * 0.8f + s[1] * rev * 0.55f);
  }
};

struct Techno {
  Groove groove;
  Kit kit;
  Acid acid;
  DubSpace space;
  volatile float bassHz[4] = {55, 65, 82, 98}, width = 0.5f, bassLevel = 1, drumLevel = 1;
  volatile bool bassAccent = false, drumAccent = false;
  volatile uint32_t hits[5] = {}; // counters for the moons: four drums and the bar
  float duck = 0;
  // What was played, for MIDI OUT. The audio code fills it, the control loop empties it.
  struct Played { uint8_t drum, velocity; float hz, gate; }; // drum 4: the bass
  static constexpr uint32_t PLAYED = 32;
  Played played[PLAYED];
  volatile uint32_t playedIn = 0, playedOut = 0;
  void tell(uint8_t drum, float velocity, float hz = 0, float gate = 0) {
    if (playedIn - playedOut >= PLAYED) return;
    played[playedIn % PLAYED] = {drum, (uint8_t)clamp(velocity * 120, 1, 127), hz, gate};
    playedIn = playedIn + 1;
  }
  explicit Techno(float *mem) : space(mem) {}

  void render(float *L, float *R, int n, Outside o = {}) { // the kick pushes the echoes of outside sound down too
    kit.prepare();
    groove.steer(n);
    space.beat = groove.interval;
    float bass[16];
    for (int s = 0; s < n; s += 16) { // events are placed within 16 samples, a third of a millisecond
      int m = n - s < 16 ? n - s : 16;
      Groove::Events e;
      for (int i = 0; i < m; i++) {
        Groove::Events x = groove.tick(1 / SR);
        e.hit |= x.hit; e.accent |= x.accent; e.bar |= x.bar; 
        if (x.bass) { e.bass = true; e.bassStep = x.bassStep; }
      }
      for (int d = 0; d < 4; d++)
        if (e.hit >> d & 1) {
          bool loud = e.accent >> d & 1 || drumAccent;
          kit.hit((Drum)d, (loud ? 1 : 0.72f) * drumLevel, (groove.step & 3) == 2 && !(groove.rolls >> d & 1));
          hits[d] = hits[d] + 1;
          tell(d, (loud ? 1 : 0.72f) * drumLevel);
          if (d == KICK) duck = 1;
        }
      if (e.bar) hits[4] = hits[4] + 1;
      if (e.bass) {
        const BassLine &b = groove.line;
        int k = e.bassStep;
        if (b.on >> k & 1) {
          bool slide = (b.slide >> k & 1) && width > 0.12f;
          float gate = groove.interval * (slide ? 1.1f : 0.15f + 0.8f * width);
          acid.play(bassHz[b.note(k)] * (b.octave >> k & 1 ? 2 : 1), gate, (b.accent >> k & 1) || bassAccent, slide);
          tell(4, (b.accent >> k & 1) || bassAccent ? 1 : 0.72f, bassHz[b.note(k)] * (b.octave >> k & 1 ? 2 : 1), gate);
        }
      }
      acid.render(bass, m);
      for (int i = 0; i < m; i++) {
        float k, r, l2, r2;
        kit.next(k, r);
        duck *= 0.99978f; // recovers in about 100 ms
        float open = 1 - 0.75f * duck, b = bass[i] * bassLevel * 0.55f * open;
        space.next(r * 0.6f + b * 0.5f + (o ? 0.5f * (o.l[s + i] + o.r[s + i]) : 0), open, l2, r2);
        L[s + i] = k * 0.75f + r * 0.55f + b + l2;
        R[s + i] = k * 0.75f + r * 0.55f + b + r2;
        if (o) { L[s + i] += 0.9f * o.l[s + i]; R[s + i] += 0.9f * o.r[s + i]; }
      }
    }
  }
};
