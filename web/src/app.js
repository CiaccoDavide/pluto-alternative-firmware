import { Panel } from "./panel.js";
import { KNOBS } from "./sim.js";
import { flashDialog } from "./flash.js";

const fw = document.body.dataset.fw, $ = (id) => document.getElementById(id), KEY = `pluto-${fw}`;
const data = await (await fetch("../panel.json")).json(), patches = data.firmwares[fw].patches;
const store = { get(k) { try { return localStorage.getItem(k); } catch { return null; } }, set(k, v) { try { localStorage.setItem(k, v); } catch { /* private window */ } }, del(k) { try { localStorage.removeItem(k); } catch { /* same */ } } };

// a pleasant starting point: patch 1, and notes that are not all the same
const NOTES = { plus: { A1: 0.3, A2: 0.45, A3: 0.38, A4: 0.6, B1: 0.15, B2: 0.25, B3: 0.3, B4: 0.2, SCALE: 0.12, INTENSITY: 0.25, TIME: 0.75, VOICE1: 0.4, VOICE2: 0.35 },
  drone: { A1: 0.25, A2: 0.4, A3: 0.5, A4: 0.6, B1: 0, B2: 0.15, B3: 0.35, B4: 0.7, SCALE: 0.12, INTENSITY: 0.5, TIME: 0.1 },
  techno: { A1: 0.1, A2: 0.2, A3: 0.3, A4: 0.45, SCALE: 0.45 }, turing: { SCALE: 0.12, INTENSITY: 0.3, TIME: 0.75, B1: 0.6, B2: 0.3, B3: 0.25, B4: 0.2, VOICE1: 0.4, VOICE2: 0.3 } }[fw];
const fresh = (p = patches[0]) => ({ knobs: { ...Object.fromEntries(Object.keys(KNOBS).map((k) => [k, 0.5])), ...NOTES, ...p.knobs }, switches: [0, 0], cables: p.cables.map((c) => [...c]), pads: [0, 0, 0, 0], clock: 8 });

function decode(hash) { // settings from a shared link; anything odd is ignored
  try {
    const s = JSON.parse(atob(hash.replace(/-/g, "+").replace(/_/g, "/"))), st = fresh(), kind = (i) => data.controls[i]?.kind;
    for (const k in KNOBS) if (k !== "VOLUME" && Number.isFinite(s.k?.[k])) st.knobs[k] = Math.min(1, Math.max(0, s.k[k] / 1000));
    if (Array.isArray(s.s)) st.switches = [0, 1].map((i) => ([0, 1, 2].includes(s.s[i]) ? s.s[i] : 0));
    if (Array.isArray(s.c)) st.cables = s.c.filter((c) => Array.isArray(c) && (c[0] === "EXT" || kind(c[0]) === "out") && kind(c[1]) === "in").slice(0, 8);
    if (Number.isFinite(s.x)) st.clock = Math.min(20, Math.max(1, s.x));
    return st;
  } catch { return null; }
}
const encode = (s) => btoa(JSON.stringify({ k: Object.fromEntries(Object.entries(s.knobs).filter(([k]) => k !== "VOLUME").map(([k, v]) => [k, Math.round(v * 1000)])), s: s.switches, c: s.cables, x: s.clock })).replace(/\+/g, "-").replace(/\//g, "_").replace(/=+$/, "");

const state = (location.hash.length > 1 && decode(location.hash.slice(1))) || fresh();
state.knobs.VOLUME = +$("volume").value / 100;

let ctx = null, node = null, modulePromise = null;
const say = (title, text) => { $("info").replaceChildren(Object.assign(document.createElement("b"), { textContent: title }), ` ${text}`); };
const send = (part) => node?.port.postMessage(part);
const panel = new Panel($("panel"), data, fw, state, { change: send, info: say });

async function start() {
  $("power").disabled = true;
  try {
    ctx ??= new AudioContext({ sampleRate: 44100 });
    await ctx.resume();
    modulePromise ??= Promise.all([fetch(`../${fw}.wasm`).then((r) => { if (!r.ok) throw new Error("The firmware could not be loaded"); return r.arrayBuffer(); }).then((b) => WebAssembly.compile(b)), ctx.audioWorklet.addModule("../worklet.js")]);
    const [module] = await modulePromise, saved = store.get(KEY);
    node = new AudioWorkletNode(ctx, "pluto", { numberOfInputs: 0, outputChannelCount: [2], processorOptions: { module, state, seed: crypto.getRandomValues(new Uint32Array(1))[0], eeprom: saved ? Uint8Array.from(atob(saved), (c) => c.charCodeAt(0)) : null } });
    node.port.onmessage = ({ data: m }) => {
      if (m.lights) panel.lights(m.lights);
      if (m.eeprom) store.set(KEY, btoa(String.fromCharCode(...m.eeprom)));
      if (m.load !== undefined) document.body.dataset.load = m.load.toFixed(3);
    };
    node.onprocessorerror = () => { stop(); say("The simulator stopped.", "Reload the page and try again."); };
    node.connect(ctx.destination);
    say("Pluto is on.", "Drag knobs up and down, drag cables between jacks, press keys 1 to 4 for the pads.");
  } catch (e) {
    modulePromise = null; node = null;
    say("The sound could not start.", `${e.message}. A current version of Chrome, Edge, Firefox or Safari is needed.`);
  }
  $("power").disabled = false;
  power();
}
function stop() { send("stop"); node?.disconnect(); node = null; panel.lights(null); power(); }
function power() { $("power").textContent = node ? "Switch off" : "Switch on"; $("power").setAttribute("aria-pressed", !!node); document.body.classList.toggle("on", !!node); }
function load(s) { const v = state.knobs.VOLUME; Object.assign(state, s, { knobs: { ...s.knobs, VOLUME: v } }); $("clock").value = state.clock; panel.pick = null; panel.refresh(); send({ knobs: state.knobs, switches: state.switches, cables: state.cables, pads: state.pads, clock: state.clock }); }

$("power").onclick = () => (node ? stop() : start());
$("volume").oninput = (e) => { state.knobs.VOLUME = e.target.value / 100; send({ knobs: { VOLUME: state.knobs.VOLUME } }); };
$("clock").value = state.clock;
$("clock").oninput = (e) => { state.clock = +e.target.value; send({ clock: state.clock }); say("OUTSIDE CLOCK", `${state.clock} pulses per second (${Math.round(state.clock * 15)} BPM at four per beat)`); };
$("reset").onclick = () => { load(fresh()); say("Reset.", "Knobs, switches and cables are back to patch 1."); };
$("forget").onclick = () => { store.del(KEY); const was = !!node; if (was) stop(); say("Memory cleared.", "Patterns saved by the simulated Pluto are gone."); if (was) start(); };
$("share").onclick = async () => { const url = `${location.href.split("#")[0]}#${encode(state)}`; history.replaceState(null, "", url); try { await navigator.clipboard.writeText(url); say("Link copied.", "It holds the knobs, switches and cables."); } catch { say("Link ready.", "Copy it from the address bar."); } };
$("patches").append(...patches.map((p, n) => Object.assign(document.createElement("button"), { type: "button", textContent: `${n + 1}. ${p.name}`, onclick: () => { load(fresh(p)); say(`${n + 1}. ${p.name}`, p.pads.length ? `Now use ${p.pads.map((x) => `pad ${x[1]}`).join(", then ")}. The manual explains how.` : "The manual explains what to listen for."); } })));
flashDialog(fw, data.firmwares[fw].title, data.firmwares[fw].pad, () => node && stop());
document.body.dataset.ready = "1";
