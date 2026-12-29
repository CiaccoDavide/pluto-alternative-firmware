// Pluto+: 16-step sequencing for both voices. Manual: docs/manuals/plus.md
#include "pluto.h"
#include "playing.h"
#include "plus.h"

BIG_MEMORY(float[Effects::N], delayMem);
static Voice voice[2];
static Effects fx(delayMem);

void renderAudio(float *left, float *right, int n) {
  voice[0].render(left, n);
  voice[1].render(right, n);
  for (int i = 0; i < n; i++) left[i] = (left[i] + right[i]) * 0.5f;
  fx.render(left, n);
  memcpy(right, left, n * sizeof *left);
}

static Moons moons;
static Plus plus;
static Rng rng;

static Store<Save> store(256);

// Saves 3 s after the last edit.
static void savePatterns() {
  store.run();
  if (store.busy() || !plus.dirty || millis() - plus.editedAt < 3000) return;
  plus.dirty = false;
  Save::encode(store.image, plus.track, ++store.serial);
  store.start();
}

static midi::Keys keys;
static synth::Player player(&keys);
static Duo duo;
static uint16_t chord = 0;             // notes held, as a scale
static int sentNote[2] = {-1, -1};
static void send(int v, float note) { // sequences 1 and 2 on channels 1 and 2; -1: ends the note
  if (sentNote[v] >= 0) sendNote(v + 1, sentNote[v], 0);
  sentNote[v] = note < 0 ? -1 : (int)lroundf(clamp(note, 0, 127));
  if (sentNote[v] >= 0) sendNote(v + 1, sentNote[v], 100);
}
static void hear(const midi::Message &m) {
  take(player, m, 0);
  if (m.type == midi::ON) duo.press(m.a, m.b);
}

static float pickNote(const Track &t) {
  float k = t.note[t.step];
  if (k > 0.99f) k = rng.uni(); // fully right: random note
  int scale = scaleNow(value(K_SCALE));
  return quantizeTo(36 + k * 48, scale == SCALES - 1 && chord ? chord : SCALE[scale]);
}
static void panelKnobs(float *k, float *voice) {
  for (int i = 0; i < 4; i++) { k[i] = value(SEQ1[i]); k[4 + i] = value(SEQ2[i]); }
  voice[0] = value(K_VOICE1);
  voice[1] = value(K_VOICE2);
}

