// Pluto Techno: drum machine and acid bass that need no cables. Manual: docs/manuals/techno.md
#include "pluto.h"
#include "frame.h"
#include "playing.h"
#include "sound.h"

BIG_MEMORY(float[DubSpace::N], delayMem);
static Techno techno(delayMem);

void renderAudio(float *left, float *right, int n) { techno.render(left, right, n, outside()); }

struct TechnoSave { // mutes, current bass line, previous bass line
  static constexpr int LINE = 12, SIZE = frame::HEAD + 1 + 2 * LINE + 3 + frame::TAIL;
  static uint32_t check(const uint8_t *b) { return frame::check(b, SIZE, "TE"); }
  static void put(uint8_t *p, const BassLine &l) {
    uint16_t w[4] = {l.on, l.accent, l.slide, l.octave};
    memcpy(p, w, 8);
    memcpy(p + 8, &l.notes, 4);
  }
  static void get(const uint8_t *p, BassLine &l) {
    uint16_t w[4];
    memcpy(w, p, 8);
    memcpy(&l.notes, p + 8, 4);
    l.on = w[0]; l.accent = w[1]; l.slide = w[2]; l.octave = w[3];
  }
};
static Store<TechnoSave> store(1024);
static TechnoPads technoPads;
static bool dirty = false;
static uint32_t editedAt = 0;

static midi::Keys keys; // a keyboard transposes the bass
static synth::Player player(&keys);
static int transpose = 0;

static constexpr float DOUBLE[3] = {0.5f, 1, 2}; // CLOCK while an outside clock leads: half, normal, double
static void clocks(float dt) {
  static synth::Steps position;
  static double lead = 0;
  Groove &g = techno.groove;
  midi::Grid grid = follow.grid(DOUBLE[position.get(value(K_CLOCK), 3)]);
  noInterrupts(); // the audio reads them
  g.target = grid.at;
  g.ledHz = grid.hz;
  g.starts = grid.epoch;
  g.led = grid.on && grid.hz > 0;
  g.halted = grid.halted;
  double at = g.straight();
  float hz = 1 / g.interval;
  interrupts();
  // the audio moves in blocks of 3 ms; the clock we send moves evenly
  lead += dt * hz;
  if (fabs(at - lead) > 1) lead = at; else lead += (at - lead) * fminf(1, dt * 20);
  leadClock(lead, hz);
}
// Drums on channel 10 with the usual General MIDI notes, bass on channel 1.
static void sendPlayed() {
  static const uint8_t DRUM[4] = {36, 38, 42, 56};
  static double off[5];
  static int bass = -1;
  static uint8_t on = 0;
  while (techno.playedOut != techno.playedIn) {
    Techno::Played p = techno.played[techno.playedOut % Techno::PLAYED];
    techno.playedOut = techno.playedOut + 1;
    if (p.drum < 4) {
      if (on >> p.drum & 1) sendNote(10, DRUM[p.drum], 0);
      sendNote(10, DRUM[p.drum], p.velocity);
      off[p.drum] = follow.t + 0.03;
    } else {
      int n = (int)clamp(lroundf(69 + 12 * log2f(p.hz / 440)), 0, 127), was = on >> 4 & 1 ? bass : -1;
      if (was == n) sendNote(1, was, 0);
      sendNote(1, n, p.velocity);
      if (was >= 0 && was != n) sendNote(1, was, 0); // a slide: the notes overlap
      bass = n;
      off[4] = follow.t + p.gate;
    }
    on |= 1 << p.drum;
  }
  for (int i = 0; i < 5; i++)
    if (on >> i & 1 && follow.t >= off[i]) { on &= ~(1 << i); sendNote(i < 4 ? 10 : 1, i < 4 ? DRUM[i] : bass, 0); }
}

