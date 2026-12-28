#pragma once
#include <stdint.h>
struct SimEeprom {
  static uint8_t data[4284];
  static uint32_t writes;
  uint8_t read(int i) { return data[i]; }
  void update(int i, uint8_t v) { if (data[i] != v) { data[i] = v; writes++; } }
};
inline SimEeprom EEPROM;
