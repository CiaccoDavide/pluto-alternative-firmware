# Pluto+ manual

**Pluto as you know it, with sequences of up to 16 steps, repeats, chance and memory.**

**[▶ Try it in your browser](https://ciaccodavide.github.io/pluto-alternative-firmware/plus/)**: the simulator has the five patches of this manual as buttons.

> [!WARNING]
> **Custom firmware: use it at your own risk.** This is a personal hobby project. It is not made, tested or supported by Modern Sounds. It comes with no warranty, and as far as the law allows, the author accepts no responsibility for any damage, data loss or other problem caused by installing or using it.
>
> **Why it should not brick your Pluto:** the program that installs firmware (the bootloader) is in a [separate chip on the Teensy 4.1](https://www.pjrc.com/store/teensy41.html), which a firmware cannot overwrite. If an install fails or a firmware does not start, press the program button briefly and install again, or go back to the original firmware. This makes a permanent failure unlikely, not impossible.
>
> Only for units from **2023 or later**. Press the program button briefly, **never hold it**: about 15 seconds erases the whole memory. Start with the volume low.

[![Watch the Pluto+ video on YouTube](../images/video-plus.jpg)](https://youtu.be/Dui_tymRA_c)

**[▶ Watch all features on YouTube](https://youtu.be/Dui_tymRA_c)** (10:40, with chapters). Sound and picture come from the simulator.

![Pluto+ panel](../images/panel-plus.svg)

## Start Pluto+
Hold **pad 1** while switching Pluto on, until the light above it blinks, then let go. Next time Pluto+ starts by itself, until you [choose another firmware](../../README.md#choose-a-firmware).

## First sound in 60 seconds
1. Turn the **volume wheel** down. Connect headphones to **AUDIO OUT** and start Pluto+.
2. Set **CLOCK** to 11 o'clock, **SPREAD** to 2 o'clock, **WIDTH** to noon and **INTENSITY** fully left.
3. Patch **CHARON** to **SEQ 1 STEP**. Raise the volume slowly: Voice 1 plays a sequence.
4. Turn the four magenta knobs to choose its notes.
5. Patch **STYX** to **SEQ 2 STEP**. Voice 2 joins at half the speed.

![Two sequences](../images/patch-plus-1.svg)

## How it works
![Signal flow](../images/flow-plus.svg)

Each sequence has up to 16 steps, in **4 pages of 4 steps**. The four knobs of a sequence always edit the selected page. The magenta knobs belong to Sequence 1, the cyan knobs to Sequence 2.

**The pads have two jobs:**
- **SEQ 1 STEP patched:** the pads choose pages and set reverse points.
- **SEQ 1 STEP not patched:** the pads are a small keyboard that plays steps 1 to 4.

## Controls
| Control | What it does |
|---|---|
| CLOCK | Speed, from one pulse every 4 seconds to very fast |
| SPREAD | **Noon:** fixed rhythms. **Right:** each moon divides the clock by a different number. **Left:** the rhythms slowly change |
| WIDTH | Pulse length. Noon is shortest. Right lengthens HYDRA most, left lengthens CHARON most |
| SEQ 1 / SEQ 2 knobs | Notes of the selected page. Fully right: a new random note every time |
| SCALE | [12 scales](../scales.md); fully left is free tuning |
| VOICE 1 / VOICE 2 | Timbre |
| Voice switches | Top: classic. Middle: FM. Bottom: pluck |
| TIME | Left: reverb (light on). Right: delay, longer the further you turn |
| INTENSITY | Amount of effect, and how long it lasts |

| Input | What it does |
|---|---|
| SEQ 1 STEP, SEQ 2 STEP | Next step |
| VOICE LEVEL | Opens the voice only while the signal is high |
| VOICE MOD | Pushes the timbre up |
| DIRECTION | Sequence 2 runs backwards while high. Without a SEQ 2 STEP cable: jumps to a random step |
| SHUFFLE | Rotates the moons by one while high |

| Output | What it sends |
|---|---|
| CHARON to HYDRA | Clock pulses |
| STEP INVERT | The opposite of SEQ 1 STEP |
| THRESHOLD | High while Sequence 1 plays a step in the upper half of its knob |
| TOUCH | High while any pad is touched |

## Audio in
Connect a phone, a synth or a drum machine to **AUDIO IN** with a stereo 3.5 mm cable. The sound goes through the **delay and reverb**, and you can play along.

- Turn **INTENSITY** up. TIME chooses reverb (left) or delay (right). Both voices can play along.
- There is no input knob: **set the level on the other device**. Start low.
- An empty jack is silent and changes nothing. More: **[Audio in](../audio-in.md)**.

## MIDI
Works on the MIDI jacks and over USB, on all channels. More about the clock, cables and controllers: **[MIDI and clock](../midi.md)**.

| Connect | What happens |
|---|---|
| A keyboard | Plays every voice whose STEP input is empty. One key plays both, two keys play two notes. Harder is louder |
| A keyboard, with SCALE **fully right** | The sequences play only the notes that you hold |
| Pitch bend, sustain pedal, CC 7, CC 11 | Bend, hold, volume |
| MIDI clock | The moons follow. With CLOCK at noon, CHARON sends one pulse per 16th note |
| Other synths | Sequence 1 plays them on channel 1, Sequence 2 on channel 2 |

A pad, a cable in STEP, or a turn of the step's knob gives the voice back to the panel.

## Pads and lights
These work while **SEQ 1 STEP is patched**. The reset works at any time.

![Pads](../images/pads-plus.svg)

**The second layer** is active while you hold two pads. The first pad you press decides the page.

| While holding two pads, turn | Result |
|---|---|
| A sequence knob to noon | Plain step |
| A sequence knob to the right | 2, 3, then 4 fast repeats of that step |
| A sequence knob to the left | Chance: the step plays less often, down to never |
| VOICE 1 or VOICE 2 | Length of Sequence 1 or 2, from 1 to 16 steps |

**A knob seems dead after changing page?** That protects your notes. Turn it past the stored value and it takes over.

![Lights](../images/leds-plus.svg)

## Patches to try
### 1. Two sequences
The patch from the first section. Now make Sequence 1 longer: hold pads 1 and 2, and turn **VOICE 1** to the right until two pages are lit.

### 2. Repeats and chance
![Repeats and chance](../images/patch-plus-2.svg)
1. Patch **CHARON** to **SEQ 1 STEP**.
2. Hold **pad 1**, then also press **pad 2**. Keep both down.
3. Turn the second magenta knob to 2:30, halfway between 2 and 3 o'clock: step 2 repeats three times. The sequence lights count the repeats while you turn.
4. Turn the fourth one to 10 o'clock: step 4 plays about two times out of three.
5. Let go.

Repeats need **VOICE LEVEL** unpatched. Chance works either way.

### 3. Moving timbre
![Moving timbre](../images/patch-plus-3.svg)

**STYX** brightens Voice 1. **HYDRA** turns Sequence 2 around now and then.

### 4. Notes and rhythm apart
![Notes and rhythm apart](../images/patch-plus-4.svg)

**CHARON** changes the note and **STYX** decides when you hear it. The melody shifts against the rhythm.

### 5. Play two voices at once
![Play two voices at once](../images/patch-plus-5.svg)

Remove the SEQ 1 STEP cable. Play Voice 1 on the pads; every touch also plays the next step of Voice 2.

## What is saved
Notes, repeats, chance, lengths and reverse points, about 3 seconds after your last change. Wait that long before switching off.

## Troubleshooting
| Problem | Try this |
|---|---|
| No sound | Check the volume wheel. Patch a moon to a STEP input, or play the pads |
| A voice is silent | Unplug its LEVEL jack |
| A knob does nothing | Turn it across its whole range once |
| Pads do not choose pages | Patch SEQ 1 STEP |
| Pads react by themselves | Switch off and on without touching them |
| Start again | Hold all four pads for 3 seconds. This clears both sequences |
| It stopped, and pads and cables are fine | Your music software sent Stop. Turn CLOCK a little |

## Quick reference
- **Tap:** reverse point · **Hold:** page · **Hold two:** second layer · **Hold four, 3 s:** reset
- **Second layer:** left chance, right repeats, VOICE knobs length
- **TIME:** left reverb, right delay

[All firmwares](../../README.md) · [Install or go back to the original](../../README.md#install)
