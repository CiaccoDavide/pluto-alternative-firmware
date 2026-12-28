#!/usr/bin/env python3
"""Receive two matching dumps from the eeprom-backup firmware and save them.
Usage: receive.py PORT OUTDIR   (listens only; never writes to the port)"""
import os, pathlib, select, sys, termios, time, zlib

EXPECTED = {"eeprom": 4284, "raw": 0x3F000}

def lines(port, timeout):
    fd = os.open(port, os.O_RDONLY | os.O_NOCTTY | os.O_NONBLOCK)
    try:
        a = termios.tcgetattr(fd)
        a[0] = a[1] = a[3] = 0
        a[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
        a[4] = a[5] = termios.B115200  # never 134: that reboots a Teensy to its bootloader
        termios.tcsetattr(fd, termios.TCSANOW, a)
        end, buf = time.time() + timeout, b""
        while time.time() < end:
            if not select.select([fd], [], [], 0.2)[0]:
                continue
            try:
                buf += os.read(fd, 65536)
            except BlockingIOError:
                continue
            *done, buf = buf.split(b"\n")
            for l in done:
                yield l.decode("ascii", "replace").strip()
    finally:
        os.close(fd)

def main():
    port, out = sys.argv[1], pathlib.Path(sys.argv[2])
    good, name, data = {k: [] for k in EXPECTED}, None, []
    for l in lines(port, 45):
        if l.startswith("BEGIN "):
            name, data = l.split()[1], []
        elif l.startswith("END ") and name:
            _, n, crc = l.split()
            try:
                b = bytes.fromhex("".join(data))
            except ValueError:
                b = b""
            if n == name and len(b) == EXPECTED.get(n) and zlib.crc32(b) == int(crc, 16):
                good[n].append(b)
            else:
                print(f"discarded a damaged {n} dump")
            name = None
            if all(len(v) >= 2 for v in good.values()):
                break
        elif name:
            data.append(l)
    for n, v in good.items():
        if len(v) < 2:
            sys.exit(f"FAILED: only {len(v)} valid {n} dump(s), need 2")
        if v[0] != v[1]:
            sys.exit(f"FAILED: two {n} dumps differ")
    out.mkdir(parents=True, exist_ok=False)
    for n, v in good.items():
        (out / f"{n}.bin").write_bytes(v[0])
        print(f"saved {out / (n + '.bin')}: {len(v[0])} bytes, {sum(x != 255 for x in v[0])} not 0xFF")

main()
