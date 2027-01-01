#!/usr/bin/env bash
# Builds .deb, .rpm, .pkg.tar.zst, and .tar.gz for Acer Control Center Linux v1.2.0
set -euo pipefail

DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$DIR"

PKG="acer-control-center"
VER="1.2.0"
REL="1"
APP_ID="io.github.shrey457.AcerControlCenter"
DEB_ARCH="$(dpkg --print-architecture 2>/dev/null || echo amd64)"
RPM_ARCH="$(uname -m)"

echo "==> 1. Compiling native C binaries..."
make clean
make all
make strip

rm -rf "$DIR/dist" "$DIR/build"
mkdir -p "$DIR/dist" "$DIR/build"

# Stage complete filesystem tree once
STAGE="$DIR/build/stage"
make DESTDIR="$STAGE" PREFIX=/usr install

# ── 2. Debian / Ubuntu / Mint (.deb) ─────────────────────────────────────────
echo "==> 2. Building .deb package..."
DEB_ROOT="$DIR/build/deb"
mkdir -p "$DEB_ROOT/DEBIAN"
cp -a "$STAGE/." "$DEB_ROOT/"
cat <<EOF > "$DEB_ROOT/DEBIAN/control"
Package: ${PKG}
Version: ${VER}
Section: utils
Priority: optional
Architecture: ${DEB_ARCH}
Depends: libgtk-4-1, libadwaita-1-0, libcap2-bin, pkexec | policykit-1
Recommends: dkms, linux-headers-generic | linux-headers-amd64
Conflicts: clevo-keyboard, clevo-keyboard-dkms, fan-control
Replaces: clevo-keyboard, fan-control
Maintainer: Shreyash <https://github.com/shrey457>
Homepage: https://github.com/shrey457/Acer-Control-Center
Description: Unified fan control & RGB keyboard backlight app for Acer/Clevo laptops
 Fast, lightweight native C and GTK4 control center combining dual-fan
 Embedded Controller (EC) thermal management, an editable 6-point curve,
 and 15-color Clevo RGB keyboard backlight control with DKMS driver support.
 Works across GNOME, KDE Plasma, Cinnamon, XFCE, and Wayland compositors.
EOF
cp -f "$DIR/packaging/postinst" "$DEB_ROOT/DEBIAN/postinst"
cp -f "$DIR/packaging/prerm"    "$DEB_ROOT/DEBIAN/prerm"
cp -f "$DIR/packaging/postrm"   "$DEB_ROOT/DEBIAN/postrm"
chmod 755 "$DEB_ROOT" "$DEB_ROOT/DEBIAN" "$DEB_ROOT/DEBIAN/postinst" "$DEB_ROOT/DEBIAN/prerm" "$DEB_ROOT/DEBIAN/postrm"
chmod 644 "$DEB_ROOT/DEBIAN/control"
find "$DEB_ROOT/usr" "$DEB_ROOT/etc" "$DEB_ROOT/lib" -type d -exec chmod 755 {} +
dpkg-deb --root-owner-group -b "$DEB_ROOT" "$DIR/dist/${PKG}_${VER}_${DEB_ARCH}.deb"

# ── 3. Fedora / RHEL / openSUSE (.rpm) ───────────────────────────────────────
if command -v rpmbuild >/dev/null 2>&1; then
    echo "==> 3. Building .rpm package..."
    RPM_TOP="$DIR/build/rpm"
    mkdir -p "$RPM_TOP/BUILD" "$RPM_TOP/BUILDROOT" "$RPM_TOP/RPMS" "$RPM_TOP/SOURCES" "$RPM_TOP/SPECS" "$RPM_TOP/SRPMS" "$RPM_TOP/rpmdb"
    cat <<EOF > "$RPM_TOP/SPECS/${PKG}.spec"
Name:           ${PKG}
Version:        ${VER}
Release:        ${REL}
Summary:        Unified fan control & RGB keyboard backlight app for Acer/Clevo laptops
License:        GPL-3.0-or-later
URL:            https://github.com/shrey457/Acer-Control-Center
Packager:       Shreyash <https://github.com/shrey457>
Requires:       gtk4, libadwaita, libcap, polkit
Recommends:     dkms, kernel-devel
Conflicts:      clevo-keyboard, fan-control

