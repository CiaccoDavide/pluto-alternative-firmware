# Changelog

All ten firmwares and the website share one version number. Everything is still beta. To update, [install again](README.md#install): your saved patterns stay.

## 1.2.0 (29 December 2026): Audio in
**New**
- **Every firmware is now an effect too.** Sound at AUDIO IN goes through its delay, reverb, tape, filter, wavefolder, strings or chorus. See [Audio in](docs/audio-in.md).
- The simulators can play a drum loop or your own audio file into AUDIO IN. The file stays on your computer.

**[Watch what is new in 1.1 and 1.2](https://youtu.be/zSgypGReFiw)** (9:10): MIDI, clock and audio in.

**Good to know**
- With nothing connected, all ten sound the same as in 1.1.0.
- There is no input knob: set the level on the other device.

## 1.1.0 (29 December 2026): MIDI everywhere
**New**
- **All ten firmwares follow a MIDI clock**, over USB or the MIDI IN jack. CLOCK then chooses the note value. See [MIDI and clock](docs/midi.md).
- **Pluto+, Techno and Turing send notes and clock**, over USB and the MIDI OUT jack.
- **Notes in for the first four:** play the voices of Pluto+ or choose its scale, play Drone's chords, transpose Techno's bass and Turing's melodies.
- Every knob of every firmware can be moved over MIDI (CC 102 to 117).
- Echoes and Marea's loop keep to note values while a clock leads.
- The simulators of the first four have a keyboard and can use MIDI gear.

**Fixed**
- Turing sent its USB notes in a way that could hold up incoming MIDI.

**Good to know**
- Without MIDI, all ten sound the same as in 1.0.0.
- Not tested yet: real MIDI gear on the jacks, and music software.

## 1.0.0 (28 December 2026): six synths, ten firmwares
- Six synths to play over MIDI: [Saudade](docs/manuals/saudade.md), [Kometa](docs/manuals/kometa.md), [Marea](docs/manuals/marea.md), [Prisma](docs/manuals/prisma.md), [Velluto](docs/manuals/velluto.md) and [Orbita](docs/manuals/orbita.md).
- Two pads at start-up choose a synth.
- Overview video, and one video for each synth.

## 0.2.0 (28 December 2026): all in one
- One install contains all firmwares. Hold a pad while switching on to choose.
- Videos of the first four firmwares.

## 0.1.0 (28 December 2026): first beta
- [Pluto+](docs/manuals/plus.md), [Drone](docs/manuals/drone.md), [Techno](docs/manuals/techno.md) and [Turing](docs/manuals/turing.md), with simulators and an installer in the browser.
- Fixed on the same day: no sound after Pluto had lost power, and Drone losing its cables.
