#!/usr/bin/env bash
# Cleanly removes Acer Control Center Linux, turns off backlight LEDs,
# resets fans to EC firmware auto control, and unloads kernel modules.
set -euo pipefail

if [ "$(id -u)" -ne 0 ]; then
    echo "Please run with sudo: sudo ./uninstall.sh"
    exit 1
fi

MODULE="acer-control-center"
VERSION="1.2.0"

echo "==> Stopping app, resetting fans to EC auto, and turning off backlight LEDs..."
pkill -x acer-control-center >/dev/null 2>&1 || true

if [ -x /usr/bin/fan-control ]; then
    /usr/bin/fan-control reset >/dev/null 2>&1 || true
fi

for p in /sys/class/leds/*kbd_backlight*/brightness; do
    if [ -w "${p}" ]; then
        echo 0 > "${p}" 2>/dev/null || true
    fi
done

echo "==> Unloading kernel modules..."
if command -v modprobe >/dev/null 2>&1; then
    for mod in tuxedo_io uniwill_wmi clevo_wmi clevo_acpi tuxedo_keyboard; do
        modprobe -r "${mod}" >/dev/null 2>&1 || true
    done
fi

echo "==> Removing DKMS registration and installed files..."
if command -v dkms >/dev/null 2>&1; then
    dkms remove -m "${MODULE}" -v "${VERSION}" --all >/dev/null 2>&1 || true
fi
if [ -d "/var/lib/dkms/${MODULE}" ]; then
    for vdir in "/var/lib/dkms/${MODULE}"/*; do
        [ -d "${vdir}" ] || continue
        oldver="$(basename "${vdir}")"
        case "${oldver}" in
            kernel-*|original_module) continue ;;
        esac
        dkms remove -m "${MODULE}" -v "${oldver}" --all >/dev/null 2>&1 || true
    done
    rm -rf "/var/lib/dkms/${MODULE}"
fi

for mod in tuxedo_keyboard clevo_wmi clevo_acpi tuxedo_io uniwill_wmi; do
    find /lib/modules -name "${mod}.ko*" -delete >/dev/null 2>&1 || true
done

rm -rf "/usr/src/${MODULE}-${VERSION}"
rm -f /usr/bin/acer-control-center \
      /usr/bin/acer-control-center-ctl \
      /usr/bin/fan-control \
      /etc/modprobe.d/tuxedo_keyboard.conf \
      /etc/modules-load.d/acer-control-center.conf \
      /lib/udev/rules.d/99-clevo-backlight.rules \
      /usr/share/applications/io.github.shrey457.AcerControlCenter.desktop \
      /usr/share/metainfo/io.github.shrey457.AcerControlCenter.metainfo.xml \
      /usr/share/icons/hicolor/scalable/apps/io.github.shrey457.AcerControlCenter.svg \
      /usr/share/icons/hicolor/scalable/apps/acer-control-center.svg \
      /usr/share/icons/hicolor/scalable/status/acer-control-center-symbolic.svg

if command -v depmod >/dev/null 2>&1; then
    depmod -a >/dev/null 2>&1 || true
fi
if command -v udevadm >/dev/null 2>&1; then
    udevadm control --reload-rules >/dev/null 2>&1 || true
fi
if command -v gtk-update-icon-cache >/dev/null 2>&1; then
    gtk-update-icon-cache -f -t /usr/share/icons/hicolor >/dev/null 2>&1 || true
fi
if command -v update-desktop-database >/dev/null 2>&1; then
    update-desktop-database -q /usr/share/applications >/dev/null 2>&1 || true
fi

echo "==> Clean uninstall complete."
