#!/bin/bash
# SPDX-License-Identifier: GPL-2.0
# Auto clone/sync + MGKI 6.6 kernel build + DT/Vendor staging for Xiaomi Redmi Note 12S (sea / MT6781)
# By: EzerMod / EzerXDA
#
# Usage on Linux server (after `gh auth login` or setting GITHUB_TOKEN):
#   bash build_sea_6.6_all.sh [WORK_DIR] [ROM_DIR]
# Example:
#   bash build_sea_6.6_all.sh ~/sea-6.6-build ~/lineage

set -e

WORK_DIR="${1:-$HOME/sea-6.6-build}"
ROM_DIR="${2:-}"
GH_USER="EzerXDA"

if [ -n "${GITHUB_TOKEN}" ]; then
    GIT_PREFIX="https://${GH_USER}:${GITHUB_TOKEN}@github.com/${GH_USER}"
else
    GIT_PREFIX="https://github.com/${GH_USER}"
fi

clone_or_pull() {
    local repo="$1"
    local branch="$2"
    local dest="$3"

    if [ -d "${dest}/.git" ]; then
        echo "==> Updating ${dest} (${branch})..."
        git -C "${dest}" fetch origin "${branch}" --depth 1
        git -C "${dest}" reset --hard "origin/${branch}"
    else
        echo "==> Cloning ${repo} (${branch}) -> ${dest}..."
        mkdir -p "$(dirname "${dest}")"
        git clone --depth 1 -b "${branch}" "${GIT_PREFIX}/${repo}.git" "${dest}"
    fi
}

echo "============================================================"
echo " Xiaomi Redmi Note 12S (sea / MT6781) - Linux 6.6 Auto Build"
echo " WORK_DIR: ${WORK_DIR}"
echo "============================================================"

mkdir -p "${WORK_DIR}/vendor/mediatek"

# 1. Clone / Sync 3 private kernel repos into exact MGKI layout
clone_or_pull "kernel_xiaomi_mt6781-6.6"              "main" "${WORK_DIR}/kernel-6.6"
clone_or_pull "kernel_xiaomi_mt6781-modules"          "main" "${WORK_DIR}/kernel_device_modules-6.6"
clone_or_pull "kernel_xiaomi_mt6781-mediatek_modules" "main" "${WORK_DIR}/vendor/mediatek/kernel_modules"

# 2. Build MGKI 6.6 kernel + mt6781.dtb + dtbo.img (sea.dtbo) + all *.ko
cd "${WORK_DIR}"
export BUILD_CONFIG="kernel_device_modules-6.6/build.config.sea"
export DEFCONFIG_OVERLAYS="mt6781_overlay.config sea_overlay.config lineage.config"
export MODE="user"

echo "==> Starting MGKI 6.6 kernel build..."
chmod +x kernel_device_modules-6.6/build_mgk_64_k66.sh kernel_device_modules-6.6/build.sh
./kernel_device_modules-6.6/build_mgk_64_k66.sh

DIST_DIR="${WORK_DIR}/out/mgk_64_k66/dist"
echo "==> Kernel build finished! Artifacts in: ${DIST_DIR}"
ls -lh "${DIST_DIR}/Image"* "${DIST_DIR}/"*.dtb "${DIST_DIR}/dtbo.img" 2>/dev/null || true

# 3. Optional: Sync private DT + Vendor into ROM_DIR and stage kernel artifacts
if [ -n "${ROM_DIR}" ]; then
    echo "==> Syncing private DT & Vendor into ${ROM_DIR}..."
    clone_or_pull "android_device_xiaomi_sea-6.6"      "kernel_6.6_A16" "${ROM_DIR}/device/xiaomi/sea"
    clone_or_pull "proprietary_vendor_xiaomi_sea-6.6"  "kernel_6.6_A16" "${ROM_DIR}/vendor/xiaomi/sea"

    echo "==> Staging 6.6 OSS kernel + dtb + dtbo + ordered modules into device/xiaomi/sea-prebuilt..."
    chmod +x "${ROM_DIR}/device/xiaomi/sea/scripts/stage_sea_6.6_kernel.sh"
    "${ROM_DIR}/device/xiaomi/sea/scripts/stage_sea_6.6_kernel.sh" "${DIST_DIR}" "${ROM_DIR}/device/xiaomi/sea-prebuilt"

    echo "==> Ready to build ROM in ${ROM_DIR}!"
    echo "    cd ${ROM_DIR} && source build/envsetup.sh && lunch lineage_sea-bp2a-userdebug && m bacon"
else
    echo "==> Tip: pass ROM_DIR as 2nd arg to also sync DT/Vendor and stage sea-prebuilt automatically!"
fi
