// Orbita: a swarm of pure tones that is never created or destroyed. Held keys are planets, which pull the tones into
// orbit around their harmonics. Chords change because the same tones fly somewhere else. No Arduino dependency.
#pragma once
#include <string.h>
#include "dsp.h"
#include "frame.h"
#include "midi.h"
#include "room.h"

namespace orbita {
constexpr int TONES = 144, PLANETS = midi::Keys::VOICES, HARMONICS = 20;
enum Path { ROUND, ELLIPTIC, CHAOTIC };
enum Share { EQUAL, NEWEST, LOWEST };
inline float pow2(float x) { // 2 to the power of x: several times faster than exp2f, within 0.01 cents
  int i = (int)x - (x < 0);
  float f = x - i;
  union { uint32_t u; float f; } e = {(uint32_t)(i + 127) << 23};
  return e.f * (1 + f * (0.69314720f + f * (0.24022651f + f * (0.05550411f + f * (0.00961813f + f * (0.00133336f + f * (0.00015404f + f * 0.00001664f)))))));
}
inline float soft(float x) { return x / sqrtf(1 + x * x); }

struct Play { // set by the control loop, 0..1 unless noted
  volatile float pull = 0.3f, orbit = 0.3f, light = 0.5f, hollow = 0.5f, swell = 0.1f, escape = 0.3f, cloud = 0.5f, memory = 0.5f;
  volatile float matter = 1, tides = 0, tuning = 0, time = 0.4f, intensity = 0.4f, volume = 1, bend = 0, pressure = 0, pan = 0.5f;
  volatile float touch[PLANETS] = {};
  volatile float moon[5] = {0.5f, 0.5f, 0.5f, 0.5f, 0.5f};
  volatile int path = ROUND, share = EQUAL;
  volatile bool bang = false, hole = false, weightless = false, slow = false;
  volatile uint32_t hits = 0; // one more: a small collision
};
struct Memory { int16_t room[4][8192]; };

// How often each key was played. Heavier notes catch tones sooner, and the cloud drifts back to them.
struct Habit {
  static constexpr int FIRST = 21, KEYS = 88, SIZE = frame::HEAD + KEYS + frame::TAIL;
  float weight[KEYS] = {};
  static uint32_t check(const uint8_t *b) { return frame::check(b, SIZE, "OR"); }
  float at(int note) const { return note >= FIRST && note < FIRST + KEYS ? weight[note - FIRST] : 0; }
  void play(int note, float sec) { if (note >= FIRST && note < FIRST + KEYS) { float &w = weight[note - FIRST]; w += sec / 45 * (1 - w); } }
  void fade(float sec) { float k = 1 - sec / 10800; for (float &w : weight) w *= k; } // three hours of playing
  void clear() { memset(weight, 0, sizeof weight); }
  void get(const uint8_t *image) { for (int i = 0; i < KEYS; i++) weight[i] = image[frame::HEAD + i] / 255.0f; }
  void put(uint8_t *image) const { for (int i = 0; i < KEYS; i++) image[frame::HEAD + i] = (uint8_t)(weight[i] * 255 + 0.5f); }
  bool differs(const uint8_t *image) const { // enough to be worth a write
    float d = 0;
    for (int i = 0; i < KEYS; i++) d = fmaxf(d, fabsf(weight[i] * 255 - image[frame::HEAD + i]));
    return d >= 8;
  }
};

struct Tone {
  float at = 60, speed = 0, amp = 0, re = 1, im = 0, step = 0; // pitch in semitones, its speed per second, loudness; cosine, sine, cycles per sample
  float turn = 0, radius = 1, rootRadius = 1, side = 0, eager = 1, blast = 60; // orbit: position, size, place in stereo; own strength of pull; place in the big bang
  float left = 0, right = 0, home = 60, leave = 0, aim = 0; // aim: loudness in the cloud
  int8_t planet = -1, harmonic = 0;                            // planet -1: in the cloud
  bool calm = false;                                           // moved by a knob, not by a key: no hurry
  bool ghost = false;                                          // in the cloud, but on the way to a remembered note
};
struct Planet { float note = 60, loud = 0, off = 0, mass = 1; bool live = false; uint32_t seen = 0; };

struct Instrument {
  static constexpr int STEP = 64, HALF = 32;
  Outside outside, heard; // from AUDIO IN: for the whole call, and for the part at work
  Play play;
  midi::Keys keys;
  Memory *m;
  Habit habit;
  Tone tone[TONES];
  Planet planet[PLANETS];
  Rng rng;
  Room<8192> room;
  float octaves[HARMONICS], seat[PLANETS][HARMONICS] = {}, power[PLANETS][HARMONICS] = {}, warp = 1, amp = 1, wet = 0, stretch = 0, dcIn[2] = {}, dcOut[2] = {}, panNow = 0.5f;
  uint8_t places[PLANETS][HARMONICS] = {}; // how many tones each harmonic may hold
  int order[TONES], active = TONES, wait = 0;
  bool dirty = true, fresh = false, wasBang = false;
  uint32_t hitsSeen = 0, moves = 0;

