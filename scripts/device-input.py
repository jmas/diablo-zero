#!/usr/bin/env python3
# Sends keys and mouse moves to the device, as if a real keyboard and mouse
# were plugged in. Run ON the device, as root (it needs /dev/uinput).
#
#   python3 device-input.py <<'EOF'
#   key enter 1
#   sleep 0.2
#   key enter 0
#   move 40 0
#   click left
#   EOF
#
# `key` takes a KEY_ name from linux/input-event-codes.h and 1 (down) or 0.
import fcntl
import os
import struct
import sys
import time

UI_DEV_CREATE = 0x5501
UI_DEV_DESTROY = 0x5502
UI_SET_EVBIT = 0x40045564
UI_SET_KEYBIT = 0x40045565
UI_SET_RELBIT = 0x40045566

EV_SYN, EV_KEY, EV_REL = 0, 1, 2

KEYS = {
    "esc": 1, "1": 2, "2": 3, "3": 4, "4": 5, "5": 6, "6": 7, "7": 8,
    "8": 9, "9": 10, "0": 11, "minus": 12, "equal": 13, "backspace": 14,
    "tab": 15, "q": 16, "w": 17, "e": 18, "r": 19, "t": 20, "y": 21,
    "u": 22, "i": 23, "o": 24, "p": 25, "leftbrace": 26, "rightbrace": 27,
    "enter": 28, "leftctrl": 29, "a": 30, "s": 31, "d": 32, "f": 33,
    "g": 34, "h": 35, "j": 36, "k": 37, "l": 38, "semicolon": 39,
    "apostrophe": 40, "grave": 41, "leftshift": 42, "backslash": 43,
    "z": 44, "x": 45, "c": 46, "v": 47, "b": 48, "n": 49, "m": 50,
    "comma": 51, "dot": 52, "slash": 53, "rightshift": 54, "leftalt": 56,
    "space": 57, "capslock": 58, "f1": 59, "f2": 60, "f3": 61, "f4": 62,
    "f5": 63, "f6": 64, "f7": 65, "f8": 66, "f9": 67, "f10": 68,
    "f11": 87, "f12": 88, "up": 103, "left": 105, "right": 106,
    "down": 108, "home": 102, "insert": 110, "delete": 111,
}
BUTTONS = {"left": 0x110, "right": 0x111, "middle": 0x112}
REL = {"x": 0, "y": 1, "wheel": 8}


def open_device():
    fd = os.open("/dev/uinput", os.O_WRONLY | os.O_NONBLOCK)
    fcntl.ioctl(fd, UI_SET_EVBIT, EV_KEY)
    fcntl.ioctl(fd, UI_SET_EVBIT, EV_REL)
    fcntl.ioctl(fd, UI_SET_EVBIT, EV_SYN)
    for code in list(KEYS.values()) + list(BUTTONS.values()):
        fcntl.ioctl(fd, UI_SET_KEYBIT, code)
    for code in REL.values():
        fcntl.ioctl(fd, UI_SET_RELBIT, code)

    # struct uinput_user_dev, the older interface: name, id, ff, four abs arrays.
    name = b"gh0st test keys"
    dev = struct.pack("80sHHHHI", name, 1, 1, 1, 1, 0)
    dev += b"\x00" * (64 * 4 * 4)
    os.write(fd, dev)
    fcntl.ioctl(fd, UI_DEV_CREATE)
    time.sleep(0.3)
    return fd


def emit(fd, kind, code, value):
    os.write(fd, struct.pack("qqHHi", 0, 0, kind, code, value))
    os.write(fd, struct.pack("qqHHi", 0, 0, EV_SYN, 0, 0))


def main():
    fd = open_device()
    try:
        for line in sys.stdin:
            parts = line.split()
            if not parts or parts[0].startswith("#"):
                continue
            cmd = parts[0]
            if cmd == "sleep":
                time.sleep(float(parts[1]))
            elif cmd == "key":
                emit(fd, EV_KEY, KEYS[parts[1].lower()], int(parts[2]))
            elif cmd == "move":
                emit(fd, EV_REL, REL["x"], int(parts[1]))
                emit(fd, EV_REL, REL["y"], int(parts[2]))
            elif cmd == "wheel":
                emit(fd, EV_REL, REL["wheel"], int(parts[1]))
            elif cmd == "down":
                emit(fd, EV_KEY, BUTTONS[parts[1].lower()], 1)
            elif cmd == "up":
                emit(fd, EV_KEY, BUTTONS[parts[1].lower()], 0)
            elif cmd == "click":
                code = BUTTONS[parts[1].lower()]
                emit(fd, EV_KEY, code, 1)
                time.sleep(0.05)
                emit(fd, EV_KEY, code, 0)
            else:
                raise SystemExit(f"unknown command: {cmd}")
    finally:
        fcntl.ioctl(fd, UI_DEV_DESTROY)
        os.close(fd)


if __name__ == "__main__":
    main()
