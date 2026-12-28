![Alternative firmwares for Pluto](docs/images/banner.svg)

# Alternative firmwares for Pluto

Four new personalities for the [Modern Sounds Pluto](https://www.modernsounds.co/pluto), a small patchable synthesizer. Install one over USB in about a minute, and go back to the original whenever you like.

> **Unofficial.** This project is not affiliated with, or supported by, Modern Sounds. All code and pictures here are original.

## The firmwares

| | Firmware | What it is | Cables needed? |
|---|---|---|---|
| <img src="docs/images/panel-plus.svg" width="260" alt="Pluto+ panel"> | **[Pluto+](docs/manuals/plus.md)** | Pluto as you know it, with 16-step sequences, repeats, chance and memory | Yes, to run the sequences |
| <img src="docs/images/panel-drone.svg" width="260" alt="Drone panel"> | **[Drone](docs/manuals/drone.md)** | Two four-note chords and a huge reverb. The moons are smooth LFOs | No |
| <img src="docs/images/panel-techno.svg" width="260" alt="Techno panel"> | **[Techno](docs/manuals/techno.md)** | Drum machine and acid bass line with live mutes, rolls and fills | No |
| <img src="docs/images/panel-turing.svg" width="260" alt="Turing panel"> | **[Turing](docs/manuals/turing.md)** | Two random melodies that change slowly, or lock into a loop. Sends USB MIDI | No |

Each manual starts with "First sound in 60 seconds" and has five patches to try. All firmwares share the same [scales](docs/scales.md).

## Compatibility

**2023 and later Pluto units, with a Teensy 4.1 inside.** Older units use a different processor and **will not work**.

The scripts are tested on macOS only. On Windows and Linux, build with PlatformIO and install the file with [Teensy Loader](https://www.pjrc.com/teensy/loader.html).

## Install

![Back panel](docs/images/back-panel.svg)

You need [PlatformIO](https://platformio.org/install/cli), Python 3 and a USB cable that carries data.

1. Download this project and open a terminal in its folder.
2. Build all four firmwares:
   ```sh
   cd firmware && pio run && cd ..
   ```
3. Turn Pluto's volume down, connect it by USB and switch it on.
4. Install one:
   ```sh
   tools/flash.sh drone      # or: plus, techno, turing
   ```
5. Wait for `Flashed`. Pluto restarts by itself.

If the script asks for it, press the **program button** briefly.

> **Never hold the program button down.** Holding it for about 15 seconds can erase the whole memory of the processor.

### Go back to the original
1. Download the official v1.5.5 firmware from the [Modern Sounds releases](https://github.com/vanslembrouck/pluto/releases).
2. Put `pluto_v0155.hex` in a folder named `stock-firmware` inside this project.
3. Run `tools/flash.sh stock`.

Your original settings stay in place: these firmwares never write to the memory area where the stock firmware keeps them. Each firmware also has its own area, so switching between them keeps your patterns.

## Status

| | Simulated tests | Automatic check on a real Pluto | Played by hand |
|---|---|---|---|
| Sound, switches, moons, patching (first version of Pluto+) | ✅ | ✅ | ✅ |
| Pluto+ sequencing | ✅ | ✅ | ⏳ awaiting hardware test |
| Drone | ✅ | ✅ | ⏳ awaiting hardware test |
| Techno | ✅ | ✅ | ⏳ awaiting hardware test |
| Turing | ✅ | ✅ | ⏳ awaiting hardware test |

- **Simulated tests** run the real sound and sequencer code on a computer.
- **Automatic checks** run on the device with the output muted: processor load, audio errors, knob noise and saving.
- **Cable behaviour** in the three new firmwares, including moon recognition in Drone, has only been simulated so far.

**Not supported yet:** audio in, MIDI in, the MIDI and SYNC jacks, and the CV outputs. See the [open issues](https://github.com/CiaccoDavide/pluto-alternative-firmware/issues).

## Safety
- Start with the volume low, above all with headphones. Drone is continuous and Techno is loud.
- Installing firmware is at your own risk. Pluto can always be started in its install mode with the program button, even after a failed install.
- Do not touch the pads while Pluto starts: it measures them at that moment.

## For developers

```
firmware/
  lib/pluto/src/     shared code: hardware, audio output, voices, effects, scales, saving
  src/<firmware>/    one folder per firmware; the .h files do not depend on the hardware
  test_host/         tests that run on a computer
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
```

After `tools/check.sh`, install a normal build again with `tools/flash.sh`: the check build never makes a sound.

## Credits
- [Modern Sounds](https://www.modernsounds.co/pluto) designed Pluto.
- Turing is inspired by the [Turing Machine](https://www.musicthing.co.uk/Turing-Machine/) by Music Thing Modular.
- Built with [PlatformIO](https://platformio.org) and the [Teensy Audio Library](https://www.pjrc.com/teensy/td_libs_Audio.html).

## Licence
[MIT](LICENSE). Pluto and Modern Sounds are names of their owner, used here only to say what the software is for.
