#include <stdio.h>
#include <stdlib.h>
#include <vector>
#include "../src/plus/plus.h"
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)

static std::vector<float> play(Voice &v, float secs) {
  std::vector<float> o; float b[128];
  for (int i = 0; i < secs * SR / 128; i++) { v.render(b, 128); o.insert(o.end(), b, b + 128); }
  return o;
}
// frequency from the best autocorrelation lag near the expected period
static float pitch(const std::vector<float> &x, float f) {
  int c = SR / f, best = 0, n = 16000, off = 6000; double bv = -1e9; std::vector<double> r(c * 2 + 2);
  for (int l = c * 0.8; l <= c * 1.2 + 1; l++) { double s = 0; for (int i = 0; i < n; i++) s += x[off + i] * x[off + i + l]; r[l] = s; if (s > bv) bv = s, best = l; }
  double a = r[best - 1], b = r[best], d = r[best + 1];
  return SR / (best + (a == 0 || d == 0 ? 0 : 0.5 * (a - d) / (a - 2 * b + d)));
}
int main() {
  for (int m = 0; m < 3; m++) for (float t : {0.f, .3f, .7f, 1.f}) for (float n : {36.f, 60.f, 84.f}) {
    static Voice v; v = Voice(); v.mode = m; v.timbre = t; v.hz = noteHz(n); v.gate = true; v.trigs = 1;
    auto x = play(v, 0.8f); float pk = 0; double dc = 0;
    for (float s : x) { CHECK(isfinite(s), "nan"); pk = fmaxf(pk, fabsf(s)); dc += s; }
    CHECK(pk > 0.05f && pk < 1.5f, "mode %d timbre %.1f note %.0f peak %.3f", m, t, n, pk);
    CHECK(fabs(dc / x.size()) < 0.08, "mode %d timbre %.1f note %.0f dc %.3f", m, t, n, dc / x.size());
    float tail = 0; for (size_t i = 6000; i < 22000; i++) tail = fmaxf(tail, fabsf(x[i]));
    bool sub = m == FM && ((int)(t * 4.99f) & 1); // half-integer ratio: true period is an octave down
    if (tail > 0.01f && !sub) { float cents = 1200 * log2f(pitch(x, v.hz) / v.hz); CHECK(fabsf(cents) < 12, "mode %d timbre %.1f note %.0f off by %.1f cents", m, t, n, cents); }
    if (m != PLUCK) { v.gate = false; auto y = play(v, 2); CHECK(fabsf(y.back()) < 0.001f, "does not release"); }
  }
  static float mem[Effects::N];
  for (float t : {0.f, .3f, .6f, 1.f}) for (float in : {0.f, .5f, 1.f}) {
    static Effects f(mem); memset(mem, 0, sizeof mem); f = Effects(mem); f.time = t; f.intensity = in;
    static Voice v; v = Voice(); v.mode = CLASSIC; v.timbre = 1; v.gate = true; v.trigs = 1; float pk = 0, end = 0, b[128];
    for (int i = 0; i < 20 * SR / 128; i++) { if (i > 5 * SR / 128) v.gate = false; v.render(b, 128); f.render(b, 128); for (float s : b) { CHECK(isfinite(s), "nan"); pk = fmaxf(pk, fabsf(s)); if (i > 19 * SR / 128) end = fmaxf(end, fabsf(s)); } }
    CHECK(pk < 6, "fx t %.1f i %.1f peak %.2f", t, in, pk); CHECK(end < pk * 0.5f + 1e-6, "fx t %.1f i %.1f does not decay: %.3f of %.3f", t, in, end, pk);
  }
  { Moons m; int rises[5] = {}; bool l[5] = {}; // 1 kHz ticks for 60 s at 4 Hz, divisions 1,2,2,4,4
    for (int i = 0; i < 60000; i++) { m.tick(.001f, .5f, .58f, .5f, false); for (int k = 0; k < 5; k++) { rises[k] += m.gate[k] && !l[k]; l[k] = m.gate[k]; } }
    int e[5] = {240, 120, 120, 60, 60}; for (int k = 0; k < 5; k++) CHECK(abs(rises[k] - e[k]) <= 1, "moon %d rises %d want %d", k, rises[k], e[k]); }
  { Moons m; uint16_t p[5]; memcpy(p, m.pattern, 10); for (int i = 0; i < 60000; i++) m.tick(.001f, .7f, .5f, .5f, false); CHECK(!memcmp(p, m.pattern, 10), "noon must lock the pattern");
    for (int i = 0; i < 60000; i++) m.tick(.001f, .7f, 0, .5f, false); CHECK(memcmp(p, m.pattern, 10), "left must evolve"); }
  { const char *names[] = {"free", "C D E G A", "C D E F G A B", "C E G B", "C D D# F G G# A#", "C D# G A#", "C E G", "D G B", "C E A", "D F A", "E G B", "all"};
    static const char *N[] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    for (int s = 1; s < 11; s++) { char b[64] = ""; for (int i = 0; i < 12; i++) if (SCALE[s] >> i & 1) { if (*b) strcat(b, " "); strcat(b, N[i]); }
      CHECK(!strcmp(b, names[s]), "scale %d is '%s' want '%s'", s, b, names[s]);
      for (int n = 36; n <= 84; n++) { int q = quantize(n + .3f, s); CHECK(SCALE[s] >> (q % 12) & 1 && abs(q - n) <= 4, "quantize %d scale %d -> %d", n, s, q); } } }
  { Rng g; Track s; int o[8]; auto run = [&] { for (int &i : o) { s.advance(g); i = s.step; } };
    run(); CHECK(o[0] == 1 && o[3] == 0 && o[4] == 1, "forward order");
    s = Track(); s.reverseAt = 4; run(); CHECK(o[1] == 2 && o[2] == 1 && o[3] == 0 && o[4] == 3 && o[5] == 2 && o[6] == 3, "reverse order");
    s = Track(); s.setLength(16); for (int i = 0; i < 16; i++) { CHECK(s.step == i, "16 steps"); s.advance(g); } CHECK(s.step == 0, "16 wraps");
    s.dir = -1; s.advance(g); CHECK(s.step == 15, "backwards wrap"); s.setLength(5); CHECK(s.step < 5, "shorten"); s.setLength(1); s.advance(g); CHECK(s.step == 0, "length 1"); }
  { Rng g; Track s; s.setLength(1); int on = 0; s.mod[0] = 0.22f; for (int i = 0; i < 20000; i++) on += s.advance(g); CHECK(abs(on - 10000) < 400, "50%% chance gave %d/20000", on);
    s.mod[0] = 0; on = 0; for (int i = 0; i < 1000; i++) on += s.advance(g); CHECK(on == 0, "0%%"); s.mod[0] = .5f; for (int i = 0; i < 1000; i++) on += s.advance(g); CHECK(on == 1000, "100%%"); }
  for (int n = 1; n <= 4; n++) { Rng g; Track s; s.setLength(1); s.mod[0] = n == 1 ? .5f : n == 2 ? .6f : n == 3 ? .8f : 1; int hits = 0, rises = 0; bool l = false; // 0.5 s steps, 50% gate, 0.5 ms loop
    for (int i = 0; i < 20000; i++) { bool h = i % 1000 < 500; if (i % 1000 == 0) hits += s.advance(g); else hits += s.tick(.0005f); bool q = s.gate(h); if (i >= 2000) rises += q && !l; if (i < 2000) hits = 0; l = q; }
    CHECK(abs(hits - 18 * n) <= 1 && abs(rises - 18 * n) <= 1, "ratchet %d: %d triggers %d gates, want %d", n, hits, rises, 18 * n); }
  { Plus p; float k[8] = {.1f, .2f, .3f, .4f, .5f, .6f, .7f, .8f}, vk[2] = {.5f, .5f}; uint32_t now = 1000; p.begin(k, vk, false);
    auto run = [&](uint8_t pads, int ms, bool patched = true) { while (ms-- > 0) p.update(++now, pads, patched, k, vk); };
    auto turn = [&](float &x, float to, uint8_t pads = 0) { float a = x; for (int i = 1; i <= 50; i++) { x = a + (to - a) * i / 50; run(pads, 1); } };
    CHECK(p.track[0].note[0] == .1f && p.track[1].note[15] == .8f, "seeded from knobs");
    turn(k[0], .3f); CHECK(p.track[0].note[0] == .3f && p.track[0].note[4] == .1f, "page 1 edit");
    run(2, 100); run(0, 50); CHECK(p.track[0].reverseAt == 2 && p.page == 0, "tap = reverse");
    run(2, 100); run(0, 50); CHECK(p.track[0].reverseAt == 0, "tap again clears");
    run(2, 400); CHECK(p.page == 1, "hold = page 2"); run(0, 50); CHECK(p.page == 1 && p.track[0].reverseAt == 0, "page sticks, hold is not a tap");
    turn(k[0], .5f); CHECK(p.track[0].note[4] == .1f && p.track[0].note[0] == .3f, "no jump before pickup");
    turn(k[0], .05f); turn(k[0], .6f); CHECK(p.track[0].note[4] == .6f && p.track[0].note[0] == .3f, "pickup after crossing");
    run(4, 50); run(12, 50); CHECK(p.layer2 && p.page == 2, "pad 3 + pad 4 = layer 2 of page 3");
    turn(k[1], .9f, 12); CHECK(p.track[0].mod[9] == .9f && p.track[0].note[9] == .2f, "layer 2 edits mod %.2f", p.track[0].mod[9]);
    turn(vk[0], 1, 12); turn(vk[1], .3f, 12); CHECK(p.track[0].length == 16 && p.track[1].length == 5, "lengths %d %d", p.track[0].length, p.track[1].length); CHECK(p.timbre[0] == .5f, "timbre held while setting length");
    run(4, 400); run(0, 50); CHECK(!p.layer2 && p.page == 2 && p.track[0].reverseAt == 0, "chord release is not a tap"); CHECK(p.timbre[0] == .5f, "no timbre jump");
    turn(vk[0], .2f); CHECK(fabsf(p.timbre[0] - .2f) < .001f, "timbre picked up %.4f", p.timbre[0]);
    float before = p.track[1].note[8]; run(0, 500); CHECK(p.track[1].note[8] == before, "no edit without movement");
    uint8_t b[Save::SIZE]; Save::encode(b, p.track, 7); CHECK(Save::check(b) == 7, "valid slot"); Track q[2]; Save::decode(b, q);
    for (int v = 0; v < 2; v++) { CHECK(q[v].length == p.track[v].length && q[v].reverseAt == p.track[v].reverseAt, "reload header"); for (int i = 0; i < 16; i++) CHECK(fabsf(q[v].note[i] - p.track[v].note[i]) < .001f && fabsf(q[v].mod[i] - p.track[v].mod[i]) < .003f && modRatchets(q[v].mod[i]) == modRatchets(p.track[v].mod[i]), "reload step"); }
    CHECK(modChance(roundf(.5f * 255) / 255) == 1 && modRatchets(roundf(.5f * 255) / 255) == 1, "neutral survives saving");
    for (int i = 0; i < Save::SIZE; i++) { b[i] ^= 4; CHECK(!Save::check(b), "corrupt byte %d accepted", i); b[i] ^= 4; }
    memset(b, 255, sizeof b); CHECK(!Save::check(b), "blank slot accepted");
    run(15, 3100); CHECK(p.track[0].length == 4 && p.track[0].mod[9] == .5f && p.page == 0 && p.show == Plus::RESET, "reset"); run(15, 200); run(0, 50); CHECK(p.track[0].mod[0] == .5f && p.track[0].reverseAt == 0, "reset stays clean"); CHECK(p.track[0].note[0] == k[0], "reset takes the knobs");
    run(8, 400); run(0, 9); run(0, 9, false); CHECK(p.page == 0, "unpatched returns to page 1"); run(1, 100, false); run(0, 9, false); CHECK(p.track[0].reverseAt == 0, "keyboard is not a tap"); }
  { Duo d; bool down[128] = {}; int last = -1; auto held = [&](int n) { return down[n]; }; auto on = [&](int n) { down[n] = true; last = n; d.press(n, 90); }; auto off = [&](int n) { down[n] = false; if (last == n) { last = -1; for (int i = 0; i < 128; i++) if (down[i]) last = i; } d.release(held, last, 90); };
    on(60); CHECK(d.key[0] == 60 && d.key[1] == 60, "one key, both voices"); on(64); CHECK(d.key[0] == 60 && d.key[1] == 64, "two keys"); on(67); CHECK(d.key[0] == 67 && d.key[1] == 64, "the third takes the older voice"); off(64); CHECK(d.key[1] < 0 && d.key[0] == 67, "release"); on(50); CHECK(d.key[1] == 50, "free voice first"); off(60); off(67); off(50); CHECK(d.key[0] < 0 && d.key[1] < 0, "all off");
    d.use(0, false); on(60); on(62); CHECK(d.key[0] < 0 && d.key[1] == 62, "one voice: the latest key"); off(62); CHECK(d.key[1] == 60, "back to the key still held"); d.use(1, false); CHECK(d.key[1] < 0, "a cable ends it"); on(61); CHECK(d.key[0] < 0 && d.key[1] < 0, "no free voice");
    Rng r; for (int i = 0; i < 200000; i++) { int n = 40 + r.next() % 20; if (r.next() % 50 == 0) d.use(r.next() % 2, r.next() % 2); down[n] ? off(n) : on(n); for (int v = 0; v < 2; v++) CHECK(d.key[v] < 0 || (down[d.key[v]] && d.open[v]), "stuck note"); if (fails) break; } }
  puts(fails ? "HOST TESTS FAILED" : "HOST TESTS PASS"); return fails != 0;
}
