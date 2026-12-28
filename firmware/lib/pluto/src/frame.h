// Envelope for saved data: 2-byte ID, version, serial number, payload, CRC-32. No Arduino dependency.
#pragma once
#include <stdint.h>
#include <string.h>

namespace frame {
constexpr int HEAD = 8, TAIL = 4;
inline uint32_t crc(const uint8_t *b, int n) {
  uint32_t c = 0xFFFFFFFF;
  while (n--) { c ^= *b++; for (int i = 0; i < 8; i++) c = c >> 1 ^ (0xEDB88320 & -(c & 1)); }
  return ~c;
}
// Fills in everything around the payload, which starts at b + HEAD.
inline void seal(uint8_t *b, int size, const char *id, uint32_t serial) {
  b[0] = id[0]; b[1] = id[1]; b[2] = 1; b[3] = 0;
  memcpy(b + 4, &serial, 4);
  uint32_t c = crc(b, size - TAIL);
  memcpy(b + size - TAIL, &c, 4);
}
// Serial number, or 0 if the data is not valid.
inline uint32_t check(const uint8_t *b, int size, const char *id) {
  uint32_t c, s;
  memcpy(&c, b + size - TAIL, 4);
  memcpy(&s, b + 4, 4);
  return b[0] == id[0] && b[1] == id[1] && b[2] == 1 && c == crc(b, size - TAIL) ? s : 0;
}
} // namespace frame
