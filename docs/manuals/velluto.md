# Velluto manual

**A vintage polysynth that ages.**

Velluto is a synthesizer that you play **over MIDI**. It has no sequencer: without notes it stays silent.

**[▶ Try it in your browser](https://ciaccodavide.github.io/pluto-alternative-firmware/velluto/)**: play the keys on the screen, or your own MIDI keyboard. The simulator has the five patches of this manual as buttons.

> [!WARNING]
> **Custom firmware: use it at your own risk.** This is a personal hobby project. It is not made, tested or supported by Modern Sounds. It comes with no warranty, and as far as the law allows, the author accepts no responsibility for any damage, data loss or other problem caused by installing or using it.
>
> **Why it should not brick your Pluto:** the program that installs firmware (the bootloader) is in a [separate chip on the Teensy 4.1](https://www.pjrc.com/store/teensy41.html), which a firmware cannot overwrite. If an install fails or a firmware does not start, press the program button briefly and install again, or go back to the original firmware. This makes a permanent failure unlikely, not impossible.
>
> Only for units from **2023 or later**. Press the program button briefly, **never hold it**: about 15 seconds erases the whole memory. Start with the volume low.

[![Watch the Velluto video on YouTube](../images/video-velluto.jpg)](https://youtu.be/oOaoZLLVCZI)

**[▶ Watch all features on YouTube](https://youtu.be/oOaoZLLVCZI)** (11:28, with chapters). Sound and picture come from the simulator.

![Velluto panel](../images/panel-velluto.svg)

## Start Velluto
Hold **pads 2 and 4** while switching Pluto on, until the lights above them blink, then let go. Next time Velluto starts by itself, until you [choose another firmware](../../README.md#choose-a-firmware).

## First sound in 60 seconds
1. Turn the **volume wheel** down. Connect headphones to **AUDIO OUT**.
2. Connect a MIDI keyboard to **MIDI IN**, or a computer over USB. Start Velluto.
3. Set **both switches** to the top: five voices, ring modulator off.
4. Turn **SEQ 1 knob 1** (cutoff) to 11 o'clock, **knob 3** to 2 o'clock, and **knob 4** to noon.
5. Turn **SEQ 2 knob 1** (attack) to 11 o'clock, and the other cyan knobs to 1 o'clock.
6. Play a wide chord, and raise the volume slowly. This is slow brass.
7. Turn **SCALE** to the right. The instrument gets older.

## How it works
![Signal flow](../images/flow-velluto.svg)

Five notes can sound at once. Every key plays **two layers** of three oscillators, each with its own ladder filter that is always a little overdriven. Layer 1 is dark, with one oscillator an octave down. Layer 2 is lighter, with one an octave up, and it opens a little later.

**Age** makes each voice lose its calibration in its own way: tuning, filter, envelope, loudness. The faults come from the serial number of the chip in your Pluto. So every Pluto ages differently, and yours sounds the same after every start.

## Controls
| Control | What it does |
|---|---|
| SEQ 1 knob 1 | Cutoff |
| SEQ 1 knob 2 | Resonance. The bass stays when you turn it up |
| SEQ 1 knob 3 | Envelope amount. **Noon:** none. **Right:** each note opens the filter. **Left:** closes it |
| SEQ 1 knob 4 | Balance: layer 1 at the left, both at noon, layer 2 at the right |
| SEQ 2 knob 1 | Attack, 1.5 ms to 3 seconds |
| SEQ 2 knob 2 | Decay, 20 ms to 8 seconds |
| SEQ 2 knob 3 | Sustain |
| SEQ 2 knob 4 | Release, 6 ms to 5 seconds |
| VOICE 1 | Wave: triangle, saw, then a pulse whose width moves |
| VOICE 1 switch | Voices. Top: five. Middle: all in unison on one note. Bottom: shared by two notes |
| VOICE 2 | Detune of the oscillators |
| VOICE 2 switch | Ring modulator. Top: off. Middle: soft bells, an octave above. Bottom: wild, falling to an odd, metallic interval |
| SCALE | Age, from new to 50 years. Near the end, contacts start to fail |
| TIME | Size and amount of the room |
| INTENSITY | Amount of the string ensemble |

## Moons
In this firmware the moons are **LFOs**: slow waves that rise and fall. Pluto recognises which moon is at the other end of a cable and applies the exact, smooth value, as in [Drone](drone.md#how-it-works).

| Knob | What it does |
|---|---|
| CLOCK | Speed: from 3 minutes per wave to 20 waves per second |
| SPREAD | **Noon:** all moons at one speed, one after the other. **Right:** speeds drift apart. **Left:** smooth random |
| WIDTH | Shape. **Noon:** sine. **Left:** slow rise, quick fall. **Right:** soft square |

| Input | A moon here | Any other signal here |
|---|---|---|
| VOICE 1 MOD | Moves the cutoff around the knob | Raises the cutoff while high |
| VOICE 2 MOD | Moves the wave around the knob | Moves it to the right while high |
| VOICE 1 LEVEL | The volume | Sounds only while high |
| VOICE 2 LEVEL | Adds ring modulator | Adds it while high |
| SEQ 1 STEP | Each rise plays the next key you hold, in the order you pressed them | Same, on each pulse |
| SEQ 2 STEP | Each rise restarts the envelopes | Same, on each pulse |
| SHUFFLE | Changes the size of the room | Larger while high |
| DIRECTION | Fades between layer 1 and layer 2 | More of layer 2 while high |

| Output | What it sends |
|---|---|
| CHARON to HYDRA | The five LFOs |
| TOUCH | On while you hold a key |
| STEP INVERT | On while nobody holds a key |
| THRESHOLD | On after a hard note (velocity 90 or more), until a softer one |

## Pads and lights
![Pads](../images/pads-velluto.svg)

**Hold** a pad to use an effect for a moment. **Tap** it to keep the effect on, and tap again to switch it off.

![Lights](../images/leds-velluto.svg)

## Audio in
Connect a phone, a synth or a drum machine to **AUDIO IN** with a stereo 3.5 mm cable. The sound goes through the **ensemble and the room**, and you can play along.

- Turn **INTENSITY** up. Pad 3 makes the ensemble faster.
- There is no input knob: **set the level on the other device**. Start low.
- An empty jack is silent and changes nothing. More: **[Audio in](../audio-in.md)**.

## MIDI
Velluto listens to all MIDI channels, on the **MIDI IN** jack and over USB. In your music software, choose **Teensy MIDI** as the output.

| Message | What it does |
|---|---|
| Notes, velocity | Play; harder notes are louder |
| Pitch bend | Two semitones up or down |
| Mod wheel (CC 1) | Vibrato |
| Aftertouch | Opens the filter, with a little volume and vibrato. Works for each key by itself, if your keyboard sends it |
| CC 7, CC 11 | Volume, expression |
| CC 64 | Sustain pedal |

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

### 1. Slow brass
![Slow brass](../images/patch-velluto-1.svg)

Play wide chords with a firm touch, and press the keys for more.

### 2. Rain on the city
![Rain on the city](../images/patch-velluto-2.svg)

Hold long chords. The filter and the pulses move in a large room.

### 3. Round bass
![Round bass](../images/patch-velluto-3.svg)

Tap pad 1 (unison), and play short, low notes.

### 4. The moon plays your chord
![The moon plays your chord](../images/patch-velluto-4.svg)

Hold four keys. STYX moves between the layers.

### 5. Bells in an old tower
![Bells in an old tower](../images/patch-velluto-5.svg)

Set the VOICE 2 switch to the middle (soft), and play slow, single notes.

## What is saved
Nothing. The sound is always what the knobs show, except for knobs moved over MIDI.

## Not supported yet
The SYNC jack and the CV outputs.

## Troubleshooting
| Problem | Try this |
|---|---|
| No sound | Turn up the volume wheel. This firmware needs MIDI notes: check the keyboard, and that your software sends to **Teensy MIDI** |
| Out of tune | Turn SCALE left, and switch off pad 4 |
| Only one note at a time | Move the VOICE 1 switch to the top, and switch off pad 1 |
| Metallic sound | Move the VOICE 2 switch to the top, and unplug VOICE 2 LEVEL |
| Notes slide | Pad 2 is glide: tap it again |
| Notes play one at a time | Unplug SEQ 1 STEP |
| A knob does nothing | MIDI may have moved it. Turn it a little and it takes over |

## Quick reference
- **Magenta:** cutoff, resonance, envelope amount, layer balance · **Cyan:** attack, decay, sustain, release
- **VOICE 1:** wave, voices · **VOICE 2:** detune, ring modulator · **SCALE:** age
- **Pads:** unison, glide, fast chorus, needs service

## Credits
Inspired by the Moog Memorymoog and the Yamaha CS-80. No affiliation; none of their code, sounds, texts or artwork are used.

[All firmwares](../../README.md) · [Install or go back to the original](../../README.md#install)
