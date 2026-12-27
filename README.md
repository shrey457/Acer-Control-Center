# Acer Control Center

A desktop app for controlling dual cooling fans, fan curves, and keyboard backlighting on Acer and Clevo laptops running Linux. Written in C and GTK4.

![Acer Control Center curve editor](screenshot.png)

## What it does

- **Fans:** shows CPU and GPU temperatures, fan duty percentage, and RPM. Lets you switch between Auto, Max, Quiet (0%), and manual sliders (linked or separate), with a reset button to hand control back to the firmware. Includes a 60-second temperature graph.
- **Curve:** edit a 6-point temperature-to-fan-speed curve, or pick from Silent, Balanced, and Aggressive presets.
- **Keyboard:** live preview of the backlight, brightness slider with presets, power toggle, and 15 built-in Clevo colors. Stays in sync with the `Fn` backlight keys, and closing the window leaves the lights on.

Follows your system light or dark theme on GNOME, KDE, Cinnamon, XFCE, and Wayland compositors.

## Hardware

Tested on an **Acer Aspire 7 (A715-79G)** running Ubuntu 26.10. Other Clevo, TUXEDO, and Sager laptops that share the same EC registers and WMI backlight interface should work as well.

This package replaces the standalone `clevo-keyboard` and `fan-control` packages because they share the same kernel modules and `/usr/bin/fan-control` helper.

## Install

Grab the installer for your distro from the [Releases](https://github.com/shrey457/Acer-Control-Center/releases) page:

```bash
# Ubuntu / Debian / Mint
sudo apt install ./acer-control-center_1.0.0_amd64.deb

# Fedora / RHEL / openSUSE
sudo dnf install ./acer-control-center_1.0.0_x86_64.rpm

# Arch / Manjaro
sudo pacman -U ./acer-control-center-1.0.0-1-x86_64.pkg.tar.zst
```

### From source

You'll need `gcc`, `make`, `pkg-config`, GTK4 dev headers, `libcap` tools, and kernel headers for your running kernel.

```bash
sudo ./install.sh
```

To build the `.deb`, `.rpm`, Arch, and tarball packages yourself:

```bash
./package.sh
```

## Secure Boot

Linux blocks direct EC port access when Secure Boot is enabled (kernel lockdown). If the app shows a Secure Boot banner, reboot into BIOS/UEFI, disable Secure Boot, and boot back into Linux to unlock fan control.

Keyboard backlighting goes through the kernel module instead, though Secure Boot systems may require enrolling a MOK key for unsigned DKMS modules.

## Shortcuts

| Key | Action |
| :--- | :--- |
| `1` / `2` / `3` / `4` | Auto / Max / Quiet / Custom fan mode (Fans tab) |
| `R` | Reset fans to firmware auto |
| `↑` / `↓` | Adjust backlight brightness (Keyboard tab) |
| `Space` | Toggle backlight on/off (Keyboard tab) |
| `C` | Next backlight color (Keyboard tab) |
| `Esc` | Quit |

## CLI

```bash
acer-control-center --status
acer-control-center --fan auto        # or max, quiet, reset, 0-100
acer-control-center --color cyan      # color name or #RRGGBB
acer-control-center --brightness 180  # 0-255
acer-control-center --on
acer-control-center --off
```

## Uninstall

Uninstalling stops the app, resets fans to firmware auto, turns off the keyboard LEDs, unloads the kernel modules, removes the DKMS entry, and refreshes the desktop/icon caches.

```bash
sudo apt purge acer-control-center     # Debian / Ubuntu / Mint
sudo dnf remove acer-control-center    # Fedora
sudo pacman -R acer-control-center     # Arch
sudo ./uninstall.sh                    # Source install
```

## Notes on how it works

- Raw EC I/O (`0x62`/`0x66`) is isolated inside `/usr/bin/fan-control` via `CAP_SYS_RAWIO`. The GUI runs unprivileged and calls it directly with `fork()`/`execv()`.
- GPU temperature is read from the EC first and `hwmon` second. `nvidia-smi` is only called as a throttled fallback when the dedicated GPU isn't suspended.
- GTK4 renders with Cairo (`GSK_RENDERER=cairo`) by default so it doesn't spin up Vulkan or the dedicated GPU for a simple settings window. You can override it with the env var.
- Bundles DKMS sources for `tuxedo_keyboard`, `clevo_acpi`, `clevo_wmi`, `uniwill_wmi`, and `tuxedo_io` (with bounds-check and ACPI free fixes) so backlight support survives kernel updates.

## License

[GPL-3.0](LICENSE)
