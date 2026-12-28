#include "util.h"
#include "select.h"
struct Run { Selector::State end; uint8_t pads; uint32_t ms; };
// held(t) gives the pads at each millisecond
template <class F> static Run go(F held) {
  Selector s(held(0), 5000); Selector::State r = Selector::WAIT; uint32_t t = 0;
  while (r == Selector::WAIT && t < 20000) { t += 2; r = s.update(held(t), 5000 + t); }
  return {r, s.pads, t};
}
int main() {
  for (int p = 1; p < 16; p++) { // every combination, clean and with uneven fingers
    auto a = go([&](uint32_t t) -> uint8_t { return t < 900 ? p : 0; });
    CHECK(a.end == Selector::DONE && a.pads == p && a.ms >= 976 && a.ms < 984, "pads %x: end %d pads %x after %u", p, a.end, a.pads, a.ms);
    auto b = go([&](uint32_t t) -> uint8_t { uint8_t h = 0; for (int i = 0; i < 4; i++) if (p >> i & 1 && t >= (i == __builtin_ctz(p) ? 0u : i * 70u) && t < 900 + i * 60u) h |= 1 << i; return h; });
    CHECK(b.end == Selector::DONE && b.pads == p, "uneven %x gives %x", p, b.pads);
    auto c = go([&](uint32_t t) -> uint8_t { return t < 900 && t % 100 > 40 ? p : t == 0 ? p : 0; }); // contact breaks for 40 ms
    CHECK(c.end == Selector::DONE && c.pads == p && c.ms > 950, "flickering contact %x, %u ms", p, c.ms);
    auto d = go([&](uint32_t) -> uint8_t { return p; });
    CHECK(d.end == Selector::STUCK && d.ms == Selector::GIVE_UP, "stuck %x ends after %u", p, d.ms);
    int n = choiceFor(p); CHECK((n >= 0) == (__builtin_popcount(p) == 1 || p == 0b0011 || p == 0b0101 || p == 0b1001 || p == 0b0110 || p == 0b1010 || p == 0b1100), "pads %x start %d", p, n);
    Selector s(p, 0); uint8_t on = 0, both = 15; for (int t = 0; t < 1000; t++) { on |= s.lights(t); both &= s.lights(t); }
    CHECK(on == (n >= 0 ? p : 15) && !both, "lights %x for %x", on, p);
  }
  for (int i = 0; i < CHOICE_COUNT; i++) CHECK(choiceById(CHOICES[i].id) == i && choiceFor(CHOICES[i].pads) == i, "table row %d", i);
  CHECK(choiceById(0) < 0 && choiceById(255) < 0 && choiceFor(0) < 0, "unknown numbers");
  { Remembered m; CHECK(m.id == 1, "first start is Pluto+"); uint32_t idle[4] = {399, 347, 348, 347}; CHECK(!m.held(idle, 0), "free pads"); CHECK(!m.learn(idle), "small drift is not saved");
    for (int p = 1; p < 16; p++) { uint32_t v[4]; for (int i = 0; i < 4; i++) v[i] = idle[i] * (p >> i & 1 ? 1.65f : 1); CHECK(m.held(v, 0) == p, "held %x gives %x", p, m.held(v, 0)); }
    uint32_t mid[4] = {540, 473, 473, 473}; CHECK(!m.held(mid, 0) && m.held(mid, 15) == 15, "hysteresis"); }
  { Remembered m; uint32_t other[4] = {700, 650, 640, 660}; CHECK(m.held(other, 0) == 15, "another Pluto can look held at first"); CHECK(m.learn(other) && !m.held(other, 0), "but only once"); // after GIVE_UP
    uint32_t bad[4] = {4000, 20, 640, 660}; CHECK(!m.learn(bad) && m.idle[0] == 700 && m.idle[1] == 650, "impossible values are ignored"); }
  { Remembered a, b; a.id = 3; uint32_t v[4] = {500, 200, 351, 1000}; a.learn(v); uint8_t im[SelectSave::SIZE] = {}; a.put(im); frame::seal(im, sizeof im, "SE", 7);
    CHECK(SelectSave::check(im) == 7, "saved"); b.get(im); CHECK(b.id == 3 && b.idle[0] == 500 && b.idle[1] == 200 && b.idle[2] == 350 && b.idle[3] == 1000, "read back");
    for (size_t i = 0; i < sizeof im; i++) { im[i] ^= 4; CHECK(!SelectSave::check(im), "damaged byte %zu is noticed", i); im[i] ^= 4; }
    im[frame::HEAD] = 77; Remembered c; c.get(im); CHECK(c.id == 1, "a removed firmware falls back to Pluto+"); }
  return finish();
}
