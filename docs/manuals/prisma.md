# Prisma manual

**Seven oscillators that bloom from one key into a chord.**

Prisma is a synthesizer that you play **over MIDI**. It has no sequencer: without notes it stays silent.

**[▶ Try it in your browser](https://ciaccodavide.github.io/pluto-alternative-firmware/prisma/)**: play the keys on the screen, or your own MIDI keyboard. The simulator has the five patches of this manual as buttons.

> [!WARNING]
> **Custom firmware: use it at your own risk.** This is a personal hobby project. It is not made, tested or supported by Modern Sounds. It comes with no warranty, and as far as the law allows, the author accepts no responsibility for any damage, data loss or other problem caused by installing or using it.
>
> **Why it should not brick your Pluto:** the program that installs firmware (the bootloader) is in a [separate chip on the Teensy 4.1](https://www.pjrc.com/store/teensy41.html), which a firmware cannot overwrite. If an install fails or a firmware does not start, press the program button briefly and install again, or go back to the original firmware. This makes a permanent failure unlikely, not impossible.
>
> Only for units from **2023 or later**. Press the program button briefly, **never hold it**: about 15 seconds erases the whole memory. Start with the volume low.

[![Watch the Prisma video on YouTube](../images/video-prisma.jpg)](https://youtu.be/VnRqincGr-I)

**[▶ Watch all features on YouTube](https://youtu.be/VnRqincGr-I)** (11:35, with chapters). Sound and picture come from the simulator.

![Prisma panel](../images/panel-prisma.svg)

## Start Prisma
Hold **pads 2 and 3** while switching Pluto on, until the lights above them blink, then let go. Next time Prisma starts by itself, until you [choose another firmware](../../README.md#choose-a-firmware).

## First sound in 60 seconds
1. Turn the **volume wheel** down. Connect headphones to **AUDIO OUT**.
2. Connect a MIDI keyboard to **MIDI IN**, or a computer over USB. Start Prisma.
3. Set **both switches** to the top: analog waves, low-pass filter.
4. Turn **SEQ 1 knob 1** to 10 o'clock, **knob 2** to 2 o'clock, **knobs 3 and 4** fully left.
5. Turn **SEQ 2 knob 3** (cutoff) to 3 o'clock, and **VOICE 1 and 2** fully left.
6. Play a chord, and raise the volume slowly. This is the classic supersaw.
7. Hold one key, and turn **SEQ 1 knob 1** slowly to the right. The note opens into a chord.

## How it works
![Signal flow](../images/flow-prisma.svg)

Five notes can sound at once, each with **seven oscillators**.

- **Detune:** in the first half of its knob, they drift apart as on the original supersaw.
- **Bloom:** in the second half, they slide away to the notes of a chord.
- **Prism:** each oscillator takes its own place in the row of waves, and one of the five moons moves it from there.

## Controls
| Control | What it does |
|---|---|
| SEQ 1 knob 1 | **Left half:** detune. **Right half:** bloom, into the chord of SCALE (TIME light on) |
| SEQ 1 knob 2: mix | The centre oscillator against the six at the sides |
| SEQ 1 knob 3: wave | Moves all oscillators through the row of four waves |
| SEQ 1 knob 4: prism | Spreads the oscillators over the row, moved by the moons |
| SEQ 2 knob 1 | Attack, 1 ms to 3 seconds |
| SEQ 2 knob 2 | Release, 4 ms to 5 seconds |
| SEQ 2 knob 3 | Cutoff |
| SEQ 2 knob 4 | Resonance |
| VOICE 1 | Wave folding: more and more overtones |
| VOICE 1 switch | Row of waves. Top: saw, pulse, square, triangle. Middle: saw, two vocal waves, glass. Bottom: saw, folded, stepped, metal |
| VOICE 2 | Sync sweep: a bright, tearing sound |
| VOICE 2 switch | Filter. Top: low-pass. Middle: band-pass. Bottom: high-pass |
| SCALE | Chord for bloom, from left to right: octaves, fifths, major, minor, major 9, minor 9, suspended, floating |
| TIME | Echo time, 20 ms to 0.7 seconds |
| INTENSITY | Amount and repeats of the echoes, which cross from side to side |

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
| VOICE 2 LEVEL | Adds bloom: the chord opens and closes | Opens while high |
| SEQ 1 STEP | Each rise plays the next key you hold, in the order you pressed them | Same, on each pulse |
| SEQ 2 STEP | Each rise restarts the envelopes | Same, on each pulse |
| SHUFFLE | Bends the echo time | Longer while high |
| DIRECTION | Moves the mix between centre and sides | More sides while high |

| Output | What it sends |
|---|---|
| CHARON to HYDRA | The five LFOs |
| TOUCH | On while you hold a key |
| STEP INVERT | On while nobody holds a key |
| THRESHOLD | On after a hard note (velocity 90 or more), until a softer one |

## Pads and lights
![Pads](../images/pads-prisma.svg)

**Hold** a pad to use an effect for a moment. **Tap** it to keep the effect on, and tap again to switch it off.

![Lights](../images/leds-prisma.svg)

## Audio in
Connect a phone, a synth or a drum machine to **AUDIO IN** with a stereo 3.5 mm cable. The sound goes through the **wavefolder, the filter and the echoes**, and you can play along.

- Turn **VOICE 1** up for new overtones, then move the cutoff.
- There is no input knob: **set the level on the other device**. Start low.
- An empty jack is silent and changes nothing. More: **[Audio in](../audio-in.md)**.

## MIDI
Prisma listens to all MIDI channels, on the **MIDI IN** jack and over USB. In your music software, choose **Teensy MIDI** as the output.

| Message | What it does |
|---|---|
| Notes, velocity | Play; harder notes are louder |
| Pitch bend | Two semitones up or down |
| Mod wheel (CC 1) | Adds bloom |
| Aftertouch | Opens the filter |
| CC 7, CC 11 | Volume, expression |
| CC 64 | Sustain pedal |

**MIDI clock:** the moons lock to it. With CLOCK at noon, one wave takes one bar. The echoes keep to note values. See [MIDI and clock](../midi.md).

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

### 1. Big chords
![Big chords](../images/patch-prisma-1.svg)

Play wide chords with both hands. Hold pad 2 before the drop.

### 2. One finger, whole chord
![One finger, whole chord](../images/patch-prisma-2.svg)

Play single, low keys, and change the chord with **SCALE**.

### 3. Slow light
![Slow light](../images/patch-prisma-3.svg)

Set the VOICE 1 switch to the middle (voices and glass), and hold long chords.

### 4. The moon opens the flower
![The moon opens the flower](../images/patch-prisma-4.svg)

Hold a single key. It unfolds into a chord, and closes again.

### 5. Running lights
![Running lights](../images/patch-prisma-5.svg)

Set the VOICE 1 switch to the bottom (digital), and hold four keys.

## What is saved
Nothing. The sound is always what the knobs show, except for knobs moved over MIDI.

## Not supported yet
The SYNC jack and the CV outputs.

## Troubleshooting
| Problem | Try this |
|---|---|
| No sound | Turn up the volume wheel. This firmware needs MIDI notes: check the keyboard, and that your software sends to **Teensy MIDI** |
| Wrong notes in a chord | Bloom adds its own notes: turn SEQ 1 knob 1 left of noon, or play one key |
| The pitch climbs | Pad 2 is the riser: tap it again |
| Sound is chopped | Pad 3 is the gate: tap it again |
| Prism does not move | Turn CLOCK right, and switch off pad 4 |
| Notes play one at a time | Unplug SEQ 1 STEP |
| A knob does nothing | MIDI may have moved it. Turn it a little and it takes over |

## Quick reference
- **Magenta:** detune then bloom, mix, wave, prism · **Cyan:** attack, release, cutoff, resonance
- **VOICE 1:** fold, waves · **VOICE 2:** sync, filter · **SCALE:** chord
- **Pads:** full bloom, riser, gate, freeze the waves

## Credits
The detune and mix curves follow the measurements of the Roland JP-8000 in Adam Szabo's paper [How to Emulate the Super Saw](https://www.adamszabo.com/internet/adam_szabo_how_to_emulate_the_super_saw.pdf). No affiliation with Roland; no code, sounds, texts or artwork of other makers are used.

[All firmwares](../../README.md) · [Install or go back to the original](../../README.md#install)
