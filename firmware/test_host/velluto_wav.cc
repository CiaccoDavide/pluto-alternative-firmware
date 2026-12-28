// Renders previews with the code that runs on Pluto. Usage: velluto_wav OUTFOLDER
#include "util.h"
#include "../src/velluto/velluto.h"
using namespace velluto;
struct Ev { float t; int n; float len; int v; };
int main(int, char **a) {
  setenv("WAV", a[1], 1); static Memory mem;
  std::vector<Ev> brass, pad, bass, lead, duo;
  int c[4][4] = {{48, 60, 64, 67}, {45, 60, 64, 69}, {41, 57, 60, 65}, {43, 59, 62, 67}}; for (int k = 0; k < 4; k++) for (int h = 0; h < 4; h++) { brass.push_back({k * 2.4f, c[k][h], 1.9f, 105}); pad.push_back({k * 4.f + h * .05f, c[k][h], 3.8f, 85}); }
  int b[16] = {33, 0, 33, 45, 0, 33, 40, 0, 31, 0, 31, 43, 0, 38, 36, 35}; for (int r = 0; r < 3; r++) for (int k = 0; k < 16; k++) if (b[k]) bass.push_back({r * 3.2f + k * .2f, b[k], .17f, k % 4 ? 85 : 120});
  int l[8] = {57, 60, 64, 62, 67, 64, 69, 65}; for (int k = 0; k < 8; k++) lead.push_back({k * 1.3f, l[k], 1.33f, 95});
  int d[4][2] = {{45, 52}, {43, 55}, {41, 57}, {43, 50}}; for (int k = 0; k < 4; k++) for (int h = 0; h < 2; h++) duo.push_back({k * 2.6f + h * .6f, d[k][h], 2.4f - h * .6f, 100});
  auto render = [&](const char *name, std::vector<Ev> &song, float secs, auto set, auto during) {
    memset(&mem, 0, sizeof mem); auto *in = new Instrument(&mem, 1979); auto &p = in->play; p.intensity = .3f; p.time = .4f; p.age = .3f; set(p); Audio out; float L[128], R[128], step = 128 / SR;
    for (int k = 0; k * step < secs; k++) { float t = k * step; for (auto &e : song) { if (e.t >= t && e.t < t + step) in->keys.on(e.n, e.v); if (e.t + e.len >= t && e.t + e.len < t + step) in->keys.off(e.n); } during(p, t); in->render(L, R, 128); out.l.insert(out.l.end(), L, L + 128); out.r.insert(out.r.end(), R, R + 128); }
    auto s = measure(out.l), q = measure(out.r); printf("%-28s peak %.2f rms %.3f %.3f %s\n", name, s.peak, s.rms, q.rms, s.finite && q.finite ? "" : "BROKEN"); wav(name, out); delete in; };
  auto still = [](Play &, float) {}; auto ramp = [](float t, float a, float z) { return clamp((t - a) / (z - a), 0, 1); };
  render("01-brass", brass, 12, [](Play &p) { p.cutoff = .3f; p.amount = .85f; p.attack = .42f; p.decay = .6f; p.sustain = .6f; p.release = .45f; p.wave = .3f; }, still);
  render("02-warm-pad-aftertouch", pad, 19, [](Play &p) { p.cutoff = .42f; p.amount = .6f; p.attack = .62f; p.release = .65f; p.wave = .6f; p.detune = .45f; p.intensity = .7f; p.time = .6f; }, [&](Play &p, float t) { p.pressure = t < 8 ? 0 : .9f * smooth(ramp(fmodf(t, 4), 1, 2.4f)) * (1 - ramp(fmodf(t, 4), 3, 3.8f)); });
  render("03-bass", bass, 10, [](Play &p) { p.cutoff = .22f; p.amount = .8f; p.resonance = .3f; p.attack = 0; p.decay = .35f; p.sustain = .2f; p.release = .15f; p.balance = .3f; p.intensity = 0; p.time = .15f; }, still);
  render("04-waves", lead, 12, [](Play &p) { p.cutoff = .7f; p.sustain = .9f; p.detune = .15f; }, [&](Play &p, float t) { p.wave = ramp(t, .5f, 10); });
  render("05-two-layers", pad, 18, [](Play &p) { p.cutoff = .5f; p.attack = .4f; p.release = .5f; }, [&](Play &p, float t) { p.balance = ramp(t, 2, 14); });
  render("06-age-new-to-50-years", pad, 18, [](Play &p) { p.cutoff = .55f; p.attack = .3f; p.release = .5f; p.detune = .2f; p.intensity = .15f; }, [&](Play &p, float t) { p.age = ramp(t, 3, 13); });
  render("07-ring-soft-bells", lead, 12, [](Play &p) { p.ring = SOFT_RING; p.cutoff = .6f; p.attack = 0; p.decay = .55f; p.sustain = .15f; p.release = .6f; p.time = .7f; }, still);
  render("08-ring-wild", duo, 12, [](Play &p) { p.ring = WILD_RING; p.cutoff = .6f; p.sustain = .8f; p.release = .5f; p.time = .6f; }, still);
  render("09a-pad-1-unison", bass, 10, [](Play &p) { p.cutoff = .35f; p.amount = .75f; p.decay = .4f; p.sustain = .4f; p.release = .2f; p.attack = 0; p.detune = .5f; }, [](Play &p, float t) { p.unison = t > 3.1f && t < 6.35f; });
  render("09b-pad-2-glide", lead, 12, [](Play &p) { p.mode = UNISON; p.cutoff = .55f; p.sustain = .9f; p.detune = .4f; }, [](Play &p, float t) { p.glide = t > 5; });
  render("09c-pad-3-fast-chorus", pad, 18, [](Play &p) { p.cutoff = .55f; p.attack = .3f; p.release = .5f; p.intensity = .9f; }, [](Play &p, float t) { p.fast = t > 5 && t < 12; });
  render("09d-pad-4-needs-service", pad, 18, [](Play &p) { p.cutoff = .55f; p.attack = .3f; p.release = .5f; p.age = 0; }, [](Play &p, float t) { p.service = t > 5 && t < 12; });
}
