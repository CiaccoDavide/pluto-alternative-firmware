// Pluto Orbita: a swarm of tones with gravity and a memory for favourite notes, played over MIDI. Manual: docs/manuals/orbita.md
#include "fastscan.h"
#include "playing.h"
#include "orbita.h"

BIG_MEMORY(orbita::Memory, memory);
static orbita::Instrument inst(&memory);
static synth::Player player(&inst.keys);
static Store<orbita::Habit> store(2048);
static uint32_t savedAt = 0, wipedAt = 0;

void renderAudio(float *left, float *right, int n) { inst.outside = outside(); inst.render(left, right, n); }

static void save() {
  memset(store.image, 0, sizeof store.image);
  noInterrupts();
  inst.habit.put(store.image);
  interrupts();
  frame::seal(store.image, orbita::Habit::SIZE, "OR", ++store.serial);
  store.start();
  savedAt = millis();
}
static void keep() { // the memory chip wears out, so rarely, and only what is worth it
  store.run();
  if (!store.busy() && millis() - savedAt > 300000 && inst.habit.differs(store.image)) save();
}

static synth::Latch latch[4];
static synth::Rise nextNote, collide;
static float centred(const ModInput &m) { return m.lfo ? 2 * m.out - 1 : m.out; } // a moon swings both ways, a gate goes one way
static bool used(int jack) { return (patched >> jack & 1) || mods[jack].lfo; }
// How fast Pluto's real moons go round, compared with Charon: Styx, Nix, Kerberos, Hydra
static const float ORBITS[5] = {1, 1 / 3.16f, 1 / 3.89f, 1 / 5.04f, 1 / 5.98f};

static void instrument(float dt) {
  uint32_t now = millis();
  readMods(dt);
  float spread = value(K_SPREAD); // left: random. Noon: the real orbits. Right: in step
  midi::Grid grid = cycleGrid();
  if (inst.warp < 0.99f) grid.halted = true; // slow time: at the tempo of the clock, but not in step
  moons.move(dt * inst.warp, value(K_CLOCK), spread > 0.98f ? 0 : clamp(1 - (spread - 0.54f) / 0.46f, 0, 1), clamp((0.46f - spread) / 0.4f, 0, 1), value(K_WIDTH), 0, grid);
  readMidi(player, 0, dt);

  bool step = used(J_STEP1);
  noInterrupts();
  player.setStepping(step);
  if (nextNote(mods[J_STEP1].out) && step) player.step();
  player.idle();
  interrupts();

  auto &p = inst.play;
  p.pull = clamp(value(SEQ1[0]) + 0.35f * centred(mods[J_LEVEL2]), 0, 1);
  p.orbit = clamp(value(SEQ1[1]) + 0.35f * centred(mods[J_MOD2]) + 0.6f * player.wheel, 0, 1);
  p.light = clamp(value(SEQ1[2]) + 0.35f * centred(mods[J_MOD1]), 0, 1);
  p.hollow = value(SEQ1[3]);
  p.swell = value(SEQ2[0]);
  p.escape = value(SEQ2[1]);
  p.cloud = value(SEQ2[2]);
  p.memory = value(SEQ2[3]);
  p.matter = value(K_VOICE1);
  p.tides = clamp(value(K_VOICE2) + 0.6f * mods[J_SHUFFLE].out, 0, 1);
  p.tuning = value(K_SCALE);
  p.path = voiceSwitch(0);            // orbits: round, elliptic, chaotic
  p.share = voiceSwitch(1);           // who gets the tones: all, the newest key, the lowest key
  p.pan = 0.5f + 0.45f * centred(mods[J_DIR2]);
  if (collide(mods[J_STEP2].out)) p.hits = p.hits + 1;
  p.bend = player.bend;
  p.pressure = player.channel;
  for (int i = 0; i < orbita::PLANETS; i++) p.touch[i] = player.touch[inst.keys.voice[i].note & 127];
  for (int i = 0; i < 5; i++) p.moon[i] = moons.value[i];
  p.volume = player.volume * player.expression * (used(J_LEVEL1) ? mods[J_LEVEL1].out : 1);
  p.time = value(K_TIME);
  p.intensity = value(K_INTENSITY);
  bool active[4], every = pads == 15;
  static uint32_t everySince = 0;
  static bool wiped = false;
  for (int i = 0; i < 4; i++) { active[i] = latch[i].update(pads >> i & 1, now) && !every; if (every) latch[i].on = latch[i].stays = false; }
  if (!every) { everySince = now; wiped = false; }
  if (every && !wiped && now - everySince > 3000 && !store.busy()) { // all four pads for 3 seconds: forget
    noInterrupts();
    inst.habit.clear();
    interrupts();
    wiped = true;
    wipedAt = now | 1;
    save();
  }
  p.bang = active[0];
  p.hole = active[1];
  p.weightless = active[2];
  p.slow = active[3];
  updateVolume();

  uint8_t lit[4];
  for (int i = 0; i < 4; i++) lit[i] = active[i] || (wipedAt && now - wipedAt < 1200 && (now / 100) & 1) ? 255 : 0;
  padLeds(lit);
  int cloud = 0;
  for (auto &t : inst.tone) cloud += t.planet < 0 && t.amp > 0.002f;
  uint32_t bits = 1u << p.path;                           // SCALE lights: the kind of orbit
  if (cloud > orbita::TONES / 8) bits |= 1u << 3;         // TIME: the cloud sounds
  for (int i = 0; i < 4; i++) if (inst.planet[i].live) bits |= 1u << SEQ2_LED[i]; // a planet for each key
  bool held = inst.keys.count > 0;
  if (!held) bits |= 1u << 21;                            // STEP INVERT: nobody plays
  if (inst.keys.lastVelocity >= 90) bits |= 1u << 22;     // THRESHOLD: the last note was a hard one
  if (held) bits |= 1u << 23;                             // TOUCH: a key is held
  panelBits = bits;
  dacOut(0, (int)(moons.value[0] * 4095));
  dacOut(1, (int)(moons.value[1] * 4095));
}

