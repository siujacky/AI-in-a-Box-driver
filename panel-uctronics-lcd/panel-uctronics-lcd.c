// SPDX-License-Identifier: GPL-2.0+
/*
 * UCTronics 5" 720x1280 MIPI DSI panel (ILITEK ILI9881C controller)
 *
 * Init sequence and display mode recovered by disassembling the vendor's
 * built-in driver in kernel 5.10.110-102-rockchip (uctronics_display_*
 * symbols, enable() at 0xffffffc0106df990): 200 DCS writes across ILI9881C
 * pages 3/4/1/0, mode 720x1280@59.94 (66 MHz), flags 0x203, 4 lanes RGB888.
 */

#include <drm/drm_mipi_dsi.h>
#include <drm/drm_modes.h>
#include <drm/drm_panel.h>
#include <drm/drm_print.h>

#include <linux/gpio/consumer.h>
#include <linux/delay.h>
#include <linux/media-bus-format.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/of_device.h>
#include <linux/regulator/consumer.h>

struct uctronics_instr {
	u8 len;
	u8 buf[4];
};

#define UC_PAGE(p)		{ .len = 4, .buf = { 0xFF, 0x98, 0x81, (p) } }
#define UC_CMD(reg, val)	{ .len = 2, .buf = { (reg), (val) } }
#define UC_CMD2(reg, a, b)	{ .len = 3, .buf = { (reg), (a), (b) } }
#define UC_DCS(cmd)		{ .len = 1, .buf = { (cmd) } }

struct uctronics_panel {
	struct drm_panel panel;
	struct mipi_dsi_device *dsi;
	struct regulator *vdd;
	struct regulator *vccio;
	struct gpio_desc *reset;
};

static inline struct uctronics_panel *panel_to_uctronics(struct drm_panel *p)
{
	return container_of(p, struct uctronics_panel, panel);
}

