// Moons as smooth LFOs through ordinary cables, for the firmwares that use them. Include after pluto.h.
// Start it with scanTimer.begin(scanTick, 31.25f) at the end of setup(); it then replaces scanInputs().
#pragma once
#include "pluto.h"
#include "lfo.h"

// 32000 ticks per second, one jack per tick: 4000 complete frames per second. Each frame sends one new
// bit of every moon, and reads what arrives at the jacks. Runs above the audio interrupt, so it stays even.
static MoonLfos moons;
static Streams streams;
static CableFinder finder;
static IntervalTimer scanTimer;
static volatile uint32_t panelBits = 0, scanMax = 0, frames = 0;

static void scanTick() {
  static uint8_t c = 0, sent = 0, read = 0, held = 0, skip = 0;
  static uint32_t f = 0;
  static bool detect = false;
  bool slow = false; // a knob reading outlasts the tick, so the next jack is read before the mux settles
  uint32_t t0 = ARM_DWT_CYCCNT;
  if (!digitalReadFast(JACKS)) read |= 1 << c; // selected during the previous tick; the input is inverted
  // one knob pair every 4th frame, and the volume wheel now and then
  if ((f & 3) == 1 && c == (f >> 2 & 7)) {
    acceptKnob(c, analogRead(KNOB_A), false);
    acceptKnob(c + 8, analogRead(KNOB_B), false);
    slow = true;
  } else if ((f & 255) == 2 && c == 0) {
    volume = volume + 0.2f * (analogRead(VOLUME) / 1023.0f - volume);
    slow = true;
  }
  c = (c + 1) & 7;
  if (c == 0) {
    if (detect) { // the moons were silent: only the detect signal or an outside gate can read high
      for (int j = 0; j < 8; j++) {
        bool plug = !((read >> j & 1) && !(held >> j & 1)) && j != J_SHUFFLE && j != J_DIR2;
        if (plug == (patched >> j & 1)) plugCount[j] = 0;
        else if (++plugCount[j] >= 4) { patched ^= 1 << j; plugCount[j] = 0; }
      }
      digitalWriteFast(DETECT, LOW);
    } else {
      read = (read & ~skip) | (gates & skip);
      finder.frame(sent, read, skip);
      gates = read;
      held = read; // last ordinary reading
      for (int j = 0; j < 8; j++) if (finder.source[j] >= 0) held &= ~(1 << j); // a moon is not an outside gate
    }
    read = skip = 0;
    f++;
    frames = f;
    detect = f % 64 == 0;
    if (detect) digitalWriteFast(DETECT, HIGH);
    else sent = streams.next(moons.value);
    uint32_t bits = panelBits;
    for (int i = 0; i < 5; i++)
      if (sent >> i & 1) bits |= 1u << MOON_LED[i] | (detect ? 0 : 1u << (16 + i));
    shift24(bits);
  }
  if (slow) skip |= 1 << c;
  for (int k = 0; k < 3; k++) digitalWriteFast(MUX_SEL[k], (c >> k) & 1);
  uint32_t t = ARM_DWT_CYCCNT - t0;
  if (t > scanMax) scanMax = t;
}

static ModInput mods[8]; // what arrives at the input jacks, 0..1
static void readMods(float dt) { for (int j = 0; j < 8; j++) mods[j].tick(dt, finder.source[j], moons.value, gates >> j & 1); }
