#include "util.h"
#include "midi.h"
#include "dsp.h"
#include <set>
using namespace midi;
static std::vector<Message> parse(std::vector<int> bytes) { Parser p; Message m; std::vector<Message> v; for (int b : bytes) if (p.feed(b, m)) v.push_back(m); return v; }
static bool is(const Message &m, int t, int c, int a, int b) { return m.type == t && m.channel == c && m.a == a && m.b == b; }
int main() {
  { auto v = parse({0x90, 60, 100, 64, 101, 60, 0, 0x81, 64, 5}); CHECK(v.size() == 4 && is(v[0], ON, 0, 60, 100) && is(v[1], ON, 0, 64, 101) && is(v[2], OFF, 0, 60, 0) && is(v[3], OFF, 1, 64, 5), "running status, velocity 0"); }
  { auto v = parse({0x90, 0xF8, 60, 0xFE, 100, 0xF8, 0xF8, 61, 0xFA, 99}); CHECK(v.size() == 2 && is(v[0], ON, 0, 60, 100) && is(v[1], ON, 0, 61, 99), "clock inside messages"); }
  { auto v = parse({60, 100, 0xF0, 1, 2, 3, 0xF8, 4, 0xF7, 5, 0xC2, 7, 8, 0xD0, 90, 0xE1, 0, 64, 0xB0, 1, 127}); CHECK(v.size() == 5 && is(v[0], PROGRAM, 2, 7, 0) && is(v[1], PROGRAM, 2, 8, 0) && is(v[2], PRESSURE, 0, 90, 0) && is(v[3], BEND, 1, 0, 64) && is(v[4], CONTROL, 0, 1, 127), "%zu messages", v.size()); }
  { auto v = parse({0x90, 60, 0x90, 61, 100, 0xF3, 5, 62, 100, 0x90, 63, 1}); CHECK(v.size() == 2 && v[0].a == 61 && v[1].a == 63, "broken message is dropped, system message ends running status"); }
  { Keys k; for (int n = 60; n < 65; n++) k.on(n, n); std::set<int> s; for (auto &v : k.voice) s.insert(v.note); CHECK(s.size() == 5 && k.count == 5, "five voices"); k.off(62); int i = k.start(70, 1); CHECK(k.voice[i].gate && i == 2, "a released voice is reused first"); i = k.start(71, 1); CHECK(i == 0, "then the oldest"); i = k.start(63, 9); CHECK(i == 3 && k.voice[3].starts == 2, "the same note keeps its voice"); }
  { Keys k; k.on(60, 1); k.setPedal(true); k.off(60); CHECK(k.sounding(), "pedal holds"); k.on(62, 1); k.setPedal(false); CHECK(k.voice[1].gate && !k.voice[0].gate, "pedal up releases only lifted keys"); k.panic(); CHECK(!k.sounding() && !k.count, "panic"); }
  { auto v = parse({0x90, 60, 1, 0xF2, 0xF8, 5, 2, 7, 0x90, 61, 1}); CHECK(v.size() == 3 && v[1].type == SONG && v[1].a == 5 && v[1].b == 2 && v[2].a == 61, "song position"); }
  Rng r; // random playing: a voice sounds only for a key that is down or held by the pedal
  { Keys k; std::set<int> down; for (int i = 0; i < 300000; i++) { int n = 36 + r.next() % 48; switch (r.next() % 9) { case 0: k.setPedal(!k.pedal); break; case 1: case 2: case 3: case 4: if (down.size() < 20) { k.on(n, 1 + r.next() % 127); down.insert(n); } break; default: k.off(n); down.erase(n); }
      if (!k.pedal) for (auto &v : k.voice) CHECK(!v.gate || down.count(v.note), "stuck note"); CHECK(k.count == (int)down.size(), "keys %d %zu", k.count, down.size()); }
    for (int n = 0; n < 128; n++) k.off(n); k.setPedal(false); CHECK(!k.sounding() && !k.count, "silence at the end"); }
  { Keys k; for (int n = 0; n < 100; n++) k.on(n, 1); CHECK(k.count == Keys::MAX, "too many keys"); for (int n = 0; n < 128; n++) k.off(n); CHECK(!k.count && !k.sounding(), "all released"); }
  { Parser p; Message m; for (int i = 0; i < 1000000; i++) if (p.feed(r.next() >> 9, m)) CHECK(m.a < 128 && m.b < 128 && m.channel < 16 && m.type >= 0x80, "garbage gives valid messages"); }
  return finish();
}