static void instrument(float dt) {
  static uint8_t lastGates = 0;
  static float mod[2];
  static uint32_t seen[5], litUntil[5], newLineAt = 0;
  uint32_t now = millis();
  uint8_t rise = gates & ~lastGates;
  lastGates = gates;
  auto in = [](Jack j) { return (bool)(gates >> j & 1); };
  auto plug = [](Jack j) { return (bool)(patched >> j & 1); };
  Groove &g = techno.groove;
  readPorts(dt, [](const midi::Message &m) {
    if (m.channel == 9) return; // channel 10 is for drums
    take(player, m, 0);
    if (m.type == midi::ON) transpose = m.a - 60; // stays after the key is let go
  });

  TechnoPads::Action act = technoPads.update(now, pads);
  if (act != TechnoPads::NONE) {
    if (act != TechnoPads::MUTE) {
      AudioNoInterrupts(); // the audio code reads the line
      if (act == TechnoPads::NEW_LINE) g.newLine(); else g.undo();
      AudioInterrupts();
      newLineAt = now;
    }
    dirty = true;
    editedAt = now;
  }
  g.mutes = technoPads.mutes;
  g.rolls = technoPads.rolls;
  g.bpm = 60 + 120 * value(K_CLOCK);
  g.spread = value(K_SPREAD);
  clocks(dt);
  sendPlayed();
  g.external = plug(J_STEP2);
  g.bassExternal = plug(J_STEP1);
  if (rise >> J_STEP2 & 1) g.pulses = g.pulses + 1;
  if (rise >> J_STEP1 & 1) g.bassPulses = g.bassPulses + 1;
  static Hold fill, shift, accent[2];
  uint32_t steps = g.steps;
  g.fill = fill.tick(in(J_DIR2), steps, 4); // a short pulse gives one beat
  g.shift = shift.tick(in(J_SHUFFLE), steps, 4);
  bool loud[2] = {accent[0].tick(in(J_LEVEL1), steps, 1), accent[1].tick(in(J_LEVEL2), steps, 1)};

  int scale = scaleNow(value(K_SCALE));
  for (int i = 0; i < 4; i++) {
    g.density[i] = value(SEQ2[i]);
    techno.bassHz[i] = noteHz(clamp(quantize(24 + 36 * value(SEQ1[i]), scale) + transpose, 12, 84) + player.bend); // C1 to C4
  }
  const Jack MOD[2] = {J_MOD1, J_MOD2};
  for (int v = 0; v < 2; v++) mod[v] += (in(MOD[v]) - mod[v]) * fminf(1, dt * (in(MOD[v]) ? 80 : 10));
  techno.acid.cutoff = clamp(value(K_VOICE1) + 0.45f * mod[0], 0, 1);
  techno.kit.tone = clamp(value(K_VOICE2) + 0.45f * mod[1], 0, 1);
  techno.acid.wave = voiceSwitch(0);
  techno.kit.kit = voiceSwitch(1);
  techno.width = value(K_WIDTH);
  techno.bassAccent = loud[0];
  techno.drumAccent = loud[1];
  techno.bassLevel = plug(J_LEVEL1) && !loud[0] ? 0.6f : 1;
  techno.drumLevel = plug(J_LEVEL2) && !loud[1] ? 0.7f : 1;
  techno.space.time = value(K_TIME);
  techno.space.intensity = value(K_INTENSITY);
  cvOut(0, 69 + 12 * log2f(techno.acid.target / 440));
  updateVolume();

  // Moons: a 15 ms pulse for every kick, snare, hat, percussion hit, and bar
  uint32_t bits = (scale + 1) & 7;
  for (int i = 0; i < 5; i++) {
    if (techno.hits[i] != seen[i]) { seen[i] = techno.hits[i]; litUntil[i] = now + 15; }
    if ((int32_t)(litUntil[i] - now) > 0) bits |= 1u << MOON_LED[i] | 1u << (16 + i);
  }
  uint8_t lit[4];
  bool flash = newLineAt && now - newLineAt < 400;
  for (int i = 0; i < 4; i++) {
    bool hit = now - (litUntil[i] - 15) < 60 && litUntil[i];
    lit[i] = flash ? 255 : technoPads.mutes >> i & 1 ? 0 : hit ? 255 : 25;
  }
  padLeds(lit);
  if (g.step >= 0) bits |= 1u << SEQ2_LED[g.step / 4]; // which beat of the bar
  if (value(K_TIME) < 0.48f) bits |= 1u << 3;           // TIME LED: reverb side
  if (!in(J_STEP1)) bits |= 1u << 21;                  // STEP INVERT
  if (techno.acid.gateLeft > 0) bits |= 1u << 22;      // THRESHOLD: bass gate
  if (pads) bits |= 1u << 23;                          // TOUCH
  showBits(bits);
}

static void save() {
  store.run();
  if (store.busy() || !dirty || millis() - editedAt < 3000) return;
  dirty = false;
  memset(store.image, 0, sizeof store.image);
  uint8_t *p = store.image + frame::HEAD;
  p[0] = technoPads.mutes;
  TechnoSave::put(p + 1, techno.groove.line);
  TechnoSave::put(p + 1 + TechnoSave::LINE, techno.groove.previous);
  frame::seal(store.image, TechnoSave::SIZE, "TE", ++store.serial);
  store.start();
}

static void status() {
  const Groove &g = techno.groove;
  Serial.printf("bpm %.1f step %d steps %lu mutes %x hits %lu %lu %lu %lu bars %lu save %lu%s\n", g.bpm, g.step, g.steps, g.mutes,
                techno.hits[0], techno.hits[1], techno.hits[2], techno.hits[3], techno.hits[4], store.serial, dirty ? " (pending)" : "");
  Serial.printf("line %04x %04x %04x %04x %08lx previous %04x density %.2f %.2f %.2f %.2f bass %.1f Hz\n", g.line.on, g.line.accent,
                g.line.slide, g.line.octave, g.line.notes, g.previous.on, g.density[0], g.density[1], g.density[2], g.density[3], techno.acid.target);
  Serial.printf("transpose %d keys %d bend %.2f place %.2f\n", transpose, keys.count, player.bend, g.straight());
  linkStatus();
}

void setup() {
  beginPluto();
  memset(delayMem, 0, sizeof delayMem); // DMAMEM is not cleared at boot
  techno.groove.rng.s ^= ARM_DWT_CYCCNT | 1;
  if (store.load()) {
    const uint8_t *p = store.image + frame::HEAD;
    technoPads.mutes = p[0] & 15;
    TechnoSave::get(p + 1, techno.groove.line);
    TechnoSave::get(p + 1 + TechnoSave::LINE, techno.groove.previous);
  }
  instrument(0); // knob settings before the first step
  Serial8.begin(31250); // MIDI jacks
  beginAudio();
}

void loop() {
  static uint32_t last = micros();
  scanInputs(false);
  uint32_t now = micros();
  instrument((now - last) * 1e-6f);
  last = now;
  save();
  serialCommands("TECHNO", status);
}
