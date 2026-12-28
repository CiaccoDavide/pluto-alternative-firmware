// Read-only backup of the Pluto (Teensy 4.1) EEPROM.
// Never writes EEPROM or flash, and leaves every GPIO in its reset state.
// Repeats the dump every 3 s, so the host only has to listen.
#include <Arduino.h>
#include <avr/eeprom.h>

static const uint32_t RAW_BASE = 0x607C0000; // flash behind the EEPROM emulation
static const uint32_t RAW_SIZE = 0x3F000;    // 63 sectors of 4 KB

static uint32_t crc;
static void crcByte(uint8_t b) {
  crc ^= b;
  for (int i = 0; i < 8; i++) crc = (crc >> 1) ^ (0xEDB88320 & -(crc & 1));
}

template <typename F> static void dump(const char *name, uint32_t size, F get) {
  static const char hex[] = "0123456789abcdef";
  crc = 0xFFFFFFFF;
  Serial.printf("BEGIN %s %lu\n", name, size);
  for (uint32_t i = 0; i < size; i += 32) {
    char line[66];
    int n = 0;
    for (uint32_t j = i; j < i + 32 && j < size; j++) {
      uint8_t b = get(j);
      crcByte(b);
      line[n++] = hex[b >> 4];
      line[n++] = hex[b & 15];
    }
    line[n++] = '\n';
    Serial.write(line, n);
  }
  Serial.printf("END %s %08lx\n", name, ~crc);
}

void setup() { Serial.begin(115200); }

void loop() {
  if (Serial) {
    dump("eeprom", E2END + 1, [](uint32_t a) { return eeprom_read_byte((const uint8_t *)a); });
    dump("raw", RAW_SIZE, [](uint32_t a) { return *(volatile const uint8_t *)(RAW_BASE + a); });
    Serial.flush();
  }
  delay(3000);
}