  explicit Instrument(Memory *mem) : m(mem), room(mem->room) {
    for (int h = 0; h < HARMONICS; h++) octaves[h] = log2f(h + 1);
    for (int i = 0; i < TONES; i++) {
      Tone &t = tone[i];
      t.at = 36 + 60 * rng.uni(); t.home = t.at;
      float angle = rng.uni();
      t.re = sin1(wrap1(angle + 0.25f)); t.im = sin1(angle); t.turn = rng.uni();
      t.radius = 0.3f + 0.7f * rng.uni(); t.rootRadius = sqrtf(t.radius);
      t.side = 2 * rng.uni() - 1;
      t.eager = 0.65f + 0.7f * rng.uni();
      t.blast = 30 + 88 * (i + rng.uni()) / TONES;
      order[i] = i;
    }
  }
  int busy() const { int n = 0; for (auto &t : tone) n += t.planet >= 0; return n; }

  // ---- who goes where
  float weight(int h, float light, float hollow) const { // h from 1
    float slope = 2.6f - 2.1f * light, w = pow2(-slope * octaves[h - 1]);
    float edge = 2 + 22 * light * light; // no place above this harmonic
    w *= clamp(edge - h + 1, 0, 1);
    if (hollow < 0.5f && !(h & 1)) w *= hollow * 2;
    int o = h;
    while (!(o & 1)) o >>= 1;
    if (hollow > 0.5f && o != 1 && o != 3) w *= 2 - hollow * 2;
    return w;
  }
  void assign() {
    float share[PLANETS] = {}, total = 0, count = 0;
    int newest = -1, lowest = -1;
    for (int p = 0; p < PLANETS; p++) if (planet[p].live) {
      count++;
      if (newest < 0 || keys.voice[p].started > keys.voice[newest].started) newest = p;
      if (lowest < 0 || planet[p].note < planet[lowest].note) lowest = p;
    }
    int favourite = play.share == NEWEST ? newest : play.share == LOWEST ? lowest : -1;
    memset(places, 0, sizeof places);
    if (!count) return;
    float light = play.light, hollow = play.hollow;
    for (int p = 0; p < PLANETS; p++) {
      if (!planet[p].live) { memset(seat[p], 0, sizeof seat[p]); continue; }
      float sum = 0, l = clamp(light + 0.4f * clamp(play.pressure + play.touch[p], 0, 1), 0, 1);
      for (int h = 0; h < HARMONICS; h++) { seat[p][h] = weight(h + 1, l, hollow); sum += seat[p][h] * seat[p][h]; }
      float g = 1 / sqrtf(sum);
      for (int h = 0; h < HARMONICS; h++) seat[p][h] *= g;
      share[p] = (p == favourite ? 5 : 1) * planet[p].mass;
      planet[p].loud = (favourite < 0 ? 1 : p == favourite ? 1.3f : 0.55f) * (0.25f + 0.75f * keys.voice[p].velocity / 127.0f) / powf(count, 0.35f);
      total += share[p];
    }
    // every fundamental first, then the largest claims
    int left = active;
    for (int p = 0; p < PLANETS; p++) if (planet[p].live && left) { places[p][0] = 1; left--; }
    float want[PLANETS][HARMONICS] = {}, all = 0;
    for (int p = 0; p < PLANETS; p++) if (planet[p].live) for (int h = 0; h < HARMONICS; h++) { want[p][h] = share[p] / total * sqrtf(seat[p][h]); if (seat[p][h] < 0.002f) want[p][h] = 0; all += want[p][h]; }
    int spare = left;
    for (int p = 0; p < PLANETS; p++) for (int h = 0; h < HARMONICS; h++) { want[p][h] *= spare / all; int n = (int)want[p][h]; places[p][h] += n; left -= n; want[p][h] -= n; }
    // The largest remainders get one more each. Halving the range finds the limit; the loop below gives out the last few.
    float low = 0, high = 1;
    for (int k = 0; k < 9 && left > 3; k++) {
      float mid = 0.5f * (low + high);
      int n = 0;
      for (auto &row : want) for (float w : row) n += w > mid;
      if (n > left) { low = mid; continue; }
      high = mid;
      for (int p = 0; p < PLANETS; p++) for (int h = 0; h < HARMONICS; h++) if (want[p][h] > mid) { places[p][h]++; want[p][h] -= 1; left--; }
    }
    while (left > 0) {
      int bp = 0, bh = 0;
      for (int p = 0; p < PLANETS; p++) for (int h = 0; h < HARMONICS; h++) if (want[p][h] > want[bp][bh]) { bp = p; bh = h; }
      places[bp][bh]++; want[bp][bh] -= 1; left--;
    }
  }
  float place(int p, int h) const { return planet[p].note + planet[p].off + 12 * octaves[h] * (1 + stretch); }
  // Tones that still have a place keep it. The others take the free places in order of pitch: the shortest way for all together.
  void settle() {
    assign();
    uint8_t taken[PLANETS][HARMONICS] = {};
    struct Free { float at; uint8_t p, h; } free[TONES];
    int pool[TONES], np = 0, nf = 0;
    for (int k = 1; k < TONES; k++) { int o = order[k], j = k; while (j && tone[order[j - 1]].at > tone[o].at) { order[j] = order[j - 1]; j--; } order[j] = o; }
    for (bool all = fresh;; all = true) {
      np = 0;
      memset(taken, 0, sizeof taken);
      for (int k = 0; k < TONES; k++) {
        Tone &t = tone[order[k]];
        if (order[k] >= active) { t.planet = -1; continue; }
        if (t.planet >= 0 && planet[t.planet].live && taken[t.planet][t.harmonic] < places[t.planet][t.harmonic]) { taken[t.planet][t.harmonic]++; continue; }
        if (t.planet >= 0 && !planet[t.planet].live && !all) continue; // on its way out: only a new key catches it
        pool[np++] = order[k];
      }
      int need = 0;
      for (int p = 0; p < PLANETS; p++) need += planet[p].live && !taken[p][0];
      if (all || np >= need) break; // a note without its fundamental catches them too
    }
    for (int p = 0; p < PLANETS; p++) for (int h = 0; h < HARMONICS; h++) for (int c = taken[p][h]; c < places[p][h]; c++) free[nf++] = {place(p, h), (uint8_t)p, (uint8_t)h};
    for (int k = 1; k < nf; k++) { Free x = free[k]; int j = k; while (j && free[j - 1].at > x.at) { free[j] = free[j - 1]; j--; } free[j] = x; }
    // more places than tones: leave out the highest harmonics; fundamentals always stay
    while (nf > np) { int worst = 0; for (int k = 1; k < nf; k++) if (free[k].h > free[worst].h) worst = k; memmove(free + worst, free + worst + 1, (nf - worst - 1) * sizeof *free); nf--; }
    for (int k = 0; k < nf; k++) {
      Tone &t = tone[pool[np > nf ? k * np / nf : k]];
      t.planet = free[k].p; t.harmonic = free[k].h; t.leave = 0; t.ghost = false;
      power[t.planet][t.harmonic] = 0;
      t.calm = !fresh;
      if (t.calm && t.amp < 1e-5f) { t.at = free[k].at; t.speed = 0; }
      moves++;
    }
    fresh = false;
  }
  void escape(Tone &t) {
    t.planet = -1;
    t.home = t.at;
    t.speed += (rng.uni() - 0.5f) * 6;
    float total = 0, mem = clamp(play.memory, 0, 1);
    for (float w : habit.weight) total += w * w;
    t.ghost = total > 0.0004f && rng.uni() < mem * (0.25f + 0.75f * clamp(total * 3, 0, 1));
    if (!t.ghost) return;
    float r = rng.uni() * total;
    int n = 0;
    while (n < Habit::KEYS - 1 && (r -= habit.weight[n] * habit.weight[n]) > 0) n++;
    static const float ABOVE[6] = {0, 0, 0, 12, 12, 19.02f};
    t.home = Habit::FIRST + n + ABOVE[rng.next() % 6];
  }

