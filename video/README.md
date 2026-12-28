# Feature videos

Renders one video per firmware from the simulators: the same code as on Pluto makes the sound, the lights and the pictures. Needs Node 22, `ffmpeg`, and `web/build-wasm.sh` run first.

```sh
npm install --ignore-scripts
node render.mjs drone                      # voice and text versions, in out/
node render.mjs drone --sample --mode text # only the chapters marked as sample
node render.mjs drone --check              # only the script against the simulator, a few seconds
node render.mjs drone --still 12,40        # single pictures; --still scenes: one per scene
node --test test/*.test.js
```

- `scenes/`: the script of each video. Every scene can check that the firmware really does what the words say; a wrong claim stops the render.
- `timeline.mjs` runs the simulator, `draw.mjs` draws, `spectrogram.mjs` analyses the sound, `voice.mjs` speaks with [Kokoro-82M](https://huggingface.co/hexgrad/Kokoro-82M) (Apache-2.0) on this computer.
- `hear.mjs` writes down what a speech model hears, to find misread words.

Besides the videos, `render.mjs` writes subtitles, the YouTube text with its chapters, a thumbnail, and what is needed to record another voice: the script with times, and the synth on its own.

- A demo ends 2.5 seconds after its last action, and lasts at most 6.5 seconds if nothing happens in it.
- The tests fail if a control, a patch from the manual or a pad gesture has no scene, or if a demo has no check.
- After changing words, run `hear.mjs`: spellings for difficult words are at the top of `voice.mjs`.
