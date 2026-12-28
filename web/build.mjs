#!/usr/bin/env node
// Assembles the website in web/dist/. Run web/build-wasm.sh and "pio run" first.  Usage: node web/build.mjs
import { cpSync, mkdirSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { createHash } from "node:crypto";
import { execSync } from "node:child_process";
const root = new URL("../", import.meta.url), at = (p) => new URL(p, root), read = (p) => readFileSync(at(p), "utf8"), D = "web/dist/";
const REPO = "https://github.com/CiaccoDavide/pluto-alternative-firmware", STOCK = "https://github.com/vanslembrouck/pluto/releases";
const data = JSON.parse(read("docs/images/panel.json")), version = execSync("git describe --always --dirty", { cwd: root }).toString().trim();
const ABOUT = {
  plus: ["Pluto as you know it, with 16-step sequences, repeats, chance and memory.", "16-step sequencing"],
  drone: ["Two four-note chords and a huge reverb. The moons are smooth LFOs.", "Endless chords"],
  techno: ["Drum machine and acid bass line with live mutes, rolls and fills.", "Drums and acid bass"],
  turing: ["Two random melodies that change slowly, or lock into a loop.", "Melodies that mutate"],
};
const VIDEO = { plus: ["Dui_tymRA_c", "10:40"], drone: ["2Y9rk46js5k", "9:31"], techno: ["dHySIKq7m5o", "10:43"], turing: ["Y7BELk4QGOI", "10:50"] }; // only linked: an embedded player would bring trackers
const list = Object.keys(data.firmwares);
// The same words as in the README and the manuals; tools/check_docs.py compares them.
const warning = `<aside class="warning" aria-label="Warning"><p><b>Custom firmware: use it at your own risk.</b> This is a personal hobby project. It is not made, tested or supported by Modern Sounds. It comes with no warranty, and as far as the law allows, the author accepts no responsibility for any damage, data loss or other problem caused by installing or using it.</p>
<p><b>Why it should not brick your Pluto:</b> the program that installs firmware (the bootloader) is in a <a href="https://www.pjrc.com/store/teensy41.html">separate chip on the Teensy 4.1</a>, which a firmware cannot overwrite. If an install fails or a firmware does not start, press the program button briefly and install again, or go back to the original firmware. This makes a permanent failure unlikely, not impossible.</p>
<p>Only for units from <b>2023 or later</b>. Press the program button briefly, <b>never hold it</b>: about 15 seconds erases the whole memory. Start with the volume low.</p></aside>`;
const csp = "default-src 'none'; script-src 'self' 'wasm-unsafe-eval'; style-src 'self' 'unsafe-inline'; img-src 'self'; connect-src 'self'; base-uri 'none'; form-action 'none'";
const page = (up, title, text, colour, body, fw) => `<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<meta http-equiv="Content-Security-Policy" content="${csp}"><meta name="referrer" content="no-referrer">
<title>${title}</title><meta name="description" content="${text}"><link rel="icon" href="${up}icon.svg"><link rel="stylesheet" href="${up}style.css">${fw ? `<script type="module" src="${up}app.js"></script>` : ""}</head>
<body style="--accent:${colour}"${fw ? ` data-fw="${fw}"` : ""}>
<header><strong><a href="${up}">Pluto firmwares</a></strong><nav aria-label="Firmwares">${list.map((f) => `<a href="${up}${f}/"${f === fw ? ' aria-current="page"' : ""}>${data.firmwares[f].title}</a>`).join("")}<a href="${REPO}">Source code</a></nav></header>
<main>${body}</main>
<footer>Unofficial. Not affiliated with, or supported by, Modern Sounds. No cookies, no tracking. Version ${version}. <a href="${REPO}/blob/main/LICENSE">MIT licence</a> · <a href="${up}notices.txt">Third-party notices</a></footer></body></html>
`;
const home = `<img class="banner" src="banner.svg" alt="Alternative firmwares for Pluto" width="1200" height="300">
<h1>Play them here, then put one on your Pluto</h1>
<p>Each simulator runs the same firmware code as the synthesizer, in your browser. Turn knobs, patch cables, press pads.</p>
<p><b>One install contains all four.</b> Hold a pad while switching Pluto on to choose: ${list.map((f) => `<b>${data.firmwares[f].pad}</b> ${data.firmwares[f].title}`).join(", ")}. Without a pad, the last one used starts.</p>
${warning}
<div class="cards">${list.map((f) => `<section class="card" style="--accent:${data.firmwares[f].colour}"><h2>${data.firmwares[f].title}</h2><img src="panel-${f}.svg" alt=""><p>${ABOUT[f][0]}</p><div class="row"><a class="button main" href="${f}/">Play ${data.firmwares[f].title}</a><a href="${REPO}/blob/main/docs/manuals/${f}.md">Manual</a><a href="https://youtu.be/${VIDEO[f][0]}">Video</a></div></section>`).join("")}</div>
<h2>Which Pluto do I need?</h2><p>To play here: none. To install a firmware: a unit from <b>2023 or later</b>, with a Teensy 4.1 inside, and Chrome or Edge on a computer.</p>
<h2>How close is the simulator?</h2><p>The sound, sequencing, cables, lights and memory are the real code. Pad feel and headphone sound depend on the hardware, so they can differ.</p>`;
const app = (f) => { const { title, pad } = data.firmwares[f]; return `<h1>${title}</h1><p class="soft">${ABOUT[f][0]} <a href="${REPO}/blob/main/docs/manuals/${f}.md">Read the manual</a> · <a href="https://youtu.be/${VIDEO[f][0]}">Watch the video</a></p>
${warning}
<div class="row"><button id="power" class="main" type="button" aria-pressed="false">Switch on</button><label>Volume <input id="volume" type="range" min="0" max="100" value="45"></label><label>Outside clock <input id="clock" type="range" min="1" max="20" step="0.5" value="8"></label><button id="share" type="button">Share</button><button id="reset" type="button">Reset panel</button><button id="forget" type="button">Clear memory</button><button id="install" type="button">Install on Pluto (beta)</button></div>
<div id="info" role="status"><b>Ready.</b> Press Switch on. Start with a low volume.</div>
<div class="scroll" id="panel"></div>
<h2>Patches from the manual</h2><div class="row" id="patches"></div>
<h2>Watch all features</h2><a class="video" href="https://youtu.be/${VIDEO[f][0]}"><img src="../video-${f}.jpg" alt="Watch the ${title} video on YouTube" width="960" height="540" loading="lazy"></a><p class="soft">${VIDEO[f][1]}, with chapters. Opens YouTube.</p>
<h2>How to use the panel</h2><ul><li><b>Knobs:</b> drag up or down, scroll, or use the arrow keys. Hold Shift for fine steps. Double-click for noon.</li><li><b>Cables:</b> drag from an output to an input, or click one and then the other. Click a connected input to unplug it.</li><li><b>Pads:</b> press them, or use keys 1 to 4. Hold several keys for combinations.</li><li><b>Memory:</b> patterns are kept in this browser, about 3 seconds after a change.</li></ul>
<dialog id="flash" aria-labelledby="flash-title"><h2 id="flash-title">Install on Pluto</h2>
<p class="note"><b>Custom firmware, at your own risk.</b> A personal hobby project, not supported by Modern Sounds, without warranty or responsibility for damage. It is a beta: tested by simulation and played by hand on one Pluto. If an install fails, press the program button briefly and try again: the installer in Pluto is in a separate chip, which a firmware cannot overwrite.</p>
<ul><li>Only for Pluto units from <b>2023 or later</b>. Older ones have a different processor.</li><li>Turn the volume <b>down</b> before you start.</li><li><b>Press the program button briefly, never hold it.</b> Holding it for about 15 seconds can erase the whole memory.</li><li>Your original Pluto settings are kept.</li></ul>
<p><b id="what">Loading…</b></p><p id="how">Contains all four firmwares. <b>To play ${title}: hold pad ${pad} while switching Pluto on</b>, until the light above it blinks. Next time it starts by itself.</p>
<div class="only-can"><p><label><input id="own" type="checkbox"> My Pluto is from 2023 or later, connected by USB and switched on</label></p>
<ol><li><button id="mode" type="button" disabled>Start install mode</button><br><span class="soft">Choose Pluto (USB Serial) in the list. Not there? Press the program button briefly.</span></li><li><button id="connect" type="button" class="main" disabled>Choose Pluto and install</button><br><span class="soft">Choose the device in the list: there should be only one. Do not unplug Pluto until it is done.</span></li></ol></div>
<p class="only-cannot note">This browser cannot install firmware. Use Chrome or Edge on a computer, or download the file and use <a href="https://www.pjrc.com/teensy/loader.html">Teensy Loader</a>.</p>
<progress id="bar" max="1" value="0" hidden></progress><p id="flash-status" role="status"></p>
<details><summary>Download, or go back to the original firmware</summary><p><a id="download" download>Download all four in one .hex file</a><br><span class="soft">SHA-256: <code id="sum"></code></span></p><p><a id="download-one" download>Download only ${title}</a>, without choosing at start-up<br><span class="soft">SHA-256: <code id="sum-one"></code></span></p><p>To go back, download the official firmware from <a href="${STOCK}">Modern Sounds</a>, unzip it, choose the <code>.hex</code> file here, then follow the same two steps.</p><p><input id="other" type="file" accept=".hex" aria-label="Choose a .hex file"> <button id="use-own" type="button">Use the Pluto firmwares instead</button></p></details>
<div class="row"><button id="close" type="button">Close</button></div></dialog>`; };

rmSync(at(D), { recursive: true, force: true });
mkdirSync(at(D + "firmware"), { recursive: true });
for (const f of ["app.js", "panel.js", "sim.js", "flash.js", "halfkay.js", "style.css"]) cpSync(at(`web/src/${f}`), at(D + f));
writeFileSync(at(D + "worklet.js"), read("web/src/sim.js").replace(/^export /gm, "") + read("web/src/worklet.js"));
for (const f of ["banner.svg", "panel.json", ...list.flatMap((f) => [`panel-${f}.svg`, `video-${f}.jpg`])]) cpSync(at(`docs/images/${f}`), at(D + f));
cpSync(at("NOTICES.txt"), at(D + "notices.txt"));
writeFileSync(at(D + "icon.svg"), `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 32 32"><rect width="32" height="32" rx="7" fill="#151821"/><circle cx="16" cy="16" r="9" fill="#0c0e14" stroke="#ff9f43" stroke-width="4"/><path d="M16 14V9" stroke="#fff" stroke-width="3" stroke-linecap="round"/></svg>`);
writeFileSync(at(D + ".nojekyll"), "");
writeFileSync(at(D + "index.html"), page("./", "Pluto firmwares: try them in your browser", "Browser simulators for four alternative firmwares for the Modern Sounds Pluto synthesizer.", "#ffc857", home));
const manifest = {};
for (const f of list) {
  mkdirSync(at(D + f));
  writeFileSync(at(`${D}${f}/index.html`), page("../", `${data.firmwares[f].title} simulator · Pluto firmwares`, ABOUT[f][0], data.firmwares[f].colour, app(f), f));
  cpSync(at(`web/build/${f}.wasm`), at(`${D}${f}.wasm`));
}
for (const f of ["all", ...list]) {
  const hex = readFileSync(at(`firmware/.pio/build/${f}/firmware.hex`));
  writeFileSync(at(`${D}firmware/pluto-${f}.hex`), hex);
  manifest[f] = { file: `pluto-${f}.hex`, version, size: hex.length, sha256: createHash("sha256").update(hex).digest("hex") };
}
writeFileSync(at(D + "firmware/manifest.json"), JSON.stringify(manifest, null, 1));
console.log(`web/dist ready, version ${version}`);
