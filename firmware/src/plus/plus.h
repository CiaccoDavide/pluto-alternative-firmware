// Pluto+ sequencing: 16-step tracks, pages, knob pickup, ratchets, probability, saving. No Arduino dependency.
#pragma once
#include "seq.h"

// A step's MOD value 0..1: left of noon = probability, noon = plain step, right of noon = 2, 3 or 4 ratchets.
inline float modChance(float m) { return m >= 0.44f ? 1 : m < 0.02f ? 0 : m / 0.44f; }
inline int modRatchets(float m) { return m <= 0.56f ? 1 : m < 0.71f ? 2 : m < 0.85f ? 3 : 4; }

struct Track {
  float note[16], mod[16];
  uint16_t reverseAt = 0;
  int length = 4, step = 0, dir = 1;
  // playback
  bool muted = false;
  int ratchets = 1, played = 1;
  float since = 0, interval = 0;
  bool haveInterval = false, fresh = true;

  Track() { for (int i = 0; i < 16; i++) { note[i] = 0.5f; mod[i] = 0.5f; } }
  void setLength(int n) { length = n < 1 ? 1 : n > 16 ? 16 : n; if (step >= length) step %= length; }

  // Called on each rising STEP edge. Returns true if the step sounds.
  bool advance(Rng &rng) {
    if (reverseAt >> step & 1) dir = -dir;
    step = ((step + dir) % length + length) % length;
    return start(rng);
  }
  bool start(Rng &rng) {
    haveInterval = !fresh && since < 4;
    interval = since;
    since = 0;
    fresh = false;
    played = 1;
    ratchets = modRatchets(mod[step]);
    float c = modChance(mod[step]);
    muted = c < 1 && rng.uni() >= c;
    return !muted;
  }
  // Advances time. Returns true when a ratchet repeat should retrigger the voice.
  bool tick(float dt) {
    if (since < 10) since += dt;
    if (muted || ratchets < 2 || !haveInterval || played >= ratchets) return false;
    if (since < interval * played / ratchets) return false;
    played++;
    return true;
  }
  bool ratcheting() const { return ratchets > 1 && haveInterval && !muted; }
  // Gate for the voice, given the STEP input level
  bool gate(bool stepHigh) const {
    if (muted) return false;
    if (!ratcheting()) return stepHigh;
    float sub = interval / ratchets;
    return since < interval && since - sub * (played - 1) < sub * 0.5f;
  }
};

// After a page change a knob does nothing until it is moved past (or onto) the stored value.
struct Pickup {
  float entry = 0, prev = 0;
  bool moved = false, caught = false;
  void release(float k) { entry = prev = k; moved = caught = false; }
  bool take(float k, float stored) {
    if (caught) return true;
    if (fabsf(k - entry) > 0.008f) moved = true;
    if (moved && (fabsf(k - stored) < 0.02f || (prev - stored) * (k - stored) <= 0)) caught = true;
    prev = k;
    return caught;
  }
};

struct Plus {
  static constexpr uint32_t HOLD_MS = 300, RESET_MS = 3000, SHOW_MS = 1200;
  enum Show { NONE, LENGTH, MOD, RESET };
  Track track[2];
  float timbre[2] = {0.5f, 0.5f};
  int page = 0;
  bool layer2 = false, dirty = false;
  Show show = NONE;
  int showTrack = 0;
  float showValue = 0;
  uint32_t showAt = 0, editedAt = 0;

  Pickup pick[8], tpick[2];
  uint8_t last = 0;
  bool chord = false, resetDone = false, lengthActive[2] = {};
  int first = -1;
  uint32_t downAt = 0, allAt = 0;
  float voiceEntry[2] = {};

  void begin(const float *k, const float *voice, bool loaded) {
    for (int i = 0; i < 8; i++) pick[i].release(k[i]);
    for (int v = 0; v < 2; v++) { timbre[v] = voice[v]; tpick[v].caught = true; }
    if (!loaded) reset(k, 0);
  }
  void reset(const float *k, uint32_t now) {
    for (int t = 0; t < 2; t++) {
      Track &x = track[t];
      for (int i = 0; i < 16; i++) { x.note[i] = k[t * 4 + i % 4]; x.mod[i] = 0.5f; }
      x.reverseAt = 0;
      x.dir = 1;
      x.setLength(4);
    }
    page = 0;
    for (auto &p : pick) p.caught = true;
    edited(now);
  }
  void edited(uint32_t now) { dirty = true; editedAt = now; }
  void display(Show s, int t, float v, uint32_t now) { show = s; showTrack = t; showValue = v; showAt = now; }
  void context(int newPage, bool newLayer, const float *k, const float *voice) {
    if (newPage == page && newLayer == layer2) return;
    if (newLayer != layer2)
      for (int v = 0; v < 2; v++) {
        if (!newLayer && lengthActive[v]) tpick[v].release(voice[v]); // VOICE knob was used for length
        lengthActive[v] = false;
        voiceEntry[v] = voice[v];
      }
    page = newPage;
    layer2 = newLayer;
    for (int i = 0; i < 8; i++) pick[i].release(k[i]);
  }