/* Byte-exact replica of the vendor enable() DCS traffic (200 writes). */
static const struct uctronics_instr uctronics_init[] = {
	UC_PAGE(0x03),
	UC_CMD(0x01, 0x00), UC_CMD(0x02, 0x00), UC_CMD(0x03, 0x73),
	UC_CMD(0x04, 0x00), UC_CMD(0x05, 0x00), UC_CMD(0x06, 0x0A),
	UC_CMD(0x07, 0x00), UC_CMD(0x08, 0x00), UC_CMD(0x09, 0x01),
	UC_CMD(0x0A, 0x00), UC_CMD(0x0B, 0x00), UC_CMD(0x0C, 0x01),
	UC_CMD(0x0D, 0x00), UC_CMD(0x0E, 0x00), UC_CMD(0x0F, 0x1D),
	UC_CMD(0x10, 0x1D), UC_CMD(0x11, 0x00), UC_CMD(0x12, 0x00),
	UC_CMD(0x13, 0x00), UC_CMD(0x14, 0x00), UC_CMD(0x15, 0x00),
	UC_CMD(0x16, 0x00), UC_CMD(0x17, 0x00), UC_CMD(0x18, 0x00),
	UC_CMD(0x19, 0x00), UC_CMD(0x1A, 0x00), UC_CMD(0x1B, 0x00),
	UC_CMD(0x1C, 0x00), UC_CMD(0x1D, 0x00), UC_CMD(0x1E, 0x40),
	UC_CMD(0x1F, 0x80), UC_CMD(0x20, 0x06), UC_CMD(0x21, 0x02),
	UC_CMD(0x22, 0x00), UC_CMD(0x23, 0x00), UC_CMD(0x24, 0x00),
	UC_CMD(0x25, 0x00), UC_CMD(0x26, 0x00), UC_CMD(0x27, 0x00),
	UC_CMD(0x28, 0x33), UC_CMD(0x29, 0x03), UC_CMD(0x2A, 0x00),
	UC_CMD(0x2B, 0x00), UC_CMD(0x2C, 0x00), UC_CMD(0x2D, 0x00),
	UC_CMD(0x2E, 0x00), UC_CMD(0x2F, 0x00), UC_CMD(0x30, 0x00),
	UC_CMD(0x31, 0x00), UC_CMD(0x32, 0x00), UC_CMD(0x33, 0x00),
	UC_CMD(0x34, 0x04), UC_CMD(0x35, 0x00), UC_CMD(0x36, 0x00),
	UC_CMD(0x37, 0x00), UC_CMD(0x38, 0x3C), UC_CMD(0x39, 0x35),
	UC_CMD(0x3A, 0x01), UC_CMD(0x3B, 0x40), UC_CMD(0x3C, 0x00),
	UC_CMD(0x3D, 0x01), UC_CMD(0x3E, 0x00), UC_CMD(0x3F, 0x00),
	UC_CMD(0x40, 0x00), UC_CMD(0x41, 0x88), UC_CMD(0x42, 0x00),
	UC_CMD(0x43, 0x00), UC_CMD(0x44, 0x1F),
	UC_CMD(0x50, 0x01), UC_CMD(0x51, 0x23), UC_CMD(0x52, 0x45),
	UC_CMD(0x53, 0x67), UC_CMD(0x54, 0x89), UC_CMD(0x55, 0xAB),
	UC_CMD(0x56, 0x01), UC_CMD(0x57, 0x23), UC_CMD(0x58, 0x45),
	UC_CMD(0x59, 0x67), UC_CMD(0x5A, 0x89), UC_CMD(0x5B, 0xAB),
	UC_CMD(0x5C, 0xCD), UC_CMD(0x5D, 0xEF), UC_CMD(0x5E, 0x11),
	UC_CMD(0x5F, 0x01), UC_CMD(0x60, 0x00), UC_CMD(0x61, 0x15),
	UC_CMD(0x62, 0x14), UC_CMD(0x63, 0x0E), UC_CMD(0x64, 0x0F),
	UC_CMD(0x65, 0x0C), UC_CMD(0x66, 0x0D), UC_CMD(0x67, 0x06),
	UC_CMD(0x68, 0x02), UC_CMD(0x69, 0x07), UC_CMD(0x6A, 0x02),
	UC_CMD(0x6B, 0x02), UC_CMD(0x6C, 0x02), UC_CMD(0x6D, 0x02),
	UC_CMD(0x6E, 0x02), UC_CMD(0x6F, 0x02), UC_CMD(0x70, 0x02),
	UC_CMD(0x71, 0x02), UC_CMD(0x72, 0x02), UC_CMD(0x73, 0x02),
	UC_CMD(0x74, 0x02), UC_CMD(0x75, 0x01), UC_CMD(0x76, 0x00),
	UC_CMD(0x77, 0x14), UC_CMD(0x78, 0x15), UC_CMD(0x79, 0x0E),
	UC_CMD(0x7A, 0x0F), UC_CMD(0x7B, 0x0C), UC_CMD(0x7C, 0x0D),
	UC_CMD(0x7D, 0x06), UC_CMD(0x7E, 0x02), UC_CMD(0x7F, 0x07),
	UC_CMD(0x80, 0x02), UC_CMD(0x81, 0x02), UC_CMD(0x82, 0x02),
	UC_CMD(0x83, 0x02), UC_CMD(0x84, 0x02), UC_CMD(0x85, 0x02),
	UC_CMD(0x86, 0x02), UC_CMD(0x87, 0x02), UC_CMD(0x88, 0x02),
	UC_CMD(0x89, 0x02), UC_CMD(0x8A, 0x02),
	UC_PAGE(0x04),
	UC_CMD(0x00, 0x80), UC_CMD(0x70, 0x00), UC_CMD(0x71, 0x00),
	UC_CMD(0x82, 0x0F), UC_CMD(0x84, 0x0F), UC_CMD(0x85, 0x0D),
	UC_CMD(0x32, 0xAC), UC_CMD(0x8C, 0x80), UC_CMD(0x3C, 0xF5),
	UC_CMD(0xB5, 0x07), UC_CMD(0x31, 0x45), UC_CMD(0x3A, 0x24),
	UC_CMD(0x88, 0x33),
	UC_PAGE(0x01),
	UC_CMD(0x22, 0x09), UC_CMD(0x31, 0x00), UC_CMD(0x53, 0x95),
	UC_CMD(0x55, 0xAC), UC_CMD(0x50, 0x81), UC_CMD(0x51, 0x85),
	UC_CMD(0x62, 0x0D),
	UC_PAGE(0x00),
	UC_CMD(0x53, 0x2C), UC_CMD(0x54, 0x2C), UC_CMD2(0x51, 0x00, 0x00),
	/* Vendor quirk kept as-is: gamma block sent after the page-0 switch */
	UC_CMD(0xA0, 0x00), UC_CMD(0xA1, 0x1A), UC_CMD(0xA2, 0x28),
	UC_CMD(0xA3, 0x13), UC_CMD(0xA4, 0x16), UC_CMD(0xA5, 0x29),
	UC_CMD(0xA6, 0x1D), UC_CMD(0xA7, 0x1E), UC_CMD(0xA8, 0x84),
	UC_CMD(0xA9, 0x1C), UC_CMD(0xAA, 0x28), UC_CMD(0xAB, 0x75),
	UC_CMD(0xAC, 0x1A), UC_CMD(0xAD, 0x19), UC_CMD(0xAE, 0x4D),
	UC_CMD(0xAF, 0x22), UC_CMD(0xB0, 0x28), UC_CMD(0xB1, 0x54),
	UC_CMD(0xB2, 0x66), UC_CMD(0xB3, 0x39),
	UC_CMD(0xC0, 0x00), UC_CMD(0xC1, 0x1A), UC_CMD(0xC2, 0x28),
	UC_CMD(0xC3, 0x13), UC_CMD(0xC4, 0x16), UC_CMD(0xC5, 0x29),
	UC_CMD(0xC6, 0x1D), UC_CMD(0xC7, 0x1E), UC_CMD(0xC8, 0x84),
	UC_CMD(0xC9, 0x1C), UC_CMD(0xCA, 0x28), UC_CMD(0xCB, 0x75),
	UC_CMD(0xCC, 0x1A), UC_CMD(0xCD, 0x19), UC_CMD(0xCE, 0x4D),
	UC_CMD(0xCF, 0x22), UC_CMD(0xD0, 0x28), UC_CMD(0xD1, 0x54),
	UC_CMD(0xD2, 0x66), UC_CMD(0xD3, 0x39),
	UC_PAGE(0x00),
	UC_CMD(0x35, 0x00),	/* TE on */
	UC_CMD(0x36, 0x03),	/* MADCTL */
	UC_DCS(0x11),		/* SLPOUT */
	UC_DCS(0x29),		/* DISPON */
	UC_DCS(0x2C),		/* RAMWR kick */
};

