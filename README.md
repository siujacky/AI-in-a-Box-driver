# AI-in-a-Box Display Driver

Linux DRM panel driver for the **UCTronics 5" MIPI DSI touchscreen** on the
**Radxa Rock 5A** (RK3588S), targeting modern mainline kernels
(tested on Armbian 26.2.5, kernel 6.18.43-current-rockchip64).

> **Key fact:** despite what most documentation implies, this panel is an
> **ILITEK ILI9881C** controller at **720x1280 @ 66 MHz** — *not* a JD9365DA
> at 800x1280. The init sequence in this driver was recovered byte-for-byte
> by disassembling UCTronics' original vendor driver from their 5.10 BSP
> kernel. See [docs/DEBUGGING-NOTES.md](docs/DEBUGGING-NOTES.md) for the
> full story.

## Repository layout

```
panel-uctronics-lcd/    DKMS kernel module source
  panel-uctronics-lcd.c   the driver (ILI9881C init, 720x1280)
  dkms.conf               DKMS packaging
  Makefile                kbuild one-liner
overlays/
  rock5a-uctronics-lcd.dtbo   device-tree overlay (panel + backlight + touch)
  rock5a-uctronics-lcd.dts    decompiled source of the same overlay
  aibox-audio.dts             speaker + mic overlay (mainline drivers only)
userspace/              buttons, screen power manager, fan, services
install.sh              one-shot installer (run on the Rock 5A as root)
docs/DEBUGGING-NOTES.md how the real panel identity was recovered
docs/HARDWARE-MAP.md    buttons, audio, fan pinout and design notes
```

## Audio (speaker + mic)

`overlays/aibox-audio.dts` brings up the box's speaker and microphone with
**stock mainline drivers** (max98357a + dmic-codec + simple-audio-card) on
I2S1 — no custom kernel code. Compile and enable:

```bash
dtc -@ -I dts -O dtb -o /boot/overlay-user/aibox-audio.dtbo overlays/aibox-audio.dts
# then add aibox-audio to user_overlays= in /boot/armbianEnv.txt and reboot
```

ALSA card `uctronics-codec` (card 0): capture = `hw:0,0`, playback = `hw:0,1`.

```bash
aplay  -D plughw:0,1 sound.wav                          # speaker
arecord -D plughw:0,0 -f S16_LE -r 48000 -c 2 rec.wav   # mic
```

## Quick install (on the Rock 5A, as root)

```bash
git clone https://github.com/siujacky/AI-in-a-Box-driver.git
cd AI-in-a-Box-driver
./install.sh
reboot
```

## Manual install

1. **Driver (DKMS):**
   ```bash
   apt-get install -y dkms linux-headers-current-rockchip64
   mkdir -p /usr/src/panel-uctronics-lcd-1.0
   cp panel-uctronics-lcd/* /usr/src/panel-uctronics-lcd-1.0/
   dkms add panel-uctronics-lcd/1.0
   dkms build panel-uctronics-lcd/1.0
   dkms install panel-uctronics-lcd/1.0
   ```

2. **Device-tree overlay:**
   ```bash
   mkdir -p /boot/overlay-user
   cp overlays/rock5a-uctronics-lcd.dtbo /boot/overlay-user/
   ```
   In `/boot/armbianEnv.txt` add:
   ```
   user_overlays=rock5a-uctronics-lcd
   ```

3. **Optional — rotate console 90° clockwise (landscape use):**
   append `fbcon=rotate:1` to the `extraargs=` line in `/boot/armbianEnv.txt`.

4. `reboot`

## Verifying

After boot, `dmesg | grep readback` should print:

```
panel-uctronics-lcd fde20000.dsi.0: readback: ID=00 00 00 (ret 1/1/1) PM=0x9c (ret 1) SM=0x80 (ret 1)
```

`PM=0x9c` is the panel's power-mode register confirming: booster on,
sleep-out, normal mode, display on. The console appears on the LCD at
720x1280.

## Hardware notes

| Item | Value |
|---|---|
| Panel controller | ILITEK ILI9881C |
| Resolution / timing | 720x1280, 66 MHz pixel clock, 59.94 Hz |
| DSI | 4 lanes, RGB888, video burst mode, no EoT packet |
| Reset GPIO | GPIO3_C1 (pin 17), must be **high** during operation |
| Backlight | PWM10 via pwm-backlight, enable on GPIO3_D2 |
| Touch | Goodix GT911 on i2c5 addr 0x14 (see known issues) |

## Known issues

- **Touch (GT911)** does not respond on I2C — appears to be a hardware-level
  issue on the tested unit, not addressed by this driver. Note the vendor
  touch config claims 800x1280 while the panel is 720x1280, so coordinate
  scaling will be needed if touch is revived.
- The gamma table in the init sequence is written to ILI9881C page 0
  (a quirk inherited from the vendor driver, which the panel's OTP tolerates);
  kept byte-identical to the vendor sequence on purpose.

## License

The kernel module is GPL-2.0+ (see SPDX header in the source).
