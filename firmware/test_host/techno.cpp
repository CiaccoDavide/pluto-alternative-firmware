#include "util.h"
#include "../src/techno/sound.h"
static float mem[DubSpace::N];
static Audio play(Techno &t, float secs) { Audio a; float l[128], r[128]; for (int b = 0; b < secs * SR / 128; b++) { t.render(l, r, 128); a.l.insert(a.l.end(), l, l + 128); a.r.insert(a.r.end(), r, r + 128); } return a; }
static Techno fresh() { memset(mem, 0, sizeof mem); return Techno(mem); }

static void timing() {
  for (float bpm : {60.f, 125.f, 180.f}) for (float sp : {.5f, 1.f}) {
    Groove g; g.bpm = bpm; g.spread = sp; std::vector<double> at; for (long i = 0; i < 60 * (long)SR; i++) { uint32_t s = g.steps; g.tick(1 / SR); if (g.steps != s) at.push_back(i / SR); }
    double want = bpm * 4; CHECK(fabs(at.size() - want) <= 1, "%.0f bpm swing %.1f: %zu steps in a minute, want %.0f", bpm, sp, at.size(), want);
    double base = 15 / bpm, a = at[1] - at[0], b = at[2] - at[1]; CHECK(fabs(a - base * (sp > .9 ? 1.33 : 1)) < .0005 && fabs(a + b - 2 * base) < .0005, "swing %.4f %.4f", a, b); }
  { Groove g; g.external = true; int n = 0; for (int i = 0; i < 100000; i++) { if (i % 5000 == 0) g.pulses = g.pulses + 1; uint32_t s = g.steps; g.tick(1 / SR); n += g.steps != s; } CHECK(n == 20 && fabsf(g.interval - 5000 / SR) < .0002f, "outside clock %d steps, interval %.4f", n, g.interval); }
  { Groove g; g.bassExternal = true; int n = 0; for (int i = 0; i < 100000; i++) { if (i % 20000 == 0) g.bassPulses = g.bassPulses + 1; n += g.tick(1 / SR).bass; } CHECK(n == 5, "bass clock %d", n); }
}
static int bar(Groove &g, int d) { int n = 0; uint32_t s = g.steps; while (g.steps < s + 16) n += g.tick(1 / SR).hit >> d & 1; return n; }
static void patterns() {
  for (int d = 0; d < 4; d++) { int last = 0; for (int k = 0; k <= 100; k++) { Groove g; g.density[d] = k / 100.f; int n = 0; for (int s = 0; s < 16; s++) n += g.plays(d, s); CHECK(n >= last && n - last <= 2, "drum %d density %d: %d to %d", d, k, last, n); last = n; if (k == 0) CHECK(n == 0, "zero is silent"); } CHECK(last >= 12, "drum %d busy end %d", d, last); }
  { Groove g; g.density[KICK] = .4f; for (int s = 0; s < 16; s++) CHECK(g.plays(KICK, s) == (s % 4 == 0), "four on the floor step %d", s); g.density[SNARE] = .1f; for (int s = 0; s < 16; s++) CHECK(g.plays(SNARE, s) == (s == 4 || s == 12), "backbeat step %d", s); g.density[HAT] = .2f; for (int s = 0; s < 16; s++) CHECK(g.plays(HAT, s) == (s % 4 == 2), "offbeat step %d", s); }
  { Groove g; g.density[HAT] = .2f; int n = bar(g, HAT); g.mutes = 1 << HAT; CHECK(n == 4 && bar(g, HAT) == 0, "mute"); g.mutes = 0; g.rolls = 1 << HAT; int r = bar(g, HAT); CHECK(abs(r - 32) <= 1, "roll %d", r); g.rolls = 1; int k = bar(g, KICK); CHECK(k == 16, "kick roll %d", k); g.rolls = 0; g.fill = true; CHECK(bar(g, SNARE) > 3, "fill"); }
  { Groove g; g.density[HAT] = .5f; g.spread = .5f; for (int i = 0; i < 50; i++) bar(g, 0); for (auto f : g.flips) CHECK(!f, "noon stays locked"); g.spread = 0; for (int i = 0; i < 20; i++) bar(g, 0); CHECK(g.flips[0] | g.flips[1] | g.flips[2] | g.flips[3], "left evolves"); CHECK(!(g.flips[KICK] & 0x1111), "kick beats protected"); uint16_t f = g.flips[2]; g.spread = .5f; for (int i = 0; i < 20; i++) bar(g, 0); CHECK(g.flips[2] == f, "noon keeps the variation"); g.spread = .8f; bar(g, 0); bar(g, 0); CHECK(!g.flips[2], "right clears it"); }
  { Groove g; BassLine a = g.line; g.newLine(); CHECK(g.line.notes != a.notes && (g.line.on & 1), "new line"); BassLine b = g.line; g.undo(); CHECK(g.line.notes == a.notes && g.line.on == a.on, "undo"); g.undo(); CHECK(g.line.notes == b.notes, "redo"); int least = 16; for (int i = 0; i < 500; i++) { g.newLine(); least = std::min(least, __builtin_popcount(g.line.on)); } CHECK(least >= 4, "emptiest line has %d notes", least); }
  { Groove g; Hold h; g.density[HAT] = .2f; int hits = 0, filled = 0; bool on = false; uint32_t pulseEnd = 0; // a 15 ms pulse at each bar gives one beat of fill
    for (uint32_t i = 0; g.steps < 65; i++) { auto e = g.tick(1 / SR); if (e.bar) pulseEnd = i + 660; uint32_t s = g.steps; if (i % 9 == 0) { g.fill = h.tick(i < pulseEnd, s, 4); if (g.fill && !on) filled++; on = g.fill; } hits += e.hit >> HAT & 1; }
    Groove plain; plain.density[HAT] = .2f; int base = 0; while (plain.steps < 65) base += plain.tick(1 / SR).hit >> HAT & 1; CHECK(filled == 4 && hits >= base + 4, "bar pulse fills: %d times, %d hits against %d", filled, hits, base); }
  { Hold h; CHECK(!h.tick(0, 5, 1) && h.tick(1, 5, 1) && h.tick(0, 5, 1) && !h.tick(0, 6, 1), "one step only"); }
  { TechnoPads p; uint32_t t = 0; int newl = 0, undo = 0, mute = 0; auto run = [&](uint8_t b, int ms) { while (ms--) { auto a = p.update(++t, b); newl += a == TechnoPads::NEW_LINE; undo += a == TechnoPads::UNDO; mute += a == TechnoPads::MUTE; } };
    run(0, 9); run(4, 80); run(0, 9); CHECK(p.mutes == 4 && mute == 1, "tap mutes"); run(2, 500); CHECK(p.rolls == 2, "hold rolls"); run(0, 9); CHECK(p.mutes == 4 && !p.rolls, "hold is not a mute"); run(1, 40); run(3, 600); run(1, 40); run(0, 9); CHECK(newl == 1 && p.mutes == 4 && !p.rolls, "1+2 = new line, %d %x", newl, p.mutes); run(12, 80); run(0, 9); CHECK(undo == 1 && p.mutes == 4, "3+4 = undo"); run(1, 60); run(0, 9); CHECK(p.mutes == 5, "tap after chord"); }
}
static void sound() {
  for (int w = 0; w < 3; w++) for (float c : {0.f, .3f, .6f, 1.f}) for (float q : {0.f, .8f, 1.f}) for (float hz : {32.f, 130.f, 520.f}) {
    Acid a; a.wave = w; a.cutoff = a.c = c; a.resonance = q; std::vector<float> o; float b[16]; for (int i = 0; i < 2 * SR / 16; i++) { if (i % 400 == 0) a.play(hz, .1f, i % 800 == 0, i % 1200 == 0); a.render(b, 16); o.insert(o.end(), b, b + 16); }
    Stats s = measure(o, 20000); CHECK(s.finite && s.peak <= 1 && s.rms > .001f, "bass wave %d cut %.1f res %.1f %.0f Hz peak %.2f rms %.4f", w, c, q, hz, s.peak, s.rms); CHECK(fabsf(s.dc) < .05f, "bass dc %.3f", s.dc);
    for (int i = 0; i < 3 * SR / 16; i++) a.render(b, 16); CHECK(fabsf(b[15]) < .01f, "bass rings forever: %.3f (wave %d cut %.1f res %.1f)", b[15], w, c, q); }
  { Acid a; float b[16]; a.play(55, 1, false, true); for (int i = 0; i < 100; i++) a.render(b, 16); a.play(110, 1, false, false); a.render(b, 16); float early = a.hz; for (int i = 0; i < 700; i++) a.render(b, 16); CHECK(early < 60 && a.hz > 108, "slide %.0f to %.0f", early, a.hz); a.play(55, .1f, false, false); CHECK(a.hz == 55, "no slide jumps"); }
  for (int k = 0; k < 3; k++) for (int d = 0; d < 4; d++) for (float tone : {0.f, .5f, 1.f}) { Kit kit; kit.kit = k; kit.tone = tone; kit.prepare(); kit.hit((Drum)d, 1, false); std::vector<float> o; for (int i = 0; i < 4 * SR; i++) { float a, b; kit.next(a, b); o.push_back(a + b); } Stats s = measure(o), z = measure(o, 3.9 * SR); CHECK(s.finite && s.peak > .12f && s.peak < 1.3f && z.peak < .01f, "kit %d drum %d tone %.1f peak %.2f tail %.4f", k, d, tone, s.peak, z.peak); }
  { float level[2]; for (int d = 0; d < 2; d++) { Techno t = fresh(); for (auto &x : t.groove.density) x = 0; t.space.intensity = 0; t.space.mix = 0; std::vector<float> o; float l[16], r[16]; for (int i = 0; i < 2 * SR / 16; i++) { if (d) t.duck = 1; t.render(l, r, 16); o.insert(o.end(), l, l + 16); } level[d] = measure(o).rms; }
    CHECK(level[1] < level[0] * .3f && level[1] > level[0] * .2f, "duck depth %.3f of %.3f", level[1], level[0]);
    Techno t = fresh(); t.groove.mutes = 15; t.duck = 1; play(t, .3f); CHECK(t.duck < .1f, "duck recovers: %.2f", t.duck); }
  const char *names[] = {"909-saw", "808-square", "industrial-sub"};
  for (int k = 0; k < 3; k++) { Techno t = fresh(); float D[4] = {.35f, .1f, .45f, .25f}; for (int d = 0; d < 4; d++) t.groove.density[d] = D[d]; t.kit.kit = k; t.acid.wave = k; t.groove.bpm = 122 + 8 * k; t.groove.spread = k == 1 ? .75f : .5f; t.space.time = k == 2 ? .1f : .75f; t.space.intensity = .45f; auto a = play(t, 30); wav((std::string("techno-") + names[k]).c_str(), a); Stats s = measure(a.l, SR); CHECK(s.finite && s.peak < 2 && s.rms > .08f && fabsf(s.dc) < .02f, "%s peak %.2f rms %.3f dc %.3f", names[k], s.peak, s.rms, s.dc); CHECK(t.hits[KICK] > 50 && t.hits[4] > 10, "moons count hits"); }
  for (float time : {0.f, .3f, .6f, 1.f}) { Techno t = fresh(); t.space.time = time; t.space.intensity = 1; for (int d = 0; d < 4; d++) t.groove.density[d] = 1; auto a = play(t, 60); t.groove.mutes = 15; t.groove.line.on = 0; auto z = play(t, 25); Stats s = measure(a.l), e = measure(z.l, SR * 22); CHECK(s.finite && s.peak < 4 && e.rms < .1f, "effects at %.1f: peak %.2f, tail %.3f", time, s.peak, e.rms); }
}
int main() { timing(); patterns(); sound(); return finish(); }
