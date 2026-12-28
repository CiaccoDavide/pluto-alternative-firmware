// All ten firmwares: how to choose one with the pads, and what each does. The demos come from the films of the firmwares.
import { warning, all, sounds } from "./common.mjs";
import { everything } from "../timeline.mjs";
import { padsOf } from "../draw.mjs";
const FILMS = Object.fromEntries(await Promise.all(Object.keys(everything).map(async (f) => [f, (await import(`./${f}.mjs`)).default])));
const NOBODY = { len: 1, notes: [] }, WORDS = ["", "one", "two", "three", "four"];
const settings = (fw, more = {}) => ({ switches: FILMS[fw].switches ?? [0, 0], song: FILMS[fw].song ?? NOBODY, ...more });
const intro = (fw) => settings(fw, FILMS[fw].chapters[0].beats[0].setup);
const beat = (fw, tip, more) => { const b = FILMS[fw].chapters.flatMap((c) => c.beats).find((q) => q.tip === tip); if (!b?.setup && !b?.patch) throw new Error(`${fw}: no scene of its own for ${tip}`); return { ...b, fw, base: FILMS[fw].base, setup: settings(fw, b.setup), ...more }; };
const runs = (fw) => (S) => S.demo.at(-1).runs === fw || `${S.demo.at(-1).runs} runs, not ${fw}`;
const chosen = (fw) => (S) => S.all.some((f) => f.runs === "select" && padsOf(fw).every((p) => f.lights[23 + p] > 0.9)) || "the lights did not blink";
const choose = { kind: "choose", title: "Hold while switching on" }, wide = { zoom: false, side: choose };
const show = (fw, say, tip, line, caption = tip) => { const s = intro(fw), pads = padsOf(fw), name = everything[fw].title[0] + everything[fw].title.slice(1).toLowerCase(), many = pads.length > 1;
  return { name, beats: [
    { ...wide, fw, setup: { ...s, song: NOBODY, off: true }, do: [[0.4, { power: { hold: pads } }], [2.3, { song: s.song }]], say: `${many ? `Pads ${pads.map((p) => WORDS[p]).join(" and ")}` : `Pad ${WORDS[pads[0]]}`}: ${say}`, tip: `${name}: pad${many ? "s" : ""} ${pads.join(" and ")}`, demo: 5, check: all(chosen(fw), runs(fw), sounds) },
    beat(fw, tip, { say: line, tip: caption }) ] }; };