/*
 * All DSI traffic lives in prepare(): with panel.prepare_prev_first set,
 * the DSI2 host is powered and in command mode here, before the video
 * stream starts.
 */
static int uctronics_prepare(struct drm_panel *panel)
{
	struct device *dev = panel->dev;
	struct uctronics_panel *p = panel_to_uctronics(panel);
	struct mipi_dsi_device *dsi = p->dsi;
	unsigned int i;
	int err;

	if (!IS_ERR_OR_NULL(p->vccio))
		(void)regulator_enable(p->vccio);

	if (!IS_ERR_OR_NULL(p->vdd))
		(void)regulator_enable(p->vdd);

	/*
	 * DT flag is ACTIVE_HIGH, so logical == physical level. The vendor
	 * driver drives the pin HIGH for operation and never lowers it;
	 * pulse low first so a warm reboot still generates a reset edge.
	 */
	gpiod_set_value(p->reset, 1);
	msleep(5);
	gpiod_set_value(p->reset, 0);
	msleep(10);
	gpiod_set_value(p->reset, 1);
	msleep(130);

	for (i = 0; i < ARRAY_SIZE(uctronics_init); i++) {
		err = mipi_dsi_dcs_write_buffer(dsi, uctronics_init[i].buf,
						uctronics_init[i].len);
		if (err < 0)
			dev_warn(dev, "cmd 0x%02x failed: %d\n",
				 uctronics_init[i].buf[0], err);
	}

	msleep(120);

	err = mipi_dsi_dcs_exit_sleep_mode(dsi);
	if (err < 0)
		dev_err(dev, "exit sleep failed: %d\n", err);

	err = mipi_dsi_dcs_set_display_on(dsi);
	if (err < 0)
		dev_err(dev, "display on failed: %d\n", err);
	msleep(20);

	/* Diagnostic read-back: proves the panel responds on the bus */
	{
		u8 id[3] = {}, pm = 0, sm = 0;
		int r1, r2, r3, r4, r5;

		r1 = mipi_dsi_dcs_read(dsi, 0xDA, &id[0], 1);
		r2 = mipi_dsi_dcs_read(dsi, 0xDB, &id[1], 1);
		r3 = mipi_dsi_dcs_read(dsi, 0xDC, &id[2], 1);
		r4 = mipi_dsi_dcs_read(dsi, 0x0A, &pm, 1);   /* RDDPM */
		r5 = mipi_dsi_dcs_read(dsi, 0x0E, &sm, 1);   /* RDDSM */
		dev_info(dev,
			 "readback: ID=%02x %02x %02x (ret %d/%d/%d) PM=0x%02x (ret %d) SM=0x%02x (ret %d)\n",
			 id[0], id[1], id[2], r1, r2, r3, pm, r4, sm, r5);
	}

	return 0;
}

