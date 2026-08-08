#!/bin/bash
# Installer for the UCTronics 5" LCD driver on Radxa Rock 5A (Armbian).
# Run as root on the board.
set -e

if [ "$(id -u)" -ne 0 ]; then
    echo "Run as root." >&2
    exit 1
fi

SRC_DIR="$(cd "$(dirname "$0")" && pwd)"
MOD=panel-uctronics-lcd
VER=1.0

echo "== Installing build prerequisites =="
apt-get update -qq
apt-get install -y dkms "linux-headers-$(uname -r | sed 's/^[0-9.]*-//')" 2>/dev/null \
    || apt-get install -y dkms linux-headers-current-rockchip64

echo "== Installing DKMS module ${MOD}/${VER} =="
rm -rf "/usr/src/${MOD}-${VER}"
mkdir -p "/usr/src/${MOD}-${VER}"
cp "${SRC_DIR}/panel-uctronics-lcd/"* "/usr/src/${MOD}-${VER}/"
dkms remove "${MOD}/${VER}" --all 2>/dev/null || true
dkms add "${MOD}/${VER}"
dkms build "${MOD}/${VER}"
dkms install "${MOD}/${VER}"

echo "== Installing device-tree overlay =="
mkdir -p /boot/overlay-user
cp "${SRC_DIR}/overlays/rock5a-uctronics-lcd.dtbo" /boot/overlay-user/

if ! grep -q "^user_overlays=.*rock5a-uctronics-lcd" /boot/armbianEnv.txt; then
    if grep -q "^user_overlays=" /boot/armbianEnv.txt; then
        sed -i 's/^user_overlays=/user_overlays=rock5a-uctronics-lcd /' /boot/armbianEnv.txt
    else
        echo "user_overlays=rock5a-uctronics-lcd" >> /boot/armbianEnv.txt
    fi
fi

echo
echo "Done. Optional: add 'fbcon=rotate:1' to extraargs= in /boot/armbianEnv.txt"
echo "for a 90-degree clockwise console. Now reboot to activate the display."
