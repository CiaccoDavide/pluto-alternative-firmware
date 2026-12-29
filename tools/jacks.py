#!/usr/bin/env python3
"""Sends commands to tools/jack-probe and prints the answers.  Usage: python3 tools/jacks.py m | q135d | ..."""
import glob, os, select, sys, termios, time
fd = os.open(glob.glob("/dev/cu.usbmodem*")[0], os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
a = termios.tcgetattr(fd); a[0] = a[1] = a[3] = 0; a[2] = termios.CS8 | termios.CREAD | termios.CLOCAL; a[4] = a[5] = termios.B115200
termios.tcsetattr(fd, termios.TCSANOW, a)
for key in sys.argv[1]:
    os.write(fd, key.encode()); end = time.time() + 5; text = b""; lines = 2 if key in "q123456" else 1
    while time.time() < end and text.count(b"\n") < lines:
        if select.select([fd], [], [], 0.1)[0]: text += os.read(fd, 4096)
    print(text.decode(errors="replace").strip() or f"no answer to {key}")
