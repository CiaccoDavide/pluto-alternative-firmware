# Kometa manual

**Two unstable voices that bend each other, through a dirty filter.**

Kometa is a synthesizer that you play **over MIDI**. It has no sequencer: without notes it stays silent.

**[▶ Try it in your browser](https://ciaccodavide.github.io/pluto-alternative-firmware/kometa/)**: play the keys on the screen, or your own MIDI keyboard. The simulator has the five patches of this manual as buttons.

> [!WARNING]
> **Custom firmware: use it at your own risk.** This is a personal hobby project. It is not made, tested or supported by Modern Sounds. It comes with no warranty, and as far as the law allows, the author accepts no responsibility for any damage, data loss or other problem caused by installing or using it.
>
> **Why it should not brick your Pluto:** the program that installs firmware (the bootloader) is in a [separate chip on the Teensy 4.1](https://www.pjrc.com/store/teensy41.html), which a firmware cannot overwrite. If an install fails or a firmware does not start, press the program button briefly and install again, or go back to the original firmware. This makes a permanent failure unlikely, not impossible.
>
> Only for units from **2023 or later**. Press the program button briefly, **never hold it**: about 15 seconds erases the whole memory. Start with the volume low.

[![Watch the Kometa video on YouTube](../images/video-kometa.jpg)](https://youtu.be/IJjFI5eE-E0)

**[▶ Watch all features on YouTube](https://youtu.be/IJjFI5eE-E0)** (12:02, with chapters). Sound and picture come from the simulator.

![Kometa panel](../images/panel-kometa.svg)

## Start Kometa
Hold **pads 1 and 3** while switching Pluto on, until the lights above them blink, then let go. Next time Kometa starts by itself, until you [choose another firmware](../../README.md#choose-a-firmware).

## First sound in 60 seconds
1. Turn the **volume wheel** down. Connect headphones to **AUDIO OUT**.
2. Connect a MIDI keyboard to **MIDI IN**, or a computer over USB. Start Kometa.
3. Set **both switches** to the top: low-pass filter, normal envelope.
4. Turn **SEQ 1 knob 1** (cutoff) to noon, **SEQ 1 knob 3** (envelope amount) to 2 o'clock, and **SCALE** fully left.
5. Play one low key, and raise the volume slowly. Both voices play it.
6. Hold a second key. Each voice takes one note.
7. Turn **SCALE** up slowly. The voices start to bend each other.

## How it works
![Signal flow](../images/flow-kometa.svg)

**One key:** both voices play it. **Two keys:** one voice each. Let go of one, and its voice glides back to join the other.

Each voice modulates the frequency of the other one. The modulation follows the envelopes, so a voice that fades bends its neighbour less: notes start wild and end pure.

## Controls
| Control | What it does |
|---|---|
| SEQ 1 knob 1 | Cutoff |
| SEQ 1 knob 2 | Resonance. Near the top the filter sings by itself, and its tone turns square |
| SEQ 1 knob 3 | Envelope amount. **Noon:** none. **Right:** each note opens the filter. **Left:** closes it |
| SEQ 1 knob 4 | Drive, into the filter and at the end of the chain |
| SEQ 2 knob 1 | Attack, 1.5 ms to 5 seconds |
| SEQ 2 knob 2 | Decay, 20 ms to 10 seconds |
| SEQ 2 knob 3 | Sustain |
| SEQ 2 knob 4 | Release, 12 ms to 12 seconds |
| VOICE 1 | Shape of both oscillators: triangle, saw, square, narrow pulse, noise |
| VOICE 1 switch | Filter. Top: low-pass. Middle: band-pass. Bottom: one of each |
| VOICE 2 | Detune of voice 2. **Around noon:** slow beating. **Further out:** a fifth and an octave above, or a fourth and an octave below (with one key) |
| VOICE 2 switch | Envelope. Top: once. Middle: loops while you hold a key. Bottom: HYDRA restarts it |
| SCALE | Cross-modulation, from none to noise |
| TIME | Delay time, 12 ms to 0.6 seconds |
| INTENSITY | Amount and repeats of the delay. Past 40% the light turns on, and the delay bends its own time |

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
| VOICE 2 MOD | Moves the shape around the knob | Raises the shape while high |
| VOICE 1 LEVEL | The volume | Sounds only while high |
| VOICE 2 LEVEL | Adds cross-modulation | Adds it while high |
| SEQ 1 STEP | Each rise plays the next key you hold, in the order you pressed them | Same, on each pulse |
| SEQ 2 STEP | Each rise restarts the envelopes | Same, on each pulse |
| SHUFFLE | Bends the delay time | Longer while high |
| DIRECTION | Fades between voice 1 and voice 2 | Voice 2 only while high |

| Output | What it sends |
|---|---|
| CHARON to HYDRA | The five LFOs |
| TOUCH | On while you hold a key |
| STEP INVERT | On while nobody holds a key |
| THRESHOLD | On after a hard note (velocity 90 or more), until a softer one |

## Pads and lights
![Pads](../images/pads-kometa.svg)

**Hold** a pad to use an effect for a moment. **Tap** it to keep the effect on, and tap again to switch it off.

![Lights](../images/leds-kometa.svg)

## Audio in
Connect a phone, a synth or a drum machine to **AUDIO IN** with a stereo 3.5 mm cable. The sound goes through the **filter, the distortion and the crossed echoes**, and you can play along.

- Turn **cutoff** up if you hear nothing: the filter also closes on outside sound. With a high resonance it rings, but it never sings by itself. The envelope of the first voice opens it when you play.
- There is no input knob: **set the level on the other device**. Start low.
- An empty jack is silent and changes nothing. More: **[Audio in](../audio-in.md)**.

## MIDI
Kometa listens to all MIDI channels, on the **MIDI IN** jack and over USB. In your music software, choose **Teensy MIDI** as the output.

| Message | What it does |
|---|---|
| Notes, velocity | Play; harder notes are louder |
| Pitch bend | Two semitones up or down |
| Mod wheel (CC 1) | Adds cross-modulation |
| Aftertouch | Opens the filter and adds cross-modulation |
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

### 1. Cold bass
![Cold bass](../images/patch-kometa-1.svg)

A plucked, driven bass line. Turn up **SEQ 1 knob 4** for more dirt.

### 2. Engine room
![Engine room](../images/patch-kometa-2.svg)

Play a low key and tap pad 1. HYDRA keeps the machine running; **CLOCK** is its speed.

### 3. The moon plays your chord
![The moon plays your chord](../images/patch-kometa-3.svg)

Hold three or four keys. CHARON plays them one by one, and STYX moves the filter.

### 4. Quarrel
![Quarrel](../images/patch-kometa-4.svg)

Hold two keys. They slowly start a fight, and make peace again.

### 5. Lost satellite
![Lost satellite](../images/patch-kometa-5.svg)

Play single high notes, into a delay that has lost its way.

## What is saved
Nothing. The sound is always what the knobs show, except for knobs moved over MIDI.

## Not supported yet
The SYNC jack and the CV outputs.

## Troubleshooting
| Problem | Try this |
|---|---|
| No sound | Turn up the volume wheel. This firmware needs MIDI notes: check the keyboard, and that your software sends to **Teensy MIDI** |
| A note never stops | Pad 1 holds the drone: tap it again |
| Only noise | Turn SCALE left, and VOICE 1 left of 3 o'clock |
| Notes repeat by themselves | Move the VOICE 2 switch to the top |
| Too harsh | Turn SEQ 1 knob 2 (resonance) and knob 4 (drive) down |
| Notes play one at a time | Unplug SEQ 1 STEP |
| A knob does nothing | MIDI may have moved it. Turn it a little and it takes over |

## Quick reference
- **Magenta:** cutoff, resonance, envelope amount, drive · **Cyan:** attack, decay, sustain, release
- **VOICE 1:** shape, filter · **VOICE 2:** detune, envelope · **SCALE:** cross-modulation
- **Pads:** hold, scream, attack each other, octave drop

## Credits
Inspired by the Formanta Polivoks and the SOMA Lyra-8. No affiliation; none of their code, sounds, texts or artwork are used.

[All firmwares](../../README.md) · [Install or go back to the original](../../README.md#install)
