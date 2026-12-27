# Xiaomi Redmi Note 12S (sea / MT6781) — Linux 6.6 Bringup

Private bringup workspace by **EzerMod / EzerXDA** based on `Firmank123` (`mt6785` 6.6 MGKI) + `MiCode/Xiaomi_Kernel_OpenSource` (`sea-t-oss` 4.19 reference).

## Repositories (Private)
- **Kernel 6.6:** `https://github.com/EzerXDA/kernel_xiaomi_mt6781-6.6`
- **Device Modules 6.6:** `https://github.com/EzerXDA/kernel_xiaomi_mt6781-modules`
- **MediaTek Modules 6.6:** `https://github.com/EzerXDA/kernel_xiaomi_mt6781-mediatek_modules`

## Already Present in 6.6 Base for MT6781
- `mt6781/mgk.enabled`
- `arch/arm64/boot/dts/mediatek/mt6781.dts`, `k6781v1_64.dts`, `mt6781-disable-unused.dtsi`, `cust_mt6781_camera.dtsi`, `cust_mt6781_msdc.dtsi`, `cust_mt6781_touch_ft3518_1080x2400.dtsi`, `bat_setting/mt6781_battery_*.dtsi`, `rt5133_for_6781.dtsi`
- `drivers/clk/mediatek/clk-mt6781*.c`
- `drivers/gpu/mediatek/gpufreq/v2_legacy/gpufreq_mt6781.c` + `gpu/mt6781/mali_avalon`
- `drivers/interconnect/mediatek/mmqos-mt6781.c`
- `drivers/misc/mediatek/cmdq/mailbox/cmdq-platform-mt6781.c`
- `drivers/misc/mediatek/cpufreq_v2/src/plat_k6781`, `dcm/mt6781_dcm_*.c`, `dvfsrc-opp-mt6781.c`, `eem_v2/plat_k6781`, `cameraisp/{fdvt,rsc}/6781`

## Added in Initial `sea` Adaptation
- `arch/arm64/boot/dts/mediatek/sea.dtso` (initial overlay with `mt6781-pinfunc.h`, `i2c5` `bq2589x@6a` + `bq2597x@66`, `xiaomi-touch`, `thermal-message`, `keypad`)
- `arch/arm64/boot/dts/mediatek/cust_mt6781_fingerprint.dtsi` (imported from `sea-t-oss` 4.19)
- `arch/arm64/boot/dts/mediatek/Makefile` updated to compile `mt6781.dtb` and `sea.dtbo`

## Next Steps (Once Linux Server + Unlocked `sea` Are Ready)
1. Compile `mt6781.dtb` + `sea.dtbo` + `Image.gz` via MGKI (`build_mgk_64_k66.sh`).
2. First boot test with `pstore`/`ramoops` + `earlycon` to verify kernel init & `mt6781` clocks/PMIC.
3. Port `sea` 90Hz AMOLED DSI panel driver + `ft3518` touch init + side fingerprint (`fpc`/`goodix`) + audio (`mt6781-mt6366`, `fs18xx`, `aw87xxx`).
4. Port `sea` camera sensors (`s5khm2sd`, `ov64b40`, `imx471`, `imx355`, `s5k4h7`, `gc02m1`).
