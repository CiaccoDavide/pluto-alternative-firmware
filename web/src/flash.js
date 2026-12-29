// The "Install on Pluto" dialog.
import { TEENSY, install, parseHex } from "./halfkay.js";
const $ = (id) => document.getElementById(id);

// Installs the all-in-one; the single files are only downloads. up: the way to the main folder. On a firmware's page also fw, its title, and its pads.
export function flashDialog({ up, fw, title, pad, before = () => {} }) {
  const d = $("flash"), can = "hid" in navigator && "serial" in navigator;
  let info = null, single = null, blocks = null, busy = false;
  const status = (t, kind = "") => { $("flash-status").textContent = t; $("flash-status").className = kind; };
  const step = () => { const ok = $("own").checked && blocks && !busy; $("mode").disabled = $("connect").disabled = !ok || !can; };
  const hex = async () => {
    if (!info) { const m = await (await fetch(`${up}firmware/manifest.json`)).json(); info = m.all; single = m[fw]; }
    const b = await (await fetch(`${up}firmware/${info.file}`)).arrayBuffer();
    const sum = [...new Uint8Array(await crypto.subtle.digest("SHA-256", b))].map((x) => x.toString(16).padStart(2, "0")).join("");
    if (sum !== info.sha256) throw new Error("The download is damaged. Reload the page and try again");
    return new TextDecoder().decode(b);
  };
  async function choose() {
    blocks = null; step();
    try {
      const file = $("other").files[0];
      blocks = parseHex(file ? await file.text() : await hex());
      $("what").textContent = file ? `Your file: ${file.name}` : `Pluto firmwares, version ${info.version}, ${Math.round(info.size / 1024)} KB`;
      if (!file) { $("download").href = `${up}firmware/${info.file}`; $("sum").textContent = info.sha256; if (single) { $("download-one").href = `${up}firmware/${single.file}`; $("sum-one").textContent = single.sha256; } }
      $("how").hidden = !!file;
      status("");
    } catch (e) { $("what").textContent = "No usable firmware selected"; status(`${e.message}.`, "bad"); }
    step();
  }
  for (const b of document.querySelectorAll("[data-install]")) b.onclick = () => { before(); d.showModal(); choose(); };
  $("other").onchange = choose; $("own").onchange = step;
  $("use-own").onclick = () => { $("other").value = ""; choose(); };
  $("close").onclick = () => d.close();
  d.addEventListener("cancel", (e) => { if (busy) e.preventDefault(); });
  addEventListener("beforeunload", (e) => { if (busy) e.preventDefault(); });
  d.classList.toggle("cannot", !can);
  $("mode").onclick = async () => {
    try {
      const port = await navigator.serial.requestPort({ filters: [{ usbVendorId: TEENSY.vendorId }] });
      try { await port.open({ baudRate: 134 }); await port.close(); } catch { /* it restarts while we talk to it */ }
      status("Pluto should now be silent and waiting. Continue with step 2.");
    } catch (e) { status(e.name === "NotFoundError" ? "Nothing chosen. If Pluto is not in the list, press its program button briefly and go to step 2." : `${e.message}. Press the program button briefly instead, then go to step 2.`, "bad"); }
  };
  $("connect").onclick = async () => {
    let device;
    try { [device] = await navigator.hid.requestDevice({ filters: [TEENSY] }); } catch (e) { return status(`${e.message}.`, "bad"); }
    if (!device) return status("Nothing chosen. An empty list means that Pluto is not in install mode yet: press the program button briefly and try again.", "bad");
    const unplugged = (e) => { if (e.device === device) device.gone = true; };
    navigator.hid.addEventListener("disconnect", unplugged);
    busy = true; step(); $("close").disabled = true; $("bar").hidden = false; $("bar").value = 0;
    status("Erasing. This can take up to a minute. Do not unplug Pluto.");
    try {
      await install(device, blocks, (p) => { $("bar").value = p; status(`Writing: ${Math.round(p * 100)}%. Do not unplug Pluto.`); });
      status($("how").hidden ? "Written. If Pluto does not restart by itself, switch it off and on." : !fw ? "Written. Switch Pluto off, hold the pads of a firmware and switch it on. Pad 1 is Pluto+. Turn the volume up slowly." : `Written. To play ${title}, switch Pluto off, hold ${pad} and switch it on. Turn the volume up slowly.`, "good");
    } catch (e) { status(`${e.message}. Nothing is broken: press the program button briefly, then repeat step 2.`, "bad"); }
    navigator.hid.removeEventListener("disconnect", unplugged);
    busy = false; $("close").disabled = false; step();
  };
}
