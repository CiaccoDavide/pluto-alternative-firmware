![Alternative firmwares for Pluto](docs/images/banner.svg)

# Alternative firmwares for Pluto

Ten new instruments for the [Modern Sounds Pluto](https://www.modernsounds.co/pluto), a small patchable synthesizer: four that play by themselves, and six synths that you play over MIDI. One file contains them all: install it over USB, hold one or two pads while switching on to choose, and go back to the original whenever you like.

> [!WARNING]
> **Custom firmware: use it at your own risk.** This is a personal hobby project. It is not made, tested or supported by Modern Sounds. It comes with no warranty, and as far as the law allows, the author accepts no responsibility for any damage, data loss or other problem caused by installing or using it.
>
> **Why it should not brick your Pluto:** the program that installs firmware (the bootloader) is in a [separate chip on the Teensy 4.1](https://www.pjrc.com/store/teensy41.html), which a firmware cannot overwrite. If an install fails or a firmware does not start, press the program button briefly and install again, or go back to the original firmware. This makes a permanent failure unlikely, not impossible.
>
> Only for units from **2023 or later**. Press the program button briefly, **never hold it**: about 15 seconds erases the whole memory. Start with the volume low.

All code and pictures here are original. The recorded instruments in Saudade are in the public domain (see [Credits](#credits)).

## Try them in your browser

**[Open the simulators](https://ciaccodavide.github.io/pluto-alternative-firmware/)**. They run the same firmware code as the synthesizer: turn knobs, patch cables, press pads and play the keys, with no Pluto needed. The synths also accept a MIDI keyboard, except in Safari. They work in current versions of Chrome, Edge, Firefox and Safari.

## Watch the videos

Start with the overview: how to choose a firmware, and what each of the ten does (6:54).

<a href="https://youtu.be/_g9L2O2a1T8"><img src="docs/images/video-overview.jpg" width="600" alt="Watch the overview of all ten firmwares on YouTube"></a>

New in 1.1 and 1.2: follow a clock, play over MIDI, and send outside sound through the effects (9:10).

<a href="https://youtu.be/zSgypGReFiw"><img src="docs/images/video-connected.jpg" width="600" alt="Watch the video about MIDI, clock and audio in on YouTube"></a>

Then one video per firmware shows every feature, in chapters. Sound and picture come from the simulators, and the voice is synthetic. The pictures open YouTube. **[All videos in one playlist](https://www.youtube.com/playlist?list=PLGAglfFpVSAk)**.

| | |
|---|---|
| <a href="https://youtu.be/Dui_tymRA_c"><img src="docs/images/video-plus.jpg" width="400" alt="Watch the Pluto+ video on YouTube"></a><br>**[Pluto+](https://youtu.be/Dui_tymRA_c)** · 10:40 | <a href="https://youtu.be/2Y9rk46js5k"><img src="docs/images/video-drone.jpg" width="400" alt="Watch the Drone video on YouTube"></a><br>**[Drone](https://youtu.be/2Y9rk46js5k)** · 9:31 |
| <a href="https://youtu.be/dHySIKq7m5o"><img src="docs/images/video-techno.jpg" width="400" alt="Watch the Techno video on YouTube"></a><br>**[Techno](https://youtu.be/dHySIKq7m5o)** · 10:43 | <a href="https://youtu.be/Y7BELk4QGOI"><img src="docs/images/video-turing.jpg" width="400" alt="Watch the Turing video on YouTube"></a><br>**[Turing](https://youtu.be/Y7BELk4QGOI)** · 10:50 |
| <a href="https://youtu.be/vib76r5HStY"><img src="docs/images/video-saudade.jpg" width="400" alt="Watch the Saudade video on YouTube"></a><br>**[Saudade](https://youtu.be/vib76r5HStY)** · 13:18 | <a href="https://youtu.be/IJjFI5eE-E0"><img src="docs/images/video-kometa.jpg" width="400" alt="Watch the Kometa video on YouTube"></a><br>**[Kometa](https://youtu.be/IJjFI5eE-E0)** · 12:02 |
| <a href="https://youtu.be/eoeSrkY-AYg"><img src="docs/images/video-marea.jpg" width="400" alt="Watch the Marea video on YouTube"></a><br>**[Marea](https://youtu.be/eoeSrkY-AYg)** · 11:14 | <a href="https://youtu.be/VnRqincGr-I"><img src="docs/images/video-prisma.jpg" width="400" alt="Watch the Prisma video on YouTube"></a><br>**[Prisma](https://youtu.be/VnRqincGr-I)** · 11:35 |
| <a href="https://youtu.be/oOaoZLLVCZI"><img src="docs/images/video-velluto.jpg" width="400" alt="Watch the Velluto video on YouTube"></a><br>**[Velluto](https://youtu.be/oOaoZLLVCZI)** · 11:28 | <a href="https://youtu.be/Jga3Bkr-TP4"><img src="docs/images/video-orbita.jpg" width="400" alt="Watch the Orbita video on YouTube"></a><br>**[Orbita](https://youtu.be/Jga3Bkr-TP4)** · 13:25 |

## The firmwares

One pad starts a firmware that plays by itself. Two pads start a synth that you play over MIDI.

All ten follow a MIDI clock, over USB or the MIDI IN jack, and Pluto+, Techno and Turing can play your other gear: **[MIDI and clock](docs/midi.md)**. All ten also work as an effect for sound from outside: **[Audio in](docs/audio-in.md)**.

### One pad: they play by themselves
| | Firmware | What it is | Cables needed? | Pad |
|---|---|---|---|---|
| <img src="docs/images/panel-plus.svg" width="260" alt="Pluto+ panel"> | **[Pluto+](docs/manuals/plus.md)** | Pluto as you know it, with 16-step sequences, repeats, chance and memory | Yes, to run the sequences | 1 |
| <img src="docs/images/panel-drone.svg" width="260" alt="Drone panel"> | **[Drone](docs/manuals/drone.md)** | Two four-note chords and a huge reverb. The moons are smooth LFOs | No | 2 |
| <img src="docs/images/panel-techno.svg" width="260" alt="Techno panel"> | **[Techno](docs/manuals/techno.md)** | Drum machine and acid bass line with live mutes, rolls and fills | No | 3 |
| <img src="docs/images/panel-turing.svg" width="260" alt="Turing panel"> | **[Turing](docs/manuals/turing.md)** | Two random melodies that change slowly, or lock into a loop | No | 4 |

### Two pads: synths that you play
Play them from a keyboard or a computer, over MIDI. The moons and cables add movement, and the pads are performance effects. Five are inspired by real instruments: each manual says which. Orbita is a new idea.

| | Firmware | What it is | Pads |
|---|---|---|---|
| <img src="docs/images/panel-saudade.svg" width="260" alt="Saudade panel"> | **[Saudade](docs/manuals/saudade.md)** | Twelve real instruments in a tape machine that wobbles, saturates and fails | 1 and 2 |
| <img src="docs/images/panel-kometa.svg" width="260" alt="Kometa panel"> | **[Kometa](docs/manuals/kometa.md)** | Two unstable voices that bend each other, through a dirty filter | 1 and 3 |
| <img src="docs/images/panel-marea.svg" width="260" alt="Marea panel"> | **[Marea](docs/manuals/marea.md)** | Strings, glass and metal, washed into a fading loop | 1 and 4 |
| <img src="docs/images/panel-prisma.svg" width="260" alt="Prisma panel"> | **[Prisma](docs/manuals/prisma.md)** | Seven oscillators that bloom from one key into a chord | 2 and 3 |
| <img src="docs/images/panel-velluto.svg" width="260" alt="Velluto panel"> | **[Velluto](docs/manuals/velluto.md)** | A vintage polysynth that ages | 2 and 4 |
| <img src="docs/images/panel-orbita.svg" width="260" alt="Orbita panel"> | **[Orbita](docs/manuals/orbita.md)** | 144 pure tones that orbit the notes you hold, and remember your favourites | 3 and 4 |

Each manual starts with "First sound in 60 seconds" and has five patches to try. All firmwares share the same [scales](docs/scales.md).

## Choose a firmware

![Hold while switching on: pad 1 for Pluto+, pad 2 for Drone, pad 3 for Techno, pad 4 for Turing, pads 1 and 2 for Saudade, pads 1 and 3 for Kometa, pads 1 and 4 for Marea, pads 2 and 3 for Prisma, pads 2 and 4 for Velluto, pads 3 and 4 for Orbita, or no pad for the last one used](docs/images/choose.svg)

1. Turn the volume down and switch Pluto off.
2. Hold the pad, or both pads, and switch Pluto on. Keep holding until the lights above them blink.
3. Let go. The firmware starts after about half a second.

Pluto remembers your choice, also without power: next time, just switch it on. The first start is Pluto+. The first four firmwares keep their own patterns, and Orbita your favourite notes; the other synths save nothing.

If all four lights flicker quickly, no firmware uses those pads. Let go, and the last one used starts.

## Compatibility

**2023 and later Pluto units, with a Teensy 4.1 inside.** Older units use a different processor and **will not work**.

## Install

![Back panel](docs/images/back-panel.svg)

### From your browser (beta)
Use Chrome or Edge on a computer.

1. Turn Pluto's volume down, connect it by USB and switch it on.
2. Open the [website](https://ciaccodavide.github.io/pluto-alternative-firmware/) and press **Install on Pluto**. The button is on every page and always installs the same file, with all ten firmwares.
3. Follow the two steps in the window.
4. [Choose a firmware](#choose-a-firmware) with the pads.

The same window also offers each firmware as a separate file. Those start without choosing, and contain only that firmware.

In other browsers, download the `.hex` file from the window and install it with [Teensy Loader](https://www.pjrc.com/teensy/loader.html).

### From the source code
The scripts are tested on macOS only.

You need [PlatformIO](https://platformio.org/install/cli), Python 3 and a USB cable that carries data.

1. Download this project and open a terminal in its folder.
2. Build everything:
   ```sh
   cd firmware && pio run && cd ..
   ```
3. Turn Pluto's volume down, connect it by USB and switch it on.
4. Install it:
   ```sh
   tools/flash.sh all        # or a single one: plus, drone, techno, turing, saudade, kometa, marea, prisma, velluto, orbita
   ```
5. Wait for `Flashed`. Pluto restarts by itself.

If the script asks for it, press the **program button** briefly.

> **Never hold the program button down.** Holding it for about 15 seconds can erase the whole memory of the processor.

### Go back to the original
1. Download the official v1.5.5 firmware from the [Modern Sounds releases](https://github.com/vanslembrouck/pluto/releases).
2. Put `pluto_v0155.hex` in a folder named `stock-firmware` inside this project.
3. Run `tools/flash.sh stock`.

Your original settings stay in place: these firmwares never write to the memory area where the stock firmware keeps them. Each firmware that saves something also has its own area, so switching between them keeps them.

## Status

Everything here is beta. What is new in each version: **[Changelog](CHANGELOG.md)**. The first four firmwares have been played by hand on one real Pluto, with the [checklist in issue 8](https://github.com/CiaccoDavide/pluto-alternative-firmware/issues/8). **The six synths are new and only partly tried by hand:** the table shows what has been heard so far.

| | Simulated tests | Automatic check on a real Pluto | Played by hand |
|---|---|---|---|
| Sound, switches, moons, patching (first version of Pluto+) | ✅ | ✅ | ✅ |
| Pluto+ sequencing | ✅ | ✅ | ✅ |
| Drone | ✅ | ✅ | ✅ |
| Techno | ✅ | ✅ | ✅ |
| Turing | ✅ | ✅ | ✅ |
| Choosing a firmware with one pad | ✅ | ✅ | ✅ |
| Saudade, Kometa, Marea, Prisma, Velluto, Orbita | ✅ | ✅ | partly: see the next two rows |
| MIDI notes and clock over USB | ✅ | ✅ | Pluto+, Techno and Turing with notes and clock; Velluto and Saudade with notes |
| Audio in, through the effects | ✅ | input level, noise and processor load | Saudade, Kometa and Marea, with outside sound |
| MIDI IN and MIDI OUT jacks | ✅ | only with a test firmware, cable from OUT to IN | not yet |

- **Simulated tests** run the real sound and sequencer code on a computer.
- **Automatic checks** run on the device with the output muted: processor load, audio errors, knob noise and saving.
- **Installing from the browser** worked on a real Pluto, from the homepage with all ten firmwares, and earlier with Drone alone in Chrome on a Mac. After the Drone install, saved patterns and original settings were unchanged.
- **Only simulated so far:** Techno following an outside clock through a cable, and some of the example patches in the manuals.
- **Installed a firmware before 28 December 2026, 11:25 UTC?** Install it again. Older files have no sound after Pluto has been switched off and unplugged, and Drone kept losing its cables.

**Not supported yet:** the SYNC jack and the CV outputs. See the [open issues](https://github.com/CiaccoDavide/pluto-alternative-firmware/issues).

## Safety
- Start with the volume low, above all with headphones. Drone is continuous and Techno is loud.
- Read the [warning](#alternative-firmwares-for-pluto) at the top of this page before you install anything.
- Touch the pads during start-up only to [choose a firmware](#choose-a-firmware). With a single-firmware file, do not touch them at all: Pluto measures them at that moment.

## For developers

```
firmware/
  lib/pluto/src/     shared code: hardware, audio output, voices, effects, scales, saving
  src/all/           all firmwares in one, chosen at start-up; includes the folders below
  src/<firmware>/    one folder per firmware; the .h files do not depend on the hardware
  test_host/         tests that run on a computer
web/
  arduino/           a small imitation of the Teensy, so that the firmware runs unchanged in a browser
  src/               the website: panel, sound, installer
  test/              tests of the simulators and the installer
tools/
  flash.sh           install a firmware
  check.sh           install a permanently muted build and print its health
  status.py          print the state of the running firmware
  probe/             the firmware and script used to map the hardware
  eeprom-backup/     read-only backup of Pluto's settings memory
docs/
  hardware.md        pins, jacks, lights and open questions
  images/generate.py draws every picture in these pages
```

```sh
firmware/test_host/run.sh              # all tests, or name one: run.sh techno
WAV=/tmp/pluto firmware/test_host/run.sh   # also write 30-second recordings (create the folder first)
tools/check.sh techno                  # check on the device, silent
python3 docs/images/generate.py        # redraw the pictures

# the website, in web/dist (needs Docker or Emscripten, and Node 22)
web/build-wasm.sh && (cd firmware && pio run) && node web/build.mjs
node --test web/test/*.test.js
python3 -m http.server 8000 -d web/dist    # then open http://localhost:8000
```

After `tools/check.sh`, install a normal build again with `tools/flash.sh`: the check build never makes a sound.

## Credits
- [Modern Sounds](https://www.modernsounds.co/pluto) designed Pluto.
- Turing is inspired by the [Turing Machine](https://www.musicthing.co.uk/Turing-Machine/) by Music Thing Modular.
- Saudade plays recordings by Versilian Studios, from [VCSL](https://github.com/sgossner/VCSL) and [VSCO 2 Community Edition](https://github.com/sgossner/VSCO-2-CE), released into the public domain (CC0).
- The synths are inspired by instruments and effects of many makers, named in their manuals. There is no affiliation, and none of their code, sounds, texts or artwork are used.
- Built with [PlatformIO](https://platformio.org) and the [Teensy Audio Library](https://www.pjrc.com/teensy/td_libs_Audio.html).

## Licence
[MIT](LICENSE). The built files also contain [third-party code](NOTICES.txt). Pluto and Modern Sounds are names of their owner, used here only to say what the software is for.
