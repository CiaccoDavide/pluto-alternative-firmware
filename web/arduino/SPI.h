#pragma once
#define MSBFIRST 1
#define SPI_MODE0 0
struct SPISettings { SPISettings(int, int, int) {} };
struct SimSpi { // the CV outputs are not simulated
  void begin() {}
  void beginTransaction(SPISettings) {}
  void transfer16(int) {}
  void endTransaction() {}
};
inline SimSpi SPI;