static int uctronics_enable(struct drm_panel *panel)
{
	return 0;
}

static int uctronics_disable(struct drm_panel *panel)
{
	struct uctronics_panel *p = panel_to_uctronics(panel);

	mipi_dsi_dcs_set_display_off(p->dsi);
	mipi_dsi_dcs_enter_sleep_mode(p->dsi);
	return 0;
}

static int uctronics_unprepare(struct drm_panel *panel)
{
	struct uctronics_panel *p = panel_to_uctronics(panel);

	/* Drive RESX low: hold the panel in reset while powered down */
	gpiod_set_value(p->reset, 0);
	msleep(120);

	if (!IS_ERR_OR_NULL(p->vdd))
		regulator_disable(p->vdd);
	if (!IS_ERR_OR_NULL(p->vccio))
		regulator_disable(p->vccio);

	return 0;
}

static int uctronics_get_modes(struct drm_panel *panel, struct drm_connector *connector)
{
	struct drm_display_mode *mode;
	static const u32 bus_format = MEDIA_BUS_FMT_RGB888_1X24;
	static const struct drm_display_mode panel_mode = {
		/*
		 * Vendor desc was 66 MHz pixel + fixed 480 Mbps lanes.
		 * Mainline couples lane rate to pixel clock (x20/3), so
		 * 72 MHz reproduces the vendor's exact 480 Mbps -- an
		 * integer PLL ratio (24 MHz x 20). Fractional lane-rate
		 * settings (e.g. 440 Mbps at 66 MHz) show as faint
		 * mid-gray haze lines from PLL spurs.
		 */
		.clock		= 72000,
		.hdisplay	= 720,
		.hsync_start	= 720 + 40,
		.hsync_end	= 720 + 40 + 20,
		.htotal		= 720 + 40 + 20 + 55,
		.vdisplay	= 1280,
		.vsync_start	= 1280 + 15,
		.vsync_end	= 1280 + 15 + 8,
		.vtotal		= 1280 + 15 + 8 + 15,
		.width_mm	= 62,
		.height_mm	= 110,
		.type		= DRM_MODE_TYPE_DRIVER | DRM_MODE_TYPE_PREFERRED,
	};

	mode = drm_mode_duplicate(connector->dev, &panel_mode);
	if (!mode)
		return -ENOMEM;

	drm_mode_set_name(mode);
	drm_mode_probed_add(connector, mode);

	connector->display_info.width_mm = panel_mode.width_mm;
	connector->display_info.height_mm = panel_mode.height_mm;
	drm_display_info_set_bus_formats(&connector->display_info,
					 &bus_format, 1);

	return 1;
}

