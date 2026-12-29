// Marea: struck and bowed strings, glass and metal, washed into a loop that slowly fades.
// The controls follow ideas documented for modal and string resonators; the code is our own. No Arduino dependency.
#pragma once
#include "dsp.h"
#include "midi.h"
#include "room.h"

namespace marea {
inline float soft(float x) { return x / sqrtf(1 + x * x); }

enum Body { STRING, GLASS, METAL };
enum Direction { FORWARD, BACKWARD, HALF };

struct Play { // set by the control loop, 0..1 unless noted
  volatile float structure = 0.3f, bright = 0.6f, damping = 0.6f, position = 0.3f; // damping: long to the right
  volatile float length = 0.7f, fading = 0.5f, blur = 0.3f, drift = 0.2f;          // the loop
  volatile float bow = 0, sympathy = 0.2f, tuning = 0;                             // tuning: 0..5, chord of the sympathetic strings
  volatile float sixteenth = 0; // seconds; with an outside clock the loop keeps to whole beats
  volatile float time = 0.3f, intensity = 0.3f, swell = 1, bend = 0, pressure = 0;
  volatile float send = 0.7f, balance = 0, warp = 0;                               // what goes into the loop; -1 dry, 1 loop; warp in semitones
  volatile int body = STRING, direction = FORWARD;
  volatile bool record = false, freeze = false, back = false, ring = false;
  volatile uint32_t strikes = 0; // one more: the held notes are struck again
};

// ---------------------------------------------------------------- one string: a delay line with losses and stiffness
struct String {
  static constexpr int N = 2048; // down to 21.5 Hz
  float *d = nullptr; // N samples in the large, slower memory
  int w = 0;
  float lp = 0, ap[2] = {}, x1[2] = {}, len = 200, now = 200, cut = 0.5f, loss = 0.99f, stiff = 0;
  // frequency, brightness 0..1 and seconds to fall by 60 dB
  void tune(float hz, float bright, float seconds, float stiffness) {
    hz = clamp(hz, 22, 8000);
    float period = SR / hz;
    cut = clamp(0.06f + 0.92f * bright * bright + hz / 9000, 0.05f, 0.98f);
    // dark strings would swallow their own high notes: open the filter until the fundamental lasts as asked
    float w0 = TAU_F / period, need = w0 * w0 / (2 * (1 - powf(0.001f, 1 / (hz * seconds))));
    cut = fminf(fmaxf(cut, 0.5f * (sqrtf(need * need + 4 * need) - need)), 0.995f);
    stiff = -0.75f * clamp(stiffness, 0, 1);
    // what the filters add at this pitch, so it stays in tune
    float om = TAU_F / period, c = 1 - cut;
    float lag = atan2f(c * sinf(om), 1 - c * cosf(om)) / om;
    float allpass = 2 * (atan2f((1 - stiff * stiff) * sinf(om), 2 * stiff + (1 + stiff * stiff) * cosf(om)));
    if (allpass < 0) allpass += 2 * TAU_F;
    float gain = cut / sqrtf(1 + c * c - 2 * c * cosf(om)); // the low-pass must not shorten the note
    len = clamp(period - lag - allpass / om, 2, N - 3);
    loss = fminf(powf(0.001f, 1 / (hz * seconds)) / gain, 0.99995f / fmaxf(gain, 0.98f));
    loss = fminf(loss, 0.9999f); // at 0 Hz the filter passes everything
  }
  float read(float back) const {
    float p = w - back;
    if (p < 0) p += N;
    int i = (int)p;
    float f = p - i, a = d[(i - 1) & (N - 1)], b = d[i & (N - 1)], c = d[(i + 1) & (N - 1)], e = d[(i + 2) & (N - 1)];
    float c1 = 0.5f * (c - a), c2 = a - 2.5f * b + 2 * c - 0.5f * e, c3 = 0.5f * (e - a) + 1.5f * (b - c);
    return ((c3 * f + c2) * f + c1) * f + b;
  }
  float tick(float in) {
    now += 0.03f * (len - now); // a voice that takes a new note glides there in 1 ms
    float y = read(now);
    lp += cut * (y - lp);
    y = lp;
    for (int k = 0; k < 2; k++) { float v = stiff * (y - ap[k]) + x1[k]; x1[k] = y; ap[k] = v; y = v; }
    y = y * loss + in;
    d[w] = y;
    w = (w + 1) & (N - 1);
    return y;
  }
};

// ---------------------------------------------------------------- one bar or glass: twelve ringing partials
struct Modes {
  static constexpr int N = 12;
  float a1[N] = {}, a2[N] = {}, gain[N] = {}, y1[N] = {}, y2[N] = {};
  // bow: the level that a bowed partial grows to; 0 = not bowed
  void tune(float hz, float structure, float bright, float seconds, float position, bool metal, float bow) {
    static const float GLASSY[N] = {1, 2.32f, 4.25f, 6.63f, 9.38f, 12.22f, 15.1f, 18.3f, 21.4f, 24.9f, 28.2f, 31.7f}; // wine glass
    static const float BAR[N] = {1, 2.756f, 5.404f, 8.933f, 13.34f, 18.64f, 24.8f, 31.87f, 39.8f, 48.6f, 58.3f, 68.9f};
    for (int k = 0; k < N; k++) {
      float even = k + 1, own = metal ? BAR[k] : GLASSY[k], r = even + (own - even) * clamp(structure * 1.25f, 0, 1); // left: in tune like a string
      float f = hz * r;
      if (f > 15000) { a1[k] = a2[k] = gain[k] = 0; y1[k] = y2[k] = 0; continue; }
      float t = seconds / (1 + (metal ? 0.35f : 0.7f) * (r - 1) * (1.3f - bright)), q = powf(0.001f, 1 / (t * SR)), c = cosf(TAU_F * f / SR), s = sinf(TAU_F * f / SR);
      float shape = powf(0.35f + 0.62f * bright, k * 0.8f) * (0.25f + fabsf(sinf(3.14159265f * (k + 1) * (0.05f + 0.45f * position))));
      if (bow > 0.001f) { // the bow gives energy until the partial is as loud as it should be: always in tune, never too loud
        float want = bow * shape / (1 + 0.6f * k), now = sqrtf(fmaxf(y1[k] * y1[k] + y2[k] * y2[k] - 2 * c * y1[k] * y2[k], 0)) / s;
        if (now < want) q = expf((1 - now / want) * fminf(9, hz * 0.12f) / SR);
      }
      a1[k] = 2 * q * c;
      a2[k] = -q * q;
      // where it is struck decides which partials sound
      gain[k] = s * shape;
    }
  }
  float tick(float in) {
    float s = 0;
    for (int k = 0; k < N; k++) {
      float y = a1[k] * y1[k] + a2[k] * y2[k] + gain[k] * in;
      y2[k] = y1[k];
      y1[k] = y;
      s += y;
    }
    return s;
  }
};

// ---------------------------------------------------------------- a voice: something that excites, something that rings
struct Voice {
  String string;
  Modes modes;
  Rng rng;
  float hz = 110, vel = 0.7f, phase = 0, burstLp = 0, bowNow = 0, bowLp = 0, level = 0, comb[1024] = {}, pan = 0, grit = 0;
  int burstFor = 0, burstLen = 1, cw = 0, wait = 0, struck = -1;
  bool gate = false;
  uint32_t seen = 0;
};

struct Memory { static constexpr int LOOP = 88200; int16_t loop[2][LOOP]; int16_t room[4][4096]; float line[midi::Keys::VOICES + 6][String::N]; }; // 4 s at half the sample rate

struct Instrument {
  static constexpr int STEP = 32;
  Outside outside, heard; // from AUDIO IN: for the whole call, and for the part at work
  Play play;
  midi::Keys keys;
  Memory *m;
  Voice voice[midi::Keys::VOICES];
  String sister[6]; // the sympathetic strings
  Rng rng;
  float amp = 1, sympathy = 0, root = 48, sent = 0, lean = 0, dcIn[2] = {}, dcOut[2] = {};
  uint32_t strikesSeen = 0;
  // the loop
  float head = 0, second = 1000, size = 60000, feed = 0.7f, speed = 1, wander = 0, wanderGoal = 0, dark[2] = {}, down[2][2] = {}, slip = 0, slipGoal = 0, smear[2][4][512] = {}, up[2] = {}, prev[2] = {}, next[2] = {}, blurNow = 0;
  int sw[4] = {}, half = 0;
  uint32_t wanderIn = 0;
  float frozen = 0; // 0..1
  // the room
  Room<4096> space;
  float roomMix = 0;

