// Velluto: two layers of three oscillators, a warm ladder filter, ring modulator, ensemble, and an age.
// Inspired by descriptions of the Memorymoog and the CS-80; the code and the sounds are our own. No Arduino dependency.
#pragma once
#include <string.h>
#include "dsp.h"
#include "midi.h"
#include "room.h"

namespace velluto {
inline float soft(float x) { return x / sqrtf(1 + x * x); }
inline float smooth(float x) { return x * x * (3 - 2 * x); }

enum Mode { FIVE, UNISON, TWO };
enum Ring { NO_RING, SOFT_RING, WILD_RING };
constexpr int VOICES = midi::Keys::VOICES, LAYERS = 2, OSC = 3;

struct Play { // set by the control loop, 0..1 unless noted
  volatile float cutoff = 0.5f, resonance = 0.15f, amount = 0.5f, balance = 0.5f; // balance: first layer to second layer
  volatile float attack = 0.1f, decay = 0.5f, sustain = 0.7f, release = 0.4f;
  volatile float wave = 0.4f, detune = 0.3f, age = 0.3f, ringMore = 0, vibrato = 0;
  volatile float time = 0.4f, intensity = 0.4f, swell = 1, bend = 0, pressure = 0;
  volatile float touch[VOICES] = {}; // pressure of single keys
  volatile int mode = FIVE, ring = NO_RING;
  volatile bool unison = false, glide = false, fast = false, service = false, stepping = false;
  volatile uint32_t trigs = 0; // one more: the envelopes start again
};

struct Memory { int16_t chorus[2][4096]; int16_t room[4][8192]; };

// What went wrong with one voice while it was built and over the years: always the same for the same seed.
struct Fault { float tune[LAYERS][OSC], scale, cutoff[LAYERS], attack, decay, release, level, width, pan; };

struct Envelope {
  float level = 0;
  bool rising = false;
  float tick(bool gate, float up, float down, float sustain, float off) {
    if (!gate) { rising = false; level -= off * level; }
    else if (rising) { level += up * (1.3f - level); if (level >= 1) { level = 1; rising = false; } }
    else level += down * (sustain - level);
    return level;
  }
};
// Four stages with the bend of the first one; solved without a delay, so it stays in tune at high resonance.
struct Ladder {
  float s[4] = {}, G = 0, kh = 0, in = 1, open = 1;
  void set(float g, float k) { // divisions are slow: a few times per block is enough
    float h = 1 / (1 + g);
    G = g * h;
    kh = k * h;
    in = 1 + 0.55f * k; // the bass stays when resonance rises
    open = 1 / (1 + k * G * G * G * G);
  }
  float tick(float x, bool four) {
    float u = (x * in - kh * (((s[0] * G + s[1]) * G + s[2]) * G + s[3])) * open;
    u = 1.25f * soft(u * 0.8f + 0.06f) - 0.0749f;                        // always a little overdriven, and not symmetrical
    float two = 0;
    for (int i = 0; i < 4; i++) { float v = (u - s[i]) * G, y = v + s[i]; s[i] = y + v; u = y; if (i == 1) two = y; }
    return four ? u : two;
  }
};
struct Layer {
  float phase[OSC] = {}, cut = 0.05f, hpIn = 0, hpOut = 0;
  Envelope env;
  Ladder ladder;
};
struct Voice {
  Layer layer[LAYERS];
  float note = 60, vel = 0.7f, drift[4] = {}, goal[4] = {}, ringPhase = 0, ringEnv = 0, shake = 0, gainNow = 0, touch = 0, crackle = 1;
  int driftIn = 0;
  bool gate = false, used = false;
  uint32_t seen = 0;
};

struct Instrument {
  static constexpr int STEP = 32;
  Outside outside, heard; // from AUDIO IN: for the whole call, and for the part at work
  Play play;
  midi::Keys keys;
  Memory *m;
  Voice voice[VOICES];
  Fault fault[VOICES];
  Rng rng;
  float amp = 1, mixNow[LAYERS] = {0.7f, 0.7f}, ringNow = 0, ageNow = 0.3f, lfo = 0, slow = 0, quick = 0, speed = 0, wet = 0, roomWet = 0, dcIn[2] = {}, dcOut[2] = {}, pwm = 0, was[2][3] = {{400, 400, 400}, {400, 400, 400}};
  int cw = 0;
  Room<8192> room;
  uint32_t trigsSeen = 0;

  explicit Instrument(Memory *mem, uint32_t serial = 1) : m(mem), room(mem->room) { build(serial); }

