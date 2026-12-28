import test from "node:test";
import assert from "node:assert/strict";
import { readFileSync, existsSync } from "node:fs";
import { parseHex, reports, install } from "../src/halfkay.js";
const root = new URL("../../", import.meta.url), hexOf = (f) => readFileSync(new URL(`firmware/.pio/build/${f}/firmware.hex`, root), "latin1");
const line = (type, addr, data) => { const b = [data.length, addr >> 8, addr & 255, type, ...data]; b.push(-b.reduce((s, x) => s + x, 0) & 255); return ":" + b.map((x) => x.toString(16).padStart(2, "0")).join(""); };

class FakeTeensy { // erases on the first block, refuses data meanwhile, then stores
  constructor({ busy = 3, dieAt = Infinity } = {}) { Object.assign(this, { busy, dieAt, opened: false, flash: new Uint8Array(0x7c0000).fill(0x55), erased: false, count: 0, restarted: false }); }
  async open() { this.opened = true; }
  async close() { this.opened = false; }
  async sendReport(id, r) {
    assert.equal(id, 0); assert.equal(r.length, 1088); assert.ok(r.subarray(3, 64).every((x) => !x));
    if (this.count >= this.dieAt) throw new Error("gone");
    const a = r[0] | r[1] << 8 | r[2] << 16;
    if (a === 0xffffff) { this.restarted = true; return; }
    if (!this.erased) { if (this.busy-- > 0) throw new Error("busy"); assert.equal(a, 0); this.flash.fill(255); this.erased = true; }
    this.flash.set(r.subarray(64), a); this.count++;
  }
}
// an independent, deliberately simple reader to compare with
const image = (text) => { const m = new Uint8Array(0x7c0000).fill(255); let base = 0; for (const l of text.trim().split(/\r?\n/)) { const b = Buffer.from(l.slice(1), "hex"); if (b[3] === 4) base = b.readUInt16BE(4) * 65536; if (b[3] === 0) m.set(b.subarray(4, 4 + b[0]), base + b.readUInt16BE(1) - 0x60000000); } return m; };

const files = ["plus", "drone", "techno", "turing"].map((f) => [f, hexOf(f)]);
const stock = new URL("stock-firmware/pluto_v0155.hex", root); // only on machines that have the official file
if (existsSync(stock)) files.push(["official v1.5.5", readFileSync(stock, "latin1")]);
for (const [name, text] of files) test(`${name}: memory ends up exactly as in the file`, async () => {
  const t = new FakeTeensy(), seen = []; assert.equal(await install(t, parseHex(text), (p) => seen.push(p), { pause: 1 }), true);
  assert.ok(Buffer.from(t.flash).equals(Buffer.from(image(text)))); assert.ok(t.restarted && !t.opened); assert.equal(seen.at(-1), 1);
});
test("damaged, truncated and wrong files are refused", () => {
  const good = hexOf("drone"), lines = good.trim().split(/\r?\n/), bad = (f, re) => assert.throws(() => parseHex(f), re);
  const k = lines[50]; bad([...lines.slice(0, 50), k.slice(0, 12) + (k[12] === "0" ? "1" : "0") + k.slice(13), ...lines.slice(51)].join("\n"), /checksum/);
  bad(lines.slice(0, -1).join("\n"), /incomplete/); bad(good.slice(0, 5000), /length|Intel|incomplete/); bad("<html>not found</html>", /Intel HEX/); bad("", /incomplete/);
  bad([line(4, 0, [0x60, 0x7c]), line(0, 0, [1]), line(1, 0, [])].join("\n"), /outside/); bad([line(4, 0, [0, 0]), line(0, 0, [1]), line(1, 0, [])].join("\n"), /outside/);
  bad([line(4, 0, [0x60, 0]), line(0, 0, [1, 2]), line(1, 0, [])].join("\n"), /not firmware for a Teensy 4/);
  const t40 = good.replace(/^:10005000.*$/m, line(0, 0x50, [0, 0, 0x20, 0, ...Array(12).fill(0)])); assert.notEqual(t40, good); bad(t40, /another board/);
});
test("a device that disappears gives an error, not a false success", async () => {
  await assert.rejects(install(new FakeTeensy({ dieAt: 40 }), parseHex(hexOf("drone")), () => {}, { pause: 1, timeout: 30 }), /stopped answering/);
  await assert.rejects(install(new FakeTeensy({ busy: 1e9 }), parseHex(hexOf("drone")), () => {}, { pause: 1, firstTimeout: 30 }), /stopped answering/);
});
test("a blank block is skipped, except the first", () => { const m = new Map([[0, new Uint8Array(1024).fill(255)], [1024, new Uint8Array(1024).fill(255)]]); assert.equal(reports(m).length, 1); });
