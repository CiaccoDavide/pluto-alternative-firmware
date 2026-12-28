// Renders previews with the code that runs on Pluto. Usage: kometa_wav OUTFOLDER
#include "util.h"
#include "../src/kometa/kometa.h"
#include "../src/drone/drone.h"
using namespace kometa;
struct Ev { float t; int n; float len; int v; };
int main(int, char **a) {
  setenv("WAV", a[1], 1); printf("shared block: Drone %zu, Kometa %zu bytes\n", sizeof(Space::Memory), sizeof(Memory));
  std::vector<Ev> riff, low, duo, one = {{0, 36, 15.5f, 100}};
  int r[16] = {36, 0, 36, 48, 0, 39, 36, 0, 34, 0, 34, 46, 0, 41, 39, 34}; for (int b = 0; b < 4; b++) for (int k = 0; k < 16; k++) if (r[k]) riff.push_back({b * 2.4f + k * .15f, r[k], .11f, k % 4 ? 80 : 120});
  int m[8] = {36, 43, 41, 39, 34, 41, 46, 43}; for (int k = 0; k < 8; k++) low.push_back({k * 1.2f, m[k], 1.05f, 100});
  int d[4][2] = {{38, 45}, {36, 43}, {34, 46}, {33, 45}}; for (int k = 0; k < 4; k++) for (int h = 0; h < 2; h++) duo.push_back({k * 3.6f + h * .9f, d[k][h], 3.5f - h * .9f, 100});
  auto render = [&](const char *name, std::vector<Ev> &song, float secs, auto set, auto during) {
    static Memory mem; memset(&mem, 0, sizeof mem); auto *in = new Instrument(&mem); auto &p = in->play; p.intensity = .15f; set(p); Audio out; float L[128], R[128], step = 128 / SR;
    for (int b = 0; b * step < secs; b++) { float t = b * step; for (auto &e : song) { if (e.t >= t && e.t < t + step) in->keys.on(e.n, e.v); if (e.t + e.len >= t && e.t + e.len < t + step) in->keys.off(e.n); } during(p, t); in->render(L, R, 128); for (int i = 0; i < 128; i++) { out.l.push_back(L[i]); out.r.push_back(R[i]); } }
    auto s = measure(out.l), q = measure(out.r); printf("%-26s peak %.2f rms %.3f %.3f %s\n", name, s.peak, s.rms, q.rms, s.finite && q.finite ? "" : "BROKEN"); wav(name, out); delete in; };
  auto still = [](Play &, float) {}; auto ramp = [](float t, float a, float z) { return clamp((t - a) / (z - a), 0, 1); };
  render("01-bass-riff", riff, 11, [](Play &p) { p.cutoff = .35f; p.resonance = .55f; p.amount = .88f; p.decay = .4f; p.sustain = .2f; p.release = .15f; p.shape = .3f; p.detune = .6f; p.drive = .4f; }, still);
  render("02-filter-sweep-to-square", low, 11, [](Play &p) { p.shape = .3f; p.amount = .5f; p.sustain = .9f; p.detune = .57f; }, [&](Play &p, float t) { p.cutoff = .25f + .5f * ramp(t, 0, 5) - .35f * ramp(t, 6, 10); p.resonance = .4f + .6f * ramp(t, 3, 8); });
  render("03-shapes", low, 11, [](Play &p) { p.cutoff = .75f; p.sustain = .9f; p.amount = .5f; }, [&](Play &p, float t) { p.shape = ramp(t, .5f, 9.5f); });
  render("04-detune-and-intervals", low, 11, [](Play &p) { p.cutoff = .6f; p.sustain = .8f; p.shape = .3f; p.drive = .3f; }, [&](Play &p, float t) { p.detune = .5f + .5f * ramp(t, .5f, 9); });
  render("05-two-voices-bend", duo, 16, [](Play &p) { p.cutoff = .65f; p.attack = .5f; p.release = .6f; p.shape = .05f; p.sustain = .8f; p.intensity = .35f; p.time = .7f; }, [&](Play &p, float t) { p.cross = .75f * ramp(t, 2, 12); });
  render("06-looping-drone", one, 17, [](Play &p) { p.loop = true; p.attack = .45f; p.decay = .5f; p.sustain = .15f; p.cutoff = .35f; p.amount = .8f; p.resonance = .6f; p.shape = .55f; p.detune = .9f; p.cross = .3f; p.intensity = .45f; p.time = .75f; p.mode = ONE_EACH; p.release = .5f; }, still);
  render("07-delay-bends-itself", low, 20, [](Play &p) { p.cutoff = .5f; p.resonance = .4f; p.decay = .3f; p.sustain = .2f; p.shape = .3f; p.time = .55f; p.drive = .3f; }, [&](Play &p, float t) { p.intensity = .3f + .7f * ramp(t, 2, 9) - .75f * ramp(t, 16, 19); });
  std::vector<Ev> tune = {{0, 38, 1.7f, 100}, {1.8f, 45, 1.7f, 100}, {3.6f, 41, 1.7f, 100}, {5.4f, 36, 3.4f, 100}};
  render("08-band-pass-lead", low, 11, [](Play &p) { p.mode = BAND_PASS; p.octave = 12; p.cutoff = .5f; p.resonance = .45f; p.drive = .35f; p.shape = .45f; p.detune = .56f; p.sustain = .7f; p.attack = .2f; p.release = .35f; p.intensity = .3f; p.time = .75f; }, still);
  auto warm = [](Play &p) { p.cutoff = .5f; p.resonance = .3f; p.shape = .3f; p.sustain = .7f; p.drive = .25f; p.intensity = .2f; p.time = .7f; p.release = .35f; p.detune = .58f; };
  render("09a-pad-1-hold", tune, 13, warm, [](Play &p, float t) { p.hold = t > 6 && t < 11.5f; });
  render("09b-pad-2-scream", tune, 10, warm, [](Play &p, float t) { p.scream = t > 1.8f && t < 5.3f; });
  render("09c-pad-3-attack", duo, 15, warm, [](Play &p, float t) { p.attackEach = t > 5 && t < 10.5f; });
  render("09d-pad-4-octave-drop", tune, 10, warm, [](Play &p, float t) { p.drop = t > 6.6f; });
}
