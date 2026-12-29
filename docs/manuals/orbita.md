# Orbita manual

**144 pure tones that orbit the notes you hold, and remember your favourites.**

Orbita is a synthesizer that you play **over MIDI**. It has no sequencer: until you play a note it stays silent.

**[▶ Try it in your browser](https://ciaccodavide.github.io/pluto-alternative-firmware/orbita/)**: play the keys on the screen, or your own MIDI keyboard. The simulator has the five patches of this manual as buttons.

> [!WARNING]
> **Custom firmware: use it at your own risk.** This is a personal hobby project. It is not made, tested or supported by Modern Sounds. It comes with no warranty, and as far as the law allows, the author accepts no responsibility for any damage, data loss or other problem caused by installing or using it.
>
> **Why it should not brick your Pluto:** the program that installs firmware (the bootloader) is in a [separate chip on the Teensy 4.1](https://www.pjrc.com/store/teensy41.html), which a firmware cannot overwrite. If an install fails or a firmware does not start, press the program button briefly and install again, or go back to the original firmware. This makes a permanent failure unlikely, not impossible.
>
> Only for units from **2023 or later**. Press the program button briefly, **never hold it**: about 15 seconds erases the whole memory. Start with the volume low.

[![Watch the Orbita video on YouTube](../images/video-orbita.jpg)](https://youtu.be/Jga3Bkr-TP4)

**[▶ Watch all features on YouTube](https://youtu.be/Jga3Bkr-TP4)** (13:25, with chapters). Sound and picture come from the simulator.

![Orbita panel](../images/panel-orbita.svg)

## Start Orbita
Hold **pads 3 and 4** while switching Pluto on, until the lights above them blink, then let go. Next time Orbita starts by itself, until you [choose another firmware](../../README.md#choose-a-firmware).

## First sound in 60 seconds
1. Turn the **volume wheel** down. Connect headphones to **AUDIO OUT**.
2. Connect a MIDI keyboard to **MIDI IN**, or a computer over USB. Start Orbita.
3. Set **both switches** to the top: round orbits, tones shared equally.
4. Turn **SEQ 1 knob 1** (pull) and **knob 2** (orbit) to 11 o'clock, **knobs 3 and 4** to noon.
5. Turn all four **SEQ 2** knobs to 10 o'clock, **VOICE 1** (matter) to 3 o'clock, **VOICE 2** and **SCALE** fully left.
6. Hold a chord, and raise the volume slowly. Then play another chord: the same tones fly to the new notes.
7. Hold **pad 1**, then let go. Everything flies apart, and comes back.

## How it works
![Signal flow](../images/flow-orbita.svg)

Other synthesizers start a new sound for every key. Orbita has one **swarm** of up to 144 pure tones, which only moves.

- **A key is a planet.** It pulls tones into orbit around its harmonics. You hear the orbits as shimmer, and as movement from left to right. Up to five keys can sound at once.
- **A new chord moves the same tones.** They fly to the new notes, go a little too far, and settle.
- **Without keys there is no gravity.** The tones drift apart into a cloud, and fade.
- **Memory.** Notes that you play often become heavier. Tones reach them sooner, and the cloud drifts back to them. Over time, your Pluto answers in its own way.

## Controls
| Control | What it does |
|---|---|
| SEQ 1 knob 1 | Pull: how fast tones reach a new note, from at once to several seconds |
| SEQ 1 knob 2 | Orbit: still, then a chorus, then wild |
| SEQ 1 knob 3 | Light: more and higher harmonics |
| SEQ 1 knob 4 | Hollow. **Noon:** all harmonics. **Left:** only odd ones, like a clarinet. **Right:** only octaves and fifths, like an organ |
| SEQ 2 knob 1 | Swell: attack, from at once to several seconds |
| SEQ 2 knob 2 | Escape: how long the tones stay after you let go, up to 8 seconds |
| SEQ 2 knob 3 | Cloud: how long free tones sound, up to about a minute. **Fully right:** the cloud never fades |
| SEQ 2 knob 4 | Memory: how strongly favourite notes attract. **Fully left:** off, and nothing new is learned |
| VOICE 1 | Matter: from 8 tones to 144 |
| VOICE 1 switch | Orbits. Top: round. Middle: elliptic, louder when close. Bottom: chaotic |
| VOICE 2 | Tides: the moons change the loudness of the tones. From 11 o'clock they also pull them out of tune |
| VOICE 2 switch | Who gets the tones. Top: all keys equally. Middle: most for the newest key. Bottom: most for the lowest key |
| SCALE | Tuning. **Left:** like a piano. **Noon:** pure intervals, without beating. **Right:** stretched harmonics, like bells |
| TIME | Size of the room |
| INTENSITY | Amount of the room |

## Moons
In this firmware the moons are **LFOs**: slow waves that rise and fall. With SPREAD at noon they keep the rhythm of [Pluto's real moons](https://en.wikipedia.org/wiki/Moons_of_Pluto): while HYDRA goes round once, CHARON goes round about six times. The tides use all five, also without cables.

| Knob | What it does |
|---|---|
| CLOCK | Speed of CHARON: from 3 minutes per wave to 20 waves per second |
| SPREAD | **Noon:** the real orbits. **Right:** all at one speed, one after the other. **Left:** smooth random |
| WIDTH | Shape. **Noon:** sine. **Left:** slow rise, quick fall. **Right:** soft square |

| Input | A moon here | Any other signal here |
|---|---|---|
| VOICE 1 MOD | Moves the light around the knob | More light while high |
| VOICE 2 MOD | Moves the orbit around the knob | Larger orbits while high |
| VOICE 1 LEVEL | The volume | Sounds only while high |
| VOICE 2 LEVEL | Moves the pull around the knob | Slower while high |
| SEQ 1 STEP | Each rise plays the next key you hold, in the order you pressed them | Same, on each pulse |
| SEQ 2 STEP | Each rise is a small collision that pushes all tones | Same, on each pulse |
| SHUFFLE | Adds tides | More tides while high |
| DIRECTION | Moves the sound left and right | To the right while high |

| Output | What it sends |
|---|---|
| CHARON to HYDRA | The five LFOs |
| TOUCH | On while you hold a key |
| STEP INVERT | On while nobody holds a key |
| THRESHOLD | On after a hard note (velocity 90 or more), until a softer one |

## Pads and lights
![Pads](../images/pads-orbita.svg)

**Hold** a pad to use an effect for a moment. **Tap** it to keep the effect on, and tap again to switch it off. Slow time also slows the moons.

**Forget:** hold **all four pads** for 3 seconds to erase the favourite notes. The four lights flicker when it is done.

![Lights](../images/leds-orbita.svg)

## Audio in
Connect a phone, a synth or a drum machine to **AUDIO IN** with a stereo 3.5 mm cable. The sound goes through the **room**, and you can play along.

- Turn **INTENSITY** up. The tones of Orbita are single sine waves, so its other effects cannot work on outside sound.
- There is no input knob: **set the level on the other device**. Start low.
- An empty jack is silent and changes nothing. More: **[Audio in](../audio-in.md)**.

## MIDI
Orbita listens to all MIDI channels, on the **MIDI IN** jack and over USB. In your music software, choose **Teensy MIDI** as the output.

| Message | What it does |
|---|---|
| Notes, velocity | Play; harder notes are louder |
| Pitch bend | Two semitones up or down |
| Mod wheel (CC 1) | Larger orbits |
| Aftertouch | More light. Works for each key by itself, if your keyboard sends it |
| CC 7, CC 11 | Volume, expression |
| CC 64 | Sustain pedal |

**MIDI clock:** the moons lock to it. With CLOCK at noon, CHARON takes one bar for one orbit. See [MIDI and clock](../midi.md).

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

### 1. Chords that fly
![Chords that fly](../images/patch-orbita-1.svg)

Hold a chord, then play the next one before you let go. Try chords that are far apart.

### 2. Five moons, one ocean
![Five moons, one ocean](../images/patch-orbita-2.svg)

Hold low, wide chords for a long time. Every moon pulls its own part of the swarm.

### 3. One moon draws a melody
![One moon draws a melody](../images/patch-orbita-3.svg)

Set the VOICE 2 switch to the middle, and hold three or four keys. The swarm flies from one to the next.

### 4. Bells collide
![Bells collide](../images/patch-orbita-4.svg)

Set the VOICE 1 switch to the bottom (chaotic), and play single, high notes. NIX makes the tones collide.

### 5. What it remembers
![What it remembers](../images/patch-orbita-5.svg)

Play a slow melody around one note for a minute, then let go and listen: the cloud drifts back to that note.

## What is saved
Only how often you played each key. Orbita saves it at most every five minutes, because the memory chip wears out with use. So up to five minutes of learning can be lost when you switch off. Knobs are not saved: the sound is what they show, except for knobs moved over MIDI.

## Not supported yet
The SYNC jack and the CV outputs.

## Troubleshooting
| Problem | Try this |
|---|---|
| No sound | Turn up the volume wheel. This firmware needs MIDI notes: check the keyboard, and that your software sends to **Teensy MIDI** |
| The sound never stops | Turn SEQ 2 knob 3 (cloud) a little to the left |
| Out of tune | Turn SCALE left or to noon, orbit and tides to the left, and switch off pads 1 and 3 |
| Notes come slowly | Turn SEQ 1 knob 1 (pull) and SEQ 2 knob 1 (swell) to the left |
| All keys play one note | Pad 2 is the black hole: tap it again |
| It always drifts to the same notes | That is its memory. Turn SEQ 2 knob 4 left, or hold all four pads for 3 seconds |
| Notes play one at a time | Unplug SEQ 1 STEP |
| A knob does nothing | MIDI may have moved it. Turn it a little and it takes over |

## Quick reference
- **Magenta:** pull, orbit, light, hollow · **Cyan:** swell, escape, cloud, memory
- **VOICE 1:** matter, orbits · **VOICE 2:** tides, sharing · **SCALE:** tuning
- **Pads:** Big Bang, black hole, weightless, slow time · **All four, 3 seconds:** forget

## Credits
Orbita is our own idea. We know of no other instrument that plays like this, but we have only searched briefly. Two ideas that it builds on have been explored before: [tones that are pulled by forces](https://dafx.de/paper-archive/details/HuyLLUbMjcEwgbCI8xJtyw) and [notes that tune each other as if joined by springs](https://arxiv.org/pdf/1706.04338). None of their code is used.

[All firmwares](../../README.md) · [Install or go back to the original](../../README.md#install)
