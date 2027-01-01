# Maintainer: Shreyash <https://github.com/shrey457>
pkgname=acer-control-center
pkgver=1.2.0
pkgrel=1
pkgdesc="Unified dual-fan EC control, thermal curve editor, and RGB keyboard backlight app for Acer/Clevo laptops"
arch=('x86_64')
url="https://github.com/shrey457/Acer-Control-Center"
license=('GPL3')
depends=('gtk4' 'libadwaita' 'libcap' 'polkit' 'dkms')
makedepends=('gcc' 'make' 'pkgconf')
conflicts=('clevo-keyboard' 'clevo-keyboard-dkms' 'fan-control')
replaces=('clevo-keyboard' 'fan-control')
install=packaging/acer-control-center.install
source=()

build() {
    cd "$startdir"
    make all
    make strip
}

package() {
    cd "$startdir"
    make DESTDIR="$pkgdir" PREFIX=/usr install
}