static void status() {
  static uint32_t last = 0, lastF = 0;
  uint32_t now = millis(), f = frames;
  auto &p = inst.play;
  Serial.printf("midi jack %lu usb %lu strays %lu keys %d pedal %d stepping %d steps %lu frames/s %lu scan max %.1f us\n", fromJack, fromUsb, cable.strays, inst.keys.count,
                inst.keys.pedal, player.stepping, player.steps, (uint32_t)((f - lastF) * 1000ull / max(1ul, now - last)), scanMax / 600.0f);
  last = now; lastF = f; scanMax = 0;
  Serial.printf("pull %.2f orbit %.2f light %.2f hollow %.2f swell %.2f escape %.2f cloud %.2f memory %.2f hits %lu\n", p.pull, p.orbit, p.light, p.hollow, p.swell, p.escape, p.cloud, p.memory, p.hits);
  Serial.printf("matter %.2f tides %.2f tuning %.2f path %d share %d pan %.2f pressure %.2f loud %.2f bend %.2f time %.2f intensity %.2f effects %d%d%d%d\n", p.matter, p.tides, p.tuning, p.path,
                p.share, p.pan, p.pressure, p.volume, p.bend, p.time, p.intensity, p.bang, p.hole, p.weightless, p.slow);
  int best = 0, ghosts = 0;
  for (int i = 0; i < orbita::Habit::KEYS; i++) if (inst.habit.weight[i] > inst.habit.weight[best]) best = i;
  for (auto &t : inst.tone) ghosts += t.planet < 0 && t.ghost;
  Serial.printf("tones %d of %d ghosts %d moves %lu favourite %d weight %.3f saves %lu%s\n", inst.busy(), inst.active, ghosts, inst.moves, best + orbita::Habit::FIRST, inst.habit.weight[best], store.serial, store.busy() ? " (saving)" : "");
  // the whole swarm, four characters per tone from '0' up: pitch (two, in 1/32 semitone from note 12), loudness, left to right
  char swarm[orbita::TONES * 4 + 1], *c = swarm;
  for (auto &t : inst.tone) {
    float level = sqrtf(t.left * t.left + t.right * t.right), note = t.step > 0 ? 69 + 12 * log2f(t.step * SR / 440) : 12;
    int v = (int)(clamp((note - 12) * 32, 0, 4095)), l = level < 1e-5f ? 0 : (int)clamp(sqrtf(level) * 80, 1, 63);
    *c++ = '0' + (v >> 6); *c++ = '0' + (v & 63); *c++ = '0' + l;
    *c++ = '0' + (level > 0 ? (int)(63 * t.right * t.right / (level * level)) : 32); // equal power: left and right are roots
  }
  *c = 0;
  Serial.print("swarm ");
  Serial.println(swarm);
  Serial.print("voices");
  for (int i = 0; i < orbita::PLANETS; i++) Serial.printf(" %d%s", inst.keys.voice[i].note, inst.keys.voice[i].gate ? "*" : "");
  Serial.print(" planets");
  for (auto &o : inst.planet) Serial.printf(" %.3f", o.note + o.off);
  Serial.print(" moons");
  for (int i = 0; i < 5; i++) Serial.printf(" %.2f", moons.value[i]);
  Serial.print(" cables");
  for (auto &s : finder.source) Serial.printf(" %d", s);
  Serial.println();
  linkStatus();
}

void setup() {
  beginPluto();
  memset(&memory, 0, sizeof memory);
  memset(store.image, 0, sizeof store.image);
  if (store.load()) inst.habit.get(store.image);
  uint32_t seed = ARM_DWT_CYCCNT | 1;
  moons.ratio = ORBITS;
  moons.rng.s ^= seed;
  streams.rng.s ^= seed * 31;
  inst.rng.s ^= seed * 7;
  Serial8.begin(31250); // MIDI jacks
  beginAudio();
  scanTimer.begin(scanTick, 31.25f);
}

void loop() {
  static uint32_t last = micros(), pass = 0;
  uint32_t now = micros();
  if (now - last < 500) return;
  scanPad(pass++ & 3);
  instrument((now - last) * 1e-6f);
  keep();
  last = now;
  serialCommands("ORBITA", status);
}