  // k: SEQ1 knobs 1-4 then SEQ2 knobs 1-4. voice: the two VOICE knobs. paging: SEQ1 STEP is patched.
  void update(uint32_t now, uint8_t pads, bool paging, const float *k, const float *voice) {
    int count = __builtin_popcount(pads);
    uint8_t down = pads & ~last;
    if (pads && !last) { first = __builtin_ctz(down); downAt = now; chord = false; }
    if (paging) {
      if (count >= 2) {
        chord = true;
        if (!layer2) context(first, true, k, voice);
      } else {
        if (layer2) context(page, false, k, voice);
        if (count == 1 && !chord && now - downAt >= HOLD_MS) context(first, false, k, voice);
      }
      if (!pads && last && !chord && now - downAt < HOLD_MS) {
        track[0].reverseAt ^= 1 << (page * 4 + first);
        edited(now);
      }
    } else {
      context(0, false, k, voice); // pads are a keyboard for steps 1-4
      if (pads) chord = true;      // and never a tap if the cable is plugged in meanwhile
    }
    if (count == 4) {
      if (last != 15) { allAt = now; resetDone = false; }
      if (!resetDone && now - allAt >= RESET_MS) {
        context(0, layer2, k, voice);
        reset(k, now);
        resetDone = true;
        display(RESET, 0, 0, now);
      }
    }
    last = pads;

    for (int i = 0; i < 8; i++) {
      Track &t = track[i / 4];
      int s = page * 4 + i % 4;
      // after a reset the knobs stay on the notes until the pads are released
      float &v = layer2 && !(resetDone && count) ? t.mod[s] : t.note[s];
      if (!pick[i].take(k[i], v) || v == k[i]) continue;
      if (&v == &t.mod[s]) display(MOD, i / 4, k[i], now);
      v = k[i];
      edited(now);
    }
    if (!pads) resetDone = false;
    for (int v = 0; v < 2; v++) {
      if (layer2) {
        if (fabsf(voice[v] - voiceEntry[v]) > 0.02f) lengthActive[v] = true;
        int n = 1 + (int)(voice[v] * 15.99f);
        if (lengthActive[v] && n != track[v].length) {
          track[v].setLength(n);
          display(LENGTH, v, n, now);
          edited(now);
        }
      } else if (tpick[v].take(voice[v], timbre[v])) timbre[v] = voice[v];
    }
    if (show != NONE && now - showAt > SHOW_MS) show = NONE;
  }
};

// A keyboard plays the voices whose sequencer is not in use: one key plays both, a second key takes one of them.
struct Duo {
  int key[2] = {-1, -1}; // what each voice holds, -1 = nothing
  uint8_t velocity[2] = {};
  uint32_t starts[2] = {}, at[2] = {}, clock = 0;
  bool open[2] = {true, true};
  void put(int v, int n, int vel) { key[v] = n; velocity[v] = vel; starts[v]++; at[v] = ++clock; }
  void press(int n, int vel) {
    int only = open[0] == open[1] ? -1 : open[1];
    if (!open[0] && !open[1]) return;
    if (only >= 0) put(only, n, vel);
    else if ((key[0] < 0 && key[1] < 0) || (key[0] == n && key[1] == n)) { put(0, n, vel); put(1, n, vel); }
    else if (key[0] == n || key[1] == n) put(key[1] == n, n, vel);
    else if (key[0] < 0 || key[1] < 0) put(key[1] < 0, n, vel);
    else if (key[0] == key[1]) put(1, n, vel);
    else put(at[1] < at[0], n, vel);
  }
  // Ends every note that is neither held nor kept by the pedal. A single voice returns to the key that is still down.
  template <class Held> void release(Held held, int latest, int vel) {
    for (int v = 0; v < 2; v++) {
      if (key[v] < 0 || held(key[v])) continue;
      if (open[v] && !open[1 - v] && latest >= 0) put(v, latest, vel); else key[v] = -1;
    }
  }
  void use(int v, bool on) { if (!on) key[v] = -1; open[v] = on; }
};

// Saved state. Two slots are written alternately, so losing power while saving keeps the older one.
struct Save {
  static constexpr int SIZE = 116;
  static uint32_t crc(const uint8_t *b, int n) {
    uint32_t c = 0xFFFFFFFF;
    while (n--) { c ^= *b++; for (int i = 0; i < 8; i++) c = c >> 1 ^ (0xEDB88320 & -(c & 1)); }
    return ~c;
  }
  static void encode(uint8_t *b, const Track *t, uint32_t serial) {
    memset(b, 0, SIZE);
    b[0] = 'P'; b[1] = '+'; b[2] = 1;
    memcpy(b + 4, &serial, 4);
    uint8_t *p = b + 8;
    for (int v = 0; v < 2; v++) {
      *p++ = t[v].length;
      *p++ = t[v].reverseAt; *p++ = t[v].reverseAt >> 8;
      for (int i = 0; i < 16; i++) { int n = lroundf(t[v].note[i] * 1023); *p++ = n; *p++ = n >> 8; *p++ = lroundf(t[v].mod[i] * 255); }
    }
    uint32_t c = crc(b, SIZE - 4);
    memcpy(b + SIZE - 4, &c, 4);
  }
  // Returns the serial number, or 0 if the slot is not valid.
  static uint32_t check(const uint8_t *b) {
    uint32_t c, s;
    memcpy(&c, b + SIZE - 4, 4);
    memcpy(&s, b + 4, 4);
    return b[0] == 'P' && b[1] == '+' && b[2] == 1 && c == crc(b, SIZE - 4) ? s : 0;
  }
  static void decode(const uint8_t *b, Track *t) {
    const uint8_t *p = b + 8;
    for (int v = 0; v < 2; v++) {
      t[v].setLength(p[0]);
      t[v].reverseAt = p[1] | p[2] << 8;
      p += 3;
      for (int i = 0; i < 16; i++, p += 3) { t[v].note[i] = clamp((p[0] | p[1] << 8) / 1023.0f, 0, 1); t[v].mod[i] = p[2] / 255.0f; }
    }
  }
};
static_assert(8 + 2 * (3 + 48) <= Save::SIZE - 4, "save layout does not fit");