  void build(uint32_t serial) { // the serial number of the chip makes every Pluto a different instrument
    Rng r;
    r.s = serial * 2654435761u | 1;
    for (int i = 0; i < 8; i++) r.next();
    auto x = [&] { return r.uni() + r.uni() - 1; }; // small errors are more common than large ones
    for (auto &f : fault) {
      for (auto &l : f.tune) for (float &t : l) t = x() * 0.42f; // semitones
      f.scale = x() * 0.012f;
      for (float &c : f.cutoff) c = x() * 0.13f;
      f.attack = x() * 0.9f; f.decay = x() * 0.8f; f.release = x() * 0.9f;
      f.level = x() * 0.4f; f.width = x() * 0.14f; f.pan = x() * 0.5f;
    }
  }

  void render(float *left, float *right, int n) {
    for (int i = 0; i < n; i += STEP) { heard = outside.from(i); part(left + i, right + i, n - i < STEP ? n - i : STEP); }
  }
  static float rate(float seconds) { return 1 - expf(-1 / (SR * seconds)); }

  void part(float *left, float *right, int n) {
    memset(left, 0, n * sizeof(float));
    memset(right, 0, n * sizeof(float));
    float sec = n / SR, years = play.service ? 1 : clamp(play.age, 0, 1);
    ageNow += 0.02f * (years - ageNow);
    float age = 0.04f + 0.96f * ageNow * ageNow; // never perfect
    lfo += sec * 5.6f;
    if (lfo >= 1) lfo -= 1;
    pwm += sec * 0.43f;
    if (pwm >= 1) pwm -= 1;
    float vib = sinf(TAU_F * lfo), wave = clamp(play.wave, 0, 1), det = clamp(play.detune, 0, 1), cents = 0.5f * det * det + 0.06f * det;
    int mode = play.unison ? UNISON : play.mode;
    keys.voices = mode == UNISON ? 1 : mode == TWO ? 2 : VOICES;
    bool again = play.trigs != trigsSeen;
    trigsSeen = play.trigs;
    float balance = clamp(play.balance, 0, 1), mixTo[LAYERS] = {fminf(1, 2 - 2 * balance), fminf(1, 2 * balance)};
    float ringTo = clamp((play.ring == NO_RING ? 0 : play.ring == SOFT_RING ? 0.4f : 0.9f) + play.ringMore, 0, 1);
    // triangle, saw, then a second saw against the first: a pulse whose width moves
    float tri = clamp(1 - wave * 4, 0, 1), saw = 1 - tri, pulse = clamp((wave - 0.35f) * 2.5f, 0, 1);
    float gain = mode == UNISON ? 0.42f : mode == TWO ? 0.62f : 1;
    float res = clamp(play.resonance, 0, 1), k = 4.15f * res * (0.55f + 0.45f * res);
    float att = 0.0015f * powf(2200, clamp(play.attack, 0, 1)), dec = 0.02f * powf(400, clamp(play.decay, 0, 1)), rel = 0.006f * powf(900, clamp(play.release, 0, 1)), sus = clamp(play.sustain, 0, 1);
    for (int c = 0; c < LAYERS; c++) mixNow[c] += 0.05f * (mixTo[c] - mixNow[c]);
    ringNow += 0.05f * (ringTo - ringNow);
    for (int v = 0; v < VOICES; v++) {
      Voice &o = voice[v];
      const Fault &f = fault[v];
      int from = mode == UNISON ? 0 : mode == TWO ? v & 1 : v;
      const auto &key = keys.voice[from];
      float note = key.note;
      bool gate = key.gate;
      if (mode == UNISON && !play.stepping && keys.count) { note = keys.down[keys.count - 1]; gate = true; } // back to the key that is still held
      if (key.starts != o.seen || (again && gate)) {
        o.seen = key.starts;
        o.vel = key.velocity / 127.0f;
        o.ringEnv = 1;
        if (o.layer[0].env.level < 0.0005f && !(play.glide && o.used)) o.note = note;
        o.used = true;
        for (auto &l : o.layer) l.env.rising = true;
      }
      o.gate = gate;
      float touch = clamp(play.pressure + play.touch[from], 0, 1);
      o.touch += 0.02f * (touch - o.touch);
      o.note += (note - o.note) * (play.glide ? sec / (sec + 0.07f) : 0.35f);
      if (!gate && o.layer[0].env.level < 0.00003f && o.layer[1].env.level < 0.00003f) { o.gainNow = 0; for (auto &l : o.layer) l.env.level = 0; continue; }
      // slow wandering, and in old age a contact that sometimes fails
      if ((o.driftIn -= n) <= 0) { o.driftIn = (int)(SR * (0.3f + 1.5f * rng.uni())); for (float &g : o.goal) g = rng.uni() * 2 - 1; o.crackle = ageNow > 0.75f && rng.uni() < (ageNow - 0.75f) * 0.9f ? 0.25f : 1; }
      for (int i = 0; i < 4; i++) o.drift[i] += sec * 0.9f * (o.goal[i] - o.drift[i]);
      o.shake = vib * (clamp(play.vibrato, 0, 1) * 0.45f + 0.16f * o.touch);
      float pitch = o.note + play.bend + o.shake + age * f.scale * (o.note - 60);
      float loud = (0.3f + 0.7f * o.vel) * (1 + age * f.level) * gain * (1 + 0.25f * o.touch) * o.crackle, dgain, base[OSC];
      static const float DETUNE[OSC] = {-0.5f, 0.55f, 0.08f}, UNI[VOICES] = {0, 1, -1, 0.55f, -0.6f};
      for (int i = 0; i < OSC; i++) base[i] = DETUNE[i] * cents + (mode != FIVE ? UNI[v] * cents * 0.6f : 0);
      // ring modulator: an octave above for bells, or an odd interval that falls from far away
      float ringHz = play.ring == SOFT_RING ? noteHz(pitch + 12.04f) : noteHz(pitch) * (1.414f + 2.2f * o.ringEnv * o.ringEnv + o.touch);
      o.ringEnv -= o.ringEnv * sec * 2.2f;
      float ringStep = fminf(ringHz, 9000) / SR, pan = clamp(0.5f + 0.22f * (v & 1 ? 1 : -1) * ((v + 1) / 2) / 2.0f + age * 0.4f * f.pan, 0.1f, 0.9f);
      float buf[LAYERS][STEP];
      for (int l = 0; l < LAYERS; l++) {
        Layer &y = o.layer[l];
        memset(buf[l], 0, sizeof buf[l]);
        for (int i = 0; i < OSC; i++) {
          // the first layer: two at pitch and one below. The second: two at pitch and one above
          float st = pitch + (i == 2 ? (l ? 12 : -12) : 0) + (l ? -0.7f : 1) * base[i] + age * (f.tune[l][i] + 0.17f * o.drift[(i + l) & 3]);
          float dt = clamp(noteHz(st), 8, 9000) / SR, ph = y.phase[i], width = clamp(0.5f + 0.32f * sinf(TAU_F * (pwm + 0.29f * i + 0.5f * l)) * pulse + age * f.width, 0.08f, 0.92f);
          float g = (i == 2 ? 0.75f : 1) * 0.42f, gt = tri * g * 1.5f, gs = saw * g, gp = saw * g * pulse;
          float *b = buf[l];
          float edge = 1 - dt, per = 1 / dt, p0 = ph;
          auto corner = [=](float p) { // blep() with the division done once
            if (p < dt) { p *= per; return p + p - p * p - 1; }
            if (p > edge) { p = (p - 1) * per; return p * p + p + p + 1; }
            return 0.0f;
          };
          if (gs > 0) for (int s = 0; s < n; s++) { b[s] += gs * (2 * ph - 1 - corner(ph)); ph += dt; if (ph >= 1) ph -= 1; }
          if (gt > 0) { ph = p0; for (int s = 0; s < n; s++) { b[s] += gt * (1 - 4 * fabsf(ph - 0.5f)); ph += dt; if (ph >= 1) ph -= 1; } }
          if (gp > 0) { float q = p0 + width; if (q >= 1) q -= 1; for (int s = 0; s < n; s++) { b[s] -= gp * (2 * q - 1 - corner(q)); q += dt; if (q >= 1) q -= 1; } }
          y.phase[i] = ph;
        }
        // brass swells: the second layer opens a little later
        float up = rate(att * exp2f(age * f.attack) * (l ? 1.5f : 1)), down = rate(dec * exp2f(age * f.decay)), off = rate(rel * exp2f(age * f.release));
        float shape = y.env.level * y.env.level * 0.4f + y.env.level * 0.6f, amount = (play.amount - 0.5f) * 2;
        float c = clamp(play.cutoff + amount * 0.6f * shape * (0.6f + 0.4f * o.vel) + 0.35f * o.touch + age * (f.cutoff[l] + 0.04f * o.drift[2]) + (l ? 0.08f : 0), 0, 1);
        float hz = clamp(24 * powf(700, c) * exp2f((pitch - 60) / 24), 16, 16000), to = tanf(3.14159265f * hz / SR), dcut = (to - y.cut) * 0.5f / n;
        float hp = 1 - TAU_F * clamp(noteHz(pitch) * 0.45f, 10, 900) / SR;
        for (int s = 0; s < n; s++) {
          if (!(s & 7)) y.ladder.set(y.cut, k);
          y.cut += dcut;
          float x = buf[l][s];
          if (l) { float h = x - y.hpIn + hp * y.hpOut; y.hpIn = x; y.hpOut = h; x = h; } // the second layer is lighter
          float e = y.env.tick(o.gate, up, down, sus, off);
          buf[l][s] = y.ladder.tick(x, !l) * e * mixNow[l];
        }
      }
      dgain = (loud - o.gainNow) / n;
      if (o.gainNow == 0) { o.gainNow = loud; dgain = 0; }
      float toL = 1.1f * (1 - 0.7f * pan), toR = 1.1f * (0.3f + 0.7f * pan);
      for (int s = 0; s < n; s++) {
        o.gainNow += dgain;
        float x = (buf[0][s] + buf[1][s]) * o.gainNow;
        o.ringPhase += ringStep;
        if (o.ringPhase >= 1) o.ringPhase -= 1;
        if (ringNow > 0.001f) { float p = o.ringPhase * 2 - 1, r = 4 * p * (1 - fabsf(p)); x *= 1 - ringNow + 1.35f * ringNow * r; }
        left[s] += x * toL;
        right[s] += x * toR;
      }
    }
    if (heard) for (int i = 0; i < n; i++) { left[i] += 1.2f * heard.l[i]; right[i] += 1.2f * heard.r[i]; }
    finish(left, right, n);
  }

