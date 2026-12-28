// Renders previews with the code that runs on Pluto. Usage: orbita_wav OUTFOLDER
#include "util.h"
#include "../src/orbita/orbita.h"
using namespace orbita;
struct Ev { float t; int n; float len; int v; };
int main(int, char **a) {
  setenv("WAV", a[1], 1); static Memory mem;
  int c[4][4] = {{48, 55, 64, 71}, {45, 57, 60, 67}, {41, 53, 60, 69}, {43, 55, 59, 62}};
  std::vector<Ev> chords, legato, fast, tune;
  for (int k = 0; k < 4; k++) for (int h = 0; h < 4; h++) { chords.push_back({k * 4.f, c[k][h], 4.02f, 95}); tune.push_back({0.2f, c[0][h] - (h == 3 ? 4 : 0), 17, 90}); }
  int l[8] = {57, 64, 62, 69, 67, 60, 65, 52}; for (int k = 0; k < 8; k++) legato.push_back({k * 1.5f, l[k], 1.52f, 100});
  int r[8] = {45, 52, 57, 60, 64, 60, 57, 52}; for (int k = 0; k < 48; k++) fast.push_back({k * .2f, r[k % 8] + (k / 16 == 1 ? -2 : 0), .16f, k % 4 ? 80 : 115});
  std::vector<Ev> cloud = {{0.2f, 45, 3, 100}, {0.2f, 52, 3, 100}, {0.2f, 60, 3, 100}, {10, 50, 4, 100}, {10, 57, 4, 100}, {10, 65, 4, 100}}, hold = {{0.2f, 45, 15, 100}, {0.2f, 52, 15, 90}, {0.2f, 60, 15, 90}, {0.2f, 64, 15, 90}}, one = {{0.2f, 33, 9.6f, 110}};
  auto render = [&](const char *name, std::vector<Ev> &song, float secs, auto set, auto during) {
    memset(&mem, 0, sizeof mem); auto *in = new Instrument(&mem); auto &p = in->play; set(p, *in); Audio out; float L[128], R[128], step = 128 / SR, ph[5] = {}; static const float RATIO[5] = {1, 1 / 3.16f, 1 / 3.89f, 1 / 5.04f, 1 / 5.98f};
    for (int k = 0; k * step < secs; k++) { float t = k * step; for (int i = 0; i < 5; i++) { ph[i] += step * 0.9f * RATIO[i]; p.moon[i] = .5f + .5f * sinf(TAU_F * ph[i]); }
      for (auto &e : song) if (e.t + e.len >= t && e.t + e.len < t + step) in->keys.off(e.n);
      for (auto &e : song) if (e.t >= t && e.t < t + step) in->keys.on(e.n, e.v);
      during(p, t); in->render(L, R, 128); out.l.insert(out.l.end(), L, L + 128); out.r.insert(out.r.end(), R, R + 128); }
    auto s = measure(out.l), q = measure(out.r); printf("%-30s peak %.2f rms %.3f %.3f %s\n", name, s.peak, s.rms, q.rms, s.finite && q.finite ? "" : "BROKEN"); wav(name, out); delete in; };
  auto still = [](Play &, float) {}; auto ramp = [](float t, float a, float z) { return clamp((t - a) / (z - a), 0, 1); };
  render("01-chords-fly", chords, 19, [](Play &p, Instrument &) { p.pull = .84f; p.orbit = .35f; p.light = .5f; }, still);
  render("02-one-note-flies", legato, 14, [](Play &p, Instrument &) { p.pull = .74f; p.light = .6f; p.orbit = .3f; }, still);
  render("03-pull-instant-to-slow", chords, 19, [](Play &p, Instrument &) { p.light = .6f; }, [&](Play &p, float t) { p.pull = t < 4 ? 0 : t < 8 ? .6f : t < 12 ? .8f : 1; });
  render("04-cloud-then-gathers", cloud, 17, [](Play &p, Instrument &) { p.pull = .75f; p.cloud = .75f; p.escape = .6f; p.memory = 0; p.light = .6f; p.intensity = .6f; p.time = .7f; }, still);
  render("05-orbits-still-to-wild", hold, 17, [](Play &p, Instrument &) { p.pull = .3f; p.light = .6f; p.intensity = .2f; }, [&](Play &p, float t) { p.orbit = ramp(t, 2, 14); });
  render("06-round-elliptic-chaotic", hold, 17, [](Play &p, Instrument &) { p.orbit = .62f; p.light = .6f; }, [](Play &p, float t) { p.path = t < 5 ? ROUND : t < 10 ? ELLIPTIC : CHAOTIC; });
  render("07-tuning-piano-pure-bells", tune, 18, [](Play &p, Instrument &) { p.orbit = .05f; p.light = .6f; p.intensity = .15f; }, [&](Play &p, float t) { p.tuning = t < 5 ? 0 : t < 10 ? .5f : .5f + .5f * ramp(t, 10, 15); });
  render("08-tides", hold, 17, [](Play &p, Instrument &) { p.orbit = .3f; p.light = .75f; }, [&](Play &p, float t) { p.tides = ramp(t, 2, 13); });
  render("09-memory-ghosts", cloud, 20, [](Play &p, Instrument &i) { p.memory = 1; p.cloud = .85f; p.escape = .4f; p.pull = .6f; for (int n : {57, 60, 64, 69}) i.habit.weight[n - Habit::FIRST] = .9f; }, still);
  render("10-fast-notes", fast, 11, [](Play &p, Instrument &) { p.pull = .12f; p.swell = 0; p.escape = 0; p.cloud = .3f; p.light = .7f; p.orbit = .25f; }, still);
  render("11a-pad-1-big-bang", hold, 16, [](Play &p, Instrument &) { p.pull = .7f; p.light = .6f; }, [](Play &p, float t) { p.bang = (t > 3 && t < 6) || (t > 10 && t < 10.4f); });
  render("11b-pad-2-black-hole", hold, 16, [](Play &p, Instrument &) { p.pull = .7f; p.light = .7f; }, [](Play &p, float t) { p.hole = t > 4 && t < 9; });
  render("11c-pad-3-weightless", chords, 19, [](Play &p, Instrument &) { p.pull = .8f; p.light = .6f; }, [](Play &p, float t) { p.weightless = t > 4.3f && t < 8.5f; });
  render("11d-pad-4-slow-time", chords, 19, [](Play &p, Instrument &) { p.pull = .7f; p.light = .6f; p.orbit = .5f; }, [](Play &p, float t) { p.slow = t > 7.9f && t < 12.5f; });
  render("12-matter-8-to-144", one, 11, [](Play &p, Instrument &) { p.light = .9f; p.orbit = .4f; }, [&](Play &p, float t) { p.matter = ramp(t, 1, 8); });
}
