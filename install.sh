#!/usr/bin/env bash
# Builds and installs Acer Control Center Linux from source
set -euo pipefail

DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$DIR"

if [ "$(id -u)" -ne 0 ]; then
    echo "Please run with sudo: sudo ./install.sh"
    exit 1
fi

echo "==> Building Acer Control Center Linux..."
make all
make strip

echo "==> Installing files to /usr, /etc, and /lib/udev..."
make DESTDIR="" PREFIX=/usr install

# Run post-install steps (setcap, DKMS, udev, modprobe, icon/desktop caches)
sh "$DIR/packaging/postinst" configure

echo ""
echo "==> Done! Launch 'Acer Control Center' from your app menu, or run:"
echo "    acer-control-center"
echo "    acer-control-center --status"
