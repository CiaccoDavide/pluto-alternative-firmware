# Turing manual

**Two melodies that write themselves. Let them change, or lock the ones you like.**

Inspired by the [Turing Machine](https://www.musicthing.co.uk/Turing-Machine/) by Music Thing Modular. The code here is new.

**[▶ Try it in your browser](https://ciaccodavide.github.io/pluto-alternative-firmware/turing/)**: the simulator has the five patches of this manual as buttons.

> [!WARNING]
> **Custom firmware: use it at your own risk.** This is a personal hobby project. It is not made, tested or supported by Modern Sounds. It comes with no warranty, and as far as the law allows, the author accepts no responsibility for any damage, data loss or other problem caused by installing or using it.
>
> **Why it should not brick your Pluto:** the program that installs firmware (the bootloader) is in a [separate chip on the Teensy 4.1](https://www.pjrc.com/store/teensy41.html), which a firmware cannot overwrite. If an install fails or a firmware does not start, press the program button briefly and install again, or go back to the original firmware. This makes a permanent failure unlikely, not impossible.
>
> Only for units from **2023 or later**. Press the program button briefly, **never hold it**: about 15 seconds erases the whole memory. Start with the volume low.

[![Watch the Turing video on YouTube](../images/video-turing.jpg)](https://youtu.be/Y7BELk4QGOI)

**[▶ Watch all features on YouTube](https://youtu.be/Y7BELk4QGOI)** (10:50, with chapters). Sound and picture come from the simulator.

![Turing panel](../images/panel-turing.svg)

## Start Turing
Hold **pad 4** while switching Pluto on, until the light above it blinks, then let go. Next time Turing starts by itself, until you [choose another firmware](../../README.md#choose-a-firmware).

## First sound in 60 seconds
1. Turn the **volume wheel** down. Connect headphones to **AUDIO OUT** and start Turing.
2. Set the knobs as in the picture, and **SCALE** a little right of fully left. No cables needed.
3. Raise the volume slowly: Voice 1 plays an endless random melody, Voice 2 another at half the speed.
4. When you hear something you like, **tap pad 1**. Both melodies are now locked and repeat.
5. Tap pad 1 again to set them free.

![Catch a melody](../images/patch-turing-1.svg)

## How it works
![One loop](../images/turing-register.svg)

Each voice has a loop of ones and zeros. At every step the loop moves along by one:
- a **1** plays a note, a **0** is a rest;
- the pattern of ones and zeros sets the pitch;
- the **chance knob** decides if the bit that returns is kept or flipped.

![Signal flow](../images/flow-turing.svg)

## Controls
The magenta knobs belong to loop 1 and Voice 1, the cyan knobs to loop 2 and Voice 2.

| Sequence knob | What it does |
|---|---|
| 1 Chance | **Fully right:** the loop repeats exactly. **Noon:** random. **Fully left:** repeats at double length, the second half being the mirror image of the first. In between: slow changes |
| 2 Length | 2 to 16 steps |
| 3 Range | How far the notes spread, up to 4 octaves. Fully left: one note |
| 4 Root | The lowest note, from C1 to C4 |

| Control | What it does |
|---|---|
| CLOCK | Speed: one step every 2 seconds up to 32 steps per second. Loop 2 runs at half speed |
| WIDTH | Note length, and length of the moon pulses |
| SCALE | [12 scales](../scales.md); fully left is free tuning |
| VOICE 1 / VOICE 2 | Timbre |
| Voice switches | Top: classic. Middle: FM. Bottom: pluck |
| TIME | Left: reverb (light on). Right: delay, longer the further you turn |
| INTENSITY | Amount of effect, and how long it lasts |

**SPREAD** sets how CHARON, STYX, NIX and KERBEROS read loop 1:

| SPREAD | A moon sends a pulse when |
|---|---|
| Noon | its bit is 1 |
| A little right | its bit and the next are both 1: fewer pulses |
| Further right | its bit differs from another: new rhythms |
| Fully right | its bit or another is 1: more pulses |
| Left | as at noon, with more and more surprises |

| Input | What it does |
|---|---|
| SEQ 1 STEP, SEQ 2 STEP | Clock for loop 1 / loop 2, instead of Pluto's own |
| DIRECTION | Loop 2 goes backwards while high. A short pulse reverses only its next step |
| SHUFFLE | Rotates the moons by one while high |
| VOICE LEVEL | Opens the voice only while the signal is high |
| VOICE MOD | Pushes the timbre up |

| Output | What it sends |
|---|---|
| CHARON, STYX, NIX, KERBEROS | Pulses made from the bits of loop 1 |
| HYDRA | Pluto's own clock |
| STEP INVERT | The opposite of the clock |
| THRESHOLD | High while loop 1 is in the upper half of its range |
| TOUCH | High while any pad is touched |

## Audio in
Connect a phone, a synth or a drum machine to **AUDIO IN** with a stereo 3.5 mm cable. The sound goes through the **delay and reverb**, and you can play along.

- Turn **INTENSITY** up. TIME chooses reverb (left) or delay (right). The melodies play along.
- There is no input knob: **set the level on the other device**. Start low.
- An empty jack is silent and changes nothing. More: **[Audio in](../audio-in.md)**.

## MIDI
Works on the MIDI jacks and over USB, on all channels. More about the clock, cables and controllers: **[MIDI and clock](../midi.md)**.

| Connect | What happens |
|---|---|
| A keyboard | Transposes both melodies. Middle C is the original pitch. It stays after you let go |
| Pitch bend | Bends both voices |
| MIDI clock | Loop 1 follows. With CLOCK at noon it moves once per 16th note |
| Other synths | Voice 1 plays them on channel 1, Voice 2 on channel 2 |

## Pads and lights
![Pads](../images/pads-turing.svg)

Tap pads 2 and 3 to write your own rhythm into the loops, even while they are locked. Changed your mind while holding a pad? Let go between half a second and a second: nothing happens.

![Lights](../images/leds-turing.svg)

## Patches to try
### 1. Catch a melody
The settings from the first section. Lock it, then tap **pad 4** a few times: each tap changes one bit in each loop. Hold **pad 1** and tap **pad 2** to save a favourite to memory 1.

### 2. Loop 1 drives loop 2
![Loop 1 drives loop 2](../images/patch-turing-2.svg)

Loop 2 moves only when loop 1 plays a 1. A short locked loop 2 becomes a bass line that follows the melody.

### 3. Bits shape the sound
![Bits shape the sound](../images/patch-turing-3.svg)

The timbre changes with the melody, and repeats when the melody does.

### 4. There and back
![There and back](../images/patch-turing-4.svg)

Loop 2 keeps turning around, so a locked loop still never gets boring.

### 5. Rhythm follows melody
![Rhythm follows melody](../images/patch-turing-5.svg)

**HYDRA** runs loop 2 at full speed. When the melody is high, **THRESHOLD** rotates the moons by one, so loop 2 takes its rhythm from KERBEROS instead.

## What is saved
Four memories, the current loops and the lock, about 3 seconds after your last pad action. A memory holds the two loops, not the knob positions.

## Troubleshooting
| Problem | Try this |
|---|---|
| No sound | Check the volume wheel. Unplug the STEP and LEVEL jacks. A loop may be all zeros: tap pad 2 |
| It never repeats | Tap pad 1 to lock it, or turn chance fully right |
| It always repeats | Tap pad 1 to unlock it, or turn chance towards noon |
| All notes are the same | Turn the range knob right |
| Recall does nothing | That memory is empty: save to it first |
| Loop 1 stops when patched | Clock SEQ 1 STEP from HYDRA, STEP INVERT or other gear. The other moons wait for loop 1 |
| It stopped, and pads and cables are fine | Your music software sent Stop. Turn CLOCK a little |

## Quick reference
- **Tap:** 1 lock · 2 write 1 · 3 write 0 · 4 change one bit
- **Hold 1 s, let go:** recall · **Hold, tap another:** save to the held pad
- **Chance:** right locked, noon random, left double length
- **Knobs:** chance, length, range, root

[All firmwares](../../README.md) · [Install or go back to the original](../../README.md#install)