  // ---- tuning: held notes pull each other towards pure intervals; a weak spring to the piano stops any drift
  void tune(float sec) {
    static const float PURE[12] = {0, 0.117f, 0.039f, 0.156f, -0.137f, -0.020f, -0.098f, 0.020f, 0.137f, -0.156f, -0.039f, -0.117f};
    static const float FORCE[12] = {1, 0.05f, 0.15f, 0.7f, 0.8f, 0.9f, 0.05f, 1, 0.5f, 0.5f, 0.15f, 0.05f};
    float amount = clamp((play.tuning - 0.03f) / 0.42f, 0, 1), far = clamp((play.tuning - 0.58f) / 0.42f, 0, 1);
    stretch += fminf(1, sec * 12) * (0.13f * far * far - stretch);
    float to[PLANETS];
    for (int p = 0; p < PLANETS; p++) {
      to[p] = planet[p].live ? 0 : planet[p].off;
      if (!planet[p].live || amount == 0) continue;
      float sum = 0, all = 0.01f;
      for (int q = 0; q < PLANETS; q++) if (q != p && planet[q].live) {
        int d = (int)lrintf(planet[p].note) - (int)lrintf(planet[q].note), i = ((d % 12) + 12) % 12;
        sum += FORCE[i] * (planet[q].off / amount + PURE[i]);
        all += FORCE[i];
      }
      to[p] = amount * sum / all;
    }
    for (int p = 0; p < PLANETS; p++) planet[p].off += fminf(1, sec * 14) * (to[p] - planet[p].off);
  }

