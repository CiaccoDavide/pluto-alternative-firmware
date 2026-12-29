# MIDI and clock

Pluto uses the **MIDI IN** and **MIDI OUT** jacks and **USB** at the same time. In your music software, Pluto is called **Teensy MIDI**.

The jacks need a stereo 3.5 mm cable. Gear with round 5-pin MIDI plugs needs a "Type A" adapter.

[![Watch the video about MIDI, clock and audio in on YouTube](images/video-connected.jpg)](https://youtu.be/zSgypGReFiw)

## What each firmware does
| Firmware | Notes in | Notes out | Follows and sends a clock |
|---|---|---|---|
| [Pluto+](manuals/plus.md#midi) | Play the voices, or choose the scale | Sequence 1 on channel 1, sequence 2 on channel 2 | Follows and sends |
| [Drone](manuals/drone.md#midi) | Become the chords | No | Follows |
| [Techno](manuals/techno.md#midi) | Transpose the bass | Bass on channel 1, drums on channel 10 | Follows and sends |
| [Turing](manuals/turing.md#midi) | Transpose both melodies | Voice 1 on channel 1, Voice 2 on channel 2 | Follows and sends |
| The six synths | Play them | No | Follow |

All firmwares listen to **all channels**. Techno and Turing ignore channel 10, which is for drums.

## Follow a clock
Send MIDI clock to Pluto and it follows by itself. **CLOCK** then chooses the speed instead of the tempo:

| CLOCK | Pluto+, Turing: one step is | Techno | Drone and synths: one wave of a moon takes |
|---|---|---|---|
| Fully left | a half note | half speed | 16 bars |
| Between | a quarter, an eighth | | 8, 4 or 2 bars |
| Noon | **a 16th note** | **normal** | **1 bar** |
| Between | a 16th triplet, a 32nd | | a half note, a quarter or an eighth |
| Fully right | a 64th note | double speed | a 16th note |

- **Start** begins at step 1. **Stop** silences the sequences, and the echoes ring out. Moons that work as LFOs swing on.
- A clock without Start also works.
- **The clock disappears** without a Stop: after about a second Pluto continues with its own tempo.
- **After Stop, Pluto waits.** Send Start or Continue, or turn CLOCK to play without the other gear.
- Echoes keep to note values in Pluto+, Techno, Turing, Kometa and Prisma. Marea's loop keeps to whole beats.
- A cable in a STEP input still decides when that sequence moves.

If clock arrives on both connections, Pluto follows the one that came first.

## Send a clock
Pluto+, Techno and Turing send clock on USB and MIDI OUT while they play at their own tempo. One 16th note is one pulse of the moons in Pluto+, and one step in the others.

Other gear expects sensible tempos, so the clock stays between about 40 and 300 BPM: outside that, it is doubled or halved.

Pluto sends **Start** only once, when it is switched on. If your drum machine was connected later, press play there.

A clock that Pluto follows is passed on to the other connection. Computer on USB, drum machine on MIDI OUT: all three play together.

## Knobs over MIDI
Every knob has a controller number, the same as in the original firmware. A knob on the panel takes over again as soon as you turn it.

| CC | Knob | CC | Knob |
|---|---|---|---|
| 102 | CLOCK | 110 | SEQ 2, knob 1 |
| 103 | SPREAD | 111 | SEQ 2, knob 2 |
| 104 | WIDTH | 112 | SEQ 2, knob 3 |
| 105 | SEQ 1, knob 1 | 113 | SEQ 2, knob 4 |
| 106 | SEQ 1, knob 2 | 114 | VOICE 2 |
| 107 | SEQ 1, knob 3 | 115 | INTENSITY |
| 108 | SEQ 1, knob 4 | 116 | TIME |
| 109 | VOICE 1 | 117 | SCALE |

Also in every firmware: pitch bend, two semitones up or down.

## What has been tested
On one real Pluto: a clock from a Mac over USB, and notes in both directions over USB. Both jacks work electrically: a small test firmware sent data from MIDI OUT to MIDI IN through a cable. **Not tested yet:** these firmwares with other MIDI gear on the jacks, and music software such as Ableton Live or Logic. If something does not work, please [open an issue](https://github.com/CiaccoDavide/pluto-alternative-firmware/issues).

[All firmwares](../README.md)
