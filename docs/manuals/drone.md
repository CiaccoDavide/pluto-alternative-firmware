# Drone manual

**Two four-note chords that never stop, and five moons that move them slowly.**

**[▶ Try it in your browser](https://ciaccodavide.github.io/pluto-alternative-firmware/drone/)**: the simulator has the five patches of this manual as buttons.

> [!WARNING]
> **Custom firmware: use it at your own risk.** This is a personal hobby project. It is not made, tested or supported by Modern Sounds. It comes with no warranty, and as far as the law allows, the author accepts no responsibility for any damage, data loss or other problem caused by installing or using it.
>
> **Why it should not brick your Pluto:** the program that installs firmware (the bootloader) is in a [separate chip on the Teensy 4.1](https://www.pjrc.com/store/teensy41.html), which a firmware cannot overwrite. If an install fails or a firmware does not start, press the program button briefly and install again, or go back to the original firmware. This makes a permanent failure unlikely, not impossible.
>
> Only for units from **2023 or later**. Press the program button briefly, **never hold it**: about 15 seconds erases the whole memory. Start with the volume low.

[![Watch the Drone video on YouTube](../images/video-drone.jpg)](https://youtu.be/2Y9rk46js5k)

**[▶ Watch all features on YouTube](https://youtu.be/2Y9rk46js5k)** (9:31, with chapters). Sound and picture come from the simulator.

![Drone panel](../images/panel-drone.svg)

## Start Drone
Hold **pad 2** while switching Pluto on, until the light above it blinks, then let go. Next time Drone starts by itself, until you [choose another firmware](../../README.md#choose-a-firmware).

## First sound in 60 seconds
1. Turn the **volume wheel** down. Connect headphones to **AUDIO OUT** and start Drone.
2. Set **SCALE** a little right of fully left (major pentatonic).
3. Set **TIME** to 8 o'clock and **INTENSITY** to noon, for a large reverb.
4. Raise the volume slowly. You hear eight notes: no cables needed.
5. Turn the magenta knobs for chord A and the cyan knobs for chord B. Notes glide to their new pitch.
6. Patch **CHARON** to **VOICE 1 MOD**. Chord A starts to breathe.

## How it works
![Signal flow](../images/flow-drone.svg)

In this firmware the moons are **LFOs**: slow waves that rise and fall. Pluto's jacks can only be on or off, so the firmware uses a trick:

![How a moon becomes an LFO](../images/drone-cable.svg)

Pluto recognises which moon is at the other end of each cable, and applies the exact smooth value. The lights fade with the LFOs too.

> **Patching a moon to other gear:** outside Pluto you get the fast on/off stream, not a smooth voltage. A simple low-pass filter turns it into one.

## Controls
| Control | What it does |
|---|---|
| SEQ 1 knobs | The four notes of chord A, from C1 to C5 |
| SEQ 2 knobs | The four notes of chord B, from C1 to C5 |
| SCALE | [12 scales](../scales.md); fully left is free tuning |
| VOICE 1 / VOICE 2 | Timbre of chord A / B |
| Voice switches | Top: warm, from soft to bright. Middle: FM, from pure to metallic. Bottom: choir, from "oo" to "ee" |
| CLOCK | LFO speed: from 3 minutes per wave to 20 waves per second |
| SPREAD | **Noon:** all moons at one speed, one after the other. **Right:** speeds drift apart. **Left:** smooth random |
| WIDTH | LFO shape. **Noon:** sine. **Left:** slow rise, quick fall. **Right:** soft square |
| TIME | Left: large reverb with a high shimmer (light on). Right: long delay that swaps sides |
| INTENSITY | Amount of effect, and how long it lasts |

![LFO shapes](../images/drone-lfos.svg)

| Input | A moon here moves | Any other signal here |
|---|---|---|
| VOICE 1 / 2 MOD | The timbre, up and down around the knob | Raises the timbre slowly |
| VOICE 1 / 2 LEVEL | The volume of the chord | Fades the chord in while high |
| SEQ 1 / SEQ 2 STEP | The detune, from calm to wide | Widens the detune |
| DIRECTION | The notes across left and right | Moves the notes across |
| SHUFFLE | Blends each moon into its neighbour | Same |

| Output | What it sends |
|---|---|
| CHARON to HYDRA | The five LFOs |
| STEP INVERT | On while CHARON is low |
| THRESHOLD | On while CHARON is higher than STYX |
| TOUCH | On while any pad is touched |

## Audio in
Connect a phone, a synth or a drum machine to **AUDIO IN** with a stereo 3.5 mm cable. The sound goes through the **shimmer reverb or the ping-pong delay**, and you can play along.

- Turn **INTENSITY** up. TIME chooses reverb (left) or delay (right). To hear only the outside sound, tap the pads until all notes are off.
- There is no input knob: **set the level on the other device**. Start low.
- An empty jack is silent and changes nothing. More: **[Audio in](../audio-in.md)**.

## MIDI
Works on the MIDI jacks and over USB, on all channels. More about the clock, cables and controllers: **[MIDI and clock](../midi.md)**.

| Connect | What happens |
|---|---|
| A keyboard | The keys that you hold become the chords, and stay when you let go. Up to four notes go to both chords; the fifth to eighth go to chord B |
| Pitch bend, CC 7, CC 11 | Bends everything, volume |
| MIDI clock | The moons lock to the bar. With CLOCK at noon, one wave takes one bar |

Turn a sequence knob to give that chord back to the knobs.

## Pads and lights
![Pads](../images/pads-drone.svg)

Each pad controls one note in **both** chords. Notes fade over about a second.

![Lights](../images/leds-drone.svg)

The cyan knobs' lights also show which notes are on.

## Patches to try
### 1. Breathing timbre
![Breathing timbre](../images/patch-drone-1.svg)

The chords open and close at different moments. One breath takes about 20 seconds; turn **CLOCK** to change it.

### 2. Tides
![Tides](../images/patch-drone-2.svg)

The two chords rise and fall like tides. The reverb fills the space between them.

### 3. Slow, uncertain tuning
![Slow, uncertain tuning](../images/patch-drone-3.svg)

With **SPREAD** fully left, the moons wander. The tuning drifts like an old tape.

### 4. Everything moves
![Everything moves](../images/patch-drone-4.svg)

Timbre, detune and stereo all move at unrelated speeds. The result takes a very long time to repeat.

### 5. Play the swells
![Play the swells](../images/patch-drone-5.svg)

Chord A is silent until you **hold** a pad, then it rises with that note in front. Let go and it fades. Hold for longer than a moment: a quick tap switches the note on or off instead.

## What is saved
Which notes are on, about 3 seconds after your last tap. Everything else follows the knobs.

## Troubleshooting
| Problem | Try this |
|---|---|
| No sound | Check the volume wheel. Tap the pads: the notes may all be off |
| One chord is silent | Unplug its LEVEL jack, or wait: its LFO may be low |
| A moon seems to do nothing | Turn CLOCK right to speed it up |
| Changes come in steps | Turn WIDTH to noon |
| Too muddy | Turn some low notes up, or turn INTENSITY down |
| The moons move at a strange speed | A MIDI clock may be arriving: see [MIDI and clock](../midi.md) |

## Quick reference
- **Tap:** note on or off · **Hold:** swell
- **SPREAD:** left random, noon together, right apart
- **WIDTH:** left ramp, noon sine, right square
- **TIME:** left shimmer reverb, right long delay

[All firmwares](../../README.md) · [Install or go back to the original](../../README.md#install)
