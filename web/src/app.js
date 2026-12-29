import { Panel } from "./panel.js";
import { KNOBS } from "./sim.js";
import { flashDialog } from "./flash.js";
import { Keys } from "./keys.js";
import { NOTES, SWITCHES } from "./start.js";
import { drumLoop, audioFile } from "./audio-in.js";

const fw = document.body.dataset.fw, $ = (id) => document.getElementById(id), KEY = `pluto-${fw}`;
const data = await (await fetch("../panel.json")).json(), me = data.firmwares[fw] ?? data.synths[fw], patches = me.patches, synth = fw in data.synths;
const store = { get(k) { try { return localStorage.getItem(k); } catch { return null; } }, set(k, v) { try { localStorage.setItem(k, v); } catch { /* private window */ } }, del(k) { try { localStorage.removeItem(k); } catch { /* same */ } } };

const fresh = (p = patches[0]) => ({ knobs: { ...Object.fromEntries(Object.keys(KNOBS).map((k) => [k, 0.5])), ...NOTES[fw], ...p.knobs }, switches: [...(SWITCHES[p.id] ?? SWITCHES[fw] ?? [0, 0])], cables: p.cables.map((c) => [...c]), pads: [0, 0, 0, 0], clock: 8 });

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
const panel = new Panel($("panel"), { controls: data.controls, ...me }, fw, state, { change: send, info: say });

const keys = new Keys($("keys"), { send: (midi) => send({ midi }), info: say });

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
    keys.sync();
    if (audio) send({ audio, audioLevel: +$("audio-level").value / 100 });
    say("Pluto is on.", synth ? "Now play the keys: on the screen, or A to L on your computer. Keys 1 to 4 are the pads." : "Drag knobs up and down, drag cables between jacks, press keys 1 to 4 for the pads.");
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
if ($("forget")) $("forget").onclick = () => { store.del(KEY); const was = !!node; if (was) stop(); say("Memory cleared.", "Everything that the simulated Pluto had saved is gone."); if (was) start(); };
$("share").onclick = async () => { const url = `${location.href.split("#")[0]}#${encode(state)}`; history.replaceState(null, "", url); try { await navigator.clipboard.writeText(url); say("Link copied.", "It holds the knobs, switches and cables."); } catch { say("Link ready.", "Copy it from the address bar."); } };
$("patches").append(...patches.map((p, n) => Object.assign(document.createElement("button"), { type: "button", textContent: `${n + 1}. ${p.name}`, onclick: () => { load(fresh(p)); say(`${n + 1}. ${p.name}`, synth ? `${p.pads.length ? `Tap ${p.pads.map((x) => `pad ${x[1]}`).join(", then ")}, and play the keys.` : "Now play the keys."} The manual explains what to try.` : p.pads.length ? `Now use ${p.pads.map((x) => `pad ${x[1]}`).join(", then ")}. The manual explains how.` : "The manual explains what to listen for."); } })));
{
  $("lower").onclick = () => keys.octave(-1); $("higher").onclick = () => keys.octave(1);
  $("hold").onchange = (e) => keys.control(64, e.target.checked ? 127 : 0);
  if (synth) { $("wheel").oninput = (e) => keys.control(1, +e.target.value); $("pressure").oninput = (e) => keys.control("pressure", +e.target.value); }
  $("midi").hidden = !navigator.requestMIDIAccess;
  $("midi").onclick = async () => {
    try { const names = await keys.connect(); say("MIDI.", names.length ? `Connected: ${names.join(", ")}. Switch Pluto on and play.` : "No MIDI gear found yet. Connect it now: it works at once."); } catch { say("MIDI.", "The browser did not allow access to MIDI gear."); }
  };
}
let audio = null; // plays into AUDIO IN, also after switching off and on
async function plug(title, get) {
  try { audio = get ? await get() : null; send({ audio, audioLevel: +$("audio-level").value / 100 }); say("AUDIO IN.", audio ? `${title} plays into Pluto.${node ? "" : " Switch Pluto on to hear it."} Try INTENSITY and TIME.` : "Nothing is connected."); $("audio-stop").disabled = !audio; }
  catch { say("AUDIO IN.", "This file could not be read. Try a WAV or MP3 file."); }
}
$("audio-loop").onclick = () => plug("A drum loop from our Techno", () => drumLoop("../techno.wasm"));
$("audio-choose").onclick = () => $("audio-file").click();
$("audio-file").onchange = (e) => { const f = e.target.files[0]; e.target.value = ""; if (f) plug(f.name, () => audioFile(f)); };
$("audio-stop").onclick = () => plug();
$("audio-level").oninput = (e) => send({ audioLevel: +e.target.value / 100 });
flashDialog({ up: "../", fw, title: me.title, pad: me.pads ? `pads ${me.pads.join(" and ")}` : `pad ${me.pad}`, before: () => node && stop() });
document.body.dataset.ready = "1";
