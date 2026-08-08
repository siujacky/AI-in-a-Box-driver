#!/usr/bin/env python3
"""Screen power manager for AI-in-a-Box.

Truly powers the display off (panel + backlight, via fb blank POWERDOWN)
after IDLE_SECONDS without a front-button press, and powers it back on
when any button is pressed. The kernel's consoleblank only soft-blanks
(black pixels, backlight still lit); writing 4 to /sys/class/graphics/
fb0/blank runs the full DRM disable path instead, which shuts the panel
down and cuts the backlight.

Press log doubles as a button hardware test:
  journalctl -u aibox-screen-wake -f
"""
import fcntl
import os
import struct
import time

BUTTONS = {139: "ENTER", 63: "UP", 43: "DOWN", 138: "BACK"}
IDLE_SECONDS = 180
FB_BLANK = "/sys/class/graphics/fb0/blank"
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


def set_fb_blank(level):
    with open(FB_BLANK, "w") as f:
        f.write(str(level))


def unblank_vt():
    with open("/dev/tty1", "rb+", buffering=0) as tty:
        fcntl.ioctl(tty, TIOCLINUX, struct.pack("B", TIOCL_UNBLANKSCREEN))


def screen_on():
    try:
        set_fb_blank(0)
    except OSError as exc:
        print(f"fb unblank failed: {exc}", flush=True)
    try:
        unblank_vt()
    except OSError:
        pass


def screen_off():
    try:
        set_fb_blank(4)  # FB_BLANK_POWERDOWN: panel off + backlight off
    except OSError as exc:
        print(f"fb powerdown failed: {exc}", flush=True)


def main():
    export_gpios()
    last = {g: "1" for g in BUTTONS}
    last_activity = time.time()
    display_on = True
    print(f"aibox-screen-wake: power off after {IDLE_SECONDS}s idle", flush=True)
    while True:
        pressed = False
        for gpio, name in BUTTONS.items():
            try:
                val = read_value(gpio)
            except OSError:
                continue
            if val == "0" and last[gpio] == "1":
                print(f"button {name} pressed", flush=True)
                pressed = True
            last[gpio] = val

        now = time.time()
        if pressed:
            last_activity = now
            if not display_on:
                print("waking display", flush=True)
                screen_on()
                display_on = True
        elif display_on and now - last_activity > IDLE_SECONDS:
            print("idle timeout -> display off (panel + backlight)", flush=True)
            screen_off()
            display_on = False

        time.sleep(0.05)


if __name__ == "__main__":
    main()
