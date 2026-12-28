# Xiaomi Redmi Note 12S (`sea` / MT6781) — Linux 6.6 MGKI Bringup

Private adaptation of Linux 6.6 (MediaTek MGKI) for **Redmi Note 12S (`sea`, MT6781 Helio G96)** by `@EzerMod` (`EzerXDA`).

## Repositories (ALL PRIVATE)
- `EzerXDA/kernel_xiaomi_mt6781-6.6` -> `kernel-6.6`
- `EzerXDA/kernel_xiaomi_mt6781-modules` -> `kernel_device_modules-6.6`
- `EzerXDA/kernel_xiaomi_mt6781-mediatek_modules` -> `vendor/mediatek/kernel_modules`

## Already Adapted & Wired for `sea`
1. **90Hz AMOLED Display Driver (`panel-sea-k7sr-38-0c-0a-fhdp-vdo.c`)**
   - Supports `dsi_panel_k7sr_38_0c_0a_video` & `dsi_panel_k7sr_38_0c_0b_video` (1080x2400 60Hz/90Hz, `DATA_RATE=1100`, `VFP_60=1236`, `VFP_90=20`, 11-bit `0x51` backlight, `mode_switch` DCS `0xF1`/`0x60`).
   - Verified against Linux 6.6 `mtk_panel_ext.h` (`ext_param_get` returns `int`, `enum MTK_PANEL_MODE_SWITCH_STAGE`).
   - Registered in `drivers/gpu/drm/panel/{Kconfig,Makefile}`, `kernel/configs/sea_overlay.config`, and `kernel/kleaf/mgk_64.bzl`.
2. **Device Tree Overlay (`arch/arm64/boot/dts/mediatek/sea.dtso`)**
   - Verified every phandle label against `mt6781.dts` & `mt6781-pinfunc.h`.
   - Includes: `&dsi0` (`reset=99`, `vci=166`, `vddi=8`, `esd=81`), `&mtkfb`/`&dispsys_config` (`GPIO99` + `GPIO97` DSI_TE), `&i2c0`/`&touch` (`cust_mt6781_touch_ft3518_1080x2400.dtsi` — `FT3518` @ `0x38`, `IRQ=15`, `RST=16`), `&i2c5` (`bq2589x@6a` + `bq2597x@66`), `&i2c6` (`aw87xxx@5b/@58` + `fs16xx@34/@35`), `&spi0`/`fpsensor_finger` (`FPC` `RST=7`, `PWR=56`), `&irtx_pwm` (`GPIO42`/`PWM1`), `&gps` (L1/L5 LNA), `&i2c2` (`mtk-usb@60`), `&odm` (`lcd-backlight`, `vibrator0`, `usb_c_pinctrl`), `&keypad`, `cust_mt6781_camera.dtsi`.
3. **MGKI / Bazel Build System**
   - `build.config.sea` (`DEFCONFIG_OVERLAYS="mt6781_overlay.config sea_overlay.config lineage.config"`)
   - `kernel/configs/sea_overlay.config`
   - `BUILD.bazel`, `arch/arm64/boot/dts/dtbo.cfg`, `build.config.mtk_kernel_device_modules`, `arch/arm64/boot/dts/mediatek/Makefile` -> all target `mt6781.dtb` + `sea.dtbo` (`dtbo.img`).

## Build Command on Linux Server
```bash
export BUILD_CONFIG=kernel_device_modules-6.6/build.config.sea
export DEFCONFIG_OVERLAYS="mt6781_overlay.config sea_overlay.config lineage.config"
export MODE=user
./kernel_device_modules-6.6/build_mgk_64_k66.sh
```
Outputs in `out/mgk_64_k66/dist/`:
- `Image.gz` (kernel)
- `mt6781.dtb` + `dtbo.img` (contains `sea.dtbo`)
- `*.ko` (all MT6781 + `sea` kernel modules)

## Device Tree (DT) & Vendor Adaptation Checklist (When `sea` is Unlocked)
1. **`vendor_boot` / `boot` / `dtbo` repacking:**
   - Replace `boot.img` kernel with `Image.gz` and `dtb` with `mt6781.dtb`.
   - Flash `dtbo.img` (built from `sea.dtbo`).
   - Put early-boot `.ko` modules (`clk-mt6781`, `pinctrl-mt6781`, `mtk-scpsys-mt6781`, `mediatek-drm`, `panel-sea-k7sr-38-0c-0a-fhdp-vdo`, `focaltech_touch`, `bq2589x_charger`, `mtk_cmdq_drv_ext`) into `vendor_boot` ramdisk (`/lib/modules`) and update `modules.load` / `modules.dep`.
2. **`vendor` / `vendor_dlkm`:**
   - Place remaining `.ko` modules (`mali_kbase` / `gpu_mt6781`, `wlan_drv_gen4m_6781`, `snd-soc-mt6781-afe`, `mt6781-mt6366`, `snd-soc-aw87xxx`, `bq2597x_charger`, `fpc_fingerprint`/`gf_tee`, `mtk_irtx_pwm`) into `/vendor/lib/modules` or `/vendor_dlkm/lib/modules`.
   - Update `init.mt6781.rc` / `fstab.mt6781` if module load order or `zram`/`f2fs`/`erofs` mount flags differ on 6.6.
   - Keep Xiaomi `sea` stock `/vendor/firmware/aw87xxx_acf.bin` (audio PA calibration), Mali Valhall userspace blobs (matching `mali_avalon` DDK), and `cam_cal` blobs.
3. **Post-Boot Bringup Phases:**
   - **Phase 1 (Boot + Display + Touch):** Verify `Image.gz` + `mt6781.dtb` + `sea.dtbo` boot to ADB/UI with 90Hz AMOLED + FT3518 touch.
   - **Phase 2 (Connectivity + Power + Audio):** Verify Wi-Fi (`gen4m_6781`), RIL/Modem (`ccci`), 33W charging (`bq2589x`+`bq2597x`), Stereo PA (`aw87xxx`), Side Fingerprint (`fpc`/`goodix`), IR blaster.
   - **Phase 3 (108MP Camera):** Port `sea` sensor drivers (`s5khm2sd`, `ov64b40`, `imx471`, `imx355`, `gc02m1`) into `imgsensor_isp6s_lag`.