  explicit Instrument(Memory *mem) : m(mem), space(mem->room) {
    for (int i = 0; i < midi::Keys::VOICES + 6; i++) (i < 6 ? sister[i] : voice[i - 6].string).d = mem->line[i];
    for (int i = 0; i < midi::Keys::VOICES; i++) { voice[i].rng.s += i * 7919; voice[i].pan = 0.5f + 0.32f * (i & 1 ? 1 : -1) * ((i + 1) / 2) / 2.0f; }
  }

  static const int *chordOf(float k) { // semitones of the sympathetic strings above the lowest held note
    static const int CHORDS[6][6] = {{0, 12, 19, 24, 31, 36}, {0, 7, 12, 14, 19, 24}, {0, 7, 12, 16, 19, 23}, {0, 7, 12, 15, 19, 22}, {0, 5, 12, 17, 19, 24}, {0, 7, 14, 18, 21, 26}};
    int i = (int)k;
    return CHORDS[i < 0 ? 0 : i > 5 ? 5 : i];
  }

  void render(float *left, float *right, int n) {
    for (int i = 0; i < n; i += STEP) { heard = outside.from(i); part(left + i, right + i, n - i < STEP ? n - i : STEP); }
  }

  void part(float *left, float *right, int n) {
    float out[STEP] = {}, wide[STEP] = {};
    float bright = clamp(play.bright + 0.35f * play.pressure, 0, 1), bow = clamp(play.bow, 0, 1), swell = clamp(play.swell, 0, 1);
    float seconds = play.ring ? 25 : 0.25f * powf(60, clamp(play.damping, 0, 1)); // 0.25 to 15 s
    bool again = play.strikes != strikesSeen;
    strikesSeen = play.strikes;
    int body = play.body, lowest = 128;
    for (int v = 0; v < midi::Keys::VOICES; v++) {
      Voice &o = voice[v];
      const auto &k = keys.voice[v];
      bool fresh = false;
      if (k.starts != o.seen || (again && k.gate)) { // struck: a short burst, longer and duller when soft
        o.seen = k.starts;
        if (k.note != o.struck) { if (o.level < 0.002f) fresh = true; else o.wait = 200; } // a string that rings goes to the new note first
        o.struck = k.note;
        o.hz = noteHz(k.note);
        o.vel = k.velocity / 127.0f;
        o.burstLen = o.burstFor = (int)(SR * (body == STRING ? fminf((0.5f - 0.32f * bright * o.vel) / o.hz, 0.012f) : fminf(0.0025f + 0.004f * (1 - o.vel), 0.4f / o.hz))); // a small hammer for high notes
      }
      o.gate = k.gate;
      if (k.gate && k.note < lowest) lowest = k.note;
      o.hz = noteHz(k.note + play.bend);
      // a key that is up damps the string, unless everything may ring
      float t = o.gate || play.ring ? seconds : fminf(seconds, 0.18f + 1.6f * play.damping * play.damping);
      if (body == STRING) {
        o.string.tune(o.hz, bright, t, play.structure);
        if (fresh) o.string.now = o.string.len;
      } else o.modes.tune(o.hz, play.structure, bright, t * (body == METAL ? 1.3f : 1), play.position, body == METAL, o.bowNow * 0.55f);
      float bowTo = o.gate ? bow * (0.4f + 0.6f * o.vel) : 0, strike = (1 - 0.85f * bow) * o.vel * o.vel * 1.1f + 0.1f * (1 - bow);
      float open = 0.15f + 0.8f * bright * (0.35f + 0.65f * o.vel), hit = 0.5f * open, loud = body == STRING ? 1.6f : 1, wide1 = clamp(0.12f - 0.08f * bright, 5 * o.hz / SR, 0.5f), dphase = o.hz / SR;
      int spot = (int)clamp(SR / o.hz * (0.03f + 0.47f * clamp(play.position, 0, 1)), 1, 1023);
      for (int i = 0; i < n; i++) {
        float x = 0;
        if (o.wait > 0) o.wait--;
        else if (o.burstFor > 0) { float u = (float)o.burstFor-- / o.burstLen; float s = sinf(3.14159265f * u);
          x = body == STRING ? strike * s * (0.6f + 0.5f * (o.rng.uni() * 2 - 1)) : // a plectrum: mostly push, some scratch
              strike * s * (0.8f + 0.4f * o.rng.uni()) * 1.57f / o.burstLen; } // a soft hammer
        o.burstLp += open * (x - o.burstLp);
        o.bowNow += (bowTo > o.bowNow ? 0.00006f : 0.00015f) * (bowTo - o.bowNow);
        float e = o.burstLp, y;
        if (body == STRING) {
          o.comb[o.cw] = e; // struck at one spot: some harmonics are missing
          float plucked = e - 0.9f * o.comb[(o.cw - spot) & 1023];
          o.cw = (o.cw + 1) & 1023;
          if (o.bowNow > 0.0005f) { // the bow sticks, slips and sticks again
            o.phase += dphase;
            if (o.phase >= 1) o.phase -= 1;
            float push = o.phase < wide1 ? 1 - cosf(TAU_F * o.phase / wide1) : 0, room = clamp(1 - o.level / (0.13f * o.bowNow), 0, 1);
            o.grit += 0.2f * (o.rng.uni() * 2 - 1 - o.grit);
            plucked += o.bowNow * ((push - wide1) * room * 0.12f + o.grit * 0.004f);
          }
          y = o.string.tick(plucked * 0.8f);
          y = y > 1.5f || y < -1.5f ? clamp(y, -1.5f, 1.5f) : y;
          o.level += 0.001f * (fabsf(y) - o.level);
        } else {
          o.grit += hit * (o.rng.uni() * 2 - 1 - o.grit);
          y = o.modes.tick(x + o.bowNow * o.grit * 0.0015f);
        }
        y *= loud;
        out[i] += y * (1 - 0.6f * o.pan);
        wide[i] += y * (0.4f + 0.6f * o.pan);
      }
    }
    if (lowest < 128) root = lowest;
    // sympathetic strings listen to all voices
    static_assert(STEP <= 32, "short blocks");
    const int *chord = chordOf(play.tuning);
    float base = root, lasts = play.ring ? 25 : 2 + 7 * clamp(play.damping, 0, 1), into = 0.035f * sqrtf(3 / lasts);
    while (base > 52) base -= 12;
    for (int k = 0; k < 6; k++) sister[k].tune(noteHz(base + chord[k]) * (1 + 0.0007f * (k - 2.5f)), 0.35f + 0.5f * bright, lasts, 0);
    float sympathyTo = clamp(play.sympathy, 0, 1);
    for (int i = 0; i < n; i++) {
      sympathy += 0.001f * (sympathyTo - sympathy);
      amp += 0.002f * (swell - amp);
      float ol = heard ? heard.l[i] * 0.75f : 0, or_ = heard ? heard.r[i] * 0.75f : 0; // outside sound sets the strings ringing too
      float in = soft((out[i] + wide[i]) * 0.5f + ol + or_) * into * sympathy, a = 0, b = 0;
      for (int k = 0; k < 6; k++) { float y = sister[k].tick(in); (k & 1 ? a : b) += y; }
      out[i] = (out[i] * 0.55f + (a + 0.35f * b) * 1.3f * sympathy) * amp;
      wide[i] = (wide[i] * 0.55f + (b + 0.35f * a) * 1.3f * sympathy) * amp;
      if (heard) { out[i] += ol * amp; wide[i] += or_ * amp; }
    }
    wash(out, wide, left, right, n);
    room(left, right, n);
  }

