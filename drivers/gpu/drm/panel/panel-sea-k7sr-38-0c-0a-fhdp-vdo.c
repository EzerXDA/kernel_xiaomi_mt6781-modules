// SPDX-License-Identifier: GPL-2.0
/*
 * DRM/MIPI-DSI 90Hz AMOLED panel driver for Xiaomi Redmi Note 12S (sea / MT6781)
 * Supports:
 *   - dsi_panel_k7sr_38_0c_0a_video (60Hz / 90Hz)
 *   - dsi_panel_k7sr_38_0c_0b_video (60Hz / 90Hz)
 *
 * Ported to Linux 6.6 mtk_drm_v2 from MiCode sea-t-oss (4.19) using rosemary 6.6
 * panel driver structure.
 * By: EzerMod / EzerXDA
 */

#include <drm/drm_connector.h>
#include <drm/drm_device.h>
#include <drm/drm_mipi_dsi.h>
#include <drm/drm_modes.h>
#include <drm/drm_panel.h>
#include <linux/delay.h>
#include <linux/gpio/consumer.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/of_device.h>
#include <video/mipi_display.h>

#define CONFIG_MTK_PANEL_EXT
#include "../mediatek/mediatek_v2/mtk_drm_graphics_base.h"
#include "../mediatek/mediatek_v2/mtk_panel_ext.h"

#define SEA_HACT		1080
#define SEA_HFP			184
#define SEA_HSA			80
#define SEA_HBP			130
#define SEA_VACT		2400
#define SEA_VFP_60		1236
#define SEA_VFP_90		20
#define SEA_VSA			2
#define SEA_VBP			10
#define SEA_DATA_RATE		1100

struct sea_panel {
	struct device *dev;
	struct drm_panel panel;
	struct gpio_desc *reset_gpio;
	struct gpio_desc *vci_gpio;
	struct gpio_desc *vddi_gpio;
	struct mtk_panel_params ext_params_60;
	struct mtk_panel_params ext_params_90;
	bool prepared;
	bool enabled;
	int error;
};

static inline struct sea_panel *panel_to_sea(struct drm_panel *panel)
{
	return container_of(panel, struct sea_panel, panel);
}

static void sea_dcs_write(struct sea_panel *ctx, const void *data, size_t len)
{
	struct mipi_dsi_device *dsi = to_mipi_dsi_device(ctx->dev);
	ssize_t ret;

	if (ctx->error < 0)
		return;

	ret = mipi_dsi_dcs_write_buffer(dsi, data, len);
	if (ret < 0) {
		dev_err(ctx->dev, "error %zd writing dcs seq: %*ph\n",
			ret, (int)min_t(size_t, len, 8), data);
		ctx->error = ret;
	}
}

#define sea_dcs_write_seq_static(ctx, seq...) \
	do { \
		static const u8 d[] = { seq }; \
		sea_dcs_write(ctx, d, ARRAY_SIZE(d)); \
	} while (0)

static const struct drm_display_mode sea_mode_60 = {
	.clock = 322629,
	.hdisplay = SEA_HACT,
	.hsync_start = SEA_HACT + SEA_HFP,
	.hsync_end = SEA_HACT + SEA_HFP + SEA_HSA,
	.htotal = SEA_HACT + SEA_HFP + SEA_HSA + SEA_HBP,
	.vdisplay = SEA_VACT,
	.vsync_start = SEA_VACT + SEA_VFP_60,
	.vsync_end = SEA_VACT + SEA_VFP_60 + SEA_VSA,
	.vtotal = SEA_VACT + SEA_VFP_60 + SEA_VSA + SEA_VBP,
	.width_mm = 67,
	.height_mm = 149,
};

static const struct drm_display_mode sea_mode_90 = {
	.clock = 322629,
	.hdisplay = SEA_HACT,
	.hsync_start = SEA_HACT + SEA_HFP,
	.hsync_end = SEA_HACT + SEA_HFP + SEA_HSA,
	.htotal = SEA_HACT + SEA_HFP + SEA_HSA + SEA_HBP,
	.vdisplay = SEA_VACT,
	.vsync_start = SEA_VACT + SEA_VFP_90,
	.vsync_end = SEA_VACT + SEA_VFP_90 + SEA_VSA,
	.vtotal = SEA_VACT + SEA_VFP_90 + SEA_VSA + SEA_VBP,
	.width_mm = 67,
	.height_mm = 149,
};