  // ---- sound
  void render(float *left, float *right, int n) { for (int i = 0; i < n; i += STEP) { heard = outside.from(i); part(left + i, right + i, n - i < STEP ? n - i : STEP); } }
  void part(float *left, float *right, int n) {
    memset(left, 0, n * sizeof(float));
    memset(right, 0, n * sizeof(float));
    float sec = n / SR, mem = clamp(play.memory, 0, 1);
    warp += fminf(1, sec * 5) * ((play.slow ? 0.125f : 1) - warp);
    float move = sec * warp;
    int live = 0, lowest = -1;
    for (int p = 0; p < PLANETS; p++) {
      Planet &o = planet[p];
      const auto &key = keys.voice[p];
      if (key.gate && (key.starts != o.seen || !o.live)) {
        if (!o.live || o.note != key.note) { for (auto &t : tone) if (t.planet == p && o.note != key.note) { t.planet = -1; t.home = t.at; } o.off = 0; }
        o.note = key.note; o.seen = key.starts; o.live = true;
        o.mass = 1 + mem * habit.at(key.note);
        dirty = fresh = true;
        wait = 0;
      } else if (!key.gate && o.live) {
        o.live = false;
        float slow = 0.02f * powf(400, clamp(play.escape, 0, 1));
        for (auto &t : tone) if (t.planet == p) t.leave = 0.05f + slow * rng.uni();
        dirty = true;
      }
      if (o.live) { live++; if (mem > 0.02f) habit.play(key.note, sec); if (lowest < 0 || o.note < planet[lowest].note) lowest = p; }
    }
    if (live && mem > 0.02f) habit.fade(sec);
    int count = 8 + (int)((TONES - 8) * clamp(play.matter, 0, 1) * clamp(play.matter, 0, 1) + 0.5f);
    if (count != active) { active = count; dirty = true; }
    tune(sec);
    if ((wait -= n) <= 0) { settle(); wait = (int)(SR * 0.02f); dirty = false; } // also follows Light and Hollow
    if (play.bang && !wasBang) for (auto &t : tone) t.speed += (rng.uni() - 0.5f) * 260;
    wasBang = play.bang;
    if (play.hits != hitsSeen) { hitsSeen = play.hits; for (auto &t : tone) { t.speed += (rng.uni() - 0.5f) * 180; t.turn = rng.uni(); } }

    // how strongly the tones of one place add up, so that slow beating does not change the loudness of a harmonic
    float re[PLANETS][HARMONICS] = {}, im[PLANETS][HARMONICS] = {};
    for (auto &t : tone) if (t.planet >= 0) { re[t.planet][t.harmonic] += t.re; im[t.planet][t.harmonic] += t.im; }
    float even = fminf(1, sec * 4);
    for (int p = 0; p < PLANETS; p++) for (int h = 0; h < HARMONICS; h++) {
      if (!planet[p].live) continue;
      float c = fmaxf(1, places[p][h]), s = re[p][h] * re[p][h] + im[p][h] * im[p][h];
      if (power[p][h] == 0) power[p][h] = c;
      power[p][h] += even * (clamp(s, 0.2f * c, 3 * c) - power[p][h]);
    }

    float tight = clamp(play.pull, 0, 1), gather = 0.0022f * powf(1400, tight), orb = clamp(play.orbit, 0, 1);
    float width = 0.012f + 0.35f * orb * orb + 2.6f * orb * orb * orb * orb * orb, turnHz = 0.12f + 1.1f * orb;
    float up = 1 - expf(-sec / (0.002f * powf(2000, clamp(play.swell, 0, 1)))), down = 1 - expf(-sec / 0.05f);
    float last = clamp(play.cloud, 0, 1), fade = last > 0.97f ? 1 : expf(-sec / (0.03f * powf(700, last)));
    float tide = clamp(play.tides, 0, 1), breath = fminf(1, tide * 1.6f), tug = clamp((tide - 0.4f) / 0.6f, 0, 1);
    float crowd = 1 / sqrtf(fmaxf(1, active)), over = 1.0f / n;
    float up12[HARMONICS], known[PLANETS], drift = 3 * sqrtf(move), slowFade = sqrtf(sqrtf(fade));
    for (int h = 0; h < HARMONICS; h++) up12[h] = 12 * octaves[h] * (1 + stretch);
    for (int p = 0; p < PLANETS; p++) known[p] = 1 - 0.5f * mem * habit.at((int)planet[p].note);
    float loudness[PLANETS][HARMONICS], share[PLANETS][HARMONICS]; // the same for every tone of a place
    for (int p = 0; p < PLANETS; p++) if (planet[p].live) for (int h = 0; h < HARMONICS; h++) {
      float root = sqrtf(power[p][h]);
      loudness[p][h] = root > 0 ? planet[p].loud * seat[p][h] / root : 0;
      share[p][h] = root / sqrtf(fmaxf(1, places[p][h]));
    }
    const float moons[5] = {play.moon[0], play.moon[1], play.moon[2], play.moon[3], play.moon[4]}, bend = play.bend;
    const int path = play.path;
    const bool bang = play.bang, hole = play.hole, weightless = play.weightless;
    for (int i = 0; i < TONES; i++) {
      Tone &t = tone[i];
      const Tone &next = tone[(i + 1) % TONES];
      if (t.planet >= 0 && !planet[t.planet].live && (t.leave -= sec) <= 0) { escape(t); dirty = true; }
      if (t.planet < 0 && t.aim < 0.000003f) t.aim = 0;
      // the orbit: pitch and stereo place are the two sides of one circle
      float hz = turnHz * (0.35f + 0.65f / (t.radius * t.rootRadius)) * 0.6f, r = t.radius * width, near = 1;
      if (path == CHAOTIC) { hz *= 1 + 1.8f * sin1(next.turn); r *= 1.4f * fabsf(sin1(wrap1(next.turn * 0.5f + 0.25f))) + 0.2f; }
      t.turn += move * hz;
      t.turn -= floorf(t.turn);
      float a = t.turn;
      if (path == ELLIPTIC) { // fast and loud when close, slow when far away
        a += 0.12f * sin1(a);
        a = t.turn + 0.12f * sin1(wrap1(a));
        a = wrap1(a);
        near = 1 - 0.75f * sin1(wrap1(a + 0.25f)); r *= 1.7f;
      }
      float x = sin1(wrap1(a + 0.25f)), y = sin1(a);
      if (path == ELLIPTIC) x = (x - 0.3f) * -1;
      // where it wants to be
      float home, reach = gather * t.eager, target;
      if (bang) { home = t.blast; reach = 0.22f * t.eager; target = t.aim = crowd; r = 0.5f; }
      else if (hole && (lowest >= 0 || t.amp > 0)) { home = lowest >= 0 ? planet[lowest].note : 36; if (home > 52) home -= 12; if (i % 5 == 0) home += 12; reach = 0.35f * t.eager; target = crowd * 1.2f * clamp(1 - fabsf(t.at - home) / 18, 0, 1); r *= 0.4f; }
      else if (t.planet >= 0) {
        const Planet &o = planet[t.planet];
        home = o.note + o.off + up12[t.harmonic];
        reach *= known[t.planet];
        if (!t.harmonic) reach = fminf(reach * 0.3f, 0.08f + 0.1f * t.eager); // the note itself always answers first
        if (t.calm) reach = fmaxf(reach, 0.25f * t.eager);
        target = o.live ? loudness[t.planet][t.harmonic] : t.amp;
        if (o.live) t.aim = target * share[t.planet][t.harmonic];
      } else {
        t.home += (rng.uni() - 0.5f) * drift * (t.ghost ? 0.05f : 1);
        t.home = clamp(t.home, 24, 122);
        home = t.home; reach = (t.ghost ? 1.6f : 2.5f) * t.eager; r += 0.15f * t.radius; target = -1;
      }
      if (i >= active) target = 0;
      float moon = moons[i % 5];
      home += bend + tug * tug * 7 * (moon - 0.5f) * (t.harmonic || t.planet < 0 ? 1 : 0.15f);
      if (!weightless) {
        float w = 2.6f / fmaxf(reach, 0.0022f), spring = w * w * (home - t.at), drag = 2 * 0.62f * w;
        t.speed = (t.speed + spring * move) / (1 + drag * move);
      } else t.speed *= 1 - fminf(1, move * 1.2f);
      t.speed = clamp(t.speed, -30000, 30000);
      t.at = clamp(t.at + t.speed * move, 12, 136);
      float pitch = t.at + r * x, f = 440 * pow2((pitch - 69) * (1 / 12.0f)), step = f / SR;
      // loudness
      if (target < 0) { t.aim *= t.aim > 0.03f * crowd ? fade : slowFade; t.amp += down * (t.aim - t.amp); }
      else t.amp += (target > t.amp ? up : down) * (target - t.amp);
      float level = t.amp * near * (1 - breath * (1 - moon) * (t.harmonic || t.planet < 0 ? 0.95f : 0.5f)) * clamp((16000 - f) * 0.0005f, 0, 1) * clamp((f - 18) * 0.1f, 0, 1);
      float pan = clamp(0.5f + 0.5f * (t.planet >= 0 && !t.harmonic ? 0.35f : 0.9f) * (0.55f * t.side + 0.55f * (0.3f + 0.7f * orb) * y), 0, 1);
      float l = level * sqrtf(1 - pan), q = level * sqrtf(pan);
      if (t.left < 1e-7f && t.right < 1e-7f && l < 1e-7f && q < 1e-7f) { t.left = l; t.right = q; t.step = step; continue; }
      // the sine turns like a wheel: its speed changes twice per part, its loudness with every sample
      float gl = t.left, gr = t.right, dl = (l - gl) * over, dr = (q - gr) * over, re = t.re, im = t.im;
      const float dl2 = 2 * dl, dl3 = 3 * dl, dl4 = 4 * dl, dr2 = 2 * dr, dr3 = 3 * dr, dr4 = 4 * dr;
      for (int s = 0; s < n; s += HALF) {
        int end = s + HALF < n ? s + HALF : n;
        float cycles = t.step + (step - t.step) * (s + 0.5f * HALF) * over;
        float c = sin1(wrap1(cycles + 0.25f)), z = sin1(cycles), fix = 1.5f - 0.5f * (c * c + z * z);
        c *= fix; z *= fix;
        int k = s; // four samples from one position: nothing waits for the sample before
        float c2 = c * c - z * z, z2 = 2 * c * z, c3 = c2 * c - z2 * z, z3 = z2 * c + c2 * z, c4 = c2 * c2 - z2 * z2, z4 = 2 * c2 * z2;
        for (; k + 4 <= end; k += 4) {
          float a1 = re * z + im * c, a2 = re * z2 + im * c2, a3 = re * z3 + im * c3, a4 = re * z4 + im * c4;
          re = re * c4 - im * z4;
          im = a4;
          left[k] += a1 * (gl + dl); left[k + 1] += a2 * (gl + dl2); left[k + 2] += a3 * (gl + dl3);
          right[k] += a1 * (gr + dr); right[k + 1] += a2 * (gr + dr2); right[k + 2] += a3 * (gr + dr3);
          gl += dl4; gr += dr4;
          left[k + 3] += a4 * gl;
          right[k + 3] += a4 * gr;
        }
        for (; k < end; k++) {
          float x2 = re * c - im * z;
          im = re * z + im * c;
          re = x2;
          gl += dl; gr += dr;
          left[k] += im * gl;
          right[k] += im * gr;
        }
      }
      float fix = 1.5f - 0.5f * (re * re + im * im);
      t.re = re * fix; t.im = im * fix; t.step = step; t.left = l; t.right = q;
    }
    finish(left, right, n);
  }

