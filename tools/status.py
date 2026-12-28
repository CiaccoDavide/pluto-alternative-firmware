#!/usr/bin/env python3
"""Print the custom firmware's status. Usage: status.py [repeats] [keys to send first, one per 0.4 s]"""
import glob, os, select, sys, termios, time
fd = os.open(glob.glob("/dev/cu.usbmodem*")[0], os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
a = termios.tcgetattr(fd); a[0] = a[1] = a[3] = 0; a[2] = termios.CS8 | termios.CREAD | termios.CLOCAL; a[4] = a[5] = termios.B115200
termios.tcsetattr(fd, termios.TCSANOW, a)
for k in (sys.argv[2] if len(sys.argv) > 2 else ""):
    os.write(fd, k.encode()); time.sleep(0.4)
for _ in range(int(sys.argv[1]) if len(sys.argv) > 1 else 1):
    os.write(fd, b"s"); end = time.time() + 1.5; out = b""
    while time.time() < end:
        if select.select([fd], [], [], 0.1)[0]: out += os.read(fd, 4096)
    print(out.decode(errors="replace"))
