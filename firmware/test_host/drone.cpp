#include "util.h"
#include "../src/drone/drone.h"
#include "lfo.h"
#include "frame.h"
#include "seq.h"

static Space::Memory mem;
static void lfos() {
  CHECK(fabsf(1 / MoonLfos::rate(0) - 182) < 5 && fabsf(MoonLfos::rate(1) - 20) < .5f, "rate range %.1f s %.2f Hz", 1 / MoonLfos::rate(0), MoonLfos::rate(1));
  for (float w : {0.f, .25f, .5f, .75f, 1.f}) for (float sp : {0.f, .5f, 1.f}) {
    MoonLfos m; float lo = 1, hi = 0, step = 0, prev = m.value[2]; int cross = 0; double mean = 0; const int N = 120000; // 60 s at 2 kHz
    for (int i = 0; i < N; i++) { m.tick(.0005f, .6f, sp, w, 0); float v = m.value[2]; CHECK(std::isfinite(v), "nan"); lo = fminf(lo, v); hi = fmaxf(hi, v); if (i) step = fmaxf(step, fabsf(v - prev)); cross += v >= .5f && prev < .5f; prev = v; mean += v; }
    float hz = MoonLfos::rate(.6f) * (sp > .54f ? 1.618f : 1);
    CHECK(lo >= 0 && hi <= 1 && lo < .1f && hi > .9f, "w %.2f s %.1f range %.2f-%.2f", w, sp, lo, hi);
    CHECK(step < .03f, "w %.2f s %.1f jumps by %.3f", w, sp, step);
    if (sp > 0) CHECK(abs(cross - (int)(hz * 60)) <= 2, "w %.2f s %.1f cycles %d want %.0f", w, sp, cross, hz * 60);
    CHECK(fabs(mean / N - .5) < .08, "w %.2f s %.1f mean %.2f", w, sp, mean / N);
  }
  { MoonLfos m; for (int i = 0; i < 40000; i++) m.tick(.0005f, .5f, 1, .5f, 0); for (int i = 0; i < 40000; i++) m.tick(.0005f, .5f, .5f, .5f, 0);
    for (int i = 0; i < 5; i++) { float e = m.phase[i] - m.master - i * .2f; e -= roundf(e); CHECK(fabsf(e) < .01f, "moon %d does not realign: %.3f", i, e); } }
  { MoonLfos m; m.tick(.0005f, .5f, .5f, .5f, 1); for (int i = 0; i < 5; i++) CHECK(m.value[i] == m.raw[(i + 4) % 5], "rotate"); }
  for (float v : {0.f, .1f, .37f, .5f, .9f, 1.f}) { Streams s; float x[5] = {v, v, v, v, v}; long n = 0; for (int i = 0; i < 40000; i++) n += s.next(x) & 1; CHECK(fabs(n / 40000. - (.1 + .8 * v)) < .002, "stream %.2f averages %.4f", v, n / 40000.); }
}
static void cables() {
  Rng g; // every moon into every jack, 0.3% read errors
  for (int moon = 0; moon < 5; moon++) for (int jack = 0; jack < 8; jack++) {
    MoonLfos m; Streams s; CableFinder c; int found = 0;
    for (int f = 0; f < 4000; f++) { m.tick(.00025f, .3f, .7f, .5f, 0); uint8_t b = s.next(m.value); bool r = b >> moon & 1; if (g.uni() < .003f) r = !r; c.frame(b, r << jack); if (!found && c.source[jack] == moon) found = f; }
    CHECK(c.source[jack] == moon && found < 1200, "moon %d jack %d found %d after %d frames", moon, jack, c.source[jack], found);
    for (int j = 0; j < 8; j++) CHECK(j == jack || c.source[j] == -1, "ghost cable on %d", j);
    for (int f = 0; f < 800; f++) { uint8_t b = s.next(m.value); c.frame(b, 0); } CHECK(c.source[jack] == -1, "unplugging not noticed");
  }
  for (float v : {0.f, .5f, 1.f}) { // five identical, frozen LFOs, the hardest case, for 10 minutes; jack 7 is empty, 6 an outside clock, 5 stuck high
    float x[5] = {v, v, v, v, v}; Streams s; CableFinder c; int wrong = 0, lost = 0;
    for (int f = 0; f < 2400000; f++) { uint8_t b = s.next(x), r = (b & 31) | (f / 317 & 1) << 6 | 1 << 5; c.frame(b, r); if (f > 1000 && f % 200 == 0) { for (int j = 0; j < 5; j++) { wrong += c.source[j] >= 0 && c.source[j] != j; lost += c.source[j] < 0; } wrong += c.source[5] != -1 || c.source[6] != -1 || c.source[7] != -1; } }
    CHECK(!wrong && !lost, "equal LFOs at %.1f: %d wrong %d lost", v, wrong, lost);
  }
  for (float v : {0.f, .5f, 1.f}) { // as on the device: after a knob reading (each jack every 32nd frame) the next jack reads as empty
    float x[5] = {v, v, v, v, v}; Streams s; CableFinder c, old; int lost = 0, oldLost = 0;
    for (int f = 0; f < 400000; f++) { uint8_t b = s.next(x), early = (f & 3) == 1 ? 1 << (f >> 2 & 7) : 0, r = b & 31 & ~early; c.frame(b, r, early); old.frame(b, r); if (f > 1000 && f % 200 == 0) for (int j = 0; j < 5; j++) { lost += c.source[j] != j; oldLost += old.source[j] != j; } }
    CHECK(!lost, "early readings at %.1f: %d lost", v, lost); CHECK(v < .4f || oldLost, "this test no longer reproduces the fault");
  }
  { ModInput m; float x[5] = {.2f, .8f, 0, 0, 0}; for (int i = 0; i < 2000; i++) m.tick(.0005f, 1, x, false); CHECK(fabsf(m.out - .8f) < .001f, "moon value %.3f", m.out);
    for (int i = 0; i < 2000; i++) m.tick(.0005f, -1, x, true); CHECK(m.out > .95f, "gate envelope rises"); for (int i = 0; i < 10000; i++) m.tick(.0005f, -1, x, false); CHECK(m.out < .01f, "gate envelope falls"); }
}
static Audio play(int mode, float timbre, float time, float inten, float secs, float stopAt = 1e9, const float *notes = nullptr) {
  memset(&mem, 0, sizeof mem); Space sp(&mem); sp.time = time; sp.intensity = inten;
  static Chord c[2]; Audio a; static const float N[8] = {36, 43, 48, 52, 55, 60, 64, 67};
  for (int v = 0; v < 2; v++) { c[v] = Chord(); c[v].mirror = v; c[v].rng.s += v * 77; c[v].mode = c[v].cur = mode; c[v].timbre = c[v].tim = timbre; for (int i = 0; i < 4; i++) c[v].hz[i] = c[v].f[i] = noteHz(notes ? notes[v * 4 + i] : N[v * 4 + i]); }
  float l[128], r[128];
  for (int b = 0; b < secs * SR / 128; b++) { memset(l, 0, sizeof l); memset(r, 0, sizeof r); if (b * 128 / SR > stopAt) c[0].amp = c[1].amp = 0; for (auto &x : c) x.render(l, r, 128); if (inten >= 0) sp.render(l, r, 128); a.l.insert(a.l.end(), l, l + 128); a.r.insert(a.r.end(), r, r + 128); }
  return a;
}
static void sound() {
  const char *names[] = {"warm", "fm", "choir"};
  for (int m = 0; m < 3; m++) {
    for (float t : {0.f, .5f, 1.f}) { auto a = play(m, t, .7f, 0, 4); for (auto *c : {&a.l, &a.r}) { Stats s = measure(*c, 88000); CHECK(s.finite && s.rms > .025f && s.peak < 1.2f, "%s timbre %.1f rms %.3f peak %.2f", names[m], t, s.rms, s.peak); CHECK(fabsf(s.dc) < .02f, "%s dc %.3f", names[m], s.dc); CHECK(s.jump < .9f, "%s timbre %.1f click %.2f", names[m], t, s.jump); } }
    auto a = play(m, .45f, .1f, .7f, 30); wav((std::string("drone-") + names[m]).c_str(), a);
  }
  for (int n = 24; n <= 72; n += 12) { // tuning, one note at a time
    float N[8]; for (float &x : N) x = n; auto a = play(0, 0, .7f, 0, 6, 1e9, N); float hz = noteHz(n), best = 0, at = 0; for (float c = -60; c <= 60; c += 2) { float p = power(a.l, hz * exp2f(c / 1200), SR, 100000, 120000); if (p > best) best = p, at = c; } CHECK(fabsf(at) <= 12, "note %d peaks at %+.0f cents", n, at); }
  for (float t : {0.f, .3f, .6f, 1.f}) { // full intensity for 10 minutes of sound, then silence
    auto a = play(0, 1, t, 1, 630, 600); size_t n = a.l.size(); Stats e = measure(a.l, SR * 20, SR * 40), s = measure(a.l, SR * 560, SR * 598), z = measure(a.l, n - SR * 3, n);
    CHECK(s.finite && s.rms < e.rms * 1.6f && s.peak < 6, "time %.1f grows from %.2f to %.2f, peak %.2f", t, e.rms, s.rms, s.peak); CHECK(z.rms < s.rms * .35f, "time %.1f does not fade: %.3f of %.3f", t, z.rms, s.rms); }
  { Chord c; float l[128], r[128], jump = 0, last = 0; for (int b = 0; b < 3000; b++) { c.mode = b / 500 % 3; memset(l, 0, 512); memset(r, 0, 512); c.render(l, r, 128); for (float x : l) { jump = fmaxf(jump, fabsf(x - last)); last = x; } } CHECK(jump < .5f, "switching sounds clicks: %.2f", jump); }
}
int main() {
  { HeldChord h; for (int n : {48, 55, 60}) h.press(n); CHECK(h.at(0, 0) == 48 && h.at(0, 3) == 60 && h.at(1, 2) == 60, "three keys: the first again, an octave up"); for (int i = 0; i < 3; i++) h.lift(); CHECK(h.count == 3 && h.active[0], "stays"); h.press(50); CHECK(h.count == 1 && h.at(1, 1) == 62 && h.at(0, 3) == 86, "a new chord"); for (int n = 60; n < 75; n++) h.press(n); CHECK(h.count == 8 && h.at(1, 0) == h.note[4] && h.at(1, 3) == h.note[7], "eight at most"); HeldChord g; g.press(90); for (int v = 0; v < 2; v++) for (int i = 0; i < 4; i++) CHECK(g.at(v, i) <= 96, "not too high"); }
  { MoonLfos a, b; for (int i = 0; i < 40000; i++) { midi::Grid g; g.on = true; g.hz = .5f; g.at = i * .0005 * .5 + 7; a.tick(.0005f, .9f, .5f, .5f, 0, g); b.tick(.0005f, .1f, 1, .5f, 0, g); if (i > 20000) { float want = .5f + .5f * sinf(TAU_F * (float)(g.at - floor(g.at))); CHECK(fabsf(a.value[0] - want) < .02f && fabsf(b.value[0] - want) < .02f, "first moon %.3f %.3f want %.3f", a.value[0], b.value[0], want); if (fails) break; } } midi::Grid s; s.on = s.halted = true; s.hz = .5f; float x = a.value[0]; for (int i = 0; i < 1000; i++) a.tick(.0005f, .9f, .5f, .5f, 0, s); CHECK(fabsf(a.value[0] - x) > .1f, "swings on after Stop"); }

  lfos(); cables(); sound();
  { DronePads p; uint32_t t = 0; auto run = [&](uint8_t b, int ms) { bool c = false; while (ms--) c |= p.update(++t, b); return c; };
    run(0, 10); run(2, 100); CHECK(run(0, 10) && p.on == 13 && p.level(1) == 0, "tap switches off"); run(2, 400); CHECK(p.level(1) > 1, "hold swells"); CHECK(!run(0, 10) && p.on == 13, "hold is not a tap"); run(3, 100); run(0, 10); CHECK(p.on == 14, "two taps at once"); }
  for (float p = 0; p < 1; p += .001f) CHECK(fabsf(sin1(p) - sinf(TAU_F * p)) < 3e-4f, "sin1(%.3f)", p);
  { uint8_t b[16] = {}; b[8] = 9; frame::seal(b, 16, "DR", 5); CHECK(frame::check(b, 16, "DR") == 5 && !frame::check(b, 16, "TE"), "frame"); b[8] ^= 1; CHECK(!frame::check(b, 16, "DR"), "frame crc"); }
  return finish();
}