static void sea_panel_power_on(struct sea_panel *ctx)
{
	if (ctx->vddi_gpio) {
		gpiod_set_value_cansleep(ctx->vddi_gpio, 1);
		usleep_range(2000, 3000);
	}
	if (ctx->vci_gpio) {
		gpiod_set_value_cansleep(ctx->vci_gpio, 1);
		usleep_range(5000, 6000);
	}
}

static void sea_panel_power_off(struct sea_panel *ctx)
{
	if (ctx->reset_gpio) {
		gpiod_set_value_cansleep(ctx->reset_gpio, 0);
		usleep_range(2000, 3000);
	}
	if (ctx->vci_gpio) {
		gpiod_set_value_cansleep(ctx->vci_gpio, 0);
		usleep_range(2000, 3000);
	}
	if (ctx->vddi_gpio) {
		gpiod_set_value_cansleep(ctx->vddi_gpio, 0);
		usleep_range(2000, 3000);
	}
}

static void sea_panel_init_seq(struct sea_panel *ctx)
{
	if (ctx->reset_gpio) {
		gpiod_set_value_cansleep(ctx->reset_gpio, 0);
		msleep(2);
		gpiod_set_value_cansleep(ctx->reset_gpio, 1);
		msleep(12);
	}

	sea_dcs_write_seq_static(ctx, 0x11);
	msleep(20);

	sea_dcs_write_seq_static(ctx, 0xF1, 0x5A, 0x5A, 0x5A, 0x5A);
	sea_dcs_write_seq_static(ctx, 0xB0, 0x00, 0x2C, 0xE0, 0x01);
	sea_dcs_write_seq_static(ctx, 0xE0, 0x00, 0x03, 0x95, 0x07, 0x85, 0x03,
				 0x39, 0x05, 0x6D, 0x05, 0x51);
	sea_dcs_write_seq_static(ctx, 0xB0, 0x00, 0x41, 0xE0, 0x01);
	sea_dcs_write_seq_static(ctx, 0xE0, 0x03);
	sea_dcs_write_seq_static(ctx, 0xF1, 0xA5, 0xA5, 0xA5, 0xA5);

	sea_dcs_write_seq_static(ctx, 0xF1, 0x5A, 0x5A);
	sea_dcs_write_seq_static(ctx, 0xB2, 0x01, 0x30);
	sea_dcs_write_seq_static(ctx, 0xF1, 0xA5, 0xA5);

	sea_dcs_write_seq_static(ctx, 0xF1, 0x5A, 0x5A, 0x5A, 0x5A);
	sea_dcs_write_seq_static(ctx, 0xB0, 0x00, 0x08, 0xEA, 0x01);
	sea_dcs_write_seq_static(ctx, 0xEA, 0xF6, 0x89);
	sea_dcs_write_seq_static(ctx, 0xB0, 0x00, 0x0A, 0xEA, 0x01);
	sea_dcs_write_seq_static(ctx, 0xEA, 0x55, 0x01, 0x04);
	sea_dcs_write_seq_static(ctx, 0xB0, 0x00, 0x0D, 0xEA, 0x01);
	sea_dcs_write_seq_static(ctx, 0xEA, 0xFF, 0xFF);
	sea_dcs_write_seq_static(ctx, 0xB0, 0x00, 0x74, 0xE1, 0x01);
	sea_dcs_write_seq_static(ctx, 0xE1, 0x3F);
	sea_dcs_write_seq_static(ctx, 0xB0, 0x00, 0x10, 0xEA, 0x01);
	sea_dcs_write_seq_static(ctx, 0xEA, 0x01);
	sea_dcs_write_seq_static(ctx, 0xB0, 0x00, 0x0B, 0xCE, 0x01);
	sea_dcs_write_seq_static(ctx, 0xCE, 0x11, 0xFC, 0xFC);
	sea_dcs_write_seq_static(ctx, 0xF1, 0xA5, 0xA5, 0xA5, 0xA5);

	sea_dcs_write_seq_static(ctx, 0xF1, 0x5A, 0x5A);
	sea_dcs_write_seq_static(ctx, 0x60, 0x21);
	sea_dcs_write_seq_static(ctx, 0xF7, 0x07);
	sea_dcs_write_seq_static(ctx, 0xF1, 0xA5, 0xA5);

	sea_dcs_write_seq_static(ctx, 0xF1, 0x5A, 0x5A, 0x5A, 0x5A);
	sea_dcs_write_seq_static(ctx, 0xB0, 0x00, 0x32, 0xF6, 0x01);
	sea_dcs_write_seq_static(ctx, 0xF6, 0x24, 0x00, 0x19, 0x00, 0x00);
	sea_dcs_write_seq_static(ctx, 0xF1, 0xA5, 0xA5, 0xA5, 0xA5);

	sea_dcs_write_seq_static(ctx, 0xF1, 0x5A, 0x5A);
	sea_dcs_write_seq_static(ctx, 0xB0, 0x00, 0x09, 0xCD);
	sea_dcs_write_seq_static(ctx, 0xCD, 0x08, 0x48, 0x20);
	sea_dcs_write_seq_static(ctx, 0xF1, 0xA5, 0xA5);

	sea_dcs_write_seq_static(ctx, 0x9D, 0x01);
	sea_dcs_write_seq_static(ctx, 0x9E,
				 0x11, 0x00, 0x00, 0x89, 0x30, 0x80, 0x09, 0x60,
				 0x04, 0x38, 0x00, 0x28, 0x02, 0x1C, 0x02, 0x1C,
				 0x02, 0x00, 0x02, 0x0E, 0x00, 0x20, 0x03, 0xDD,
				 0x00, 0x07, 0x00, 0x0C, 0x02, 0x77, 0x02, 0x8B,
				 0x18, 0x00, 0x10, 0xF0, 0x03, 0x0C, 0x20, 0x00,
				 0x06, 0x0B, 0x0B, 0x33, 0x0E, 0x1C, 0x2A, 0x38,
				 0x46, 0x54, 0x62, 0x69, 0x70, 0x77, 0x79, 0x7B,
				 0x7D, 0x7E, 0x01, 0x02, 0x01, 0x00, 0x09, 0x40,
				 0x09, 0xBE, 0x19, 0xFC, 0x19, 0xFA, 0x19, 0xF8,
				 0x1A, 0x38, 0x1A, 0x78, 0x1A, 0xB6, 0x2A, 0xF6,
				 0x2B, 0x34, 0x2B, 0x74, 0x3B, 0x74, 0x6B, 0xF4,
				 0x00);

	sea_dcs_write_seq_static(ctx, 0xF1, 0x5A, 0x5A);
	sea_dcs_write_seq_static(ctx, 0xB0, 0x00, 0x0D, 0xB2, 0x01);
	sea_dcs_write_seq_static(ctx, 0xB2, 0x20);
	sea_dcs_write_seq_static(ctx, 0xB0, 0x00, 0x0C, 0xB2, 0x01);
	sea_dcs_write_seq_static(ctx, 0xB2, 0x30);
	sea_dcs_write_seq_static(ctx, 0xF1, 0xA5, 0xA5);
	sea_dcs_write_seq_static(ctx, 0x53, 0x30);

	msleep(100);
	sea_dcs_write_seq_static(ctx, 0x29);
}

