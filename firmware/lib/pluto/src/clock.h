// Follows a MIDI clock (24 pulses per quarter note), and makes one. No Arduino dependency.
#pragma once
#include <math.h>
#include <stdint.h>

namespace midi {
// Where the music is. `at` counts steps or cycles since the start and never goes back, except when `epoch` changes.
struct Grid {
  bool on = false, halted = false; // on: an outside clock leads
  double at = 0;
  float hz = 0;
  uint32_t epoch = 0;
  float scale = 1; // steps per 16th note
};

// Turns unevenly arriving pulses into a steady position. Ports: 0 the jack, 1 USB. The first one that sends leads.
struct Follower {
  static constexpr double LOST = 0.75, ECHO = 0.004; // seconds. Macs were seen to hold a clock back for 0.51 s: that is not the end of it
  static constexpr float FASTEST = 170;             // pulses per second, about 400 bpm
  double t = 0, pos = 0;  // pos: pulses since the start, smoothed
  float rate = 0;         // pulses per second
  int source = -1;        // port that leads
  bool halted = false;    // after Stop
  uint32_t epoch = 0;     // counts starts

  bool following() const { return source >= 0; }
  float bpm() const { return rate * 2.5f; }
  Grid grid(float scale) const { return {following(), halted, pos * scale / 6, rate * scale / 6, epoch, scale}; } // scale: steps per 16th note

  void tick(double dt) {
    t += dt;
    if (source < 0) return;
    if (t - last[source] > LOST) { source = -1; return; } // a Start that has just arrived still counts
    if (halted || !known) return;
    est = fmin(est + rate * dt, fmax(est, n + 1.75)); // the next pulse is late: wait for it
    pos = fmax(pos, est);
  }
  void pulse(int port) {
    double since = t - last[port];
    last[port] = t;
    if (source >= 0 && port != source) return;
    double two = since + before; // the last two gaps
    before = since;
    if (source < 0) {
      if (since > LOST || seen[port] == 12) seen[port] = foreign[port] = 0;
      seen[port]++;
      if (t - sentAt[port] > ECHO) foreign[port]++; // our own clock may come back through a cable
      if (foreign[port] < 2 && !(pending && pendingPort == port)) return;
      source = port;
      known = 0;
      wobble = 0;
      if (!halted) pending = true; // no Start: the music starts here
    }
    if (pending && pendingPort != port) pendingPort = port;
    if (pending || resume) {
      if (pending) { n = est = pos = 0; epoch++; }
      else { n = floor(n) + 1; est = n; pos = fmax(pos, est); }
      pending = resume = halted = false;
      if (!known) { known = 1; first = t; }
      return;
    }
    if (!known) { known = 1; first = t; if (!halted) n += 1; return; }
    if (halted) { if (since > 1 / FASTEST) rate += 0.1f * ((float)(1 / since) - rate); return; }
    n += 1;
    if (known < 7) { // measure first
      rate = fmin(known / fmax(t - first, 0.001), FASTEST);
      known++;
      est = n;
    } else {
      double err = n - est;
      wobble += 0.15 * (err - wobble);
      if (fabs(err) > 4) { est = n; rate = fmin(2 / fmax(two, 0.001), FASTEST); wobble = 0; }
      else {
        bool jump = fabs(wobble) > 0.5; // not just uneven: another tempo
        est += (jump ? 0.35 : 0.1) * err;
        rate = fmin(rate + (jump ? 0.07 : 0.0053) * err * rate, FASTEST);
      }
    }
    // Computers sometimes hold pulses back and then send them all at once. That is not a tempo: the next even gaps correct it.
    if (rate * two > 3.2) { rate = 2 / two; est = n; wobble = 0; }
    pos = fmax(pos, est);
  }
  bool start(int port) { // false: our own, or not from the one that leads
    if (t - startedAt[port] < 0.05 || !mayLead(port)) return false;
    pending = true;
    resume = false;
    pendingPort = port;
    return true;
  }
  void go(int port) { if (mayLead(port) && halted) { resume = true; pendingPort = port; } } // Continue
  void stop(int port) { if (source == port) { halted = true; pending = resume = false; } }
  void song(int port, int sixteenth) { if (mayLead(port) && halted) { n = est = pos = sixteenth * 6.0 - 1; if (n < 0) n = est = pos = -1; epoch++; } } // the next pulse lands on it
  void release() { if (halted) { halted = false; pending = source >= 0; } } // the user turned CLOCK
  void sent(int port) { sentAt[port] = t; }
  void sentStart(int port) { startedAt[port] = t; }

private:
  double last[2] = {-9, -9}, sentAt[2] = {-9, -9}, startedAt[2] = {-9, -9};
  double n = 0, est = 0, first = 0, wobble = 0, before = 0;
  int seen[2] = {}, foreign[2] = {}, known = 0, pendingPort = 0;
  bool pending = false, resume = false;
  bool mayLead(int port) const { return source < 0 || source == port; }
};

// Finds the moments at which a new step begins.
struct Stepper {
  double last = -1;
  uint32_t epoch = 0;
  float scale = 0;
  bool tick(const Grid &g) {
    double now = floor(g.at);
    if (g.epoch != epoch) { epoch = g.epoch; scale = g.scale; last = now; return true; }
    if (g.scale != scale) { scale = g.scale; last = now; return false; }
    if (now <= last) return false;
    last = now;
    return true;
  }
};

// CLOCK while following: how many steps fit into a 16th note.
constexpr int SPEEDS = 7;
constexpr float SPEED[SPEEDS] = {0.125f, 0.25f, 0.5f, 1, 1.5f, 2, 4};
// Moons as LFOs: bars per cycle.
constexpr int CYCLES = 9;
constexpr float CYCLE[CYCLES] = {16, 8, 4, 2, 1, 0.5f, 0.25f, 0.125f, 0.0625f};

// Pulses to send for our own tempo. Kept between 40 and 300 bpm by halving or doubling: other gear cannot follow more.
struct ClockOut {
  double last = 0;
  float fold = 1;
  int tick(double sixteenths, float hz) {
    float bpm = hz * 15, f = fold;
    if (bpm * f > 310 || bpm * f < 38) {
      f = 1;
      while (bpm * f > 300) f /= 2;
      while (bpm * f < 40 && f < 64) f *= 2;
    }
    double now = floor(sixteenths * 6 * f);
    if (f != fold || now < last || now > last + 6) { fold = f; last = now; return 0; }
    int k = (int)(now - last);
    last = now;
    return k;
  }
};

// The note value closest to a time, for echoes. sixteenth: its length in seconds, 0 = no clock. Very short times stay as they are.
inline float snapTime(float seconds, float sixteenth, float longest) {
  static const float NOTE[] = {0.5f, 1, 4 / 3.0f, 1.5f, 2, 8 / 3.0f, 3, 4, 6, 8, 12, 16, 24, 32};
  if (sixteenth <= 0 || seconds < 0.35f * sixteenth) return seconds;
  float best = seconds, off = 1e9f;
  for (float k : NOTE) {
    float s = k * sixteenth, d = fabsf(logf(s / seconds));
    if (s <= longest && d < off) { off = d; best = s; }
  }
  return best;
}
} // namespace midi
