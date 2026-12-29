# Techno manual

**A drum machine and an acid bass line that play from the moment you switch on.**

**[▶ Try it in your browser](https://ciaccodavide.github.io/pluto-alternative-firmware/techno/)**: the simulator has the five patches of this manual as buttons.

> [!WARNING]
> **Custom firmware: use it at your own risk.** This is a personal hobby project. It is not made, tested or supported by Modern Sounds. It comes with no warranty, and as far as the law allows, the author accepts no responsibility for any damage, data loss or other problem caused by installing or using it.
>
> **Why it should not brick your Pluto:** the program that installs firmware (the bootloader) is in a [separate chip on the Teensy 4.1](https://www.pjrc.com/store/teensy41.html), which a firmware cannot overwrite. If an install fails or a firmware does not start, press the program button briefly and install again, or go back to the original firmware. This makes a permanent failure unlikely, not impossible.
>
> Only for units from **2023 or later**. Press the program button briefly, **never hold it**: about 15 seconds erases the whole memory. Start with the volume low.

[![Watch the Techno video on YouTube](../images/video-techno.jpg)](https://youtu.be/dHySIKq7m5o)

**[▶ Watch all features on YouTube](https://youtu.be/dHySIKq7m5o)** (10:43, with chapters). Sound and picture come from the simulator.

![Techno panel](../images/panel-techno.svg)

## Start Techno
Hold **pad 3** while switching Pluto on, until the light above it blinks, then let go. Next time Techno starts by itself, until you [choose another firmware](../../README.md#choose-a-firmware).

## First sound in 60 seconds
1. Turn the **volume wheel** down. Connect headphones to **AUDIO OUT** and start Techno.
2. Set the knobs as in the picture. No cables needed.
3. Raise the volume slowly: kick on every beat, snare, offbeat hats, percussion and bass.
4. Turn **VOICE 1** slowly to the right. The bass opens up.
5. Press **pads 1 and 2 together** for a new bass line. Do not like it? Press **3 and 4 together** to go back.

![First groove](../images/patch-techno-1.svg)

## How it works
![Signal flow](../images/flow-techno.svg)

Four drums and one bass line share a 16-step bar. Each kick pushes the bass and the effects down for a moment, so it always cuts through.

**The cyan knobs are density knobs.** Fully left the drum is silent. The further right, the more steps it plays, starting with the most natural ones:

![Density](../images/techno-density.svg)

## Controls
| Control | What it does |
|---|---|
| CLOCK | Tempo, 60 to 180 BPM. Noon is 120 |
| SEQ 2 knobs | Density: kick (top left), snare (top right), hats (bottom left), percussion (bottom right) |
| VOICE 2 | Drum tone and length: left short and low, right long and bright |
| VOICE 2 switch | Drum kit. Top: 909 style. Middle: 808 style. Bottom: industrial |
| SEQ 1 knobs | The four notes the bass line uses, from C1 to C4 |
| VOICE 1 | Bass filter |
| VOICE 1 switch | Bass sound. Top: saw. Middle: square. Bottom: distorted sub |
| SCALE | [12 scales](../scales.md) for the bass; fully left is free tuning |
| WIDTH | Bass note length. Near fully left it also removes the slides |
| SPREAD | **Noon:** the pattern stays as it is. **Right:** swing. **Left:** the drums change a little every bar |
| TIME | Left: short, dirty reverb (light on). Right: delay in time with the beat |
| INTENSITY | Amount of effect, and how long it lasts |

**Keep a variation:** turn SPREAD left until you like the drums, then back to noon. The variation stays. Turn SPREAD right for one bar to clear it.

| Input | What it does |
|---|---|
| SEQ 2 STEP | Outside clock: one pulse per 16th note. CLOCK is ignored while patched |
| SEQ 1 STEP | Separate clock for the bass |
| DIRECTION | Fill: busier drums. A short pulse gives one beat of fill |
| SHUFFLE | Moves the bass line two steps ahead. A short pulse lasts one beat |
| VOICE 1 LEVEL | Accents the bass; notes without a signal play softer |
| VOICE 2 LEVEL | Accents the drums; hits without a signal play softer |
| VOICE 1 MOD | Opens the bass filter |
| VOICE 2 MOD | Raises the drum tone |

| Output | What it sends |
|---|---|
| CHARON, STYX, NIX, KERBEROS | A short pulse with each kick, snare, hat and percussion hit |
| HYDRA | A short pulse at the start of each bar |
| STEP INVERT | The opposite of SEQ 1 STEP |
| THRESHOLD | High while a bass note is held |
| TOUCH | High while any pad is touched |

## Audio in
Connect a phone, a synth or a drum machine to **AUDIO IN** with a stereo 3.5 mm cable. The sound goes through the **reverb or the dub delay**, and you can play along.

- Turn **INTENSITY** up. TIME chooses reverb (left) or delay (right). The kick pushes the echoes down, so they pump with the groove.
- There is no input knob: **set the level on the other device**. Start low.
- An empty jack is silent and changes nothing. More: **[Audio in](../audio-in.md)**.

## MIDI
Works on the MIDI jacks and over USB, on all channels. More about the clock, cables and controllers: **[MIDI and clock](../midi.md)**.

| Connect | What happens |
|---|---|
| A keyboard | Transposes the bass line. Middle C is the original pitch. It stays after you let go |
| Pitch bend | Bends the bass |
| MIDI clock | The groove follows, with swing. CLOCK chooses half, normal or double speed |
| Other synths and drum machines | The bass plays on channel 1. The drums play on channel 10: kick 36, snare 38, hats 42, percussion 56 |

A cable in SEQ 2 STEP is stronger than MIDI clock.

## Pads and lights
Pad 1 is the kick, 2 the snare, 3 the hats, 4 the percussion.

![Pads](../images/pads-techno.svg)

Rolls play every 16th note for the kick, and twice as fast for the others. A muted drum stays silent when you hold its pad, so unmute it first.

![Lights](../images/leds-techno.svg)

## Patches to try
### 1. First groove
The settings from the first section. Play it live: mute the kick for four bars, roll the hats, bring the kick back.

### 2. Drums move the sound
![Drums move the sound](../images/patch-techno-2.svg)

Each snare opens the bass filter. Percussion hits raise the drum tone.

### 3. Bass follows the percussion
![Bass follows the percussion](../images/patch-techno-3.svg)

The bass moves one step with each percussion hit. The percussion knob now also controls how busy the bass is.

### 4. Busy first beat, accented bass
![Busy first beat, accented bass](../images/patch-techno-4.svg)

**HYDRA** adds a fill to the first beat of each bar. **CHARON** accents the bass note after each kick.

### 5. Follow other gear
![Follow other gear](../images/patch-techno-5.svg)

Send a clock with four pulses per beat into **SEQ 2 STEP**. This project has not measured how much voltage the inputs accept, so start with gear that is known to work with Pluto.

> Do not patch a moon into SEQ 2 STEP. The groove would wait for a pulse that only the groove itself can make.

## What is saved
The bass line, the previous one and the mutes, about 3 seconds after your last change. Everything else follows the knobs.

## Troubleshooting
| Problem | Try this |
|---|---|
| Nothing plays | Unplug SEQ 2 STEP. Turn the cyan knobs right. Check the volume wheel |
| One drum is missing | Tap its pad: it may be muted |
| The bass does not move | Unplug SEQ 1 STEP |
| No swing | Unplug SEQ 2 STEP: swing works with Pluto's own clock and with MIDI clock |
| Drums or bass sound weak | Unplug the LEVEL jacks |
| It stopped, and pads and cables are fine | Your music software sent Stop. Turn CLOCK a little |

## Quick reference
- **Tap:** mute · **Hold:** roll · **1+2:** new bass line · **3+4:** previous bass line
- **SPREAD:** left evolve, noon keep, right swing
- **TIME:** left dirty reverb, right delay in time

[All firmwares](../../README.md) · [Install or go back to the original](../../README.md#install)
