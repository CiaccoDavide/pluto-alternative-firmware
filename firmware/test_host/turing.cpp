#include "util.h"
#include "../src/turing/turing.h"
#include "seq.h"
static std::vector<int> run(Register &r, Rng &g, float knob, int n, bool lock = false, bool back = false) { std::vector<int> v; while (n--) { r.step(g, knob, lock, back); v.push_back(lroundf(r.value() * 255) << 1 | r.at(0)); } return v; }
int main() {
  Rng g;
  for (int len = 2; len <= 16; len++) for (int seed = 1; seed < 40; seed++) {
    Register r; r.length = len; r.bits = seed * 2654435761u >> 16;
    run(r, g, 1, 40); auto a = run(r, g, 1, len), b = run(r, g, 1, len); CHECK(a == b, "length %d does not repeat when locked", len);
    run(r, g, 0, 40); a = run(r, g, 0, len); b = run(r, g, 0, len); auto c = run(r, g, 0, len); CHECK(a != b && a == c, "length %d: double length mode", len);
    for (int i = 0; i < len; i++) CHECK((a[i] & 1) != (b[i] & 1), "second half is the mirror image");
    a = run(r, g, .5f, len, true); b = run(r, g, .5f, len, true); a = b; b = run(r, g, .5f, len, true); CHECK(a == b, "lock pad wins over the knob");
    a = run(r, g, 1, len, false, true); b = run(r, g, 1, len, false, true); CHECK(a == b, "length %d backwards", len);
    uint16_t before = r.bits & ((1 << len) - 1); run(r, g, 1, 5); run(r, g, 1, 5, false, true); CHECK((r.bits & ((1 << len) - 1)) == before, "length %d: 5 forward and 5 back returns", len);
  }
  for (float k : {.03f, .25f, .5f, .75f, .9f}) { Register r; int flips = 0; const int N = 40000; for (int i = 0; i < N; i++) { bool out = r.at(r.length - 1); r.step(g, k, false, false); flips += r.at(0) != out; } float want = Register::flipChance(k); CHECK(fabsf(flips / (float)N - want) < .012f, "knob %.2f flips %.3f want %.3f", k, flips / (float)N, want); }
  CHECK(Register::lengthOf(0) == 2 && Register::lengthOf(1) == 16, "length range"); { int seen = 0; for (int i = 0; i <= 1023; i++) seen |= 1 << Register::lengthOf(i / 1023.f); CHECK(seen == 0x1FFFC, "every length reachable %x", seen); }
  { Register r; r.write = 1; r.bits = 0; r.step(g, 1, false, false); CHECK(r.bits == 1 && r.write == -1, "write one"); r.bits = 0xFFFF; r.write = 0; r.step(g, 1, true, false); CHECK(!(r.bits & 1), "write zero, even when locked"); uint16_t b = r.bits; r.mutate(g); CHECK(__builtin_popcount(b ^ r.bits) == 1, "mutate one bit"); }
  { Register r; r.length = 16; r.bits = 0; CHECK(r.value() == 0, "value 0"); r.bits = 0xFFFF; CHECK(r.value() == 1, "value 1"); }
  { Register r; r.length = 8; r.bits = 0b10110101; CHECK(moonBits(r, .5f, g) == (16 | 0b0101), "single bits %x", moonBits(r, .5f, g)); CHECK(moonBits(r, .6f, g) == 16, "and %x", moonBits(r, .6f, g)); int n[4] = {}; for (int s = 0; s < 4; s++) for (int b = 0; b < 256; b++) { r.bits = b; n[s] += __builtin_popcount(moonBits(r, s ? .6f + .15f * (s - 1) + .02f : .5f, g) & 15); } CHECK(n[1] < n[0] && abs(n[2] - n[0]) < 40 && n[3] > n[0], "rows get %d %d %d %d", n[0], n[1], n[2], n[3]); r.bits = 0; int c = 0; for (int i = 0; i < 4000; i++) c += moonBits(r, 0, g) & 1; CHECK(abs(c - 2000) < 150, "left variation %d", c); }
  { TuringClock c; int n = 0; for (int i = 0; i < 60 * 4000; i++) n += c.tick(1 / 4000.f, .5f); CHECK(abs(n - 240) <= 1, "clock %d", n); for (float w : {0.f, .5f, 1.f}) for (float k : {0.f, 1.f}) { float s = 1 / TuringClock::rate(k), l = TuringClock::gateLength(w, s); CHECK(l >= .0049f && l < s, "gate %.4f of %.4f", l, s); } }
  { TuringPads p; uint32_t t = 0; auto press = [&](uint8_t b, int ms) { TuringPads::Action r; while (ms--) { auto a = p.update(++t, b); if (a.kind) r = a; } return r; };
    for (int i = 0; i < 4; i++) { press(1 << i, 90); auto a = press(0, 9); CHECK(a.kind == TuringPads::LOCK + i, "tap %d gives %d", i, a.kind); }
    CHECK(press(4, 1500).kind == TuringPads::NONE, "nothing until release"); auto a = press(0, 9); CHECK(a.kind == TuringPads::RECALL && a.slot == 2, "recall"); press(2, 700); CHECK(press(0, 9).kind == TuringPads::NONE, "cancelled"); press(2, 1300); a = press(10, 50); CHECK(a.kind == TuringPads::SAVE && a.slot == 1, "save to held pad, slot %d", a.slot); press(2, 1200); CHECK(press(0, 9).kind == TuringPads::NONE, "no recall after a save"); }
  { static float mem[Effects::N]; static Voice v[2]; static Effects fx(mem); Audio out; const char *names[] = {"classic", "fm", "pluck"}; // the instrument loop in miniature
    for (int m = 0; m < 3; m++) { memset(mem, 0, sizeof mem); fx = Effects(mem); fx.intensity = .4f; fx.time = .7f; out = Audio(); Register r[2]; r[1].bits = 0x1234; TuringClock c; float left[2] = {}; for (int k = 0; k < 2; k++) { v[k] = Voice(); v[k].mode = v[k].cur = m; v[k].timbre = .4f; }
      for (int b = 0; b < 30 * SR / 128; b++) { float dt = 128 / SR; if (c.tick(dt, .6f)) for (int k = 0; k < 2; k++) if (!k || c.count % 2 == 0) { r[k].length = 8 - 3 * k; r[k].step(g, .93f, false, false); if (r[k].at(0)) { v[k].hz = noteHz(quantize((k ? 28 : 45) + 30 * r[k].value(), 1)); v[k].trigs = v[k].trigs + 1; left[k] = .1f * (k + 1); } }
        float x[128], y[128]; for (int k = 0; k < 2; k++) { left[k] -= dt; v[k].gate = left[k] > 0; } v[0].render(x, 128); v[1].render(y, 128); for (int i = 0; i < 128; i++) x[i] = (x[i] + y[i]) * .5f; fx.render(x, 128); out.l.insert(out.l.end(), x, x + 128); }
      out.r = out.l; wav((std::string("turing-") + names[m]).c_str(), out); Stats s = measure(out.l); CHECK(s.finite && s.rms > .02f && s.peak < 1.6f && fabsf(s.dc) < .02f, "%s peak %.2f rms %.3f", names[m], s.peak, s.rms); } }
  return finish();
}
