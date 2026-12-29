// All firmwares in one. Hold pads while switching on to choose; without a pad, the last one starts again.
// The firmwares are the same source files as the single builds. To add one: include it below, add it to
// FIRMWARES and to CHOICES in select.h, and give it a free EEPROM area.
#define PLUTO_ALL
#include "pluto.h"
#include "select.h"
#include "frame.h"
#include "playing.h"
#include "../plus/plus.h"
#include "../drone/drone.h"
#include "fastscan.h"
#include "playing.h"
#include "../techno/sound.h"
#include "../turing/turing.h"
#include "../saudade/saudade.h"
#include "../kometa/kometa.h"
#include "../marea/marea.h"
#include "../prisma/prisma.h"
#include "../velluto/velluto.h"
#include "../orbita/orbita.h"

// Only one firmware runs, so all use the same effects memory. BIG_MEMORY checks that it is large enough.
DMAMEM alignas(32) static uint8_t bigMemory[sizeof(saudade::Memory)];

namespace fw_plus {
#include "../plus/main.cpp"
}
namespace fw_drone {
#include "../drone/main.cpp"
}
namespace fw_techno {
#include "../techno/main.cpp"
}
namespace fw_turing {
#include "../turing/main.cpp"
}
namespace fw_saudade {
#include "../saudade/main.cpp"
}
namespace fw_kometa {
#include "../kometa/main.cpp"
}
namespace fw_marea {
#include "../marea/main.cpp"
}
namespace fw_prisma {
#include "../prisma/main.cpp"
}
namespace fw_velluto {
#include "../velluto/main.cpp"
}
namespace fw_orbita {
#include "../orbita/main.cpp"
}

struct Firmware { void (*setup)(), (*loop)(), (*render)(float *, float *, int); };
#define FIRMWARE(n) {n::setup, n::loop, n::renderAudio}
static const Firmware FIRMWARES[] = {FIRMWARE(fw_plus), FIRMWARE(fw_drone), FIRMWARE(fw_techno), FIRMWARE(fw_turing), FIRMWARE(fw_saudade), FIRMWARE(fw_kometa), FIRMWARE(fw_marea), FIRMWARE(fw_prisma), FIRMWARE(fw_velluto), FIRMWARE(fw_orbita)}; // order of CHOICES
static_assert(sizeof FIRMWARES / sizeof *FIRMWARES == CHOICE_COUNT, "CHOICES and FIRMWARES differ");

static const Firmware *running = nullptr;
void renderAudio(float *left, float *right, int n) { running->render(left, right, n); } // called only after a firmware's setup()

static Store<SelectSave> choiceStore(128);
static Remembered memory;
static Selector *selector = nullptr;
static uint32_t measured[4], firstMeasured[4];
static uint8_t held = 0;

static void measure() {
  for (auto &m : measured) m = 0;
  for (int n = 0; n < 8; n++)
    for (int i = 0; i < 4; i++) { measured[i] += padCycles(i); delayMicroseconds(50); }
  for (auto &m : measured) m /= 8;
}
static void remember() {
  memset(choiceStore.image, 0, sizeof choiceStore.image);
  memory.put(choiceStore.image);
  frame::seal(choiceStore.image, SelectSave::SIZE, "SE", ++choiceStore.serial);
  choiceStore.start();
  while (choiceStore.busy()) choiceStore.run(); // nothing plays yet
}
static void startFirmware(int choice) { // the pads are free here, or were misread
  measure();
  bool save = memory.learn(measured) || CHOICES[choice].id != memory.id || !choiceStore.serial; // or nothing saved yet
  memory.id = CHOICES[choice].id;
  if (save) remember();
  running = &FIRMWARES[choice];
  running->setup(); // measures the pads once more
}

static void startStatus() {
  Serial.printf("start pads %lu %lu %lu %lu idle %d %d %d %d chosen %x last %d save %lu\n", firstMeasured[0], firstMeasured[1], firstMeasured[2],
                firstMeasured[3], memory.idle[0], memory.idle[1], memory.idle[2], memory.idle[3], selector ? selector->pads : 0, memory.id, choiceStore.serial);
}
#ifdef MUTED
static void restartAs(int choice) { // unattended checks cannot hold a pad
  if (choice >= CHOICE_COUNT) return;
  memory.id = CHOICES[choice].id;
  remember();
  SCB_AIRCR = 0x05FA0004;
}
#endif
static void noStatus() {}

void setup() {
  beginPins();
  statusHook = startStatus;
#ifdef MUTED
  restartHook = restartAs;
#endif
  delay(5);
  if (choiceStore.load()) memory.get(choiceStore.image);
  measure();
  memcpy(firstMeasured, measured, sizeof measured);
  held = memory.held(measured, 0);
  if (!held) return startFirmware(choiceById(memory.id));
  static Selector s(held, millis());
  selector = &s;
}

void loop() {
  if (running) return running->loop();
  delay(2);
  measure();
  held = memory.held(measured, held);
  uint32_t now = millis();
  Selector::State state = selector->update(held, now);
  uint8_t on = state == Selector::WAIT ? selector->lights(now) : 0, level[4];
  for (int i = 0; i < 4; i++) level[i] = on >> i & 1 ? 255 : 0;
  padLeds(level);
  serialCommands("SELECT", noStatus);
  if (state == Selector::WAIT) return;
  int choice = state == Selector::DONE ? choiceFor(selector->pads) : -1;
  silentUntil = millis() + 400;
  startFirmware(choice >= 0 ? choice : choiceById(memory.id));
}