  // Ensemble: three taps per side, moved by a slow and a quick wave. Then a room.
  float tap(int c, float back) const {
    int b = (int)back;
    float f = back - b, a = m->chorus[c][(cw - b) & 4095], z = m->chorus[c][(cw - b - 1) & 4095];
    return (a + (z - a) * f) * (1 / 16000.0f);
  }
  void finish(float *left, float *right, int n) {
    float k = clamp(play.intensity, 0, 1), t = clamp(play.time, 0, 1), swell = clamp(play.swell, 0, 1), sec = n / SR;
    speed += (play.fast ? sec / 0.7f : sec / 1.1f) * ((play.fast ? 1 : 0) - speed); // the motor needs time
    slow += sec * (0.55f + 5.2f * speed);
    quick += sec * (5.9f + 1.5f * speed);
    slow -= floorf(slow);
    quick -= floorf(quick);
    float back[2][3], next[2][3], depth = 90 - 45 * speed;
    for (int c = 0; c < 2; c++) for (int i = 0; i < 3; i++) {
      float p = (i + 0.5f * c) / 3;
      next[c][i] = 380 + 60 * i + depth * sinf(TAU_F * (slow + p)) + 9 * sinf(TAU_F * (quick + p));
      back[c][i] = was[c][i];
      was[c][i] = next[c][i];
    }
    static const int LENGTH[4] = {2473, 3557, 5519, 7933};
    float roomTo = t * t * 0.9f, fb = 0.4f + 0.5f * t;
    for (int i = 0; i < n; i++) {
      float u = (float)i / n, dry = 1 - 0.45f * wet, in[2], y[2];
      amp += 0.002f * (swell - amp);
      wet += 0.001f * (k - wet);
      roomWet += 0.001f * (roomTo - roomWet);
      m->chorus[0][cw] = (int16_t)(soft(left[i] * 0.45f) * 32000);
      m->chorus[1][cw] = (int16_t)(soft(right[i] * 0.45f) * 32000);
      for (int c = 0; c < 2; c++) {
        float s = 0;
        for (int j = 0; j < 3; j++) s += tap(j == 1 ? 1 - c : c, back[c][j] + (next[c][j] - back[c][j]) * u);
        in[c] = ((c ? right : left)[i] * dry + s * 0.62f * wet) * amp;
      }
      cw = (cw + 1) & 4095;
      room.tick(in[0], in[1], LENGTH, fb, 0.35f, y[0], y[1]);
      for (int c = 0; c < 2; c++) {
        float v = in[c] + y[c] * roomWet, o = v - dcIn[c] + 0.9985f * dcOut[c];
        dcIn[c] = v;
        dcOut[c] = o;
        (c ? right : left)[i] = soft(o * 0.62f);
      }
    }
  }
};
} // namespace velluto
