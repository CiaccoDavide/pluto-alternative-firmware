// Renders previews with the code that runs on Pluto. Usage: saudade_wav BANK OUTFOLDER
#include "util.h"
#include "../src/saudade/tape.h"
#include "../src/drone/drone.h"
using namespace saudade;
static std::vector<uint8_t> bank;
struct Ev { float t; int n, v; }; // v 0 = off
int main(int c, char **a) {
  FILE *f = fopen(a[1], "rb"); fseek(f, 0, SEEK_END); bank.resize(ftell(f)); rewind(f); if (fread(bank.data(), 1, bank.size(), f) != bank.size()) return 1;
  setenv("WAV", a[2], 1);
  static const char *NAMES[] = {"piano", "strings", "cellos", "flute", "clarinet", "organ", "harmonica", "psaltery", "harp", "trumpet", "recorder", "fm-piano"};
  static const int SHIFT[] = {0, 0, -12, 12, 0, 0, 0, 12, -5, 12, 12, 0};
  // four slow chords and a line above
  std::vector<Ev> song; int ch[4][4] = {{50, 57, 60, 65}, {46, 53, 58, 65}, {43, 55, 58, 62}, {45, 52, 57, 61}}, top[4][2] = {{69, 67}, {70, 65}, {67, 70}, {64, 69}};
  for (int i = 0; i < 4; i++) { for (int k = 0; k < 4; k++) { song.push_back({i * 2.6f + k * .05f, ch[i][k], 70 + 8 * k}); song.push_back({i * 2.6f + 2.4f, ch[i][k], 0}); } for (int k = 0; k < 2; k++) { song.push_back({i * 2.6f + .7f + k * .9f, top[i][k], 100}); song.push_back({i * 2.6f + 1.5f + k * .9f, top[i][k], 0}); } }
  auto render = [&](const char *name, int sound, auto set, auto during, float secs) {
    static Tape::Memory tm; static Space::Memory sm; memset(&tm, 0, sizeof tm); memset(&sm, 0, sizeof sm);
    auto *in = new Instrument(&tm); in->bank.data = bank.data(); Space sp(&sm); sp.time = .2f; sp.intensity = .35f;
    in->play.sound = sound; in->play.dark = .85f; in->play.release = .5f; in->play.attack = .05f; set(*in);
    Audio out; float L[128], R[128];
    for (int b = 0; b * 128 < secs * SR; b++) { float t = b * 128 / SR; for (auto &e : song) if (e.t >= t && e.t < t + 128 / SR) { int n = e.n + SHIFT[sound]; if (e.v) in->keys.on(n, e.v); else in->keys.off(n); }
      during(*in, t); in->render(L, R, 128); sp.render(L, R, 128); for (int i = 0; i < 128; i++) { out.l.push_back(L[i]); out.r.push_back(R[i]); } }
    auto s = measure(out.l), r = measure(out.r); printf("%-28s peak %.2f rms %.3f %.3f %s\n", name, s.peak, s.rms, r.rms, s.finite && r.finite ? "" : "BROKEN"); wav(name, out); delete in; };
  auto none = [](Instrument &, float) {};
  for (int s = 0; s < 12; s++) { char n[60]; snprintf(n, 60, "%02d-%s-1-clean", s + 1, NAMES[s]); render(n, s, [](Instrument &) {}, none, 13);
    snprintf(n, 60, "%02d-%s-2-tape", s + 1, NAMES[s]); render(n, s, [&](Instrument &i) { i.knobs.machine = 3 + s % 3; i.knobs.wow = .55f; i.knobs.flutter = .4f; i.knobs.saturate = .35f; i.knobs.failure = .3f; i.knobs.noise = 1; i.play.company = .4f; }, none, 13); }
  for (int m = 0; m < 12; m++) { char n[60]; snprintf(n, 60, "machine-%02d", m + 1); render(n, 0, [&](Instrument &i) { i.knobs.machine = m; i.knobs.noise = 1; i.knobs.saturate = .2f; }, none, 8); }
  render("pads", 1, [](Instrument &i) { i.play.company = .5f; i.knobs.wow = .4f; i.knobs.machine = 3; }, [](Instrument &i, float t) { i.knobs.stop = t > 1.5f && t < 2.7f; i.knobs.fail = t > 4 && t < 6; i.knobs.half = t > 7 && t < 8.6f; i.knobs.freeze = t > 10 && t < 14; }, 16);
}