static int sea_disable(struct drm_panel *panel)
{
	struct sea_panel *ctx = panel_to_sea(panel);

	if (!ctx->enabled)
		return 0;

	ctx->enabled = false;
	return 0;
}

static int sea_unprepare(struct drm_panel *panel)
{
	struct sea_panel *ctx = panel_to_sea(panel);

	if (!ctx->prepared)
		return 0;

	sea_dcs_write_seq_static(ctx, 0x28);
	msleep(20);
	sea_dcs_write_seq_static(ctx, 0x10);
	msleep(120);

	sea_panel_power_off(ctx);
	ctx->error = 0;
	ctx->prepared = false;
	return 0;
}

static int sea_prepare(struct drm_panel *panel)
{
	struct sea_panel *ctx = panel_to_sea(panel);

	if (ctx->prepared)
		return 0;

	ctx->error = 0;
	sea_panel_power_on(ctx);
	sea_panel_init_seq(ctx);

	if (ctx->error < 0) {
		sea_panel_power_off(ctx);
		return ctx->error;
	}

	ctx->prepared = true;
	return 0;
}

static int sea_enable(struct drm_panel *panel)
{
	struct sea_panel *ctx = panel_to_sea(panel);

	if (ctx->enabled)
		return 0;

	ctx->enabled = true;
	return 0;
}

