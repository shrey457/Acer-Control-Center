<div align="center">
  <img src="assets/acer-control-center.svg" alt="Acer Control Center logo" width="128" />

  <h1>Acer Control Center</h1>

  <p>Fan control, fan curves, keyboard backlighting, and battery charge limits for Acer & Clevo laptops on Linux. Built in C, GTK4, and libadwaita.</p>

  <p>
    <a href="https://github.com/shrey457/Acer-Control-Center/releases"><img src="https://img.shields.io/github/v/release/shrey457/Acer-Control-Center?style=flat" alt="Latest release" /></a>
    <a href="https://github.com/shrey457/Acer-Control-Center/releases"><img src="https://img.shields.io/github/downloads/shrey457/Acer-Control-Center/total?style=flat" alt="Total downloads" /></a>
    <a href="https://github.com/shrey457/Acer-Control-Center/stargazers"><img src="https://img.shields.io/github/stars/shrey457/Acer-Control-Center?style=flat" alt="GitHub stars" /></a>
    <a href="https://github.com/shrey457/Acer-Control-Center/commits"><img src="https://img.shields.io/github/last-commit/shrey457/Acer-Control-Center?style=flat" alt="Last commit" /></a>
    <a href="LICENSE"><img src="https://img.shields.io/github/license/shrey457/Acer-Control-Center?style=flat" alt="GPL-3.0 license" /></a>
  </p>

  <p>
    <img src="https://img.shields.io/badge/Linux-FCC624?style=flat&logo=linux&logoColor=black" alt="Linux" />
    <img src="https://img.shields.io/badge/C-A8B9CC?style=flat&logo=c&logoColor=black" alt="C" />
  </p>

  <p>
    <a href="#install">Install</a> &bull;
    <a href="#cli">CLI</a> &bull;
    <a href="#warnings">Warnings</a> &bull;
    <a href="https://github.com/shrey457/Acer-Control-Center/releases">Releases</a> &bull;
    <a href="https://github.com/shrey457/Acer-Control-Center/issues">Report a Bug</a>
  </p>
</div>

## Why I Made This

I dual-boot Windows 11 and Linux on my Acer Aspire 7 (`A715-79G`). On Windows you already get Acer's Control Center for fans, keyboard lights, and battery capping. On Linux there was nothing like that for this laptop, so I kept having to live with firmware defaults or dig around with separate tools. I built this app for my own machine so I could handle all of it from one native GTK4 window.

If this saves you from rebooting back into Windows every time you want to tweak your fan curve or cap your battery, please give the repo a star so other Acer and Clevo Linux users can find it.

## What It Does

* **Fans:** Shows CPU and GPU temperatures, fan duty percentage, and RPM. I put in Auto, Max, Quiet (0%), and manual sliders (linked or separate), plus a reset button to hand control back to the firmware. There's also a 60-second temperature graph.
* **Curve:** Lets you drag any of the 6 points directly on the graph (or edit them below), or pick from Silent, Balanced, and Aggressive presets.
* **Keyboard:** Live preview of the backlight, brightness slider with presets, power toggle, and 15 built-in Clevo colors. It stays in sync with the `Fn` backlight keys, and closing the window leaves your lights on.
* **Battery:** Shows charge level, charging status, battery health percentage, and full/design capacity (or cycle count if your firmware actually reports it). You can switch between Battery Health (80% cap, restarts below 70%), Full Charge (100%), and custom start/stop thresholds.

It follows your system light or dark theme on GNOME, KDE, Cinnamon, XFCE, and Wayland compositors.

## Hardware

I built and tested this on my **Acer Aspire 7 (A715-79G, BIOS 1.14RA1)** running Ubuntu 26.10. Other Clevo, TUXEDO, and Sager laptops that share the same EC registers and WMI interface should work too, though I can't test every model myself.

This package replaces the standalone `clevo-keyboard` and `fan-control` packages because they share the same kernel modules and `/usr/bin/fan-control` helper.

## Warnings

