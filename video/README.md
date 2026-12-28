# Feature videos

Renders one video per firmware from the simulators: the same code as on Pluto makes the sound, the lights and the pictures. Needs Node 22, `ffmpeg`, and `web/build-wasm.sh` run first.

```sh
npm install --ignore-scripts
node render.mjs drone                      # voice and text versions, in out/
node render.mjs drone --sample --mode text # only the chapters marked as sample
node render.mjs drone --still 12,40        # single pictures
node --test test/*.test.js
```

- `scenes/`: the script of each video. Every scene can check that the firmware really does what the words say; a wrong claim stops the render.
- `timeline.mjs` runs the simulator, `draw.mjs` draws, `spectrogram.mjs` analyses the sound, `voice.mjs` speaks with [Kokoro-82M](https://huggingface.co/hexgrad/Kokoro-82M) (Apache-2.0) on this computer.
- `hear.mjs` writes down what a speech model hears, to find misread words.
