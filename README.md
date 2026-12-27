# Acer Control Center for Linux

A single, lightweight desktop app that brings **dual-fan cooling control**, a **custom thermal curve editor**, and **RGB keyboard backlight control** together for Acer and Clevo laptops running Linux.

Built in pure **C** and **GTK4** — no Python runtime, no heavy background daemons, instant startup, and only **~54 MB RSS (~16 MB real PSS)** using CPU Cairo rendering so your dedicated GPU stays asleep.

## Preview

![Acer Control Center — Curve Editor & GNOME HIG icon in Ubuntu dock](screenshot.png)

---

## Features

- **Fans Dashboard**
  - Live **CPU & GPU temperature** gauges with **fan duty (%)** and **RPM** readouts
  - Four quick modes: **Automatic**, **Maximum (100%)**, **Quiet (Zero-RPM)**, and **Custom**
  - Collapsible manual speed sliders (linked or independent) and one-click **Firmware Reset**
  - Live **60-second temperature trend chart**
- **Thermal Curve Editor**
  - Editable 6-point temperature-to-fan-speed curve with live graph preview
  - One-click presets: **Silent**, **Balanced**, and **Aggressive**
- **Keyboard Backlight**
  - Live keyboard preview showing your current color and brightness
  - **15 standard OEM colors** with brightness slider, preset buttons, and instant power toggle
  - Real-time sync with physical `Fn` keyboard backlight keys
  - Closing the window **keeps your backlight on** as you left it
- **Adapts to Your Desktop**
  - Automatically follows your system **light or dark theme** on GNOME, KDE Plasma, Cinnamon, XFCE, MATE, LXQt, Sway, and Hyprland (X11 & Wayland)

---

## Tested Hardware

| Laptop | Status |
| :--- | :--- |
| **Acer Aspire 7 (A715-79G / Clevo base)** | ✅ **Tested & verified** |
| Other Clevo / TUXEDO / Sager backlit laptops | Compatible (uses standard EC & WMI interfaces) |

> **Note:** This unified package replaces the standalone `clevo-keyboard` and `fan-control` packages so they don't fight over the same kernel modules or `/usr/bin/fan-control`.

---

## Installation

Download the package for your distro from the [Releases](https://github.com/shrey457/Acer-Control-Center/releases) page (or build locally with `./package.sh`):

### Ubuntu / Debian / Linux Mint (`.deb`)

```bash
sudo apt install ./dist/acer-control-center_1.0.0_amd64.deb
```

### Fedora / RHEL / openSUSE (`.rpm`)

```bash
sudo dnf install ./dist/acer-control-center_1.0.0_x86_64.rpm
```

### Arch Linux / Manjaro (`.pkg.tar.zst`)

```bash
sudo pacman -U ./dist/acer-control-center-1.0.0-1-x86_64.pkg.tar.zst
```

### Build & Install from Source

Make sure you have `gcc`, `make`, `pkg-config`, GTK4 development headers (`libgtk-4-dev` / `gtk4-devel` / `gtk4`), `libcap` tools, and your kernel headers installed:

```bash
sudo ./install.sh
```

To rebuild all distribution packages locally:

```bash
./package.sh
```

---

## Secure Boot & Fan Control

Linux Kernel Lockdown blocks direct Embedded Controller (EC) I/O port writes while **UEFI Secure Boot** is turned on. If the app shows a **Locked (Secure Boot)** banner:

1. Reboot into your laptop's BIOS/UEFI settings.
2. Disable **Secure Boot**.
3. Save and boot back into Linux — fan control will unlock automatically.

Keyboard backlight control works through the kernel driver and does not require disabling Secure Boot (on Secure Boot systems, you may need to enroll a MOK key for unsigned DKMS modules).

---

## Keyboard Shortcuts

| Shortcut | Action |
| :--- | :--- |
| `1` / `2` / `3` / `4` | Switch fan mode (Auto / Max / Quiet / Custom) on **Fans** tab |
| `R` | Reset fans to EC firmware auto control |
| `↑` / `↓` | Adjust keyboard brightness on **Keyboard** tab |
| `Space` | Toggle keyboard backlight on/off on **Keyboard** tab |
| `C` | Cycle keyboard backlight color on **Keyboard** tab |
| `Esc` | Quit app (leaves backlight on) |

---

## Command-Line Usage

You can script fans and lighting without opening the window:

```bash
acer-control-center --status              # Show temps, fans, driver, brightness & color
acer-control-center --fan auto            # Firmware automatic fan control
acer-control-center --fan max             # 100% cooling
acer-control-center --fan quiet           # 0% silent mode
acer-control-center --fan 65              # Set both fans to 65%
acer-control-center --color cyan          # Set keyboard color (name or #RRGGBB)
acer-control-center --brightness 180      # Set keyboard brightness (0..255)
acer-control-center --on / --off          # Toggle keyboard backlight power
```

---

## Clean Uninstallation

Uninstalling cleanly stops the app, restores fans to EC firmware auto control, **turns off the keyboard backlight LEDs**, unloads all 5 kernel modules, removes the DKMS registration, and refreshes icon/desktop caches:

```bash
# Ubuntu / Debian / Mint
sudo apt purge acer-control-center

# Fedora
sudo dnf remove acer-control-center

# Arch Linux
sudo pacman -R acer-control-center

# Source install
sudo ./uninstall.sh
```

---

## Under the Hood

- **Pure C + GTK4 + Cairo** — compiles to a tiny native binary with no interpreter overhead; defaults to CPU Cairo rendering (`GSK_RENDERER=cairo`, overridable) to skip ~120+ MB of Vulkan/LLVM/NVIDIA shader stacks and keep hybrid dGPUs asleep.
- **EC-first thermal polling** — reads the GPU temperature directly from the Embedded Controller register before falling back to `hwmon`, and skips `nvidia-smi` whenever the dedicated GPU is suspended.
- **Least-privilege architecture** — only the small `fan-control` helper receives `CAP_SYS_RAWIO` for EC port access (`0x62`/`0x66`). The GUI runs as a normal user, invokes `fan-control` via shell-free `fork()`/`execv()`, and writes keyboard `sysfs` nodes granted via `udev`.
- **Cross-DE integration** — reads `org.freedesktop.appearance` `color-scheme` over the XDG Desktop Portal D-Bus interface and uses reverse-DNS desktop/icon IDs (`io.github.shrey457.AcerControlCenter`) for crisp dock matching on Wayland and X11.
- **DKMS kernel drivers** — bundles fixed `tuxedo_keyboard`, `clevo_acpi`, `clevo_wmi`, `uniwill_wmi`, and `tuxedo_io` sources (including bounds checks and ACPI leak fixes) so backlight support survives kernel updates.

---

## License

Licensed under the [GPL-3.0](LICENSE) license.
