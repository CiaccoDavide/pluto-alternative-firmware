// Installs an Intel HEX file on a Teensy 4.1 in its install mode (HalfKay bootloader), over WebHID.
// Protocol: 1088-byte reports = 3 address bytes, 61 zero bytes, 1024 data bytes. The first one also erases the chip.
export const TEENSY = { vendorId: 0x16c0, productId: 0x0478 };
export const BLOCK_SIZE = 1024;
const START = 0x60000000, MAX = 0x7c0000; // above this lies the settings memory

export function parseHex(text) { // returns a Map: block address -> Uint8Array(1024)
  const blocks = new Map();
  let base = 0, ended = false, n = 0, end = 0;
  for (const raw of text.split(/\r?\n/)) {
    n++;
    const line = raw.trim();
    if (!line) continue;
    if (ended) throw new Error(`Line ${n}: data after the end of the file`);
    if (!/^:(?:[0-9a-f]{2}){5,}$/i.test(line)) throw new Error(`Line ${n} is not Intel HEX`);
    const b = Uint8Array.from(line.slice(1).match(/../g), (h) => parseInt(h, 16));
    if (b.length !== b[0] + 5) throw new Error(`Line ${n} has the wrong length`);
    if (b.reduce((s, x) => s + x, 0) & 255) throw new Error(`Line ${n} is damaged (checksum)`);
    const at = b[1] << 8 | b[2], data = b.subarray(4, 4 + b[0]);
    if (b[3] === 1) ended = true;
    else if (b[3] === 4 && data.length === 2) base = (data[0] << 8 | data[1]) * 65536;
    else if (b[3] === 2 && data.length === 2) base = (data[0] << 8 | data[1]) * 16;
    else if (b[3] === 0) {
      const from = base + at - START;
      if (from < 0 || from + data.length > MAX) throw new Error(`Line ${n} is outside Pluto's program memory`);
      data.forEach((v, i) => {
        const a = from + i, k = a - a % BLOCK_SIZE;
        if (!blocks.has(k)) blocks.set(k, new Uint8Array(BLOCK_SIZE).fill(255));
        blocks.get(k)[a % BLOCK_SIZE] = v;
      });
      end = Math.max(end, from + data.length);
    } else if (b[3] !== 3 && b[3] !== 5) throw new Error(`Line ${n} has an unknown type`);
  }
  if (!ended) throw new Error("The file is incomplete");
  const word = (a) => { const k = blocks.get(a - a % BLOCK_SIZE); return k ? new DataView(k.buffer).getUint32(a % BLOCK_SIZE, true) : 0; };
  if (word(0) !== 0x42464346 || word(0x1000) !== 0x432000d1) throw new Error("This is not firmware for a Teensy 4");
  if (word(0x50) !== 0x800000) throw new Error("This firmware is for another board, not a Teensy 4.1");
  return new Map([...blocks].sort((a, b) => a[0] - b[0]));
}

export function reports(blocks) { // what must be sent, in order; blank blocks are skipped, erasing already blanked them
  const out = [];
  for (const [a, data] of blocks) {
    if (a && data.every((v) => v === 255)) continue;
    const r = new Uint8Array(64 + BLOCK_SIZE);
    r.set([a & 255, a >> 8 & 255, a >> 16 & 255]);
    r.set(data, 64);
    out.push(r);
  }
  return out;
}

const wait = (ms) => new Promise((r) => setTimeout(r, ms));

export async function install(device, blocks, progress = () => {}, { pause = 15, timeout = 45000 } = {}) { // the caller sets device.gone if it is unplugged
  const list = reports(blocks);
  if (!device.opened) await device.open();
  try {
    for (let i = 0; i < list.length; i++) {
      const limit = Date.now() + timeout; // the chip refuses data while it erases or writes: often, and for seconds, in files above 370 KB
      for (;;) {
        try { await device.sendReport(0, list[i]); break; } catch (e) {
          if (device.gone || Date.now() > limit) throw new Error(`Pluto stopped answering at ${Math.round(100 * i / list.length)}%`, { cause: e });
          await wait(pause);
        }
      }
      progress((i + 1) / list.length);
    }
    const restart = new Uint8Array(64 + BLOCK_SIZE);
    restart.fill(255, 0, 3);
    for (let n = 0; n < 60; n++) {
      try { await device.sendReport(0, restart); return true; } catch { await wait(pause); } // it may leave before it answers
    }
    return false;
  } finally {
    try { await device.close(); } catch { /* already gone */ }
  }
}
