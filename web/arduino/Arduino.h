// A fake Teensy 4.1, just big enough to run the Pluto firmwares unchanged. Behaviour is in sim.cpp.
#pragma once
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DMAMEM
#define LOW 0
#define HIGH 1
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define OUTPUT_OPENDRAIN 4

namespace sim {
extern uint64_t cycles; // virtual time, 600 per microsecond
extern uint32_t seed;
void spend(uint32_t n);  // moves time forward and runs timers that are due
void write(int pin, bool v);
bool read(int pin);
void mode(int pin, int m);
int analog(int pin);
void pwm(int pin, int v);
void print(const char *s);
int serialRead();
int serialWaiting();
void midi(int status, int a, int b);
bool midiIn(uint8_t *m); // next message from the computer
int jackWaiting();        // bytes at the MIDI IN jack
int jackRead();
void jackWrite(uint8_t b);   // MIDI OUT jack
void lock(bool on);
} // namespace sim

inline uint32_t simCycleCount() { sim::spend(4); return (uint32_t)sim::cycles + sim::seed; }
#define ARM_DWT_CYCCNT (simCycleCount())
inline uint32_t micros() { sim::spend(6); return (uint32_t)(sim::cycles / 600); }
inline uint32_t millis() { sim::spend(4); return (uint32_t)(sim::cycles / 600000); }
inline void delayNanoseconds(uint32_t n) { sim::spend(n * 6 / 10); }
inline void delayMicroseconds(uint32_t n) { sim::spend(n * 600); }
inline void delay(uint32_t n) { while (n--) sim::spend(600000); }
inline void pinMode(int p, int m) { sim::mode(p, m); }
inline void digitalWrite(int p, int v) { sim::write(p, v); }
inline void digitalWriteFast(int p, int v) { sim::write(p, v); }
inline int digitalRead(int p) { return sim::read(p); }
inline int digitalReadFast(int p) { return sim::read(p); }
inline int analogRead(int p) { return sim::analog(p); }
inline void analogWrite(int p, int v) { sim::pwm(p, v); }
inline void analogWriteFrequency(int, float) {}
inline void noInterrupts() { sim::lock(true); }
inline void interrupts() { sim::lock(false); }
template <class A, class B> constexpr auto min(A a, B b) -> decltype(a + b) { return a < b ? a : b; }
template <class A, class B> constexpr auto max(A a, B b) -> decltype(a + b) { return a > b ? a : b; }

struct SimSerial {
  void begin(int) {}
  int available() { return sim::serialWaiting(); }
  int read() { return sim::serialRead(); }
  void print(const char *s) { sim::print(s); }
  void println(const char *s = "") { sim::print(s); sim::print("\n"); }
  void printf(const char *f, ...) {
    char b[1024];
    va_list a;
    va_start(a, f);
    vsnprintf(b, sizeof b, f, a);
    va_end(a);
    sim::print(b);
  }
};
inline SimSerial Serial;

struct SimMidi {
  uint8_t in[3];
  bool read() { return sim::midiIn(in); }
  uint8_t getType() { return in[0] < 0xF0 ? in[0] & 0xF0 : in[0]; }
  uint8_t getChannel() { return (in[0] & 15) + 1; }
  uint8_t getData1() { return in[1]; }
  uint8_t getData2() { return in[2]; }
  void sendNoteOn(int n, int v, int ch) { sim::midi(0x90 | (ch - 1), n, v); }
  void sendNoteOff(int n, int v, int ch) { sim::midi(0x80 | (ch - 1), n, v); }
  void sendRealTime(int type) { sim::midi(type, 0, 0); }
  void sendSongPosition(int n) { sim::midi(0xF2, n & 127, n >> 7); }
  void send_now() {}
};
inline SimMidi usbMIDI;
struct SimJack {
  void begin(int) {}
  int available() { return sim::jackWaiting(); }
  int read() { return sim::jackRead(); }
  int availableForWrite() { return 39; }
  void write(uint8_t b) { sim::jackWrite(b); }
};
inline SimJack Serial8;

struct IntervalTimer {
  bool begin(void (*f)(), float microseconds);
};

void setup();
void loop();
