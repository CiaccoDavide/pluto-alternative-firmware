#!/usr/bin/env node
// Installs a .hex file with the code of the website, over tools/halfkay.c. The loader that comes with PlatformIO stops at 1 MB.
// Usage: node tools/install.mjs FILE.hex   (Pluto must be in its bootloader)
import { spawn, spawnSync } from "node:child_process";
import { readFileSync, mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { parseHex, install, reports } from "../web/src/halfkay.js";
const dir = mkdtempSync(join(tmpdir(), "pluto-")), exe = join(dir, "halfkay");
const built = spawnSync("clang", ["-O2", "-framework", "IOKit", "-framework", "CoreFoundation", "-o", exe, new URL("halfkay.c", import.meta.url).pathname], { stdio: "inherit" });
if (built.status) process.exit(1);
const blocks = parseHex(readFileSync(process.argv[2], "utf8")), helper = spawn(exe, { stdio: ["pipe", "pipe", "inherit"] });
let answer = null; helper.stdout.on("data", (b) => answer?.(b[0] === 49)); helper.on("close", () => answer?.(false, true)); helper.stdin.on("error", () => {});
const device = { opened: true, close: async () => helper.stdin.end(), sendReport: (id, data) => new Promise((ok, no) => {
  if (helper.exitCode !== null) return no(new Error("no bootloader"));
  answer = (good) => { answer = null; good ? ok() : no(new Error("refused")); }; helper.stdin.write(data); }) };
const t = Date.now(); let shown = 0;
try {
  const restarted = await install(device, blocks, (x) => { if (x >= shown + 0.25) console.log(`${Math.round(100 * (shown = x))}%`); });
  console.log(`Installed ${process.argv[2]}: ${reports(blocks).length} KB in ${((Date.now() - t) / 1000).toFixed(1)} s${restarted ? "" : ", but it did not confirm the restart"}`);
} catch (e) { console.error(e.message); process.exitCode = 1; } finally { rmSync(dir, { recursive: true }); }
