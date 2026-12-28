// Renders previews with the code that runs on Pluto. Usage: marea_wav OUTFOLDER
#include "util.h"
#include "../src/marea/marea.h"
using namespace marea;
struct Ev { float t; int n; float len; int v; };
int main(int, char **a) {
  setenv("WAV", a[1], 1);
  std::vector<Ev> tune, slow, few, high;
  int m[16] = {50, 57, 62, 65, 64, 57, 60, 69, 46, 53, 58, 62, 65, 60, 57, 53}; for (int k = 0; k < 16; k++) tune.push_back({k * .55f + (k & 1) * .04f, m[k], .5f, 70 + (k * 37) % 50});
  int c[4][3] = {{50, 57, 65}, {46, 58, 62}, {53, 60, 69}, {48, 55, 64}}; for (int k = 0; k < 4; k++) for (int h = 0; h < 3; h++) slow.push_back({k * 4.f + h * .35f, c[k][h], 3.7f - h * .35f, 95});
  int f[6] = {62, 69, 65, 74, 72, 67}; for (int k = 0; k < 6; k++) few.push_back({k * 1.1f, f[k], .9f, 80 + (k * 29) % 40});
  int g[8] = {74, 81, 77, 86, 84, 79, 72, 69}; for (int k = 0; k < 8; k++) high.push_back({k * .8f, g[k], .7f, 70 + (k * 31) % 50});
  auto render = [&](const char *name, std::vector<Ev> &song, float secs, auto set, auto during) {
    static Memory mem; memset(&mem, 0, sizeof mem); auto *in = new Instrument(&mem); auto &p = in->play; set(p); Audio out; float L[128], R[128], step = 128 / SR;
    for (int b = 0; b * step < secs; b++) { float t = b * step; for (auto &e : song) { if (e.t >= t && e.t < t + step) in->keys.on(e.n, e.v); if (e.t + e.len >= t && e.t + e.len < t + step) in->keys.off(e.n); } during(p, t); in->render(L, R, 128); out.l.insert(out.l.end(), L, L + 128); out.r.insert(out.r.end(), R, R + 128); }
    auto s = measure(out.l), q = measure(out.r); printf("%-32s peak %.2f rms %.3f %.3f %s\n", name, s.peak, s.rms, q.rms, s.finite && q.finite ? "" : "BROKEN"); wav(name, out); delete in; };
  auto still = [](Play &, float) {}; auto ramp = [](float t, float a, float z) { return clamp((t - a) / (z - a), 0, 1); };
  render("01-struck-strings", tune, 16, [](Play &p) { p.structure = .15f; p.damping = .65f; }, still);
  render("02-bowed-strings", slow, 20, [](Play &p) { p.bow = 1; p.bright = .55f; p.damping = .6f; p.position = .2f; p.fading = .6f; }, still);
  render("03-glass-struck", high, 14, [](Play &p) { p.body = GLASS; p.structure = .5f; p.damping = .7f; p.bright = .5f; }, still);
  render("04-glass-bowed", slow, 20, [](Play &p) { p.body = GLASS; p.bow = 1; p.structure = .2f; p.bright = .35f; p.fading = .7f; p.blur = .6f; }, still);
  render("05-metal", tune, 16, [](Play &p) { p.body = METAL; p.structure = .7f; p.damping = .7f; p.bright = .45f; }, still);
  render("06-strike-becomes-bow", slow, 18, [](Play &p) { p.damping = .6f; p.send = .4f; }, [&](Play &p, float t) { p.bow = ramp(t, 1, 14); });
  render("07-sympathetic-strings", few, 13, [](Play &p) { p.sympathy = .9f; p.tuning = 3; p.damping = .7f; p.send = .3f; p.bright = .5f; }, still);
  render("08-loop-drifts-apart", few, 40, [](Play &p) { p.fading = .95f; p.drift = .9f; p.blur = .5f; p.length = .9f; p.damping = .6f; p.send = 1; }, still);
  render("09-loop-half-speed", few, 24, [](Play &p) { p.fading = .85f; p.direction = HALF; p.length = .9f; p.send = 1; }, still);
  render("10a-pad-1-record", tune, 16, [](Play &p) { p.send = 0; p.damping = .5f; }, [](Play &p, float t) { p.record = t > 2.2f && t < 4.5f; });
  render("10b-pad-2-freeze", tune, 18, [](Play &p) { p.damping = .5f; }, [](Play &p, float t) { p.freeze = t > 4.4f && t < 14; });
  render("10c-pad-3-backwards", tune, 16, [](Play &p) { p.damping = .5f; p.fading = .7f; p.send = 1; }, [](Play &p, float t) { p.back = t > 5 && t < 11; });
  render("10d-pad-4-everything-rings", tune, 22, [](Play &p) { p.damping = .3f; p.send = .4f; }, [](Play &p, float t) { p.ring = t > 3 && t < 9; });
}
