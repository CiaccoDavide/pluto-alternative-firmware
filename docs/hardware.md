# Pluto hardware reference (2023+ units, Teensy 4.1)

Status: **M** = measured on the unit with `tools/probe` or `tools/jack-probe`; **S** = read from the stock v1.5.5 binary, not yet tested; **L** = library default, assumed.
Raw measurements: `hardware-map.json`.

| Function | Pins | Status |
|---|---|---|
| Mux address bits 0/1/2 | 38 / 37 / 36 | M |
| Knob mux A / B (analog, 0-1023, clockwise = high) | 41 / 27 | M |
| Input-jack mux (INPUT_PULLUP, **inverted**: high at the jack reads 0) | 39 | M |
| Cable-detect signal into unpatched input jacks | 16 | M |
| Volume wheel | 26 | M |
| VOICE 1 / VOICE 2 switch (INPUT_PULLUP pairs) | 15+33 / 24+25 | M |
| Touch pads 1-4 (charge time: discharge, then INPUT_PULLUP and time it) | 30, 29, 1, 0 | M |
| LEDs under SEQ1 steps 1-4 (PWM capable) | 2, 3, 4, 5 | M |
| Shift register data / clock / latch (24 bits) | 28 / 32 / 31 | M |
| SYNC in / out | 22 / 14 | S |
| TRS MIDI, Serial8 RX / TX. Two jacks; measured with a cable from OUT to IN: 12,578 bytes at full speed, no errors | 34 / 35 | M |
| CV DAC, MCP4822-style commands, SPI MOSI 11, SCK 13, 14 MHz | CS 17 | S |
| Audio out I2S: OUT 7, LRCLK 20, BCLK 21, MCLK 23 | | M |
| Audio chip SGTL5000 on I2C (Wire): SDA 18, SCL 19. **Must be configured at every start**: it forgets its settings without power | | M |
| Audio in I2S: IN 8, line input, left and right not swapped. With `lineInLevel(0)`: noise -86 dB with an empty jack, full scale about 3.1 V peak to peak, distortion below -75 dB. Empty jack and silent source look the same | | M |
| Delay from audio out to audio in, through a cable: 7.8 ms | | M |
| Battery voltage | 40 | S |

## Mux channels
| Ch | Mux A (41) | Mux B (27) | Input jacks (39) |
|---|---|---|---|
| 0 | SEQ1 step 3 | SEQ2 bottom right | SHUFFLE (no cable detect) |
| 1 | SEQ1 step 4 | SEQ2 top right | SEQ1 STEP |
| 2 | SEQ1 step 1 | SEQ2 top left | VOICE 1 modulation |
| 3 | SEQ1 step 2 | VOICE 2 | VOICE 1 LEVEL |
| 4 | CLOCK | WIDTH | SEQ2 DIRECTION (no cable detect) |
| 5 | SPREAD | SCALE | VOICE 2 modulation |
| 6 | VOICE 1 | INTENSITY | SEQ2 STEP |
| 7 | SEQ2 bottom left | TIME | VOICE 2 LEVEL |

## Shift register bits
Numbered as in `shift24()` in `tools/probe/src/main.cpp`: low byte sent first, each byte MSB first.

- LEDs: 0-2 SCALE 1-3, 3 TIME, 4 KERBEROS, 5 HYDRA, 6 SEQ2 bottom right, 7 SEQ2 bottom left, 8 SEQ2 top left, 9 SEQ2 top right, 12 CHARON, 13 STYX, 14 NIX
- Output jacks: 16 CHARON, 17 STYX, 18 NIX (inferred by elimination), 19 KERBEROS, 20 HYDRA, 21 STEP INVERT, 22 THRESHOLD, 23 TOUCH
- 10, 11, 15: nothing visible

All eight output jacks are digital (on/off) only.

## Switch states
Value = first pin + 2 x second pin, for both switches: top = 1, middle = 3, bottom = 2. Confirmed by ear with the custom firmware (the `bottom_state` of 3 for VOICE 2 in the JSON is a mapping slip).

## Open questions
- Which physical connector carries the two CV outs, and the DAC scaling (the manual says 0-5 V, 1 V/oct).
- Repeated USB dropouts while patching STYX and NIX, and one at the VOICE 2 switch; cause unknown.

## Settings memory (EEPROM, 4284 bytes)
| Bytes | Used by |
|---|---|
| 48-59 | the stock firmware's settings: never written here |
| 128-171 | all-in-one firmware: last firmware used, and what the untouched pads measure |
| 256-487 | Pluto+ |
| 512-543 | Drone |
| 1024-1103 | Techno |
| 1536-1607 | Turing |
| 2048-2247 | Orbita: how often each key was played |

Each area holds two copies, written in turn, so losing power while saving keeps the older one. New firmwares start at 2304. Saudade, Kometa, Marea, Prisma and Velluto save nothing.
