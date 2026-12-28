// Parts that every video shares, and small helpers for the checks.
export const MOONS = ["CHARON", "STYX", "NIX", "KERBEROS", "HYDRA"], SEQ_A = ["A1", "A2", "A3", "A4"], SEQ_B = ["B1", "B2", "B3", "B4"], PADS = ["P1", "P2", "P3", "P4"];
export const spread = (v) => Math.max(...v) - Math.min(...v);
export const col = (S, re, k = 0, from = "demo") => S[from].map((f) => S.num(f, re)?.[k]).filter((x) => x !== undefined && x !== null);
export const changes = (v) => v.filter((x, i) => i && x !== v[i - 1]).length;
import { OUTPUTS } from "../../web/src/sim.js";
export const rises = (S, id, from = "demo") => { const k = OUTPUTS[id]; return S[from].filter((f, i, a) => i && f.gates >> k & 1 && !(a[i - 1].gates >> k & 1)).length; };
export const points = (title, ...lines) => ({ kind: "points", title, lines });
export const all = (...tests) => (S) => { for (const t of tests) { const r = t(S); if (r !== true) return r; } return true; };
export const sounds = (S) => S.rms > 0.004 || `silent: ${S.rms}`;

export const warning = { name: "Read this first", beats: [
  { full: "card", card: { warn: true, title: "Custom firmware: use it at your own risk", lines: ["A personal hobby project, not made, tested or supported by Modern Sounds", "No warranty. As far as the law allows, the author accepts no responsibility for any damage", "Only for units from 2023 or later, with a Teensy 4.1 inside"] },
    say: "First, a warning. This is custom firmware, a personal hobby project, not made or supported by Modern Sounds. You install it at your own risk. There is no warranty, and as far as the law allows, the author accepts no responsibility for any damage. It only works on units from 2023 or later." },
  { full: "card", card: { warn: true, title: "Why it should not brick your Pluto", lines: ["The bootloader, which installs firmware, is in a separate chip that a firmware cannot overwrite", "If an install fails, press the program button briefly and install again", "Never hold that button: about 15 seconds erases the whole memory", "A permanent failure is unlikely, not impossible"] },
    say: "It should not brick your synth, because the bootloader is in a separate chip that a firmware cannot overwrite. If an install fails, press the program button briefly, and install again. Never hold it down: about fifteen seconds erases the memory. A permanent failure is unlikely, but not impossible." } ] };

export const news = (fresh, lost, sayFresh, sayLost) => ({ name: "What is new", beats: [
  { full: "card", card: { title: "New compared with the original", lines: fresh }, say: sayFresh },
  { full: "card", card: { title: "What you give up", lines: lost }, say: sayLost } ] });

export const ending = (title, recap, sayRecap, setup, start = []) => ({ name: "Install, go back, recap", beats: [
  { setup, full: "card", card: { title: "Install it from your browser", lines: ["Open the project page in Chrome or Edge on a computer", "Turn the volume down, connect Pluto by USB and switch it on", "Press Install on Pluto and follow the two steps", "You can play the simulator first, without a Pluto"] },
    say: "To install it, turn the volume down, and connect Pluto to a computer over USB. Open the project page in Chrome or Edge, and press Install on Pluto. You can also try the simulator there first." },
  ...start,
  { full: "card", card: { title: "Go back whenever you like", lines: ["Install the official firmware from the Modern Sounds releases page", "The memory area with your original settings is never written", "Each firmware keeps its own patterns"] },
    say: "To go back, install the official firmware from Modern Sounds. Your original settings stay in place, and each firmware keeps its own patterns." },
  { full: "card", card: { title: `${title} in short`, lines: recap }, say: sayRecap },
  { full: "title", line: "Free and open source. Links are in the description.", setup, demo: 8, check: sounds } ] });
