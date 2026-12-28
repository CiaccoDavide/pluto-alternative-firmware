#!/usr/bin/env python3
"""Reboot a running Teensy into its bootloader (USB serial set to 134 baud). Usage: enter_bootloader.py PORT"""
import os, sys, termios, time
fd = os.open(sys.argv[1], os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
try:
    a = termios.tcgetattr(fd)
    a[4] = a[5] = termios.B134
    termios.tcsetattr(fd, termios.TCSANOW, a)
    time.sleep(0.3)
except OSError as e:
    print("port closed while rebooting:", e)  # expected if it reboots quickly
finally:
    try: os.close(fd)
    except OSError: pass