%description
Fast, lightweight native C and GTK4 control center combining dual-fan
Embedded Controller (EC) thermal management, an editable 6-point curve,
and 15-color Clevo RGB keyboard backlight control with DKMS driver support.
Works across GNOME, KDE Plasma, Cinnamon, XFCE, and Wayland compositors.

%install
rm -rf %{buildroot}
mkdir -p %{buildroot}
cp -a ${STAGE}/* %{buildroot}/

%files
/usr/bin/acer-control-center
/usr/bin/fan-control
/usr/share/applications/${APP_ID}.desktop
/usr/share/metainfo/${APP_ID}.metainfo.xml
/usr/share/icons/hicolor/scalable/apps/${APP_ID}.svg
/usr/share/icons/hicolor/scalable/apps/acer-control-center.svg
/usr/share/icons/hicolor/scalable/status/acer-control-center-symbolic.svg
/lib/udev/rules.d/99-clevo-backlight.rules
/etc/modprobe.d/tuxedo_keyboard.conf
/etc/modules-load.d/${PKG}.conf
/usr/src/${PKG}-${VER}

%post
$(tail -n +2 "$DIR/packaging/postinst")

%preun
$(tail -n +2 "$DIR/packaging/prerm")

%postun
$(tail -n +2 "$DIR/packaging/postrm")
EOF
    rpmbuild -bb --nodeps \
        --define "_topdir $RPM_TOP" \
        --define "_tmppath /tmp" \
        --define "_dbpath $RPM_TOP/rpmdb" \
        --define "debug_package %{nil}" \
        "$RPM_TOP/SPECS/${PKG}.spec"
    cp -f "$RPM_TOP"/RPMS/*/*.rpm "$DIR/dist/${PKG}_${VER}_${RPM_ARCH}.rpm"
fi

# ── 4. Arch Linux / Manjaro (.pkg.tar.zst) ───────────────────────────────────
if command -v zstd >/dev/null 2>&1; then
    echo "==> 4. Building Arch package..."
    ARCH_ROOT="$DIR/build/arch"
    mkdir -p "$ARCH_ROOT"
    cp -a "$STAGE/." "$ARCH_ROOT/"
    INSTALLED_SIZE=$(du -sb "$ARCH_ROOT/usr" "$ARCH_ROOT/etc" "$ARCH_ROOT/lib" | awk '{s+=$1} END {print s}')
    BUILD_DATE=$(date +%s)
    cat <<EOF > "$ARCH_ROOT/.PKGINFO"
pkgname = ${PKG}
pkgbase = ${PKG}
pkgver = ${VER}-${REL}
pkgdesc = Unified fan control & RGB keyboard backlight app for Acer/Clevo laptops
url = https://github.com/shrey457/Acer-Control-Center
builddate = ${BUILD_DATE}
packager = Shreyash <https://github.com/shrey457>
size = ${INSTALLED_SIZE}
arch = ${RPM_ARCH}
license = GPL3
depend = gtk4
depend = libadwaita
depend = libcap
depend = polkit
optdepend = dkms: automatic kernel module rebuilds
conflict = clevo-keyboard
conflict = clevo-keyboard-dkms
conflict = fan-control
replaces = clevo-keyboard
replaces = fan-control
EOF
    cp -f "$DIR/packaging/acer-control-center.install" "$ARCH_ROOT/.INSTALL"
    tar --zstd -cf "$DIR/dist/${PKG}-${VER}-${REL}-${RPM_ARCH}.pkg.tar.zst" -C "$ARCH_ROOT" .PKGINFO .INSTALL usr etc lib
    cp -f "$DIR/PKGBUILD" "$DIR/dist/PKGBUILD"
fi

# ── 5. Universal tarball (.tar.gz) ───────────────────────────────────────────
echo "==> 5. Building universal tarball..."
tar -czf "$DIR/dist/${PKG}_${VER}_${DEB_ARCH}.tar.gz" -C "$STAGE" usr etc lib

# Clean intermediate staging & compiled binaries from repo root
rm -rf "$DIR/build" "$DIR/acer-control-center" "$DIR/acer-control-center-ctl" "$DIR/fan-control"

echo ""
echo "==> Done! Packages in dist/:"
ls -lh "$DIR/dist/"
