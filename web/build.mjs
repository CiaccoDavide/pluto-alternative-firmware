#!/usr/bin/env node
// Assembles the website in web/dist/. Run web/build-wasm.sh and "pio run" first.  Usage: node web/build.mjs
import { cpSync, mkdirSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { createHash } from "node:crypto";
import { execSync } from "node:child_process";
const root = new URL("../", import.meta.url), at = (p) => new URL(p, root), read = (p) => readFileSync(at(p), "utf8"), D = "web/dist/";
const REPO = "https://github.com/CiaccoDavide/pluto-alternative-firmware", STOCK = "https://github.com/vanslembrouck/pluto/releases";
const data = JSON.parse(read("docs/images/panel.json")), version = `${read("firmware/lib/pluto/src/version.h").toString().match(/PLUTO_VERSION "([\d.]+)"/)[1]} (${execSync("git describe --always --dirty --exclude='*'", { cwd: root }).toString().trim()})`;
const ABOUT = {
  plus: ["Pluto as you know it, with 16-step sequences, repeats, chance and memory.", "16-step sequencing"],
  drone: ["Two four-note chords and a huge reverb. The moons are smooth LFOs.", "Endless chords"],
  techno: ["Drum machine and acid bass line with live mutes, rolls and fills.", "Drums and acid bass"],
  turing: ["Two random melodies that change slowly, or lock into a loop.", "Melodies that mutate"],
  saudade: ["Twelve real instruments in a tape machine that wobbles, saturates and fails.", "Broken tape machine"],
  kometa: ["Two unstable voices that bend each other, through a dirty filter.", "Two voices that fight"],
  marea: ["Strings, glass and metal, washed into a fading loop.", "Strings and a fading loop"],
  prisma: ["Seven oscillators that bloom from one key into a chord.", "Supersaw that blooms"],
  velluto: ["A vintage polysynth that ages.", "Vintage polysynth"],
  orbita: ["144 pure tones that orbit the notes you hold, and remember your favourites.", "Sound with gravity"],
};
const VIDEO = { plus: ["Dui_tymRA_c", "10:40"], drone: ["2Y9rk46js5k", "9:31"], techno: ["dHySIKq7m5o", "10:43"], turing: ["Y7BELk4QGOI", "10:50"],
  saudade: ["vib76r5HStY", "13:18"], kometa: ["IJjFI5eE-E0", "12:02"], marea: ["eoeSrkY-AYg", "11:14"], prisma: ["VnRqincGr-I", "11:35"], velluto: ["oOaoZLLVCZI", "11:28"], orbita: ["Jga3Bkr-TP4", "13:25"] }; // only linked: an embedded player would bring trackers
const all = { ...data.firmwares, ...data.synths }, list = Object.keys(all), pads = (f) => (all[f].pads ?? [all[f].pad]).join(" and "), hold = (f) => `pad${all[f].pads ? "s" : ""} ${pads(f)}`;
const OVERVIEW = "_g9L2O2a1T8"; // all ten firmwares, 6:54
const CONNECTED = "zSgypGReFiw", PLAYLIST = "https://www.youtube.com/playlist?list=PLGAglfFpVSAk"; // MIDI, clock and audio in, 9:10; all videos
const watch = (f, text) => (VIDEO[f] ? `<a href="https://youtu.be/${VIDEO[f][0]}">${text}</a>` : ""); // no link before a video is online
// The same words as in the README and the manuals; tools/check_docs.py compares them.
const warning = `<aside class="warning" aria-label="Warning"><p><b>Custom firmware: use it at your own risk.</b> This is a personal hobby project. It is not made, tested or supported by Modern Sounds. It comes with no warranty, and as far as the law allows, the author accepts no responsibility for any damage, data loss or other problem caused by installing or using it.</p>
<p><b>Why it should not brick your Pluto:</b> the program that installs firmware (the bootloader) is in a <a href="https://www.pjrc.com/store/teensy41.html">separate chip on the Teensy 4.1</a>, which a firmware cannot overwrite. If an install fails or a firmware does not start, press the program button briefly and install again, or go back to the original firmware. This makes a permanent failure unlikely, not impossible.</p>
<p>Only for units from <b>2023 or later</b>. Press the program button briefly, <b>never hold it</b>: about 15 seconds erases the whole memory. Start with the volume low.</p></aside>`;
const csp = "default-src 'none'; script-src 'self' 'wasm-unsafe-eval'; style-src 'self' 'unsafe-inline'; img-src 'self'; connect-src 'self'; frame-src https://www.youtube-nocookie.com; base-uri 'none'; form-action 'none'";
const page = (up, title, text, colour, body, fw) => `<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<meta http-equiv="Content-Security-Policy" content="${csp}"><meta name="referrer" content="no-referrer">
<title>${title}</title><meta name="description" content="${text}"><link rel="icon" href="${up}icon.svg"><link rel="stylesheet" href="${up}style.css">${fw ? `<script type="module" src="${up}app.js"></script>` : `<script type="module" src="${up}home.js"></script>`}<script type="module" src="${up}menu.js"></script><script type="module" src="${up}video.js"></script></head>
<body style="--accent:${colour}"${fw ? ` data-fw="${fw}"` : ""}>
<header><div class="bar"><a class="logo" href="${up}"><img src="${up}icon.svg" alt="" width="30" height="30"><span>Pluto firmwares</span></a>
<nav aria-label="Main"><details class="menu"><summary>${fw ? `<span class="now">${all[fw].title}</span>` : "Simulators"}</summary><div class="sheet">
${[["One pad: they play by themselves", data.firmwares], ["Two pads: synths that you play", data.synths]].map(([name, some]) => `<div><b>${name}</b>${Object.keys(some).map((f) => `<a href="${up}${f}/" style="--accent:${all[f].colour}"${f === fw ? ' aria-current="page"' : ""}><span class="pads" aria-hidden="true">${[1, 2, 3, 4].map((n) => `<i${(all[f].pads ?? [all[f].pad]).includes(n) ? ' class="on"' : ""}></i>`).join("")}</span>${all[f].title}</a>`).join("")}</div>`).join("\n")}
<div class="more"><a href="${up}#videos">Videos</a><a href="${REPO}#the-firmwares">Manuals</a><a href="${REPO}">Source code</a></div></div></details>
<a class="wide" href="${up}#videos">Videos</a><a class="wide" href="${REPO}#the-firmwares">Manuals</a><a class="wide" href="${REPO}">Source code</a></nav>
<button class="main" type="button" data-install>Install<span class="long"> on Pluto</span></button></div></header>
<main>${body}</main>
<footer>Unofficial. Not affiliated with, or supported by, Modern Sounds. No cookies, no tracking; the videos load from YouTube only when you press play. <a href="${REPO}/blob/main/CHANGELOG.md">Version ${version}</a>. <a href="${REPO}/blob/main/LICENSE">MIT licence</a> · <a href="${up}notices.txt">Third-party notices</a></footer></body></html>
`;
const cards = (some) => `<div class="cards ${some.length % 3 ? "four" : "three"}">${some.map((f) => `<section class="card" style="--accent:${all[f].colour}"><h2>${all[f].title}</h2><img src="panel-${f}.svg" alt=""><p>${ABOUT[f][0]}</p><div class="row"><a class="button main" href="${f}/">Play ${all[f].title}</a><span class="links"><a href="${REPO}/blob/main/docs/manuals/${f}.md">Manual</a>${watch(f, "Video")}</span></div></section>`).join("")}</div>`;
const choices = list.map((f) => `${hold(f)}: ${all[f].title}`).join(", ");
// The install window: on the page of a firmware, or without f on the home page.
const dialog = (f) => { const title = f && all[f].title, synth = f in data.synths; return `<dialog id="flash" aria-labelledby="flash-title"><h2 id="flash-title">Install on Pluto</h2>
<p class="note"><b>Custom firmware, at your own risk.</b> A personal hobby project, not supported by Modern Sounds, without warranty or responsibility for damage. It is a beta: tested by simulation and on one Pluto${!f ? ". The six synths have hardly been played by hand yet" : synth ? `. ${title} has hardly been played by hand yet` : ", and played by hand"}. If an install fails, press the program button briefly and try again: the installer in Pluto is in a separate chip, which a firmware cannot overwrite.</p>
<ul><li>Only for Pluto units from <b>2023 or later</b>. Older ones have a different processor.</li><li>Turn the volume <b>down</b> before you start.</li><li><b>Press the program button briefly, never hold it.</b> Holding it for about 15 seconds can erase the whole memory.</li><li>Your original Pluto settings are kept.</li></ul>
<p><b id="what">Loading…</b></p>${f ? `<p id="how">Contains all ten firmwares. <b>To play ${title}: hold ${hold(f)} while switching Pluto on</b>, until the light${synth ? "s above them blink" : " above it blinks"}. Next time it starts by itself.</p>` : `<div id="how"><p>Contains all ten firmwares. <b>To choose one, hold its pads while switching Pluto on</b>, until the lights above them blink. Next time it starts by itself.</p><details><summary>Which pads start which firmware</summary><img class="choose" src="choose.svg" alt="${choices}" width="900" height="708"></details></div>`}
<div class="only-can"><p><label><input id="own" type="checkbox"> My Pluto is from 2023 or later, connected by USB and switched on</label></p>
<ol><li><button id="mode" type="button" disabled>Start install mode</button><br><span class="soft">Choose Pluto (USB Serial) in the list. Not there? Press the program button briefly.</span></li><li><button id="connect" type="button" class="main" disabled>Choose Pluto and install</button><br><span class="soft">Choose the device in the list: there should be only one. Do not unplug Pluto until it is done.</span></li></ol></div>
<p class="only-cannot note">This browser cannot install firmware. Use Chrome or Edge on a computer, or download the file and use <a href="https://www.pjrc.com/teensy/loader.html">Teensy Loader</a>.</p>
<progress id="bar" max="1" value="0" hidden></progress><p id="flash-status" role="status"></p>
<details><summary>Download, or go back to the original firmware</summary><p><a id="download" download>Download all ten in one .hex file</a><br><span class="soft">SHA-256: <code id="sum"></code></span></p>${f ? `<p><a id="download-one" download>Download only ${title}</a>, without choosing at start-up<br><span class="soft">SHA-256: <code id="sum-one"></code></span></p>` : `<p>Only one firmware, without choosing at start-up: ${list.map((k) => `<a href="firmware/pluto-${k}.hex" download>${all[k].title}</a>`).join(", ")}<br><span class="soft"><a href="firmware/manifest.json">SHA-256 of every file</a></span></p>`}<p>To go back, download the official firmware from <a href="${STOCK}">Modern Sounds</a>, unzip it, choose the <code>.hex</code> file here, then follow the same two steps.</p><p><input id="other" type="file" accept=".hex" aria-label="Choose a .hex file"> <button id="use-own" type="button">Use the Pluto firmwares instead</button></p></details>
<div class="row"><button id="close" type="button">Close</button></div></dialog>`; };
const player = (id, img, title, length) => `<a class="video" href="https://youtu.be/${id}" data-title="${title}"><img src="${img}" alt="${title}" width="960" height="540" loading="lazy"><span class="play" aria-hidden="true"></span></a><p class="soft">${length}, with chapters. Plays here, from YouTube. <a href="https://youtu.be/${id}">Open on YouTube</a></p>`;
const home = `<img class="banner" src="banner.svg" alt="Alternative firmwares for Pluto" width="1200" height="410">
<h1>Play them here, then put one on your Pluto</h1>
<p>Each simulator runs the same firmware code as the synthesizer, in your browser. Turn knobs, patch cables, press pads, play the keys.</p>
<p><b>One install contains all ten.</b> Hold one or two pads while switching Pluto on to choose. Without a pad, the last one used starts.</p>
<div class="row"><button class="main big" type="button" data-install>Install on Pluto (beta)</button><a class="button big" href="#play">Try them here first</a></div><p class="soft">Installing takes a Pluto from 2023 or later, a USB cable, and Chrome or Edge on a computer.</p>
<div class="start"><div><h2>Choose with the pads</h2><img class="choose" src="choose.svg" alt="${choices}" width="900" height="708"></div>
<div><h2 id="videos">Watch the overview</h2>${player(OVERVIEW, "video-overview.jpg", "Watch the overview of all ten firmwares", "6:54")}
<h2>Which Pluto do I need?</h2><p>To play here: none. To install a firmware: a unit from <b>2023 or later</b>, with a Teensy 4.1 inside, and Chrome or Edge on a computer.</p></div></div>
${warning}
<div class="start"><div><h2>New: plug it in</h2>${player(CONNECTED, "video-connected.jpg", "Watch the video about MIDI, clock and audio in", "9:10")}</div>
<div><h2>What you can connect</h2><ul><li><b>A clock:</b> all ten follow the tempo of your drum machine or computer.</li><li><b>A keyboard:</b> play Pluto+ and Drone too, or transpose Techno and Turing.</li><li><b>Another synth:</b> Pluto+, Techno and Turing send their notes and clock.</li><li><b>Any sound:</b> a phone or a drum machine, through the effects of every firmware.</li></ul><p><a href="${REPO}/blob/main/docs/midi.md">MIDI and clock</a> · <a href="${REPO}/blob/main/docs/audio-in.md">Audio in</a></p><p><a href="${PLAYLIST}">All videos in one playlist</a></p></div></div>
<h2 id="play">One pad: they play by themselves</h2><p>Sequencers and drones, for knobs, pads and patch cables. No keyboard needed.</p>
${cards(Object.keys(data.firmwares))}
<h2>Two pads: synths that you play</h2><p>Play them over MIDI, from a keyboard or a computer. Here you can use the keys on the screen, your computer's keys, or a MIDI keyboard. New: tested by simulation and automatically on one Pluto, only partly tried by hand.</p>
${cards(Object.keys(data.synths))}
<h2>How close is the simulator?</h2><p>The sound, sequencing, cables, lights and memory are the real code. Pad feel and headphone sound depend on the hardware, so they can differ.</p>
${dialog()}`;
const THROUGH = { plus: "Outside sound goes through the delay and reverb.", drone: "Outside sound goes through the large space.", techno: "Outside sound goes through the dub delay and reverb.", turing: "Outside sound goes through the delay and reverb.", saudade: "Outside sound goes through the whole tape machine. The four pads work on it too.", kometa: "Outside sound goes through the filter, the distortion and the crossed echoes.", marea: "Outside sound sets the sympathetic strings ringing, and goes through the loop and the room.", prisma: "Outside sound goes through the wavefolder, the filter and the echoes.", velluto: "Outside sound goes through the ensemble and the room.", orbita: "Outside sound goes through the room." };
const KEYS = { plus: "The keys play the voices that have no cable in STEP. With SCALE fully right, sequences use only the notes you hold.", drone: "The keys become the chords. Turn a sequence knob to go back to the knobs.", techno: "The keys transpose the bass.", turing: "The keys transpose both melodies." };
const app = (f) => { const { title } = all[f], synth = f in data.synths; return `<h1>${title}</h1><p class="soft">${ABOUT[f][0]} <a href="${REPO}/blob/main/docs/manuals/${f}.md">Read the manual</a>${VIDEO[f] ? ` · ${watch(f, "Watch the video")}` : ""}</p>
${warning}
<div class="row"><button id="power" class="main" type="button" aria-pressed="false">Switch on</button><label>Volume <input id="volume" type="range" min="0" max="100" value="45"></label><label>Outside clock <input id="clock" type="range" min="1" max="20" step="0.5" value="8"></label><button id="share" type="button">Share</button><button id="reset" type="button">Reset panel</button>${synth && f !== "orbita" ? "" : `<button id="forget" type="button">Clear memory</button>`}<button id="install" type="button" data-install>Install on Pluto (beta)</button></div>
<div id="info" role="status"><b>Ready.</b> Press Switch on. Start with a low volume.</div>
<div class="scroll" id="panel"></div>
<div id="keys" role="group" aria-label="Keyboard, three octaves. On a computer, play with the keys A to L"></div>
<div class="row"><button id="lower" type="button">Octave down</button><button id="higher" type="button">Octave up</button><label><input id="hold" type="checkbox"> Hold notes</label>${synth ? `<label>Mod wheel <input id="wheel" type="range" min="0" max="127" value="0"></label><label>Aftertouch <input id="pressure" type="range" min="0" max="127" value="0"></label>` : ""}<button id="midi" type="button">Connect MIDI gear</button></div>
${synth ? "" : `<p class="soft">${KEYS[f]}</p>\n`}<div class="row"><b>AUDIO IN</b><button id="audio-loop" type="button">Play a drum loop into it</button><button id="audio-choose" type="button">Play your own file</button><input id="audio-file" type="file" accept="audio/*" hidden><label>Level <input id="audio-level" type="range" min="0" max="100" value="60"></label><button id="audio-stop" type="button" disabled>Unplug</button></div>
<p class="soft">${THROUGH[f]} Your file stays in this browser.</p>
<h2>Patches from the manual</h2><div class="row" id="patches"></div>
${VIDEO[f] ? `<h2>Watch all features</h2>${player(VIDEO[f][0], `../video-${f}.jpg`, `Watch the ${title} video`, VIDEO[f][1])}` : ""}
<h2>How to use the panel</h2><ul><li><b>Knobs:</b> drag up or down, scroll, or use the arrow keys. Hold Shift for fine steps. Double-click for noon.</li><li><b>Cables:</b> drag from an output to an input, or click one and then the other. Click a connected input to unplug it.</li><li><b>Pads:</b> press them, or use keys 1 to 4. Hold several keys for combinations.</li><li><b>Keyboard:</b> play it with the mouse or your fingers; lower on a key is louder. On a computer, A to L are the white keys, W to O the black ones, Z and X change the octave.</li><li><b>MIDI gear:</b> connect it to your computer and press the button. Pluto also follows its clock. Not available in Safari.</li>${synth ? "" : "<li><b>Memory:</b> patterns are kept in this browser, about 3 seconds after a change.</li>"}</ul>
${dialog(f)}`; };

rmSync(at(D), { recursive: true, force: true });
mkdirSync(at(D + "firmware"), { recursive: true });
for (const f of ["app.js", "panel.js", "sim.js", "flash.js", "halfkay.js", "keys.js", "start.js", "audio-in.js", "video.js", "menu.js", "home.js", "style.css"]) cpSync(at(`web/src/${f}`), at(D + f));
writeFileSync(at(D + "worklet.js"), read("web/src/sim.js").replace(/^export /gm, "") + read("web/src/worklet.js"));
for (const f of ["banner.svg", "choose.svg", "panel.json", ...list.map((f) => `panel-${f}.svg`), "video-overview.jpg", "video-connected.jpg", ...Object.keys(VIDEO).map((f) => `video-${f}.jpg`)]) cpSync(at(`docs/images/${f}`), at(D + f));
cpSync(at("NOTICES.txt"), at(D + "notices.txt"));
writeFileSync(at(D + "icon.svg"), `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 32 32"><rect width="32" height="32" rx="7" fill="#151821"/><circle cx="16" cy="16" r="9" fill="#0c0e14" stroke="#ff9f43" stroke-width="4"/><path d="M16 14V9" stroke="#fff" stroke-width="3" stroke-linecap="round"/></svg>`);
writeFileSync(at(D + ".nojekyll"), "");
writeFileSync(at(D + "index.html"), page("./", "Pluto firmwares: try them in your browser", "Browser simulators for ten alternative firmwares for the Modern Sounds Pluto synthesizer.", "#ffc857", home));
const manifest = {};
for (const f of list) {
  mkdirSync(at(D + f));
  writeFileSync(at(`${D}${f}/index.html`), page("../", `${all[f].title} simulator · Pluto firmwares`, ABOUT[f][0], all[f].colour, app(f), f));
  cpSync(at(`web/build/${f}.wasm`), at(`${D}${f}.wasm`));
}
for (const f of ["all", ...list]) {
  const hex = readFileSync(at(`firmware/.pio/build/${f}/firmware.hex`));
  writeFileSync(at(`${D}firmware/pluto-${f}.hex`), hex);
  manifest[f] = { file: `pluto-${f}.hex`, version, size: hex.length, sha256: createHash("sha256").update(hex).digest("hex") };
}
writeFileSync(at(D + "firmware/manifest.json"), JSON.stringify(manifest, null, 1));
console.log(`web/dist ready, version ${version}`);
