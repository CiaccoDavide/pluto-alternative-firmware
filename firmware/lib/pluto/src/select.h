// Start-up choice of the all-in-one firmware: which pads start what, and what is remembered. No Arduino dependency.
#pragma once
#include <stdint.h>
#include "frame.h"

struct Choice { uint8_t id; const char *name; uint8_t pads; }; // pads: bit 0 = pad 1
// `id` is saved, so never change or reuse one. Later firmwares take a free combination of pads.
constexpr Choice CHOICES[] = {
  {1, "PLUS", 0b0001},
  {2, "DRONE", 0b0010},
  {3, "TECHNO", 0b0100},
  {4, "TURING", 0b1000},
  {5, "SAUDADE", 0b0011},
  {6, "KOMETA", 0b0101},
  {7, "MAREA", 0b1001},
  {8, "PRISMA", 0b0110},
  {9, "VELLUTO", 0b1010},
  {10, "ORBITA", 0b1100},
};
constexpr int CHOICE_COUNT = sizeof CHOICES / sizeof *CHOICES;
constexpr bool choicesAreUnique() {
  for (int a = 0; a < CHOICE_COUNT; a++) {
    if (!CHOICES[a].id || !CHOICES[a].pads || CHOICES[a].pads > 15) return false;
    for (int b = 0; b < a; b++) if (CHOICES[a].id == CHOICES[b].id || CHOICES[a].pads == CHOICES[b].pads) return false;
  }
  return true;
}
static_assert(choicesAreUnique(), "two firmwares share a number or pads");
inline int choiceFor(uint8_t pads) { for (int i = 0; i < CHOICE_COUNT; i++) if (CHOICES[i].pads == pads) return i; return -1; }
inline int choiceById(uint8_t id) { for (int i = 0; i < CHOICE_COUNT; i++) if (CHOICES[i].id == id) return i; return -1; }

// Saved between starts: the last firmware, and what the untouched pads measure.
struct SelectSave {
  static constexpr int SIZE = frame::HEAD + 10 + frame::TAIL;
  static uint32_t check(const uint8_t *b) { return frame::check(b, SIZE, "SE"); }
};
struct Remembered {
  uint8_t id = CHOICES[0].id;
  uint16_t idle[4] = {400, 350, 350, 350}; // typical, until the first start
  void get(const uint8_t *image) {
    const uint8_t *p = image + frame::HEAD;
    if (choiceById(p[0]) >= 0) id = p[0];
    for (int i = 0; i < 4; i++) { uint16_t v = p[2 + 2 * i] | p[3 + 2 * i] << 8; if (plausible(v)) idle[i] = v; }
  }
  void put(uint8_t *image) const {
    uint8_t *p = image + frame::HEAD;
    p[0] = id; p[1] = 0;
    for (int i = 0; i < 4; i++) { p[2 + 2 * i] = idle[i]; p[3 + 2 * i] = idle[i] >> 8; }
  }
  static bool plausible(uint32_t v) { return v >= 100 && v <= 2500; }
  // Takes over what the untouched pads measure now. True if it is worth saving: small drifts are not.
  bool learn(const uint32_t *now) {
    bool changed = false;
    for (int i = 0; i < 4; i++) {
      int d = (int)now[i] - idle[i];
      if (plausible(now[i]) && (d < 0 ? -d : d) * 12 > idle[i]) { idle[i] = now[i]; changed = true; }
    }
    return changed;
  }
  uint8_t held(const uint32_t *now, uint8_t before) const {
    uint8_t h = 0;
    for (int i = 0; i < 4; i++) if (now[i] > idle[i] * (before >> i & 1 ? 1.3f : 1.45f)) h |= 1 << i;
    return h;
  }
};

// Collects the pads until all are released.
struct Selector {
  static constexpr uint32_t RELEASED = 80, GIVE_UP = 10000; // ms
  enum State { WAIT, DONE, STUCK }; // STUCK: held too long, so probably a wrong reading
  uint8_t pads;
  uint32_t start, lastHeld;
  Selector(uint8_t held, uint32_t now) : pads(held), start(now), lastHeld(now) {}
  State update(uint8_t held, uint32_t now) {
    pads |= held;
    if (held) lastHeld = now;
    if (now - lastHeld >= RELEASED) return DONE;
    return now - start >= GIVE_UP ? STUCK : WAIT;
  }
  uint8_t lights(uint32_t now) const { // chosen pads blink; all four flicker if nothing is there
    uint32_t t = now - start;
    return choiceFor(pads) >= 0 ? (t / 160 & 1 ? 0 : pads) : (t / 50 & 1 ? 0 : 15);
  }
};
