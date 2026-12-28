// Drone, chapter by chapter. Times are in seconds; see the notes in timeline.mjs.
const spread = (v) => Math.max(...v) - Math.min(...v);
const col = (S, re, k = 0) => S.demo.map((f) => S.num(f, re)?.[k]).filter((x) => x !== undefined);
const TIMBRE_A = /timbre ([\d.]+)/, CABLES = /cables ([-\d]+) ([-\d]+) ([-\d]+) ([-\d]+) ([-\d]+) ([-\d]+) ([-\d]+) ([-\d]+)/;
const chord = { A1: 0.26, A2: 0.45, A3: 0.58, A4: 0.74, B1: 0.13, B2: 0.36, B3: 0.5, B4: 0.66, SCALE: 0.12, TIME: 0.06, INTENSITY: 0.55 };
const notes = ["A1", "A2", "A3", "A4", "B1", "B2", "B3", "B4"];
export default { fw: "drone", chapters: [
  { name: "Drone", sample: true, beats: [
    { full: "title", line: "Two chords that never stop, moved by five moons", setup: { knobs: { ...chord, CLOCK: 0.42, SPREAD: 0.75, VOICE1: 0.45, VOICE2: 0.35, INTENSITY: 0.65 }, cables: [["CHARON", "MOD1"], ["NIX", "MOD2"], ["STYX", "LEVEL2"]], before: 6 }, demo: 9 },
    { full: "title", line: "Two chords that never stop, moved by five moons", say: "This is Drone. Two four-note chords that never stop, and five moons that slowly move them. Everything you hear here comes from the browser simulator, which runs the same code as the synthesizer." } ] },
  { name: "Two chords", sample: true, beats: [
    { setup: { knobs: { ...chord, INTENSITY: 0.4, VOICE1: 0.3, VOICE2: 0.3 }, before: 4 }, say: "The four magenta knobs are the notes of chord A. The four cyan knobs are chord B. Turn one, and its note glides to the new pitch.", tip: "Eight knobs, eight notes", focus: notes, side: { kind: "chords", title: "Playing now" },
      demo: 9, play: [[0.6, { knob: { A3: 0.7 }, over: 1.5 }], [3.2, { knob: { A4: 0.9 }, over: 1.5 }], [5.8, { knob: { B2: 0.24 }, over: 1.5 }]], check: (S) => { const a = col(S, /chord [\d.]+ [\d.]+ ([\d.]+)/); return a.at(-1) > a[0] * 1.2 || "the third note did not rise"; } } ] },
  { name: "The moons are smooth waves", sample: true, beats: [
    { setup: { knobs: { ...chord, CLOCK: 0.5, INTENSITY: 0.4, VOICE1: 0.45, VOICE2: 0.2 }, before: 4 }, say: "In the original firmware, the moons switch on and off. In Drone they are slow waves, called LFOs, and their lights fade up and down with them.", tip: "Five moons, five slow waves", focus: ["CHARON", "STYX", "NIX", "KERBEROS", "HYDRA"], side: { kind: "moons", title: "The five moons" } },
    { say: "But Pluto's jacks can only be on or off. So each moon sends its wave as thousands of very fast pulses. Drone recognises which moon is at the other end of your cable, and applies the exact wave.", tip: "A smooth wave through an on/off jack", focus: ["CHARON", "MOD1"], side: { kind: "stream", title: "One cable, one wave" }, do: [[8, { plug: ["CHARON", "MOD1"] }]] },
    { say: "Here, Charon opens and closes the sound of chord A.", tip: "CHARON to VOICE 1 MOD: the sound opens and closes", focus: ["CHARON", "MOD1"], side: { kind: "moons", title: "The five moons" }, demo: 11,
      check: (S) => S.demo.every((f) => S.num(f, CABLES)?.[2] === 0) ? spread(col(S, TIMBRE_A)) > 0.5 || "the timbre hardly moves" : "CHARON was not recognised" },
    { say: "Turn CLOCK to the right, and the waves go faster.", tip: "CLOCK: from three minutes per wave to twenty waves per second", focus: ["CLOCK", "CHARON", "MOD1"], side: { kind: "moons", title: "The five moons" }, demo: 8, play: [[0.3, { knob: { CLOCK: 0.74 }, over: 3 }], [5.4, { knob: { CLOCK: 0.5 }, over: 1.5 }]] } ] },
] };
