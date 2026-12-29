# Saudade manual

**Twelve real instruments in a tape machine that wobbles, saturates and fails.**

Saudade is a synthesizer that you play **over MIDI**. It has no sequencer: without notes it stays silent.

**[▶ Try it in your browser](https://ciaccodavide.github.io/pluto-alternative-firmware/saudade/)**: play the keys on the screen, or your own MIDI keyboard. The simulator has the five patches of this manual as buttons.

> [!WARNING]
> **Custom firmware: use it at your own risk.** This is a personal hobby project. It is not made, tested or supported by Modern Sounds. It comes with no warranty, and as far as the law allows, the author accepts no responsibility for any damage, data loss or other problem caused by installing or using it.
>
> **Why it should not brick your Pluto:** the program that installs firmware (the bootloader) is in a [separate chip on the Teensy 4.1](https://www.pjrc.com/store/teensy41.html), which a firmware cannot overwrite. If an install fails or a firmware does not start, press the program button briefly and install again, or go back to the original firmware. This makes a permanent failure unlikely, not impossible.
>
> Only for units from **2023 or later**. Press the program button briefly, **never hold it**: about 15 seconds erases the whole memory. Start with the volume low.

[![Watch the Saudade video on YouTube](../images/video-saudade.jpg)](https://youtu.be/vib76r5HStY)

**[▶ Watch all features on YouTube](https://youtu.be/vib76r5HStY)** (13:18, with chapters). Sound and picture come from the simulator.

![Saudade panel](../images/panel-saudade.svg)

## Start Saudade
Hold **pads 1 and 2** while switching Pluto on, until the lights above them blink, then let go. Next time Saudade starts by itself, until you [choose another firmware](../../README.md#choose-a-firmware).

## First sound in 60 seconds
1. Turn the **volume wheel** down. Connect headphones to **AUDIO OUT**.
2. Connect a MIDI keyboard to **MIDI IN**, or a computer over USB. Start Saudade.
3. Turn **SCALE** fully left (piano), and **SEQ 1 knob 3** (dark) fully right, so the filter is open.
4. Turn **VOICE 2** to 1 o'clock (pocket player), and the cyan knobs down.
5. Play a chord, and raise the volume slowly.
6. Turn **SEQ 2 knob 1** (wow) up. The pitch starts to drift.
7. Tap **pad 1**. The tape stops. Tap again to start it.

## How it works
![Signal flow](../images/flow-saudade.svg)

Five notes can sound at once. The sampler plays real recordings, then the tape machine changes the speed, tone and noise of everything together.

## Controls
| Control | What it does |
|---|---|
| SCALE | The sound, 12 of them, listed below |
| SEQ 1 knob 1: arrive | Attack, from 2 ms to 3 seconds. At the very end, notes spin up like a tape that starts |
| SEQ 1 knob 2: linger | Release, from 30 ms to 15 seconds |
| SEQ 1 knob 3: dark | Low-pass filter: dark at the left, open at the right |
| SEQ 1 knob 4: weight | **Left:** thin. **Noon:** as recorded. **Right:** adds an octave below |
| VOICE 1: company | From one player to a loose group, a little late and out of tune |
| VOICE 1 switch | Top: an octave up. Middle: as played. Bottom: an octave down |
| SEQ 2 knob 1: wow | Slow, random pitch drift |
| SEQ 2 knob 2: flutter | Fast shaking of pitch and loudness |
| SEQ 2 knob 3: saturate | Tape drive, from warm to broken |
| SEQ 2 knob 4: failure | Dropouts, pitch snags, crackles and pops, up to about six a second |
| VOICE 2: machine | The tape machine, 12 of them, listed below |
| VOICE 2 switch | Tape noise. Top: heavy. Middle: mild. Bottom: none |
| TIME | Left: large reverb with a high shimmer (light on). Right: long delay that swaps sides |
| INTENSITY | Amount of effect, and how long it lasts |

| | SCALE: sound | VOICE 2: machine |
|---|---|---|
| 1 (left) | Upright piano | Clean |
| 2 | Violin section | Studio reel |
| 3 | Cellos | Home reel |
| 4 | Flute | Cassette deck |
| 5 | Clarinet | Four-track |
| 6 | Quiet pipe organ | Four-track, half speed |
| 7 | Harmonica | Car stereo |
| 8 | Bowed psaltery | Pocket player |
| 9 | Harp | Dictaphone |
| 10 | Muted trumpet | Answering machine |
| 11 | Recorder | Toy recorder |
| 12 (right) | FM electric piano | Copy of a copy |

## Moons
In this firmware the moons are **LFOs**: slow waves that rise and fall. Pluto recognises which moon is at the other end of a cable and applies the exact, smooth value, as in [Drone](drone.md#how-it-works).

| Knob | What it does |
|---|---|
| CLOCK | Speed: from 3 minutes per wave to 20 waves per second |
| SPREAD | **Noon:** all moons at one speed, one after the other. **Right:** speeds drift apart. **Left:** smooth random |
| WIDTH | Shape. **Noon:** sine. **Left:** slow rise, quick fall. **Right:** soft square |

| Input | A moon here | Any other signal here |
|---|---|---|
| VOICE 1 MOD | Makes the sound darker as it rises | Darker while high |
| VOICE 2 MOD | Adds wow | Adds wow while high |
| VOICE 1 LEVEL | The volume: a held chord swells and fades | Sounds only while high |
| VOICE 2 LEVEL | Adds failure | Adds failure while high |
| SEQ 1 STEP | Each rise plays the next key you hold, in the order you pressed them | Same, on each pulse |
| SEQ 2 STEP | Each rise makes the tape snag once | Same, on each pulse |
| SHUFFLE | The tape sags, by up to four semitones | Sags while high |
| DIRECTION | Moves the sound left and right | Moves it to the right while high |

| Output | What it sends |
|---|---|
| CHARON to HYDRA | The five LFOs |
| TOUCH | On while you hold a key |
| STEP INVERT | On while nobody holds a key |
| THRESHOLD | On after a hard note (velocity 90 or more), until a softer one |

## Pads and lights
![Pads](../images/pads-saudade.svg)

**Hold** a pad to use an effect for a moment. **Tap** it to keep the effect on, and tap again to switch it off.

![Lights](../images/leds-saudade.svg)

## Audio in
Connect a phone, a synth or a drum machine to **AUDIO IN** with a stereo 3.5 mm cable. The sound goes through the **whole tape machine**, then the reverb or delay, and you can play along.

- Try **wow, saturate and failure**, and other machines with VOICE 2. **All four pads work on it**: stop, fail, freeze and half speed.
- There is no input knob: **set the level on the other device**. Start low.
- An empty jack is silent and changes nothing. More: **[Audio in](../audio-in.md)**.

## MIDI
Saudade listens to all MIDI channels, on the **MIDI IN** jack and over USB. In your music software, choose **Teensy MIDI** as the output.

| Message | What it does |
|---|---|
| Notes, velocity | Play; harder notes are louder |
| Pitch bend | Two semitones up or down |
| Mod wheel (CC 1) | Adds wow |
| Aftertouch | Opens the filter |
| CC 7, CC 11 | Volume, expression |
| CC 64 | Sustain pedal |
| Program change | Chooses the sound: 1 to 12, then again from 1 |

**MIDI clock:** the moons lock to it. With CLOCK at noon, one wave takes one bar. See [MIDI and clock](../midi.md).

Every knob also has a controller number, the same as in the original firmware. A knob on the panel takes over again as soon as you turn it.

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

## Patches to try
Knobs that are not lit in a picture can stay where they are.

### 1. Found in the attic
![Found in the attic](../images/patch-saudade-1.svg)

A piano in a worn pocket player, with a little of every fault.

### 2. The moon plays your chord
![The moon plays your chord](../images/patch-saudade-2.svg)

Hold a chord on the harp. **CLOCK** sets the speed.

### 3. It breaks when you let go
![It breaks when you let go](../images/patch-saudade-3.svg)

Play a chord, then lift your hands. The tape only fails in the pauses.

### 4. Tides
![Tides](../images/patch-saudade-4.svg)

Hold one string chord. Three moons move its volume, tone and place.

### 5. Dying batteries
![Dying batteries](../images/patch-saudade-5.svg)

With **SPREAD** fully left, random moons pull at the speed of a toy recorder.

## What is saved
Nothing. The sound is always what the knobs show, except for knobs moved over MIDI.

## Not supported yet
The SYNC jack and the CV outputs.

## Troubleshooting
| Problem | Try this |
|---|---|
| No sound | Turn up the volume wheel. This firmware needs MIDI notes: check the keyboard, and that your software sends to **Teensy MIDI** |
| Sound is thin or dull | Turn VOICE 2 (machine) left, SEQ 1 knob 3 right, and SEQ 1 knob 4 to noon |
| Sound drops out | That is failure: turn SEQ 2 knob 4 left and unplug VOICE 2 LEVEL |
| Only hiss after a note | Move the VOICE 2 switch down. The noise also fades 8 seconds after the last note |
| Notes play one at a time | Unplug SEQ 1 STEP |
| A knob does nothing | MIDI may have moved it. Turn it a little and it takes over |

## Quick reference
- **Magenta:** arrive, linger, dark, weight · **Cyan:** wow, flutter, saturate, failure
- **SCALE:** sound · **VOICE 1:** company, octave · **VOICE 2:** machine, noise
- **Pads:** stop, fail, freeze, half speed

## Credits
Inspired by the FRAKnoise Melancholytron and the Chase Bliss Generation Loss MKII. No affiliation; none of their code, sounds, texts or artwork are used. The recordings come from [VCSL](https://github.com/sgossner/VCSL) and [VSCO 2 Community Edition](https://github.com/sgossner/VSCO-2-CE) by Versilian Studios, in the public domain (CC0).

[All firmwares](../../README.md) · [Install or go back to the original](../../README.md#install)