static int sea_ext_reset(struct drm_panel *panel, int on)
{
	struct sea_panel *ctx = panel_to_sea(panel);

	if (ctx->reset_gpio)
		gpiod_set_value_cansleep(ctx->reset_gpio, on);
	return 0;
}

static int sea_setbacklight_cmdq(void *dsi, dcs_write_gce cb,
				 void *handle, unsigned int level)
{
	char bl_tb0[] = { MIPI_DCS_SET_DISPLAY_BRIGHTNESS, 0x03, 0xff };

	if (!cb)
		return -EINVAL;

	if (level > 2047)
		level = 2047;

	bl_tb0[1] = (level >> 8) & 0x07;
	bl_tb0[2] = level & 0xff;

	cb(dsi, handle, bl_tb0, ARRAY_SIZE(bl_tb0));
	return 0;
}

static int sea_ext_param_get(struct drm_panel *panel,
			     struct drm_connector *connector,
			     struct mtk_panel_params **ext_para,
			     unsigned int mode_idx)
{
	struct sea_panel *ctx = panel_to_sea(panel);

	if (!ext_para)
		return -EINVAL;

	if (mode_idx == 1)
		*ext_para = &ctx->ext_params_90;
	else
		*ext_para = &ctx->ext_params_60;

	return 0;
}

static int sea_mode_switch(struct drm_panel *panel,
			   struct drm_connector *connector,
			   unsigned int cur_mode, unsigned int dst_mode,
			   enum MTK_PANEL_MODE_SWITCH_STAGE stage)
{
	struct sea_panel *ctx = panel_to_sea(panel);

	if (stage != AFTER_DSI_POWERON)
		return 0;

	sea_dcs_write_seq_static(ctx, 0xF1, 0x5A, 0x5A, 0x5A, 0x5A);
	if (dst_mode == 1)
		sea_dcs_write_seq_static(ctx, 0x60, 0x01); /* 90Hz */
	else
		sea_dcs_write_seq_static(ctx, 0x60, 0x21); /* 60Hz */
	sea_dcs_write_seq_static(ctx, 0xF1, 0xA5, 0xA5, 0xA5, 0xA5);

	return 0;
}

static int sea_get_virtual_height(void)
{
	return SEA_VACT;
}

static int sea_get_virtual_width(void)
{
	return SEA_HACT;
}

static struct mtk_panel_funcs sea_ext_funcs = {
	.reset = sea_ext_reset,
	.set_backlight_cmdq = sea_setbacklight_cmdq,
	.ext_param_get = sea_ext_param_get,
	.mode_switch = sea_mode_switch,
	.get_virtual_heigh = sea_get_virtual_height,
	.get_virtual_width = sea_get_virtual_width,
};

static int sea_get_modes(struct drm_panel *panel,
			 struct drm_connector *connector)
{
	struct drm_display_mode *mode60, *mode90;

	mode60 = drm_mode_duplicate(connector->dev, &sea_mode_60);
	if (!mode60)
		return -ENOMEM;
	drm_mode_set_name(mode60);
	mode60->type = DRM_MODE_TYPE_DRIVER | DRM_MODE_TYPE_PREFERRED;
	drm_mode_probed_add(connector, mode60);

	mode90 = drm_mode_duplicate(connector->dev, &sea_mode_90);
	if (!mode90)
		return -ENOMEM;
	drm_mode_set_name(mode90);
	mode90->type = DRM_MODE_TYPE_DRIVER;
	drm_mode_probed_add(connector, mode90);

	connector->display_info.width_mm = sea_mode_60.width_mm;
	connector->display_info.height_mm = sea_mode_60.height_mm;

	return 2;
}

static const struct drm_panel_funcs sea_drm_funcs = {
	.disable = sea_disable,
	.unprepare = sea_unprepare,
	.prepare = sea_prepare,
	.enable = sea_enable,
	.get_modes = sea_get_modes,
};

