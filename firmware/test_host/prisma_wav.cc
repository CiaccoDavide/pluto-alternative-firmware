// Renders previews with the code that runs on Pluto. Usage: prisma_wav OUTFOLDER
#include "util.h"
#include "../src/prisma/prisma.h"
using namespace prisma;
struct Ev { float t; int n; float len; int v; };
int main(int, char **a) {
  setenv("WAV", a[1], 1); static Memory mem; build(mem);
  std::vector<Ev> chords, lead, bass, one, slow;
  int c[4][4] = {{53, 60, 65, 68}, {49, 56, 61, 65}, {56, 60, 63, 68}, {51, 58, 63, 67}}; for (int k = 0; k < 4; k++) for (int h = 0; h < 4; h++) chords.push_back({k * 2.4f, c[k][h], 2.2f, 100});
  int l[16] = {65, 0, 68, 72, 0, 70, 68, 0, 63, 0, 67, 70, 0, 68, 67, 63}; for (int b = 0; b < 3; b++) for (int k = 0; k < 16; k++) if (l[k]) lead.push_back({b * 3.2f + k * .2f, l[k], .17f, k % 4 ? 80 : 120});
  int m[8] = {41, 41, 37, 37, 44, 44, 39, 39}; for (int k = 0; k < 8; k++) bass.push_back({k * 1.2f, m[k], 1.0f, 100});
  int o[4] = {53, 49, 56, 51}; for (int k = 0; k < 4; k++) one.push_back({k * 3.f, o[k], 2.8f, 105});
  slow.push_back({0, 41, 19, 90}); slow.push_back({0, 56, 19, 90}); slow.push_back({0, 63, 19, 90});
  auto render = [&](const char *name, std::vector<Ev> &song, float secs, auto set, auto during) {
    memset(mem.delay, 0, sizeof mem.delay); auto *in = new Instrument(&mem); auto &p = in->play; p.intensity = .25f; p.time = .7f; p.prism = 0; set(p); Audio out; float L[128], R[128], step = 128 / SR; const float RATE[5] = {.31f, .23f, .17f, .41f, 2.f};
    for (int b = 0; b * step < secs; b++) { float t = b * step; for (int i = 0; i < 5; i++) p.moon[i] = .5f + .5f * sinf(TAU_F * RATE[i] * t + i); for (auto &e : song) { if (e.t >= t && e.t < t + step) in->keys.on(e.n, e.v); if (e.t + e.len >= t && e.t + e.len < t + step) in->keys.off(e.n); } during(p, t); in->render(L, R, 128); out.l.insert(out.l.end(), L, L + 128); out.r.insert(out.r.end(), R, R + 128); }
    auto s = measure(out.l), q = measure(out.r); printf("%-28s peak %.2f rms %.3f %.3f %s\n", name, s.peak, s.rms, q.rms, s.finite && q.finite ? "" : "BROKEN"); wav(name, out); delete in; };
  auto still = [](Play &, float) {}; auto ramp = [](float t, float a, float z) { return clamp((t - a) / (z - a), 0, 1); };
  render("01-supersaw-chords", chords, 12, [](Play &p) { p.bloom = .32f; p.mix = .75f; p.cutoff = .85f; }, still);
  render("02-detune-knob", bass, 12, [](Play &p) { p.mix = .8f; p.cutoff = .75f; }, [&](Play &p, float t) { p.bloom = .5f * ramp(t, .5f, 9); });
  render("03-one-key-blooms", one, 15, [](Play &p) { p.mix = .9f; p.cutoff = .75f; p.release = .6f; }, [&](Play &p, float t) { int k = (int)(t / 3); float u = t - 3 * k; const int C[5] = {5, 4, 4, 6, 6}; p.chord = C[k > 4 ? 4 : k]; p.bloom = t > 12 ? 1 : .25f + .75f * ramp(u, .4f, 1.6f); });
  render("04-prism-moons-morph", slow, 22, [](Play &p) { p.prism = .8f; p.wave = .5f; p.bloom = .25f; p.mix = .8f; p.attack = .55f; p.release = .7f; p.row = 1; p.cutoff = .8f; p.intensity = .4f; }, still);
  render("05-row-1-analog", lead, 11, [](Play &p) { p.bloom = .2f; p.cutoff = .75f; p.release = .3f; }, [&](Play &p, float t) { p.wave = ramp(t, 1, 9); });
  render("06-row-2-voices-and-glass", lead, 11, [](Play &p) { p.row = 1; p.bloom = .2f; p.cutoff = .8f; p.release = .3f; }, [&](Play &p, float t) { p.wave = ramp(t, 1, 9); });
  render("07-row-3-digital", lead, 11, [](Play &p) { p.row = 2; p.bloom = .2f; p.cutoff = .75f; p.release = .3f; }, [&](Play &p, float t) { p.wave = ramp(t, 1, 9); });
  render("08-folding", bass, 11, [](Play &p) { p.bloom = .15f; p.wave = .9f; p.cutoff = .75f; }, [&](Play &p, float t) { p.fold = ramp(t, 1, 5) - .8f * ramp(t, 6, 9.5f); });
  render("09-sync-sweep", bass, 11, [](Play &p) { p.bloom = .12f; p.cutoff = .85f; }, [&](Play &p, float t) { p.sync = .5f - .5f * cosf(t * 1.3f); });
  render("10a-pad-1-full-bloom", one, 15, [](Play &p) { p.bloom = .25f; p.mix = .85f; p.chord = 5; p.cutoff = .75f; p.release = .6f; }, [](Play &p, float t) { p.open = (t > 1.2f && t < 3) || (t > 7 && t < 10.5f); });
  render("10b-pad-2-riser", chords, 14, [](Play &p) { p.bloom = .2f; p.cutoff = .5f; p.resonance = .4f; }, [](Play &p, float t) { p.rise = t > .2f && t < 9.55f; });
  render("10c-pad-3-gate", chords, 12, [](Play &p) { p.bloom = .32f; p.mix = .75f; p.cutoff = .8f; }, [](Play &p, float t) { p.moon[4] = fmodf(t * 5, 1) < .5f; p.gate = t > 2.4f && t < 9.6f; });
  render("10d-pad-4-freeze-waves", slow, 21, [](Play &p) { p.prism = 1; p.wave = .5f; p.bloom = .2f; p.row = 2; p.cutoff = .7f; p.attack = .4f; }, [](Play &p, float t) { p.freeze = t > 7 && t < 14; });
}
