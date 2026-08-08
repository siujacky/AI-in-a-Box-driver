# How the real panel identity was recovered

This documents the debugging journey that led to this driver, so nobody has
to repeat it.

## Symptom

On mainline kernels (Armbian 6.18), the UCTronics 5" LCD showed only white
horizontal scan lines. Every published hint said the panel was a
**JD9365DA at 800x1280**, and an init sequence extracted from the vendor's
5.10 BSP kernel binary *appeared* to confirm that — 194 command pairs of
JD9365DA-style `E0`-page writes were found in the kernel image, alongside a
`drm_display_mode` of 800x1280 @ 70 MHz.

Weeks of tuning that configuration (timings, sync modes, inversion, reset
polarity, callback ordering) changed nothing, because...

## The init sequence belonged to a different panel

The vendor kernel has **several** panel drivers built in
(`CONFIG_DRM_PANEL_JADARD_JD9365DA_H3`, `CONFIG_DRM_PANEL_RADXA_DISPLAY_8HD`,
`CONFIG_DRM_PANEL_UCTRONICS_LCD`). Their data tables sit adjacent in the
image. The 194-pair JD9365DA table at file offset `0xfa3d88` belongs to the
**jadard** driver (`cz101b4001` panel), not to the UCTronics driver.

## Ground truth via System.map + disassembly

The old SD card carried `System.map-5.10.110-102-rockchip-g9e38c248f2d3`
with full symbols. With `file offset = vaddr - 0xffffffc010000000`:

- `uctronics_display_probe` → sets `dsi->mode_flags = 0x203`
  (VIDEO | BURST | EOT_PACKET-disable), 4 lanes, RGB888
- `uctronics_display_desc` → **720x1280**, clock **66000 kHz**,
  h: 720/760/780/835, v: 1280/1295/1303/1318 (59.94 Hz)
- the `enable()` function (5.6 KB of straight-line code) performs
  **200 hardcoded `mipi_dsi_dcs_write` calls** — an **ILITEK ILI9881C**
  init: page switches via `FF 98 81 <page>` across pages 3, 4, 1, 0,
  ending with TE-on (`35 00`), MADCTL (`36 03`), SLPOUT, DISPON.

The full sequence was recovered by emulating the disassembly
(every immediate byte accounted for) and is reproduced verbatim in
`panel-uctronics-lcd.c`.

## Portability notes for mainline

The vendor driver sent its init from `enable()`, which worked on the 5.10
BSP's callback ordering. On mainline with the `dw-mipi-dsi2` host (RK3588),
the host switches to video mode *before* `enable()` runs, so this driver:

- sends everything in `prepare()`,
- sets `panel.prepare_prev_first = true` so the host's `pre_enable`
  (which powers the DSI link up in command mode) runs first,
- keeps the reset GPIO **high** during operation (the vendor driver drives
  it high in prepare and never lowers it; the DT flag is ACTIVE_HIGH so
  logical == physical),
- performs a DCS read-back after init (`RDDPM`, expect `0x9C`) as a
  built-in health check visible in `dmesg`.

## Faithful quirks

Two oddities of the vendor sequence are preserved deliberately:

1. The gamma tables (`A0..B3`, `C0..D3`) are written after switching to
   page 0 instead of page 1 (vendor copy-paste bug; the panel's OTP gamma
   applies instead).
2. `SLPOUT`/`DISPON`/`RAMWR` appear inline in the command list *and* are
   sent again as proper DCS calls afterwards — harmless duplication kept
   to remain byte-identical to what the working vendor system transmitted.
