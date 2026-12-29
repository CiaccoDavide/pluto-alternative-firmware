#include "util.h"
#include "clock.h"
#include "dsp.h"
using namespace midi;
static Rng rng;
struct Bench { // the control loop: about 1.4 passes a millisecond, reading what has arrived
  Follower f; Stepper s; double now = 0; std::vector<double> steps; float speed = 1;
  void loop(double dt) { now += dt; f.tick(dt); }
  void step() { if (f.following() && !f.halted && s.tick(f.grid(speed))) steps.push_back(now); }
};
// Plays pulses at a tempo, each late by up to `jitter`.
static void play(Bench &b, float bpm, double seconds, double jitter, int port = 1, bool first = false) {
  double end = b.now + seconds, at = b.now + (first ? 0 : 2.5 / bpm), late = jitter * rng.uni();
  while (b.now < end) { b.loop(0.0005 + 0.0004 * rng.uni()); while (b.now >= at + late) { b.f.pulse(port); at += 2.5 / bpm; late = jitter * rng.uni(); } b.step(); }
}
int main() {
  for (float bpm : {30.f, 60.f, 120.f, 174.f, 300.f}) for (double j : {0., .001, .005}) for (float speed : {.125f, 1.f, 1.5f, 4.f}) {
    Bench b; b.speed = speed; b.f.start(1); play(b, bpm, 600, j, 1, true);
    double want = 600 * bpm / 15 * speed, period = 15 / bpm / speed; CHECK(fabs(b.steps.size() - want) <= 2, "%.0f bpm jitter %.0f ms speed %.2f: %zu steps, want %.0f", bpm, j * 1000, speed, b.steps.size(), want);
    double worst = 0, sum = 0; int n = 0; for (size_t i = 0; i < b.steps.size(); i++) { double off = b.steps[i] - b.steps[0] - i * period; if (i * period < 5) continue; sum += off; n++; } double mean = n ? sum / n : 0;
    for (size_t i = 0; i < b.steps.size(); i++) if (i * period >= 5) worst = std::max(worst, fabs(b.steps[i] - b.steps[0] - i * period - mean));
    CHECK(worst < .0015 + .6 * j, "%.0f bpm jitter %.0f ms speed %.2f: a step is %.2f ms off", bpm, j * 1000, speed, worst * 1000); CHECK(mean < .0015 + j && mean > -.0015 - j, "late %.2f ms", mean * 1000); }
  for (float to : {30.f, 60.f, 119.f, 135.f, 240.f, 300.f}) for (double j : {0., .003}) { Bench b; play(b, 120, 10, j); double from = b.now; size_t k = b.steps.size(); play(b, to, 10, j); double beat = 60 / to, last = 0; for (size_t i = k + 1; i < b.steps.size(); i++) if (fabs(b.steps[i] - b.steps[i - 1] - 15 / to) > .003 + 1.5 * j) last = b.steps[i] - from; CHECK(last < 8 * beat, "120 to %.0f bpm settles after %.2f s", to, last); CHECK(fabsf(b.f.bpm() - to) < .02f * to, "tempo %.1f want %.0f", b.f.bpm(), to); }
  { Bench b; play(b, 120, 3, 0); CHECK(b.f.following() && b.steps.size() > 20, "clock without Start runs"); uint32_t e = b.f.epoch; b.f.stop(1); size_t k = b.steps.size(); play(b, 120, 3, 0); CHECK(b.steps.size() == k && b.f.halted, "Stop, while the clock goes on"); b.f.start(1); double t = b.now; play(b, 120, 1, 0); CHECK(b.f.epoch == e + 1 && b.steps.size() >= k + 8 && b.steps[k] - t < .023, "Start: first step after %.3f s", b.steps[k] - t);
    double at = b.f.pos; b.f.stop(1); play(b, 120, 1, 0); CHECK(b.f.pos == at, "holds"); b.f.go(1); play(b, 120, 1, 0); CHECK(b.f.epoch == e + 1 && fabs(b.f.pos - at - 48) < 2.5, "Continue goes on: %.1f", b.f.pos - at); }
  { Bench b; play(b, 120, 3, 0); for (int i = 0; i < 600; i++) b.loop(.001); CHECK(b.f.following(), "0.6 s is only a hiccup"); for (int i = 0; i < 200; i++) b.loop(.001); CHECK(!b.f.following() && !b.f.halted, "clock lost: Pluto's own tempo"); play(b, 120, 3, 0); b.f.stop(1); for (int i = 0; i < 5000; i++) b.loop(.001); CHECK(!b.f.following() && b.f.halted, "stays silent after Stop"); size_t k = b.steps.size(); play(b, 120, 2, 0); CHECK(b.f.halted && b.steps.size() == k, "also when a clock returns"); b.f.release(); play(b, 120, 1, 0); CHECK(!b.f.halted && b.steps.size() > k, "until CLOCK is turned"); }
  for (float bpm : {40.f, 125.f, 240.f}) for (int held : {5, 12, 22}) { // pulses held back at the start, and once more later, then sent in a burst
    Bench b; double gap = 2.5 / bpm; if (held * gap > .45) continue; b.f.start(1); for (int i = 0; i < held; i++) b.f.pulse(1); play(b, bpm, 3, 0); size_t early = 0; for (double s : b.steps) early += s < 1.5; CHECK(early <= (1.5 + held * gap) * bpm / 15 + 2, "%.0f bpm, burst of %d: %zu steps in 1.5 s", bpm, held, early); CHECK(fabsf(b.f.bpm() - bpm) < .03f * bpm, "burst: %.1f bpm want %.0f", b.f.bpm(), bpm);
    double from = b.now; size_t k = b.steps.size(); while (b.now < from + held * gap) { b.loop(.0007); b.step(); } for (int i = 0; i < held; i++) { b.f.pulse(1); b.step(); } play(b, bpm, 3, 0); double want = (b.now - from) * bpm / 15; CHECK(b.steps.size() - k <= want + 1.5, "%.0f bpm, gap of %d: %zu steps, want %.1f", bpm, held, b.steps.size() - k, want); CHECK(fabsf(b.f.bpm() - bpm) < .03f * bpm, "after a gap: %.1f bpm", b.f.bpm()); CHECK(fabs(b.f.pos - (b.now * bpm / 2.5 + held)) < 3, "no pulse is lost: %.1f want %.1f", b.f.pos, b.now * bpm / 2.5 + held); }
  for (float bpm : {60.f, 120.f, 174.f}) { // half a second without pulses, then all of them at once: no restart, and back in place
    Bench b; b.f.start(1); play(b, bpm, 4, 0); uint32_t epoch = b.f.epoch; double from = b.now, gap = 2.5 / bpm; int held = ceil(.511 / gap); while (b.now < from + held * gap) { b.loop(.0007); b.step(); }
    for (int i = 0; i < held; i++) { b.f.pulse(1); b.step(); } play(b, bpm, 3, 0); CHECK(b.f.epoch == epoch && b.f.source == 1, "%.0f bpm: restarted after half a second", bpm); CHECK(fabs(b.f.pos - b.now / gap) < 2.5, "%.0f bpm: at %.1f, want %.1f", bpm, b.f.pos, b.now / gap); }
  for (int k = 0; k <= 20; k++) for (bool go : {false, true}) { // Stop, then Start or Continue: at any pause, even if the old clock times out just before the first pulse
    Bench b; b.f.start(1); play(b, 120, 2, 0); b.f.stop(1); double from = b.now, pause = k * .05; while (b.now < from + pause) { b.loop(.0007); b.step(); }
    if (go) b.f.go(1); else b.f.start(1); from = b.now; while (b.now < from + .1) { b.loop(.0007); b.step(); }
    size_t before = b.steps.size(); play(b, 120, 2, 0); CHECK(!b.f.halted && b.steps.size() - before >= 15, "%s after %.2f s: %zu steps", go ? "Continue" : "Start", pause, b.steps.size() - before); }
  { Bench b; play(b, 120, 2, 0); b.f.stop(1); b.f.song(1, 32); b.f.go(1); play(b, 120, .03, 0); CHECK(fabs(b.f.pos - 192) < 2, "song position %.1f", b.f.pos); }
  { Bench b; b.f.stop(1); b.f.start(0); for (int i = 0; i < 900; i++) b.loop(.001); CHECK(!b.f.halted && !b.f.following(), "Start and Stop without a clock do nothing"); }
  for (float bpm : {40.f, 120.f, 300.f}) for (double delay : {.0004, .0015}) { Bench b; double at = 0; std::vector<double> back; size_t got = 0; for (int i = 0; i < 200000; i++) { b.loop(.0005); while (got < back.size() && back[got] <= b.now) { b.f.pulse(0); got++; } if (b.now >= at) { at += 2.5 / bpm; b.f.sent(0); back.push_back(b.now + delay * (1 + rng.uni())); } } CHECK(!b.f.following() && got > 100, "own clock at %.0f bpm came back and was followed", bpm);
    double mine = at, his = b.now; int k = 0; while (!b.f.following() && k < 200) { b.loop(.0005); if (b.now >= mine) { mine += 2.5 / bpm; b.f.sent(0); } if (b.now >= his) { his += 2.5 / 133; b.f.pulse(0); k++; } } CHECK(k < 30, "a real clock takes over after %d pulses", k); }
  { Bench b; play(b, 120, 2, 0, 0); float r = b.f.rate; for (int i = 0; i < 1000; i++) { b.loop(.001); if (i % 20 == 0) b.f.pulse(0); if (i % 7 == 0) b.f.pulse(1); } CHECK(b.f.source == 0 && b.f.rate < r * 1.3f, "two clocks: the first one leads"); b.f.stop(1); CHECK(!b.f.halted, "the other one cannot stop it"); }
  { Follower f; double before = 0; for (int i = 0; i < 2000000; i++) { double e = f.epoch; before = f.pos; f.tick(.0005); switch (rng.next() % 60) { case 0: case 1: case 2: f.pulse(rng.next() % 2); break; case 3: if (rng.next() % 50 == 0) f.start(rng.next() % 2); break; case 4: if (rng.next() % 50 == 0) f.stop(rng.next() % 2); break; case 5: if (rng.next() % 50 == 0) f.go(rng.next() % 2); break; case 6: if (rng.next() % 90 == 0) f.release(); } CHECK(std::isfinite(f.pos) && std::isfinite(f.rate) && f.rate >= 0 && f.rate <= 2000 && (f.pos >= before || f.epoch != e), "chaos: pos %.2f rate %.2f", f.pos, f.rate); if (fails) break; } }
  for (float hz : {.25f, 2.f, 8.f, 20.f, 64.f}) { ClockOut c; double p = 0; int n = 0, most = 0; for (int i = 0; i < 120000; i++) { p += hz * .0005; int k = c.tick(p, hz); n += k; most = std::max(most, k); } float bpm = n / 24.f; CHECK(bpm > 38 && bpm < 302 && most == 1, "sends %.1f bpm", bpm); float k = log2f(bpm / (hz * 15)); CHECK(fabsf(k - roundf(k)) < .03f, "%.2f Hz sends %.1f bpm", hz, bpm); }
  CHECK(snapTime(.4f, 0, 9) == .4f && snapTime(.27f, .125f, 9) == .25f && snapTime(.01f, .125f, 9) == .01f && snapTime(5, .5f, 1.2f) == 1, "echo times");
  return finish();
}