  void finish(float *left, float *right, int n) {
    static const int LENGTH[4] = {2131, 3389, 5483, 7951};
    float k = clamp(play.intensity, 0, 1), t = clamp(play.time, 0, 1), fb = 0.45f + 0.5f * t, volume = clamp(play.volume, 0, 1), pan = clamp(play.pan, 0, 1);
    for (int i = 0; i < n; i++) {
      amp += 0.002f * (volume - amp);
      wet += 0.001f * (k - wet);
      panNow += 0.002f * (pan - panNow);
      float in[2] = {left[i] * amp * 0.42f * fminf(1, 2 - 2 * panNow), right[i] * amp * 0.42f * fminf(1, 2 * panNow)}, y[2];
      if (heard) { in[0] += 0.9f * heard.l[i]; in[1] += 0.9f * heard.r[i]; }
      room.tick(in[0], in[1], LENGTH, fb, 0.45f, y[0], y[1]);
      for (int c = 0; c < 2; c++) {
        float v = in[c] * (1 - 0.35f * wet) + y[c] * wet * 0.9f, o = v - dcIn[c] + 0.9985f * dcOut[c];
        dcIn[c] = v; dcOut[c] = o;
        (c ? right : left)[i] = soft(o);
      }
    }
  }
};
} // namespace orbita