static void instrument(float dt) {
  static uint8_t lastGates = 0, lastPads = 0;
  static bool lastLevel[2];
  static float note[2] = {36, 36}, modEnv[2];
  uint8_t rise = gates & ~lastGates, padRise = pads & ~lastPads;
  lastGates = gates;
  lastPads = pads;
  auto in = [](Jack j) { return gates >> j & 1; };
  auto plug = [](Jack j) { return patched >> j & 1; };

  readPorts(dt, hear);
  if (keys.count || !keys.pedal) chord = 0;
  for (int i = 0; i < keys.count; i++) chord |= 1 << keys.down[i] % 12;
  duo.release([](int n) { return keys.isDown(n) || keys.pedal; }, keys.count ? keys.down[keys.count - 1] : -1, keys.lastVelocity);

  static uint32_t starts = 0;
  midi::Grid grid = stepGrid();
  moons.tick(dt, value(K_CLOCK), value(K_SPREAD), value(K_WIDTH), in(J_SHUFFLE), grid);
  leadClock(moons.count + (double)moons.phase, moons.hz);
  if (grid.epoch != starts) { // Start: the next step is step 1
    starts = grid.epoch;
    for (Track &t : plus.track) { t.step = t.length - 1; t.dir = t.reverseAt >> t.step & 1 ? -1 : 1; }
  }

  float k[8], vk[2];
  panelKnobs(k, vk);
  plus.update(millis(), pads, plug(J_STEP1), k, vk);
  Track *tr = plus.track;

  // Sequence 1: STEP input, or the pads as a small keyboard. Sequence 2: STEP input;
  // DIRECTION reverses it, or picks random steps when STEP is unpatched.
  bool sound[2] = {false, false}, retrig[2] = {false, false};
  const bool seqOn[2] = {(bool)plug(J_STEP1), (bool)plug(J_STEP2)};
  if (!seqOn[0] && padRise) { tr[0].step = __builtin_ctz(padRise); tr[0].dir = 1; sound[0] = true; }
  if (seqOn[1]) tr[1].dir = in(J_DIR2) ? -1 : 1;
  else if (rise >> J_DIR2 & 1) { tr[1].step = rng.next() % tr[1].length; sound[1] = true; }
  for (int v = 0; v < 2; v++) {
    if (seqOn[v]) {
      if (rise >> (v ? J_STEP2 : J_STEP1) & 1) sound[v] = tr[v].advance(rng);
      else retrig[v] = tr[v].tick(dt);
    } else {
      tr[v].muted = false;
      tr[v].ratchets = 1;
      tr[v].fresh = true;
    }
  }

  bool level[2] = {plug(J_LEVEL1) ? in(J_LEVEL1) && !tr[0].muted : seqOn[0] ? tr[0].gate(in(J_STEP1)) : pads != 0,
                   plug(J_LEVEL2) ? in(J_LEVEL2) && !tr[1].muted : seqOn[1] && tr[1].gate(in(J_STEP2))};
  if (testing()) level[0] = level[1] = true;
  // A key plays the voice until a pad, a cable or the step's knob takes it back
  static bool played[2];
  static float knobWas[2];
  static uint32_t keyStarts[2];
  bool struck[2] = {false, false};
  for (int v = 0; v < 2; v++) {
    duo.use(v, !seqOn[v]);
    if (duo.starts[v] != keyStarts[v]) { keyStarts[v] = duo.starts[v]; played[v] = struck[v] = true; knobWas[v] = tr[v].note[tr[v].step]; }
    if (sound[v] || seqOn[v] || (duo.key[v] < 0 && fabsf(tr[v].note[tr[v].step] - knobWas[v]) > 0.02f)) played[v] = struck[v] = false;
    if (played[v] && !(v ? plug(J_LEVEL2) : plug(J_LEVEL1))) level[v] = level[v] || duo.key[v] >= 0;
  }
  const Jack mod[2] = {J_MOD1, J_MOD2};
  const bool levelPlug[2] = {(bool)plug(J_LEVEL1), (bool)plug(J_LEVEL2)};
  for (int v = 0; v < 2; v++) {
    // a muted step keeps the previous pitch, so the last note can ring out
    if (played[v]) { if (duo.key[v] >= 0) note[v] = duo.key[v]; }
    else if (sound[v] || (!tr[v].muted && tr[v].note[tr[v].step] <= 0.99f)) note[v] = pickNote(tr[v]);
    voice[v].mode = voiceSwitch(v);
    voice[v].hz = noteHz(note[v] + player.bend);
    voice[v].loud = (played[v] ? 0.3f + 0.7f * duo.velocity[v] / 127 : 1) * player.volume * player.expression;
    modEnv[v] += (in(mod[v]) - modEnv[v]) * fminf(1, dt * (in(mod[v]) ? 60 : 8));
    voice[v].timbre = clamp(plus.timbre[v] + 0.6f * modEnv[v], 0, 1);
    voice[v].gate = level[v];
    bool padNote = v == 0 && !seqOn[0] && !levelPlug[0] && padRise;
    bool again = !levelPlug[v] && (retrig[v] || (seqOn[v] && sound[v]));
    bool hit = (level[v] && !lastLevel[v]) || padNote || again || (struck[v] && !levelPlug[v]);
    if (hit) voice[v].trigs = voice[v].trigs + 1;
    if (hit && !played[v] && level[v]) send(v, note[v]);
    else if ((!level[v] || played[v]) && sentNote[v] >= 0) send(v, -1);
    lastLevel[v] = level[v];
    cvOut(v, note[v]);
  }
  fx.intensity = value(K_INTENSITY);
  fx.time = value(K_TIME);
  fx.sixteenth = sixteenth();
  updateVolume();

  uint32_t sr = 0;
  for (int i = 0; i < 5; i++)
    if (moons.gate[i]) sr |= 1u << MOON_LED[i] | 1u << (16 + i);
  if (!in(J_STEP1)) sr |= 1u << 21;                          // STEP INVERT
  if (tr[0].note[tr[0].step] > 0.5f) sr |= 1u << 22;        // THRESHOLD
  if (pads) sr |= 1u << 23;                                  // TOUCH
  // LEDs under the sequence knobs: steps, or a readout while editing
  uint8_t lit1[4], lit2 = 1 << (tr[1].step & 3);
  bool here = tr[0].step / 4 == plus.page, blink = millis() / 125 & 1;
  for (int i = 0; i < 4; i++) {
    lit1[i] = i == (tr[0].step & 3) ? (here ? 255 : 90) : (tr[0].reverseAt >> (plus.page * 4 + i) & 1) ? 12 : 0;
    if (pads && seqOn[0]) lit1[i] = i == plus.page && (!plus.layer2 || blink) ? 255 : 0;
  }
  if (plus.show == Plus::LENGTH) {
    int n = plus.showValue;
    for (int i = 0; i < 4; i++) lit1[i] = i <= (n - 1) / 4 ? 255 : 0;
    lit2 = (1 << ((n - 1) % 4 + 1)) - 1;
  } else if (plus.show == Plus::MOD) {
    int n = modRatchets(plus.showValue);
    float c = modChance(plus.showValue);
    for (int i = 0; i < 4; i++) lit1[i] = n > 1 ? (i < n ? 255 : 0) : (i < c * 4 ? 25 : 0);
  } else if (plus.show == Plus::RESET) {
    for (auto &l : lit1) l = blink ? 255 : 0;
    lit2 = blink ? 15 : 0;
  }
  for (int i = 0; i < 4; i++)
    if (lit2 >> i & 1) sr |= 1u << SEQ2_LED[i];
  sr |= ((scaleNow(value(K_SCALE)) + 1) & 7);               // SCALE LEDs: binary
  if (value(K_TIME) < 0.48f) sr |= 1u << 3;                   // TIME LED: reverb side
  showBits(sr);
  padLeds(lit1);
}

