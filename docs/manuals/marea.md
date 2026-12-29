# Marea manual

**Strings, glass and metal, washed into a fading loop.**

Marea is a synthesizer that you play **over MIDI**. It has no sequencer: without notes it stays silent.

**[▶ Try it in your browser](https://ciaccodavide.github.io/pluto-alternative-firmware/marea/)**: play the keys on the screen, or your own MIDI keyboard. The simulator has the five patches of this manual as buttons.

> [!WARNING]
> **Custom firmware: use it at your own risk.** This is a personal hobby project. It is not made, tested or supported by Modern Sounds. It comes with no warranty, and as far as the law allows, the author accepts no responsibility for any damage, data loss or other problem caused by installing or using it.
>
> **Why it should not brick your Pluto:** the program that installs firmware (the bootloader) is in a [separate chip on the Teensy 4.1](https://www.pjrc.com/store/teensy41.html), which a firmware cannot overwrite. If an install fails or a firmware does not start, press the program button briefly and install again, or go back to the original firmware. This makes a permanent failure unlikely, not impossible.
>
> Only for units from **2023 or later**. Press the program button briefly, **never hold it**: about 15 seconds erases the whole memory. Start with the volume low.

[![Watch the Marea video on YouTube](../images/video-marea.jpg)](https://youtu.be/eoeSrkY-AYg)

**[▶ Watch all features on YouTube](https://youtu.be/eoeSrkY-AYg)** (11:14, with chapters). Sound and picture come from the simulator.

![Marea panel](../images/panel-marea.svg)

## Start Marea
Hold **pads 1 and 4** while switching Pluto on, until the lights above them blink, then let go. Next time Marea starts by itself, until you [choose another firmware](../../README.md#choose-a-firmware).

## First sound in 60 seconds
1. Turn the **volume wheel** down. Connect headphones to **AUDIO OUT**.
2. Connect a MIDI keyboard to **MIDI IN**, or a computer over USB. Start Marea.
3. Set **both switches** to the top: string, loop forwards.
4. Turn **VOICE 1** fully left (strike), and **SEQ 1 knobs 2 and 3** to 1 o'clock.
5. Play a few slow notes, and raise the volume slowly.
6. Stop playing. The loop brings your notes back, darker each time.
7. Turn **VOICE 1** right, and hold a key. Now a bow plays the string.

## How it works
![Signal flow](../images/flow-marea.svg)

Five notes can sound at once. Each key strikes or bows a **string**, a **glass** or a bar of **metal**. Six more strings, the sympathetic ones, are never played: they ring along with your notes, tuned to a chord above your lowest key.

Everything also falls into a stereo **loop**. With each pass it gets darker and a little further out of tune. A second playback head runs on a slightly shorter circle, so the loop never repeats exactly.

## Controls
| Control | What it does |
|---|---|
| SEQ 1 knob 1: structure | **Glass and metal:** overtones from in tune to bell-like. **String:** gets stiffer, like a piano wire |
| SEQ 1 knob 2: brightness | From soft to bright |
| SEQ 1 knob 3: damping | How long it rings, from 0.25 to 15 seconds |
| SEQ 1 knob 4: position | Where it is struck. This takes some harmonics away |
| SEQ 2 knob 1: length | Length of the loop, from 0.25 to 4 seconds |
| SEQ 2 knob 2: fading | How many passes a note survives: more to the right |
| SEQ 2 knob 3: blur | Smears the loop into a cloud |
| SEQ 2 knob 4: drift | The loop wanders in pitch |
| VOICE 1 | From strike to bow |
| VOICE 1 switch | Top: string. Middle: glass. Bottom: metal |
| VOICE 2 | Amount of the sympathetic strings |
| VOICE 2 switch | Loop. Top: forwards. Middle: backwards. Bottom: half speed, an octave lower |
| SCALE | Chord of the sympathetic strings, from left to right: octaves, fifths, major seventh, minor seventh, suspended, floating |
| TIME | Size of the room at the end |
| INTENSITY | Amount and length of the room |

## Moons
In this firmware the moons are **LFOs**: slow waves that rise and fall. Pluto recognises which moon is at the other end of a cable and applies the exact, smooth value, as in [Drone](drone.md#how-it-works).

| Knob | What it does |
|---|---|
| CLOCK | Speed: from 3 minutes per wave to 20 waves per second |
| SPREAD | **Noon:** all moons at one speed, one after the other. **Right:** speeds drift apart. **Left:** smooth random |
| WIDTH | Shape. **Noon:** sine. **Left:** slow rise, quick fall. **Right:** soft square |

| Input | A moon here | Any other signal here |
|---|---|---|
| VOICE 1 MOD | Moves the brightness around the knob | Brighter while high |
| VOICE 2 MOD | Moves the structure around the knob | More structure while high |
| VOICE 1 LEVEL | The volume of the strings | They sound only while high |
| VOICE 2 LEVEL | How much falls into the loop | Notes enter the loop only while high |
| SEQ 1 STEP | Each rise plays the next key you hold, in the order you pressed them | Same, on each pulse |
| SEQ 2 STEP | Each rise strikes all held notes again | Same, on each pulse |
| SHUFFLE | Bends the loop speed, up to 5 semitones each way | 5 semitones faster while high |
| DIRECTION | Fades between your notes and the loop | Loop only while high |

| Output | What it sends |
|---|---|
| CHARON to HYDRA | The five LFOs |
| TOUCH | On while you hold a key |
| STEP INVERT | On while nobody holds a key |
| THRESHOLD | On after a hard note (velocity 90 or more), until a softer one |

## Pads and lights
![Pads](../images/pads-marea.svg)

**Hold** a pad to use an effect for a moment. **Tap** it to keep the effect on, and tap again to switch it off.

![Lights](../images/leds-marea.svg)

## Audio in
Connect a phone, a synth or a drum machine to **AUDIO IN** with a stereo 3.5 mm cable. The sound goes through the **sympathetic strings, the loop and the room**, and you can play along.

- Turn **VOICE 2** up: the strings ring with every sound that has their notes. Pad 1 records it into the loop.
- There is no input knob: **set the level on the other device**. Start low.
- An empty jack is silent and changes nothing. More: **[Audio in](../audio-in.md)**.

## MIDI
Marea listens to all MIDI channels, on the **MIDI IN** jack and over USB. In your music software, choose **Teensy MIDI** as the output.

| Message | What it does |
|---|---|
| Notes, velocity | Play; harder notes are louder |
| Pitch bend | Two semitones up or down |
| Mod wheel (CC 1) | Adds bow |
| Aftertouch | Brighter |
| CC 7, CC 11 | Volume, expression |
| CC 64 | Sustain pedal |

**MIDI clock:** the moons lock to it. With CLOCK at noon, one wave takes one bar. The loop keeps to whole beats. See [MIDI and clock](../midi.md).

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

### 1. Harp by the sea
![Harp by the sea](../images/patch-marea-1.svg)

Play slow, broken chords. Then stop, and listen.

### 2. The moon plays your chord
![The moon plays your chord](../images/patch-marea-2.svg)

Set the VOICE 1 switch to the middle (glass) and hold four keys.

### 3. Slow bows
![Slow bows](../images/patch-marea-3.svg)

Hold long chords. They swell and fall like breathing.

### 4. The tide turns
![The tide turns](../images/patch-marea-4.svg)

Set the VOICE 2 switch to the middle (backwards). Your notes sink, and the loop comes up behind them.

### 5. Only what you let go
![Only what you let go](../images/patch-marea-5.svg)

Play short chords with long gaps. The loop only catches the tail of each chord.

## What is saved
Nothing. The sound is always what the knobs show, except for knobs moved over MIDI.

## Not supported yet
The SYNC jack and the CV outputs.

## Troubleshooting
| Problem | Try this |
|---|---|
| No sound | Turn up the volume wheel. This firmware needs MIDI notes: check the keyboard, and that your software sends to **Teensy MIDI** |
| The loop is silent | Unplug VOICE 2 LEVEL and DIRECTION, and switch off pad 2 |
| New notes do not enter the loop | Pad 2 freezes the loop: tap it again |
| Too muddy | Turn SEQ 2 knob 2 (fading) left, and switch off pad 4 |
| Out of tune | Turn SEQ 2 knob 4 (drift) left. With glass or metal, also SEQ 1 knob 1 |
| Notes play one at a time | Unplug SEQ 1 STEP |
| A knob does nothing | MIDI may have moved it. Turn it a little and it takes over |

## Quick reference
- **Magenta:** structure, brightness, damping, position · **Cyan:** length, fading, blur, drift
- **VOICE 1:** strike to bow, material · **VOICE 2:** sympathetic strings, loop direction · **SCALE:** their chord
- **Pads:** record, freeze, backwards, let all ring

## Credits
Inspired by the ideas of modal resonators such as Mutable Instruments Rings, and by tape loops. No affiliation; none of their code, sounds, texts or artwork are used.

[All firmwares](../../README.md) · [Install or go back to the original](../../README.md#install)
