# Lessons learned — AI-in-a-Box bring-up on mainline Linux

Written at the end of the 2026-08 debugging effort that took this box from
"white lines on the screen" to fully working display, buttons, speaker and
mic on Armbian 6.18. Read this before touching the hardware support again.

## The big lesson: verify the chip, not the folklore

Weeks were lost because everyone (docs, prior analysis, file names) said the
panel was a **JD9365DA at 800x1280**. A plausible-looking JD9365DA init
table was even found inside the vendor kernel binary — but it belonged to a
*different* panel driver compiled into the same kernel. The panel is
actually an **ILITEK ILI9881C at 720x1280**.

**Rule:** identify hardware from the *driver code path* (System.map symbols
→ disassemble the actual probe/enable functions), never from data patterns
that merely sit near each other in a binary, and never from product-page
folklore. Adjacent data lies; executed code does not.

## Techniques that paid off (reuse these)

1. **System.map + vmlinuz = full source recovery.** File offset =
   vaddr − 0xffffffc010000000 (arm64, this kernel). The "compressed"
   `vmlinuz-*` on the old SD was actually an uncompressed Image. We
   recovered the entire 200-command init sequence, display mode, DSI flags
   (0x203) and GPIO semantics by disassembling/emulating `uctronics_*` and
   `uc_codec_*` functions. Zero guessed bytes.
2. **DCS read-back as a health check.** Reading RDDPM (0x0A) after init —
   0x9C means booster on / sleep-out / display-on. One dmesg line separates
   "panel ignores us" from "panel initialized, video path broken". Keep it
   in the driver.
3. **Flat-field test patterns.** Solid gray reveals what photos hide
   (haze, mura); a 1-px checkerboard provokes crosstalk; white/black
   isolate saturation. Content-level bugs disappear on flat fields.
4. **Change one physical variable per reboot.** The haze was isolated by
   sweeping only the lane rate: 440 (fractional PLL) → 432 (integer)
   → 480 (integer, vendor value). Reduced, reduced, gone.

## Mainline-vs-BSP traps (RK3588 specific)

- **Callback ordering:** vendor 5.10 drivers send panel init from
  `enable()`; on mainline the DSI2 host is already in video mode by then.
  Init belongs in `prepare()` with `panel.prepare_prev_first = true`.
- **Lane rate is coupled to pixel clock** on mainline
  (`dw-mipi-dsi2-rockchip`: lane_kbps = clock×bpp/lanes ×10/9 for burst).
  The BSP's `rockchip,lane-rate` DT property is ignored. Pick a pixel
  clock whose resulting lane rate is an **integer multiple of 24 MHz**;
  fractional PLL settings show as faint haze lines at mid-gray.
  72 MHz → 480 Mbps (vendor value) is the sweet spot here.
- **Reset polarity:** the DT flag said ACTIVE_HIGH and the vendor driver
  treats logical==physical: the pin must **end high** for operation.
  A driver that "asserts then deasserts" by mainline convention holds this
  panel in reset forever.
- **Multi-codec simple-audio-card links expose playback only** when mixing
  a playback-only amp with a capture-only dmic. Use two dai-links on the
  same CPU DAI, one per direction.
- **/tmp on Armbian is tmpfs** — every reboot destroys extraction
  artifacts. Copy recovered data off-box immediately (this repo exists
  partly because of that lesson).

## Process lessons

- A "did the fix work?" report of *"still the same"* hides distinct states.
  The screen went white-lines → white-with-black-lines → boot-log-visible;
  asking *what exactly* changed after each step mattered.
- Fine-grained GitHub PATs: repo-owner `admin:true` in the API does NOT
  mean the token can push — it needs **Contents: Read and write**, and must
  be sent as the *password* (`https://oauth2:TOKEN@github.com/...`).
- Counting artifacts in binaries: the "196 command" miscount came from
  including alignment padding. Find the structural terminator, don't
  pattern-match to a boundary.

## What's left for the next AI

In rough priority order:

1. **Touch (GT911)** — dead at the I2C level on this unit (no response at
   addr 0x14 on i2c5). Suspect hardware: FPC cable seating, TP power rail
   (vcc_tp, GPIO0_D5 active-low), or a dead controller. If revived:
   the vendor config claims 800x1280 but the panel is 720x1280 — touch
   coordinates need rescaling (or the GT911 config block reflashing).
2. **Speaker volume control** — the amp's three gain-select pins are
   currently gpio-hogged low (= vendor boot default). Options: an ALSA
   softvol plugin on top, or drop the hogs and expose the pins to
   userspace, or a tiny codec driver replicating the vendor's
   `snd_volctl_uc_codec_*` control. The vendor volume logic lives at
   `snd_volctl_uc_codec_put` (0xbda344 in the old vmlinuz) if fidelity
   matters.
3. **Boot pop** — reduced by `sdmode-delay = <5>` in the audio overlay;
   whatever remains happens before Linux owns the pin (u-boot window).
   A full fix is hardware (mute circuit) or a u-boot patch driving
   GPIO1_B5 low early.
4. **Vendor application** — the old SD's `/home/ubuntu/speech_kit`
   (realtime translation demo: whisper + NLLB + the buttons/LCD UI) was
   never ported. `userspace/run_on_aib.sh` and the services show how it
   launched. Python deps will need rebuilding for the new OS.
5. **Fan** — vendor controlled it in userspace (`userspace/fan/`); nothing
   is deployed on the new system yet. Check whether mainline's PWM-fan DT
   binding can replace the scripts entirely.
6. **Gamma** — the vendor driver's gamma tables never reached the panel
   (written to the wrong ILI9881C page — a vendor bug we reproduce
   deliberately). Colors run on panel OTP gamma. If tone tuning is ever
   needed, write the A0–D3 values on **page 1**, then compare.

## Where things are

- The old UCTronics SD card is the primary archaeological source — image
  it before it dies. Key files: `boot/vmlinuz-5.10.110-102-*` +
  `boot/System.map-5.10.110-102-*` (driver recovery),
  `usr/lib/linux-image-*/rockchip/rk3588s-rock-5a.dtb` (hardware wiring),
  `/home/ubuntu/speech_kit` (application).
- Deployed on the box: DKMS module `panel-uctronics-lcd/1.0`, overlays in
  `/boot/overlay-user/`, `aibox-screen-wake.service`, blanking + rotation
  in `/boot/armbianEnv.txt`.
- Everything reproducible from this repo: `install.sh` + `overlays/` +
  `userspace/`.