static void status() {
  Serial.printf("steps %d %d notes %.1f %.1f Hz clock %lu\n", plus.track[0].step, plus.track[1].step, voice[0].hz, voice[1].hz,
                moons.count);
  Serial.printf("page %d layer %d lengths %d %d save %lu%s\n", plus.page + 1, plus.layer2 + 1, plus.track[0].length,
                plus.track[1].length, store.serial, plus.dirty || store.busy() ? " (pending)" : "");
  for (const Track &t : plus.track) {
    for (int i = 0; i < 16; i++) Serial.printf("%d/%d ", (int)lroundf(t.note[i] * 1023), (int)lroundf(t.mod[i] * 255));
    Serial.printf("reverse %04x\n", t.reverseAt);
  }
  Serial.printf("keys %d voices %d %d bend %.2f\n", keys.count, duo.key[0], duo.key[1], player.bend);
  linkStatus();
}

void setup() {
  beginPluto();
  memset(delayMem, 0, sizeof delayMem); // DMAMEM is not cleared at boot
  rng.s ^= ARM_DWT_CYCCNT | 1;
  float k[8], vk[2];
  panelKnobs(k, vk);
  bool loaded = store.load();
  if (loaded) Save::decode(store.image, plus.track);
  plus.begin(k, vk, loaded);
  Serial8.begin(31250); // MIDI jacks
  beginAudio();
}

void loop() {
  static uint32_t last = micros();
  scanInputs(false);
  uint32_t now = micros();
  instrument((now - last) * 1e-6f);
  last = now;
  savePatterns();
  serialCommands("PLUS", status);
}
