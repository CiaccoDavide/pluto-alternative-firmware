#include "util.h"
#include "synth.h"
using namespace synth;
static midi::Message msg(int t, int a, int b = 0) { midi::Message m; m.type = t; m.a = a; m.b = b; return m; }
int main() {
  { Control c; CHECK(c.get(0.4f) == 0.4f, "knob"); c.set(0.9f, 0.4f); CHECK(c.get(0.41f) == 0.9f, "MIDI holds against noise"); CHECK(c.get(0.5f) == 0.5f && c.get(0.4f) == 0.4f, "turning the knob takes over"); }
  { Steps s; for (int i = 0; i < 12; i++) CHECK(s.get((i + 0.5f) / 12, 12) == i, "step %d", i); CHECK(s.get(1, 12) == 11 && s.get(0, 12) == 0, "ends"); s.get(5.5f / 12, 12); CHECK(s.get(6.05f / 12, 12) == 5 && s.get(6.2f / 12, 12) == 6 && s.get(5.95f / 12, 12) == 6, "no flicker"); }
  { Latch l; CHECK(l.update(true, 1000) && l.update(true, 2000) && !l.update(false, 2001), "hold"); CHECK(l.update(true, 3000) && l.update(false, 3100) && l.update(false, 9000), "tap stays"); CHECK(!l.update(true, 9100) && !l.update(false, 9150), "next touch ends it"); }
  { midi::Keys k; Player p(&k); p.take(msg(midi::BEND, 0, 64)); CHECK(p.bend == 0, "centre"); p.take(msg(midi::BEND, 127, 127)); CHECK(fabsf(p.bend - 2) < 0.001f, "bend %f", p.bend); p.take(msg(midi::BEND, 0, 0)); CHECK(p.bend == -2, "bend %f", p.bend); p.take(msg(midi::CONTROL, 105, 9)); CHECK(p.cc == 105 && p.ccValue == 9, "knob controller"); p.take(msg(midi::PROGRAM, 4)); CHECK(p.program == 4, "program");
    p.take(msg(midi::ON, 60, 90)); p.take(msg(midi::CONTROL, 64, 127)); p.take(msg(midi::OFF, 60)); CHECK(k.sounding(), "pedal"); p.take(msg(midi::CONTROL, 121, 0)); CHECK(!k.sounding() && p.bend == 0, "reset"); p.take(msg(midi::ON, 60, 90)); p.take(msg(midi::CONTROL, 123, 0)); CHECK(!k.sounding() && !k.count, "all notes off"); }
  { midi::Keys k; Player p(&k); auto now = [&] { for (auto &v : k.voice) if (v.gate) return (int)v.note; return 0; }; p.setStepping(true); for (int n : {60, 64, 67}) p.take(msg(midi::ON, n, 100)); CHECK(!k.sounding(), "waits for the cable");
    int want[] = {60, 64, 67, 60}; for (int w : want) { p.step(); CHECK(now() == w, "step plays %d, not %d", now(), w); int n = 0; for (auto &v : k.voice) n += v.gate; CHECK(n == 1, "one at a time"); }
    p.take(msg(midi::OFF, 60)); p.idle(); CHECK(!k.sounding(), "let go"); p.step(); p.step(); p.step(); CHECK(now() == 64 || now() == 67, "two left"); p.setStepping(false); { int n = 0; for (auto &v : k.voice) n += v.gate; CHECK(n == 2, "cable out: the chord, %d", n); } p.take(msg(midi::OFF, 64)); p.take(msg(midi::OFF, 67)); CHECK(!k.sounding(), "silent"); }
  { midi::Keys k; Player p(&k); p.setStepping(true); p.take(msg(midi::CONTROL, 64, 127)); for (int n : {50, 55}) { p.take(msg(midi::ON, n, 9)); p.take(msg(midi::OFF, n)); } p.step(); p.idle(); CHECK(k.sounding() && k.count == 2, "pedal holds the chord"); p.take(msg(midi::CONTROL, 64, 0)); p.idle(); CHECK(!k.sounding() && !k.count, "and lets go"); }
  { Rng r; midi::Keys k; Player p(&k); for (int i = 0; i < 400000; i++) { int n = r.next() % 30 + 40; switch (r.next() % 12) { case 0: p.take(msg(midi::CONTROL, 64, r.next() % 128)); break; case 1: p.setStepping(r.next() & 1); break; case 2: case 3: p.step(); break; case 4: case 5: case 6: p.take(msg(midi::ON, n, 1 + r.next() % 127)); break; default: p.take(msg(midi::OFF, n)); } p.idle(); }
    for (int n = 0; n < 128; n++) p.take(msg(midi::OFF, n)); p.take(msg(midi::CONTROL, 64, 0)); p.idle(); CHECK(!k.sounding() && !k.count, "stuck note"); }
  return finish();
}