* Battery charge limiting uses Clevo's FlexiCharger WMI commands (`0x76` / `0x77`). I checked those against the Acer Aspire 7 (A715-79G, BIOS `1.14RA1`) DSDT and tested them on my laptop. On other models, the control only appears if the firmware responds with valid values, otherwise the tab stays read-only.
* Charge limits are stored inside the laptop firmware and stay active after reboot or shutdown. If anything acts weird, switch back to Full Charge (100%) in the app or reset the option in BIOS.
* I clamp thresholds to safe bounds (`10 <= start < stop <= 100`, `stop >= 50`).
* Fan control writes directly to the Embedded Controller (`0x62` / `0x66`). Use it at your own risk on untested laptops, and keep an eye on your temps if you set low custom fan speeds.
* Some Clevo batteries always report `0` for `cycle_count` from the BIOS, so I fall back to showing full/design capacity (`mAh`) when cycle count is `0`.
* The percentage in the app can differ by 1% from GNOME's top bar while charging because I read `/sys/class/power_supply/BAT0/capacity` directly while GNOME reads from `upower`.

## Install

Grab the package for your distro from the [Releases](https://github.com/shrey457/Acer-Control-Center/releases) page:

```bash
# Ubuntu / Debian / Mint
sudo apt install ./acer-control-center_1.2.0_amd64.deb

# Fedora / RHEL / openSUSE
sudo dnf install ./acer-control-center_1.2.0_x86_64.rpm

# Arch / Manjaro
sudo pacman -U ./acer-control-center-1.2.0-1-x86_64.pkg.tar.zst
```

If you're upgrading from `1.0.0`, reboot once (or reload the `tuxedo_keyboard` module) so the updated kernel driver exposes the battery charge limit controls.

### Build from source

You'll need `gcc`, `make`, `pkg-config`, GTK4 and libadwaita dev headers, `libcap` tools, and kernel headers for your running kernel.

```bash
sudo ./install.sh
```

To build the `.deb`, `.rpm`, Arch, and tarball packages yourself:

```bash
./package.sh
```

## Secure Boot

Linux blocks direct EC port access when Secure Boot is turned on (kernel lockdown). If you see a Secure Boot banner in the app, reboot into BIOS/UEFI, disable Secure Boot, and boot back into Linux to unlock fan control.

Keyboard backlighting and battery charge limits go through the kernel module instead, though Secure Boot systems may need you to enroll a MOK key for unsigned DKMS modules.

## CLI

I also added CLI flags so you can script things or skip opening the GUI:

```bash
acer-control-center --status
acer-control-center --fan auto          # or max, quiet, reset, 0-100
acer-control-center --color cyan        # color name or #RRGGBB
acer-control-center --brightness 180    # 0-255
acer-control-center --on
acer-control-center --off
acer-control-center --battery-status
acer-control-center --battery-limit 80  # 50-99 enables cap, 100 disables
```

## Uninstall

Uninstalling stops the app, resets the fans back to firmware auto, turns off the keyboard LEDs, unloads the kernel modules, removes the DKMS entry, and refreshes your desktop/icon caches.

```bash
sudo apt purge acer-control-center     # Debian / Ubuntu / Mint
sudo dnf remove acer-control-center    # Fedora
sudo pacman -R acer-control-center     # Arch
sudo ./uninstall.sh                    # Source install
```

## How I Built It

* I isolated raw EC I/O (`0x62`/`0x66`) inside `/usr/bin/fan-control` using `CAP_SYS_RAWIO`. The GUI runs unprivileged and calls it directly with `fork()`/`execv()`.
* I read GPU temperature from the EC first and `hwmon` second. `nvidia-smi` only runs as a throttled fallback when the dedicated GPU isn't suspended.
* I forced Cairo rendering in GTK4 (`GSK_RENDERER=cairo`) by default so a simple settings window doesn't wake up Vulkan or the dedicated GPU. You can override it with that env var if you want.
* For battery charge control, I expose `battery_charge_mode` and `battery_charge_thresholds` under `/sys/devices/platform/tuxedo_keyboard/` using `clevo_evaluate_method()` (`0x76` / `0x77`). On non-Clevo laptops, it falls back to `/sys/class/power_supply/BAT*/charge_control_end_threshold` if that exists.
* I bundled DKMS sources for `tuxedo_keyboard`, `clevo_acpi`, `clevo_wmi`, `uniwill_wmi`, and `tuxedo_io` (with bounds-check and ACPI free fixes) so backlight and battery limit support survive kernel updates.

## Support

If this works on your laptop or saved you some headaches, **drop a star on this repo**! Bug reports and hardware test results from other Acer or Clevo models are also welcome in [Issues](https://github.com/shrey457/Acer-Control-Center/issues).

## License

[GPL-3.0](LICENSE)
