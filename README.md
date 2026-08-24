# paczapanel

> Native Linux control for the **Gigabyte Aorus FO32U2P** monitor and RGB lighting — OSD, monitor LED, and case RGB from one Qt6 application and CLI.

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Platform: Linux](https://img.shields.io/badge/Platform-Linux-6c757d.svg)](#installation)
[![Language: C++23 / Qt6](https://img.shields.io/badge/C%2B%2B-23%20%2F%20Qt6-00599c.svg)](#architecture)

`paczapanel` is a small, self-contained C++23 / Qt6 application that brings
together every control surface of the FO32U2P (and compatible Gigabyte /
ASUS hardware) under Linux — without any Windows software, vendor daemon, or
cloud account.

📖 Polish version: [CZYTAJMIE.md](CZYTAJMIE.md)

---

## Why this exists

Gigabyte ships the Aorus FO32U2P with **Gigabyte Control Center (GCC)** — a
Windows-only application. On Linux there was no way to reach the monitor's
full feature set from one place:

- **OSD settings** (brightness, contrast, sharpness, color preset, RGB gains,
  input source) live on the DDC/CI I²C bus.
- The **RGB LED on the back of the monitor** is driven by an ITE 8595
  controller speaking the RGB Fusion 2.0 HID protocol.
- **Case / fan RGB** runs through the ASUS AURA controller on the motherboard.
- The **OSD Sidekick** features (crosshair, KVM, timer, game color modes) are
  exposed only over a separate Realtek USB HID interface.

Existing tools each cover a slice — `ddcutil` for DDC/CI, OpenRGB for some RGB
controllers, `gbmonctl` for the Realtek OSD path — but none unified them for
this exact hardware, and none offered a native KDE Plasma application.
**paczapanel fills that gap**: one native application that speaks all four
protocols, with both a CLI and a Qt6 GUI.

## Developed on

Built and daily-tested on **Debian 13 (Trixie) with KDE Plasma 6**. It relies
only on portable Linux APIs — Qt6, hidapi, ddcutil, the `i2c-dev` kernel
module, and standard udev rules — so it builds and runs on any modern
distribution (Fedora, Arch, Ubuntu, openSUSE, …). Only the package names
differ between distros; see [Installation](#installation).

## Hardware

| Component | Model |
|---|---|
| Monitor | **Gigabyte Aorus FO32U2P** — 32" QD-OLED, 4K 240Hz, DP 2.1 UHBR20 |
| GPU | Sapphire AMD Radeon RX 6900 XT (Navi 21, 16GB) |
| Motherboard | ASUS Z690 (WiFi) |
| Case | Gigabyte Aorus C700 Glass |

## Architecture

```
paczapanel                ← CLI + GUI (C++23 / Qt6)
├── src/
│   ├── main.cpp              ← entry point (CLI + GUI)
│   ├── cli.cpp               ← CLI interface
│   ├── monitor_ddc.cpp       ← DDC/CI over I²C (brightness, contrast, sharpness…)
│   ├── monitor_cache.cpp     ← cached monitor reads for fast GUI updates
│   ├── rgb_ite8595.cpp       ← ITE 8595 RGB Fusion 2.0 (monitor RGB LED)
│   ├── rgb_aura.cpp          ← ASUS AURA (motherboard / case RGB)
│   ├── realtek_hid.cpp       ← Realtek USB HID (OSD Sidekick)
│   ├── hid_util.cpp          ← shared HID helpers
│   └── gui/                  ← Qt6 GUI (Display, Monitor RGB, Case RGB, Gaming tabs)
└── research/                 ← protocol research notes (DDC/CI, Realtek, ITE, AURA)
```

Four independent control paths:

| Path | Transport | Device | Covers |
|---|---|---|---|
| OSD | DDC/CI over I²C | monitor on the GPU's I²C bus | brightness, contrast, sharpness, color preset, RGB gains, input source |
| Monitor RGB | USB HID | ITE 8595 (`048d:8295`) | LED color, effects (static / pulse / rainbow / wave), speed, per-channel |
| Case RGB | USB HID | ASUS AURA (`0b05:19af`) | color, effects (static / breathing / rainbow), speed |
| OSD Sidekick | USB HID | Realtek (`0bda:1100`) | crosshair, KVM, timer, game color modes |

> **Note:** the monitor RGB path requires the monitor's **USB upstream cable**
> to be connected to the PC.

## Installation

```bash
# 1. System dependencies (Debian/Ubuntu)
sudo apt install ddcutil i2c-tools cmake g++ pkg-config \
     qt6-base-dev libhidapi-dev

# 2. Kernel module + persistent load
sudo modprobe i2c-dev
echo "i2c-dev" | sudo tee /etc/modules-load.d/i2c.conf

# 3. Permissions: add your user to the relevant groups, then re-login
sudo usermod -aG plugdev,i2c "$USER"

# 4. udev rules (HID access without root — Realtek, ITE, AURA)
sudo cp install/99-pacza-hid.rules /etc/udev/rules.d/
sudo udevadm control --reload-rules
sudo udevadm trigger

# 5. Build & install
cmake -S . -B build
cmake --build build -j"$(nproc)"
sudo install -m 755 build/paczapanel /usr/local/bin/paczapanel

# 6. (optional) KDE menu entry
mkdir -p ~/.local/share/applications
cp paczapanel.desktop ~/.local/share/applications/
update-desktop-database ~/.local/share/applications/

# 7. Verify
sudo ddcutil detect
paczapanel display info
```

Or use the bundled installer, which automates steps 1–6:

```bash
sudo ./install/install.sh
```

**Other distributions** — replace the `apt` packages with their equivalents,
e.g. on Fedora: `qt6-qtbase-devel hidapi-devel ddcutil i2c-tools`, on Arch:
`qt6-base hidapi ddcutil i2c-tools`.

## Usage — CLI

```bash
paczapanel display info                  # monitor info + current settings
paczapanel display brightness 75
paczapanel display contrast 50
paczapanel display sharpness 5
paczapanel display color 6500k
paczapanel display rgb-gains 125 126 128
paczapanel display save

paczapanel monitor-rgb info              # monitor RGB LED (needs USB upstream)
paczapanel monitor-rgb color FF0000      # red
paczapanel monitor-rgb pulse 00FF00      # green pulse
paczapanel monitor-rgb cycle             # rainbow
paczapanel monitor-rgb off

paczapanel case-rgb color 0000FF         # blue (ASUS AURA)
paczapanel case-rgb breathing FF00FF     # magenta breathing
paczapanel case-rgb cycle
paczapanel case-rgb off
```

## Usage — GUI

```bash
paczapanel --gui
```

Tabs:

- 🖥 **Display (OSD)** — brightness, contrast, sharpness, color preset, RGB
  gains, input source.
- 💡 **Monitor RGB** — LED color, effects (static / pulse / rainbow / wave),
  speed, per-channel control.
- 🏠 **Case RGB** — color, effects (static / breathing / rainbow), speed.
- 🎮 **Gaming** — OSD Sidekick features (crosshair, timer, game modes).

## Roadmap

- [x] Native C++23 / Qt6 GUI with tabbed interface
- [x] DDC/CI OSD control with cached reads
- [x] ITE 8595 monitor RGB (RGB Fusion 2.0)
- [x] ASUS AURA case RGB
- [x] Realtek HID OSD Sidekick
- [ ] Full per-LED ARGB addressing (currently per-channel colors)
- [ ] Advanced effects with smooth transitions
- [ ] OpenRGB SDK integration
- [ ] KDE Plasma 6 panel applet (QML + C++ backend)
- [ ] YAML/JSON configuration
- [ ] Presets (day / night / gaming / movie)
- [ ] D-Bus interface for desktop-environment integration

## Credits

paczapanel builds on protocol knowledge documented by the community:

- [ddcutil](https://www.ddcutil.com/) — Sanford Rockowitz
- [OpenRGB](https://openrgb.org/) — Adam Honse (CalcProgrammer1) and contributors
- [liquidctl](https://github.com/liquidctl/liquidctl) — Jonas Malaco and contributors
- [gbmonctl](https://github.com/kelvie/gbmonctl) — kelvie
- [jackun/IT8297-rgb-controller](https://github.com/jackun/IT8297-rgb-controller)
- [Hoff Industries — Reversing the G1980TI](https://www.hoff.industries/files/reversing-the-g1980ti.pdf)

## License

MIT — see [LICENSE](LICENSE).