const title = { full: "title", line: "Hold a pad, switch on, and Pluto is another instrument", setup: intro("prisma"), fw: "overview" };
// the title and the last cards have the sound of Prisma, but the look of the whole collection
const play = (more) => ({ ...title, setup: { ...title.setup, sound: "prisma" }, ...more });
export default { fw: "overview", base: {}, song: NOBODY,
  credits: "Inspired by many instruments and by the people who made them; see the manual of each firmware. No affiliation; none of their code, sounds, texts or artwork are used. Saudade plays public-domain recordings by Versilian Studios (CC0).\n\n",
  chapters: [
  { name: "Ten in one", beats: [
    play({ demo: 7, check: sounds }),
    { full: "title", line: title.line, say: "One small synthesizer, ten instruments. These are ten free alternative firmwares for the Modern Sounds Pluto. A single install contains all of them, and you choose one while you switch Pluto on. What you see and hear is the browser simulator, which runs the same code as the hardware." } ] },
  warning,
  { name: "Choose with the pads", beats: [
    { ...wide, live: true, silent: true, setup: { ...intro("drone"), off: true }, say: "Here's how to choose. Turn the volume down, and switch Pluto off. Hold the pad of the firmware that you want, and switch Pluto on. Keep holding until the light above the pad blinks. Then let go, and the firmware starts.", tip: "Hold the pad, switch on, let go when it blinks", demo: 7.5, play: [[0.5, { power: { hold: [2], for: 1.8 } }], [5, { song: NOBODY }]], check: all(chosen("drone"), runs("drone"), sounds) },
    { ...wide, live: true, silent: true, setup: { ...intro("saudade"), song: NOBODY, off: true }, say: "The first four firmwares use one pad each. The six synths use two pads. For example, hold one and two for Saudade.", tip: "Two pads: hold both", demo: 7.5, play: [[0.4, { power: { hold: [1, 2], for: 1.5 } }], [2.8, { song: intro("saudade").song }], [5, { song: intro("saudade").song }]], check: all(chosen("saudade"), runs("saudade"), sounds) },
    { ...wide, live: true, say: "Pluto remembers your choice, even without power. So next time, just switch it on.", tip: "No pad: the last one used", demo: 7.5, play: [[0.6, { off: true }], [2, { power: {} }], [2.8, { song: intro("saudade").song }], [5, { song: intro("saudade").song }]], check: all((S) => S.demo.some((f) => !f.on) || "never off", runs("saudade"), sounds) },
    { ...wide, live: true, say: "If all four lights flicker, no firmware uses those pads. Let go, and the last one starts.", tip: "All four flicker: a free combination", demo: 7.5, play: [[0.4, { off: true }], [1.4, { power: { hold: [1, 2, 3], for: 1.8 } }], [4, { song: intro("saudade").song }], [5, { song: intro("saudade").song }]], check: all((S) => S.demo.some((f) => f.runs === "select" && [24, 25, 26, 27].every((k) => f.lights[k] > 0.9)) || "no flicker", runs("saudade")) },
    { full: "card", card: { title: "Two families", lines: ["One pad: these play by themselves, or from patch cables", "Two pads: these are synths that you play over MIDI", "Connect a keyboard to MIDI IN, or a computer over USB"] }, say: "So there are two families. The firmwares with one pad play by themselves, or from patch cables. The ones with two pads are synths, that you play over MIDI, from a keyboard or a computer." } ] },
  show("plus", "Pluto Plus. The Pluto that you know, with up to sixteen steps, and new sound engines.", "Hold two pads, turn right: 2, 3 or 4 ratchets", "Every step can have ratchets and its own probability."),
  show("drone", "Drone. Two endless chords, in a shimmer reverb. The moons become smooth LFOs.", "2. Tides", "Patch two moons, and the chords rise and fall like tides.", "Two moons into the LEVEL inputs"),
  show("techno", "Techno. A drum machine, and an acid bass line.", "Tap: mute or unmute", "You perform it on the pads: mutes, rolls, and new bass lines."),
  show("turing", "Turing. Two random melodies that slowly change.", "Pad 1: lock both loops", "When you hear a good one, tap a pad, and it stays."),
  show("saudade", "Saudade. Twelve real instruments, inside a failing tape machine.", "Pad 1: tape stop", "The pads stop the tape, break it, freeze it, or slow it down."),
  show("kometa", "Kometa. Two unstable voices, and a dirty filter.", "SCALE: cross-modulation", "The voices modulate each other, from a growl, to metal, to noise."),
  show("marea", "Marea. Strings, glass and metal, in a loop that slowly fades.", "VOICE 1: from strike to bow", "One knob takes you from a struck string, to a bowed one."),
  show("prisma", "Prisma. A supersaw, with seven oscillators per voice.", "Second half: bloom into a chord", "Turn one knob, and a single key blooms into a chord."),
  show("velluto", "Velluto. A warm, vintage polysynth, with two layers.", "SCALE: age, from new to 50 years", "This knob is its age: from factory new, to fifty years old."),
  show("orbita", "Orbita. A swarm of pure tones, with gravity and a memory.", "Every chord moves the same tones", "Each key is a planet. Change the chord, and the same tones fly to the new notes."),
  { name: "Install, or go back", beats: [
    play({ full: "card", card: { title: "Install it from your browser", lines: ["Open the project page in Chrome or Edge on a computer", "Turn the volume down, connect Pluto by USB and switch it on", "Press Install on Pluto and follow the two steps", "You can play all ten in the simulator first"] },
      say: "To install all ten at once, turn the volume down, and connect Pluto to a computer over USB. Open the project page in Chrome or Edge, and press Install on Pluto. You can also play all of them there first, without a Pluto." }),
    { full: "card", card: { title: "Go back whenever you like", lines: ["Install the official firmware from the Modern Sounds releases page", "The memory area with your original settings is never written"] }, say: "To go back, install the official firmware from Modern Sounds. Your original settings stay in place." },
    play({ line: "Free and open source. Links are in the description.", demo: 8, check: sounds }) ] },
] };
