// Pluto Techno: drum machine and acid bass that need no cables. Manual: docs/manuals/techno.md
#include "pluto.h"
#include "frame.h"
#include "sound.h"

DMAMEM static float delayMem[DubSpace::N];
static Techno techno(delayMem);

void renderAudio(float *left, float *right, int n) { techno.render(left, right, n); }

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
  g.bpm = 60 + 120 * knob[K_CLOCK];
  g.spread = knob[K_SPREAD];
  g.external = plug(J_STEP2);
  g.bassExternal = plug(J_STEP1);
  if (rise >> J_STEP2 & 1) g.pulses = g.pulses + 1;
  if (rise >> J_STEP1 & 1) g.bassPulses = g.bassPulses + 1;
  static Hold fill, shift, accent[2];
  uint32_t steps = g.steps;
  g.fill = fill.tick(in(J_DIR2), steps, 4); // a short pulse gives one beat
  g.shift = shift.tick(in(J_SHUFFLE), steps, 4);
  bool loud[2] = {accent[0].tick(in(J_LEVEL1), steps, 1), accent[1].tick(in(J_LEVEL2), steps, 1)};

  int scale = scaleNow();
  for (int i = 0; i < 4; i++) {
    g.density[i] = knob[SEQ2[i]];
    techno.bassHz[i] = noteHz(quantize(24 + 36 * knob[SEQ1[i]], scale)); // C1 to C4
  }
  const Jack MOD[2] = {J_MOD1, J_MOD2};
  for (int v = 0; v < 2; v++) mod[v] += (in(MOD[v]) - mod[v]) * fminf(1, dt * (in(MOD[v]) ? 80 : 10));
  techno.acid.cutoff = clamp(knob[K_VOICE1] + 0.45f * mod[0], 0, 1);
  techno.kit.tone = clamp(knob[K_VOICE2] + 0.45f * mod[1], 0, 1);
  techno.acid.wave = voiceSwitch(0);
  techno.kit.kit = voiceSwitch(1);
  techno.width = knob[K_WIDTH];
  techno.bassAccent = loud[0];
  techno.drumAccent = loud[1];
  techno.bassLevel = plug(J_LEVEL1) && !loud[0] ? 0.6f : 1;
  techno.drumLevel = plug(J_LEVEL2) && !loud[1] ? 0.7f : 1;
  techno.space.time = knob[K_TIME];
  techno.space.intensity = knob[K_INTENSITY];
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
  if (knob[K_TIME] < 0.48f) bits |= 1u << 3;           // TIME LED: reverb side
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
  beginAudio();
}

void loop() {
  static uint32_t last = micros();
  scanInputs(false);
  uint32_t now = micros();
  instrument((now - last) * 1e-6f);
  last = now;
  save();
  while (usbMIDI.read()) {}
  serialCommands("TECHNO", status);
}
