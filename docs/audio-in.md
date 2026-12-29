# Audio in

Every firmware can work as an effect: sound at the **AUDIO IN** jack goes through its effects.

1. Turn the **volume wheel** down, and the level of the other device too.
2. Connect the headphone or line output of a phone, synth or drum machine to **AUDIO IN**, with a **stereo 3.5 mm cable**.
3. Raise the level on the other device. Pluto has no input knob. If the sound is rough, it is too loud.
4. Turn up the effects of the firmware.

[![Watch the video about MIDI, clock and audio in on YouTube](images/video-connected.jpg)](https://youtu.be/zSgypGReFiw)

## What each firmware does with it
| Firmware | Outside sound goes through |
|---|---|
| [Pluto+](manuals/plus.md#audio-in), [Turing](manuals/turing.md#audio-in) | Delay and reverb |
| [Drone](manuals/drone.md#audio-in) | Shimmer reverb or ping-pong delay |
| [Techno](manuals/techno.md#audio-in) | Dub delay or reverb, pushed down by the kick |
| [Saudade](manuals/saudade.md#audio-in) | The whole tape machine, with its four pads, then reverb or delay |
| [Kometa](manuals/kometa.md#audio-in) | Filter, distortion and crossed echoes |
| [Marea](manuals/marea.md#audio-in) | Sympathetic strings, loop and room |
| [Prisma](manuals/prisma.md#audio-in) | Wavefolder, filter and echoes |
| [Velluto](manuals/velluto.md#audio-in) | Ensemble, slow or fast, and room |
| [Orbita](manuals/orbita.md#audio-in) | Room |

The original sound stays audible, except where an effect replaces it: a closed filter, folding, or a stopped tape. The synth can play at the same time.

## Good to know
- **An empty jack is silent.** Pluto ignores very quiet sound. After about a second and a half of silence, the input fades out, and it opens again with the next sound.
- **How loud:** the input takes up to about 3 V peak to peak. A phone at full volume fits.
- **Delay:** the sound comes out about 8 milliseconds later.
- **Do not connect AUDIO OUT to AUDIO IN** with the volume up. It cannot get louder than the normal maximum, but it can whistle.
- To record the result, use AUDIO OUT. USB carries only MIDI, not sound.

## Try it in your browser
Every [simulator](https://ciaccodavide.github.io/pluto-alternative-firmware/) can play a drum loop or your own audio file into AUDIO IN. Your file stays on your computer.

[All firmwares](../README.md)