static const struct drm_panel_funcs uctronics_funcs = {
	.prepare	= uctronics_prepare,
	.enable		= uctronics_enable,
	.disable	= uctronics_disable,
	.unprepare	= uctronics_unprepare,
	.get_modes	= uctronics_get_modes,
};

static int uctronics_probe(struct mipi_dsi_device *dsi)
{
	struct device *dev = &dsi->dev;
	struct uctronics_panel *p;
	int ret;

	p = devm_kzalloc(dev, sizeof(*p), GFP_KERNEL);
	if (!p)
		return -ENOMEM;

	/* Vendor driver: 0x203 = VIDEO | BURST | (NO_)EOT_PACKET */
	dsi->mode_flags = MIPI_DSI_MODE_VIDEO | MIPI_DSI_MODE_VIDEO_BURST |
			  MIPI_DSI_MODE_NO_EOT_PACKET;
	dsi->format = MIPI_DSI_FMT_RGB888;
	dsi->lanes = 4;

	p->reset = devm_gpiod_get(dev, "reset", GPIOD_OUT_HIGH);
	if (IS_ERR(p->reset)) {
		dev_err(dev, "failed to get reset GPIO: %ld\n", PTR_ERR(p->reset));
		return PTR_ERR(p->reset);
	}

	p->vdd = devm_regulator_get_optional(dev, "vdd");
	if (IS_ERR(p->vdd) && PTR_ERR(p->vdd) != -ENODEV)
		return PTR_ERR(p->vdd);

	p->vccio = devm_regulator_get_optional(dev, "vccio");
	if (IS_ERR(p->vccio) && PTR_ERR(p->vccio) != -ENODEV)
		return PTR_ERR(p->vccio);

	drm_panel_init(&p->panel, dev, &uctronics_funcs, DRM_MODE_CONNECTOR_DSI);
	p->panel.prepare_prev_first = true;

	ret = drm_panel_of_backlight(&p->panel);
	if (ret)
		return ret;

	drm_panel_add(&p->panel);

	mipi_dsi_set_drvdata(dsi, p);
	p->dsi = dsi;

	ret = mipi_dsi_attach(dsi);
	if (ret < 0) {
		drm_panel_remove(&p->panel);
		return ret;
	}

	return 0;
}

static void uctronics_remove(struct mipi_dsi_device *dsi)
{
	struct uctronics_panel *p = mipi_dsi_get_drvdata(dsi);

	mipi_dsi_detach(dsi);
	drm_panel_remove(&p->panel);
}

static const struct of_device_id uctronics_of_match[] = {
	{ .compatible = "uctronics,uctronics-lcd" },
	{ /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, uctronics_of_match);

static struct mipi_dsi_driver uctronics_driver = {
	.probe  = uctronics_probe,
	.remove = uctronics_remove,
	.driver = {
		.name = "panel-uctronics-lcd",
		.of_match_table = uctronics_of_match,
	},
};
module_mipi_dsi_driver(uctronics_driver);

MODULE_DESCRIPTION("UCTronics 5-inch DSI panel (ILI9881C)");
MODULE_LICENSE("GPL v2");