static int sea_panel_probe(struct mipi_dsi_device *dsi)
{
	struct device *dev = &dsi->dev;
	struct sea_panel *ctx;
	int ret;

	ctx = devm_kzalloc(dev, sizeof(*ctx), GFP_KERNEL);
	if (!ctx)
		return -ENOMEM;

	mipi_dsi_set_drvdata(dsi, ctx);
	ctx->dev = dev;

	dsi->lanes = 4;
	dsi->format = MIPI_DSI_FMT_RGB888;
	dsi->mode_flags = MIPI_DSI_MODE_VIDEO | MIPI_DSI_MODE_VIDEO_SYNC_PULSE |
			  MIPI_DSI_MODE_LPM | MIPI_DSI_MODE_NO_EOT_PACKET |
			  MIPI_DSI_CLOCK_NON_CONTINUOUS;

	ctx->reset_gpio = devm_gpiod_get_optional(dev, "reset", GPIOD_OUT_HIGH);
	if (IS_ERR(ctx->reset_gpio))
		return dev_err_probe(dev, PTR_ERR(ctx->reset_gpio),
				     "failed to get reset-gpios\n");

	ctx->vci_gpio = devm_gpiod_get_optional(dev, "vci", GPIOD_OUT_HIGH);
	if (IS_ERR(ctx->vci_gpio))
		return dev_err_probe(dev, PTR_ERR(ctx->vci_gpio),
				     "failed to get vci-gpios\n");

	ctx->vddi_gpio = devm_gpiod_get_optional(dev, "vddi", GPIOD_OUT_HIGH);
	if (IS_ERR(ctx->vddi_gpio))
		return dev_err_probe(dev, PTR_ERR(ctx->vddi_gpio),
				     "failed to get vddi-gpios\n");

	ctx->ext_params_60.data_rate = SEA_DATA_RATE;
	ctx->ext_params_60.physical_width_um = 67000;
	ctx->ext_params_60.physical_height_um = 149000;
	ctx->ext_params_60.dyn_fps.switch_en = 1;
	ctx->ext_params_60.dyn_fps.vact_timing_fps = 90;

	ctx->ext_params_90 = ctx->ext_params_60;

	ctx->prepared = true;
	ctx->enabled = true;

	drm_panel_init(&ctx->panel, dev, &sea_drm_funcs, DRM_MODE_CONNECTOR_DSI);
	drm_panel_add(&ctx->panel);

	ret = mipi_dsi_attach(dsi);
	if (ret < 0) {
		drm_panel_remove(&ctx->panel);
		return ret;
	}

	mtk_panel_tch_handle_reg(&ctx->panel);
	ret = mtk_panel_ext_create(dev, &ctx->ext_params_60, &sea_ext_funcs,
				   &ctx->panel);
	if (ret < 0) {
		mipi_dsi_detach(dsi);
		drm_panel_remove(&ctx->panel);
		return ret;
	}

	dev_info(dev, "Xiaomi sea (MT6781) k7sr 90Hz AMOLED panel probed\n");
	return 0;
}

static void sea_panel_remove(struct mipi_dsi_device *dsi)
{
	struct sea_panel *ctx = mipi_dsi_get_drvdata(dsi);
	struct mtk_panel_ctx *ext_ctx = find_panel_ctx(&ctx->panel);

	mipi_dsi_detach(dsi);
	drm_panel_remove(&ctx->panel);

	if (ext_ctx) {
		mtk_panel_detach(ext_ctx);
		mtk_panel_remove(ext_ctx);
	}
}

static const struct of_device_id sea_panel_of_match[] = {
	{ .compatible = "dsi_panel_k7sr_38_0c_0a_video" },
	{ .compatible = "dsi_panel_k7sr_38_0c_0b_video" },
	{ }
};
MODULE_DEVICE_TABLE(of, sea_panel_of_match);

static struct mipi_dsi_driver sea_panel_driver = {
	.probe = sea_panel_probe,
	.remove = sea_panel_remove,
	.driver = {
		.name = "panel-sea-k7sr-38-0c-0a-fhdp-vdo",
		.of_match_table = sea_panel_of_match,
	},
};
module_mipi_dsi_driver(sea_panel_driver);

MODULE_AUTHOR("EzerMod <192820865+EzerXDA@users.noreply.github.com>");
MODULE_DESCRIPTION("Xiaomi Redmi Note 12S (sea / MT6781) 90Hz AMOLED DSI Panel Driver");
MODULE_LICENSE("GPL");
