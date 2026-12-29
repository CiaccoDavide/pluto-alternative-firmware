// Both MIDI connections, the jacks and USB: reading, sending, and the clock. Include after pluto.h.
// Knobs can be moved over MIDI too: read them with value(), not from knob[].
#pragma once
#include "pluto.h"
#include "synth.h"
#include "clock.h"

static const uint8_t CC_KNOB[16] = {K_CLOCK, K_SPREAD, K_WIDTH, 2, 3, 0, 1, K_VOICE1, 10, 9, 7, 8, K_VOICE2, K_INTENSITY, K_TIME, K_SCALE}; // CC 102-117, as the stock firmware sends them
static synth::Control control[16];
static float value(int k) { return control[k].get(knob[k]); }

enum Port { JACK, USB };
static midi::Parser cable;
static midi::Follower follow;
static midi::ClockOut clockOut;
static uint32_t fromJack = 0, fromUsb = 0, notesOut = 0, clocksOut = 0, dropped = 0;

// ---------------------------------------------------------------- sending
// Never call usbMIDI.send_now(): with it, incoming clock was often held back for up to half a second (measured on
// Pluto: 5 of 5 runs, and 0 of 5 without). The library sends by itself within about a millisecond.
// Notes for the jack wait here, so that at most 6 bytes are ahead of a clock byte. Nothing ever waits for the cable.
static uint8_t waiting[256], waitIn = 0, waitOut = 0;
static void flushJack() { while (waitIn != waitOut && Serial8.availableForWrite() >= 34) Serial8.write(waiting[waitOut++]); }

struct SentNote { uint8_t status = 0, note = 0; double at = -1; };
static SentNote sentNotes[32];
static bool isEcho(const midi::Message &m) { // our own note, back through a cable or through music software
  if (m.type != midi::ON && m.type != midi::OFF) return false;
  for (auto &s : sentNotes) if (s.status == (m.type | m.channel) && s.note == m.a && follow.t - s.at < 0.05) return true;
  return false;
}
[[maybe_unused]] static void sendNote(int channel, int note, int velocity) { // channel from 1; velocity 0: ends the note
  static uint8_t next = 0;
  uint8_t status = (velocity ? midi::ON : midi::OFF) | (channel - 1), room = waitOut - waitIn - 1;
  sentNotes[next++ & 31] = {status, (uint8_t)note, follow.t};
  if (velocity) usbMIDI.sendNoteOn(note, velocity, channel); else usbMIDI.sendNoteOff(note, 0, channel);
  notesOut++;
  if (room < (velocity ? 100 : 3)) { dropped++; return; } // keep room for the ends of notes
  waiting[waitIn++] = status;
  waiting[waitIn++] = note;
  waiting[waitIn++] = velocity;
}
static void sendSystem(int port, uint8_t type, int song = 0) {
  if (type == midi::CLOCK) follow.sent(port);
  if (type == midi::START) follow.sentStart(port);
  if (port == USB) {
    if (type == midi::SONG) usbMIDI.sendSongPosition(song); else usbMIDI.sendRealTime(type);
  } else if (type != midi::SONG) { if (Serial8.availableForWrite() > 0) Serial8.write(type); }
  else if (waitIn == waitOut) { waiting[waitIn++] = type; waiting[waitIn++] = song & 127; waiting[waitIn++] = song >> 7; flushJack(); }
}
// Call it in every pass with the position of our own music, in 16th notes. Sends nothing while another clock leads.
[[maybe_unused]] static void leadClock(double sixteenths, float hz) {
  static bool started = false;
  int k = clockOut.tick(sixteenths, hz);
  if (follow.following() || follow.halted) return;
  while (k-- > 0) {
    for (int p = JACK; p <= USB; p++) { if (!started) sendSystem(p, midi::START); sendSystem(p, midi::CLOCK); }
    started = true;
    clocksOut++;
  }
}

// ---------------------------------------------------------------- reading
static void takeSystem(int port, uint8_t type, int song = 0) {
  bool lead = follow.source < 0 || follow.source == port;
  switch (type) {
    case midi::CLOCK: follow.pulse(port); lead = follow.source == port; break;
    case midi::START: lead = follow.start(port); break;
    case midi::CONTINUE: follow.go(port); break;
    case midi::STOP: lead = follow.source == port; follow.stop(port); break;
    case midi::SONG: follow.song(port, song); break;
    default: return;
  }
  if (lead) sendSystem(1 - port, type, song); // pass it on to the other port
}
template <class F> static void readPorts(double dt, F take) {
  static bool halted = false;
  static float clockAt = 0;
  follow.tick(dt);
  midi::Message m;
  while (Serial8.available()) {
    uint8_t x = Serial8.read();
    if (x >= 0xF8) takeSystem(JACK, x);
    else if (cable.feed(x, m)) {
      if (m.type == midi::SONG) takeSystem(JACK, m.type, m.a | m.b << 7);
      else if (!isEcho(m)) { fromJack++; take(m); }
    }
  }
  while (usbMIDI.read()) {
    m.type = usbMIDI.getType();
    m.channel = usbMIDI.getChannel() - 1;
    m.a = usbMIDI.getData1();
    m.b = usbMIDI.getData2();
    if (m.type >= 0xF0) { takeSystem(USB, m.type, m.a | m.b << 7); continue; }
    if (m.type < 0x80) continue;
    if (m.type == midi::ON && !m.b) m.type = midi::OFF;
    if (isEcho(m)) continue;
    fromUsb++;
    take(m);
  }
  if (follow.halted && !halted) clockAt = value(K_CLOCK);
  if (follow.halted && fabsf(value(K_CLOCK) - clockAt) > 0.03f) follow.release();
  halted = follow.halted;
  flushJack();
}

// ---------------------------------------------------------------- the clock, for the instruments
[[maybe_unused]] static midi::Grid stepGrid() { // one step is a 16th with CLOCK at noon
  static synth::Steps position;
  return follow.grid(midi::SPEED[position.get(value(K_CLOCK), midi::SPEEDS)]);
}
[[maybe_unused]] static midi::Grid cycleGrid() { // moons as LFOs: 16 bars to a 16th
  static synth::Steps position;
  return follow.grid(1 / (16 * midi::CYCLE[position.get(value(K_CLOCK), midi::CYCLES)]));
}
[[maybe_unused]] static float sixteenth() { return follow.following() && follow.rate > 1 ? 6 / follow.rate : 0; } // seconds; 0 = no clock
static void linkStatus() {
  Serial.printf("clock %s %.1f bpm at %.2f starts %lu out %lu notes out %lu dropped %lu\n", follow.halted ? "stopped" : follow.source < 0 ? "own" : follow.source == JACK ? "jack" : "usb",
                follow.bpm(), follow.pos / 6, follow.epoch, clocksOut, notesOut, dropped);
}