  // The loop: everything is written over what was there. Each pass is darker and a little further out of tune.
  // A second head, on a slightly shorter circle, keeps it from repeating exactly.
  float at(int c, float p, float around) const {
    while (p >= around) p -= around;
    while (p < 0) p += around;
    int i = (int)p, j = i + 1;
    if (j >= (int)around) j = 0;
    return (m->loop[c][i] + (m->loop[c][j] - m->loop[c][i]) * (p - i)) * (1 / 26000.0f);
  }
  void wash(const float *a, const float *b, float *left, float *right, int n) {
    float sizeTo = SR / 2 * 0.25f * powf(15.9f, clamp(play.length, 0, 1)); // 0.25 to 3.97 s
    if (play.sixteenth > 0) {
      float beat = play.sixteenth * 4 * SR / 2, most = floorf(3.97f * SR / 2 / beat);
      if (most >= 1) sizeTo = beat * clamp(roundf(sizeTo / beat), 1, most);
    }
    float fade = clamp(play.fading, 0, 1), feedTo = play.freeze ? 1 : play.ring ? 0.97f : 0.35f + 0.63f * sqrtf(fade), sendTo = play.freeze ? 0 : play.record ? 1.15f : clamp(play.send, 0, 1);
    bool back = play.back != (play.direction == BACKWARD);
    float sec = n / SR, drift = clamp(play.drift, 0, 1);
    if (wanderIn <= (uint32_t)n) { wanderIn = (uint32_t)(SR * (0.4f + 1.2f * rng.uni())); wanderGoal = rng.uni() * 2 - 1; slipGoal = rng.uni() * 150; } else wanderIn -= n;
    wander += sec * 1.6f * (wanderGoal - wander);
    float speedTo = (play.direction == HALF ? 0.5f : 1) * exp2f((play.warp + wander * drift * drift * 0.8f) / 12) * (back ? -1 : 1);
    float darkTo = play.freeze ? 1 : 0.16f + 0.6f * fade, blurTo = clamp(play.blur, 0, 1), balance = clamp(play.balance, -1, 1);
    for (int i = 0; i < n; i++) {
      size += 0.00015f * (sizeTo - size);
      feed += 0.001f * (feedTo - feed);
      sent += 0.001f * (sendTo - sent);
      speed += 0.0004f * (speedTo - speed);
      blurNow += 0.001f * (blurTo - blurNow);
      lean += 0.002f * (balance - lean);
      const float in[2] = {a[i], b[i]};
      for (int c = 0; c < 2; c++) { down[c][0] += 0.6f * (in[c] - down[c][0]); down[c][1] += 0.6f * (down[c][0] - down[c][1]); } // no more than half the sample rate can hold
      if ((half ^= 1)) { // the loop runs at half the sample rate
        int w = writer;
        float other = size * 0.8713f;
        frozen += 0.003f * ((play.freeze ? 1 : 0) - frozen);
        if (play.freeze && frozen > 0.999f) frozen = 1; // from here on nothing is written, so nothing is lost
        slip += 0.00006f * (slipGoal * drift - slip); // every pass is written back a little earlier or later: out of tune
        head += speed;
        if (head >= size) head -= size; else if (head < 0) head += size;
        second += speed * 0.9986f;
        if (second >= other) second -= other; else if (second < 0) second += other;
        for (int c = 0; c < 2; c++) {
          // near the point where the writer passes, the other head takes over
          float gap = fabsf(head - w), near = clamp(fminf(gap, size - gap) / 500, 0, 1);
          float gap2 = fminf(fabsf(second - w), fminf(second, other - second)), near2 = clamp(gap2 / 500, 0, 1); // its own seam too
          float y = at(c, head, size) * near + at(1 - c, second, size) * (0.55f + 0.45f * (1 - near)) * near2;
          for (int k = 0; k < 4; k++) { // blur: four short all-pass delays
            static const int L[4] = {113, 211, 337, 467};
            float &z = smear[c][k][(sw[k] + (c ? 17 : 0)) % L[k]], g = 0.62f * blurNow, v = z - g * y;
            z = y + g * v;
            y = v;
          }
          dark[c] += darkTo * (y - dark[c]);
          prev[c] = next[c];
          next[c] = y;
          if (frozen == 1) continue;
          float keep = m->loop[c][w] * (1 / 26000.0f), v = (slip > 0.01f ? at(c, w + slip, size) : keep) * feed + down[c][1] * sent;
          lowpass[c] += (0.35f + 0.6f * fade) * (v - lowpass[c]);
          v = lowpass[c];
          v = v > 0.7f || v < -0.7f ? (v < 0 ? -0.7f : 0.7f) + 0.5f * soft((v - (v < 0 ? -0.7f : 0.7f)) * 2) : v;
          v += frozen * (keep - v);
          m->loop[c][w] = (int16_t)clamp(v * 26000, -32000, 32000);
        }
        for (int k = 0; k < 4; k++) sw[k]++;
        if (++writer >= (int)size) writer = 0;
        for (int c = 0; c < 2; c++) up[c] = prev[c];
      } else for (int c = 0; c < 2; c++) up[c] = 0.5f * (prev[c] + next[c]);
      float dry = lean > 0 ? 1 - lean : 1, wet = lean < 0 ? 1 + lean : 1;
      left[i] = a[i] * dry + up[0] * 1.1f * wet;
      right[i] = b[i] * dry + up[1] * 1.1f * wet;
    }
  }
  int writer = 0;
  float lowpass[2] = {};

  // TIME and INTENSITY: a room of any size around everything.
  void room(float *left, float *right, int n) {
    float k = clamp(play.intensity, 0, 1), scale = 0.25f + 0.75f * clamp(play.time, 0, 1), fb = 0.35f + 0.6f * k;
    static const int LENGTH[4] = {1117, 1789, 2657, 3911};
    int length[4];
    for (int j = 0; j < 4; j++) length[j] = (int)(LENGTH[j] * scale);
    for (int i = 0; i < n; i++) {
      roomMix += 0.001f * (k - roomMix);
      float in[2] = {left[i], right[i]}, y[2];
      space.tick(in[0], in[1], length, fb, 0.45f, y[0], y[1]);
      for (int c = 0; c < 2; c++) {
        float v = in[c] * (1 - 0.3f * roomMix) + y[c] * roomMix * 1.3f, o = v - dcIn[c] + 0.9985f * dcOut[c];
        dcIn[c] = v;
        dcOut[c] = o;
        (c ? right : left)[i] = soft(o * 0.9f);
      }
    }
  }
};
} // namespace marea
