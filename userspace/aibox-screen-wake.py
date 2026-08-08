#!/usr/bin/env python3
"""Wake the blanked console when any AI-in-a-Box front button is pressed.

The console blanks after `consoleblank=180` (3 min) of inactivity; the box
has no keyboard, so this daemon polls the four front-panel buttons via
sysfs GPIO and unblanks the console (TIOCLINUX/TIOCL_UNBLANKSCREEN) on any
press. Presses are logged, which also serves as a button hardware test:
  journalctl -u aibox-screen-wake -f
"""
import fcntl
import os
import struct
import time

BUTTONS = {139: "ENTER", 63: "UP", 43: "DOWN", 138: "BACK"}
TIOCLINUX = 0x541C
TIOCL_UNBLANKSCREEN = 4


def export_gpios():
    for gpio in BUTTONS:
        if not os.path.exists(f"/sys/class/gpio/gpio{gpio}"):
            with open("/sys/class/gpio/export", "w") as f:
                f.write(str(gpio))
    time.sleep(0.2)


def read_value(gpio):
    with open(f"/sys/class/gpio/gpio{gpio}/value") as f:
        return f.read().strip()


def unblank():
    with open("/dev/tty1", "rb+", buffering=0) as tty:
        fcntl.ioctl(tty, TIOCLINUX, struct.pack("B", TIOCL_UNBLANKSCREEN))


def main():
    export_gpios()
    last = {g: "1" for g in BUTTONS}
    print("aibox-screen-wake: watching buttons", flush=True)
    while True:
        for gpio, name in BUTTONS.items():
            try:
                val = read_value(gpio)
            except OSError:
                continue
            if val == "0" and last[gpio] == "1":
                print(f"button {name} pressed -> unblank", flush=True)
                try:
                    unblank()
                except OSError as exc:
                    print(f"unblank failed: {exc}", flush=True)
            last[gpio] = val
        time.sleep(0.05)


if __name__ == "__main__":
    main()
