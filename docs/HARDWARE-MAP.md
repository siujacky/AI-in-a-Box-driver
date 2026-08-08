# AI-in-a-Box hardware map (beyond the display)

Recovered from the original UCTronics Ubuntu 22.04 SD image
(`/home/ubuntu/speech_kit`, systemd units, and the vendor 5.10 device tree).

## Buttons (no kernel driver needed)

Four tactile buttons wired to GPIOs, **active-low**, readable via sysfs on
any kernel. Legacy sysfs numbers (bank base + offset, identical on 5.10 and
6.18 since both use bases 0/32/64/96/128):

| Button | sysfs GPIO | Bank/pin |
|---|---|---|
| ENTER | 139 | GPIO4_B3 |
| BACK  | 138 | GPIO4_B2 |
| UP    | 63  | GPIO1_D7 |
| DOWN  | 43  | GPIO1_B3 |

Reference implementation: [`userspace/buttons.py`](../userspace/buttons.py)
(vendor code: exports the GPIOs, polls at 100 Hz, press = value `0` held
≥ 0.1 s then released).

## Audio (speaker + mic) — needs a small port on mainline

The vendor kernel exposes an ALSA card `uctronics-codec`
(PulseAudio source `alsa_input.platform-uctronics-sound`), built from:

- **Sound card**: `rockchip,multicodecs-card` (BSP-only framework),
  i2s format, mclk-fs 256, CPU DAI = an I2S/TDM controller with
  `rockchip,clk-trcm=1`, 2ch playback + 2ch capture.
- **"Codec"**: `uctronics,uctronics-codec` — in reality a GPIO-managed
  class-D speaker amplifier + mic path, with:
  - `sdmode-gpios` = header GPIO bank pin 13 (amp shutdown/mode — same
    property the mainline `maxim,max98357a` driver uses)
  - `gainsel_1/2/3-gpios` = pins 3, 5, 2 (amp gain select)
- Mic: I2S capture on the same DAI (MEMS mic, no control bus).

### Mainline port plan

No register-level codec exists, so mainline needs only device tree:

1. `simple-audio-card` node tying the same I2S controller to
   `maxim,max98357a` (speaker, using the sdmode GPIO) for playback and
   `dmic-codec` (or a dummy codec) for capture.
2. Fix the gain-select GPIOs as `gpio-hog`s or set them once at boot.
3. Enable the I2S node in an overlay (same pins/pinctrl as vendor DT).

Vendor volume conventions live in
[`userspace/configure_devices.sh`](../userspace/configure_devices.sh)
(uctronics source at 100%, plus presets for several USB mics).

## Fan

PWM fan control was done in userspace:
[`userspace/fan/`](../userspace/fan) — `fan_control.py`, `pwm_fan.py`,
`fan_state_machine.py` (the vendor kernel deb also shipped an
`Image-pwm-fan-enabled` kernel variant).

## Screen rotation

Vendor ran the console 90° clockwise via
`rotate-screen.service` (`echo 1 > /sys/class/graphics/fbcon/rotate`).
On Armbian, `fbcon=rotate:1` in `extraargs=` of `/boot/armbianEnv.txt`
does the same earlier in boot.

## Boot application

`run-translation-startup.service` launched
`/home/ubuntu/speech_kit/ai_box/realtime_translation/run_on_aib.sh`
(the realtime translation demo) at boot. Copies preserved under
[`userspace/`](../userspace).

## Touch (known broken on tested unit)

Goodix GT911 on i2c5 addr 0x14 — unresponsive at the I2C level on the
tested unit (hardware issue). Vendor touch config declares 800x1280 while
the panel is 720x1280, so coordinate scaling is needed if revived.
