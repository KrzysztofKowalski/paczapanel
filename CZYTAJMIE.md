# paczapanel

> Natywne sterowanie pod Linuksem monitorem **Gigabyte Aorus FO32U2P** i oświetleniem RGB — OSD, LED monitora i RGB obudowy z jednej aplikacji Qt6 i CLI.

[![Licencja: MIT](https://img.shields.io/badge/Licencja-MIT-blue.svg)](LICENSE)
[![Platforma: Linux](https://img.shields.io/badge/Platforma-Linux-6c757d.svg)](#instalacja)
[![Język: C++23 / Qt6](https://img.shields.io/badge/C%2B%2B-23%20%2F%20Qt6-00599c.svg)](#architektura)

📖 Wersja angielska: [README.md](README.md)

---

## Po co to powstało

Gigabyte dostarcza monitor Aorus FO32U2P z aplikacją **Gigabyte Control Center
(GCC)** — dostępną wyłącznie na Windows. Pod Linuksem nie było sposobu, by z
jednego miejsca obsłużyć pełen zestaw funkcji monitora:

- **Ustawienia OSD** (jasność, kontrast, ostrość, preset kolorów, RGB gains,
  źródło wejścia) żyją na magistrali I²C przez DDC/CI.
- **LED RGB na tylnej paneli monitora** jest sterowany przez kontroler ITE
  8595 protokołem RGB Fusion 2.0 po USB HID.
- **RGB wentylatorów i obudowy** przechodzi przez kontroler ASUS AURA na
  płycie głównej.
- **Funkcje OSD Sidekick** (celownik, KVM, timer, tryby kolorów w grach) są
  dostępne tylko przez osobny interfejs Realtek USB HID.

Istniejące narzędzia pokrywają po kawałku — `ddcutil` dla DDC/CI, OpenRGB dla
części kontrolerów RGB, `gbmonctl` dla ścieżki Realtek — ale żadne nie
ujednoliciło ich dla tego sprzętu i żadne nie dawało natywnej aplikacji KDE
Plasma. **paczapanel wypełnia tę lukę**: jedna natywna aplikacja mówiąca
wszystkimi czterema protokołami, z CLI i GUI Qt6.

## Środowisko rozwoju

Budowane i testowane na co dzień na **Debian 13 (Trixie) z KDE Plasma 6**.
Aplikacja korzysta wyłącznie z przenośnych API Linuksa — Qt6, hidapi, ddcutil,
moduł kernela `i2c-dev` i standardowych reguł udev — więc buduje się i działa
na każdej nowej dystrybucji (Fedora, Arch, Ubuntu, openSUSE, …). Różnią się
tylko nazwy pakietów; patrz [Instalacja](#instalacja).

## Sprzęt

| Komponent | Model |
|---|---|
| Monitor | **Gigabyte Aorus FO32U2P** — 32" QD-OLED, 4K 240Hz, DP 2.1 UHBR20 |
| GPU | Sapphire AMD Radeon RX 6900 XT (Navi 21, 16GB) |
| Płyta główna | ASUS Z690 (WiFi) |
| Obudowa | Gigabyte Aorus C700 Glass |

## Architektura

```
paczapanel                ← CLI + GUI (C++23 / Qt6)
├── src/
│   ├── main.cpp              ← wejście (CLI + GUI)
│   ├── cli.cpp               ← interfejs CLI
│   ├── monitor_ddc.cpp       ← DDC/CI przez I²C (jasność, kontrast, ostrość…)
│   ├── monitor_cache.cpp     ← keszowane odczyty monitora (szybkie GUI)
│   ├── rgb_ite8595.cpp       ← ITE 8595 RGB Fusion 2.0 (LED monitora)
│   ├── rgb_aura.cpp          ← ASUS AURA (RGB płyty/obudowy)
│   ├── realtek_hid.cpp       ← Realtek USB HID (OSD Sidekick)
│   ├── hid_util.cpp          ← wspólne pomocniki HID
│   └── gui/                  ← GUI Qt6 (Display, RGB Monitora, RGB Obudowy, Gaming)
└── research/                 ← notatki badawcze protokołów (DDC/CI, Realtek, ITE, AURA)
```

Cztery niezależne ścieżki kontroli:

| Ścieżka | Transport | Urządzenie | Zakres |
|---|---|---|---|
| OSD | DDC/CI przez I²C | monitor na magistrali I²C GPU | jasność, kontrast, ostrość, preset kolorów, RGB gains, źródło wejścia |
| RGB monitora | USB HID | ITE 8595 (`048d:8295`) | kolor LED, efekty (statyczny/puls/tęcza/fala), prędkość, per-kanał |
| RGB obudowy | USB HID | ASUS AURA (`0b05:19af`) | kolor, efekty (statyczny/oddychanie/tęcza), prędkość |
| OSD Sidekick | USB HID | Realtek (`0bda:1100`) | celownik, KVM, timer, tryby kolorów w grach |

> **Uwaga:** ścieżka RGB monitora wymaga podłączonego **kabla USB upstream**
> z monitora do komputera.

## Instalacja

```bash
# 1. Zależności systemowe (Debian/Ubuntu)
sudo apt install ddcutil i2c-tools cmake g++ pkg-config \
     qt6-base-dev libhidapi-dev

# 2. Moduł kernela + trwałe ładowanie
sudo modprobe i2c-dev
echo "i2c-dev" | sudo tee /etc/modules-load.d/i2c.conf

# 3. Uprawnienia: dodaj użytkownika do grup, potem wyloguj się
sudo usermod -aG plugdev,i2c "$USER"

# 4. Reguły udev (dostęp HID bez roota — Realtek, ITE, AURA)
sudo cp install/99-pacza-hid.rules /etc/udev/rules.d/
sudo udevadm control --reload-rules
sudo udevadm trigger

# 5. Budowanie i instalacja
cmake -S . -B build
cmake --build build -j"$(nproc)"
sudo install -m 755 build/paczapanel /usr/local/bin/paczapanel

# 6. (opcjonalnie) wpis w menu KDE
mkdir -p ~/.local/share/applications
cp paczapanel.desktop ~/.local/share/applications/
update-desktop-database ~/.local/share/applications/

# 7. Sprawdzenie
sudo ddcutil detect
paczapanel display info
```

Albo użyj dołączonego instalatora, który automatyzuje kroki 1–6:

```bash
sudo ./install/install.sh
```

**Inne dystrybucje** — zastąp pakiety `apt` odpowiednikami, np. na Fedorze:
`qt6-qtbase-devel hidapi-devel ddcutil i2c-tools`, na Archu:
`qt6-base hidapi ddcutil i2c-tools`.

## Użycie — CLI

```bash
paczapanel display info                  # info o monitorze + aktualne ustawienia
paczapanel display brightness 75
paczapanel display contrast 50
paczapanel display sharpness 5
paczapanel display color 6500k
paczapanel display rgb-gains 125 126 128
paczapanel display save

paczapanel monitor-rgb info              # RGB LED monitora (wymaga USB upstream)
paczapanel monitor-rgb color FF0000      # czerwony
paczapanel monitor-rgb pulse 00FF00      # zielony puls
paczapanel monitor-rgb cycle             # tęcza
paczapanel monitor-rgb off

paczapanel case-rgb color 0000FF         # niebieski (ASUS AURA)
paczapanel case-rgb breathing FF00FF     # fioletowy oddech
paczapanel case-rgb cycle
paczapanel case-rgb off
```

## Użycie — GUI

```bash
paczapanel --gui
```

Zakładki:

- 🖥 **Display (OSD)** — jasność, kontrast, ostrość, preset kolorów, RGB gains,
  źródło wejścia.
- 💡 **RGB Monitora** — kolor LED, efekty (statyczny/puls/tęcza/fala),
  prędkość, kontrola per-kanał.
- 🏠 **RGB Obudowy** — kolor, efekty (statyczny/oddychanie/tęcza), prędkość.
- 🎮 **Gaming** — funkcje OSD Sidekick (celownik, timer, tryby gier).

## Roadmapa

- [x] Natywne GUI C++23 / Qt6 z zakładkami
- [x] Sterowanie OSD przez DDC/CI z keszowanymi odczytami
- [x] RGB monitora ITE 8595 (RGB Fusion 2.0)
- [x] RGB obudowy ASUS AURA
- [x] OSD Sidekick przez Realtek HID
- [ ] Pełne adresowanie ARGB per-dioda (obecnie kolory per-kanał)
- [ ] Efekty zaawansowane z płynnymi przejściami
- [ ] Integracja OpenRGB SDK
- [ ] Aplet panelu KDE Plasma 6 (QML + backend C++)
- [ ] Konfiguracja YAML/JSON
- [ ] Presety (dzień/noc/gaming/film)
- [ ] Interfejs D-Bus dla integracji ze środowiskiem graficznym

## Podziękowania

paczapanel opiera się na wiedzy o protokołach udokumentowanej przez community:

- [ddcutil](https://www.ddcutil.com/) — Sanford Rockowitz
- [OpenRGB](https://openrgb.org/) — Adam Honse (CalcProgrammer1) i kontrybutorzy
- [liquidctl](https://github.com/liquidctl/liquidctl) — Jonas Malaco i kontrybutorzy
- [gbmonctl](https://github.com/kelvie/gbmonctl) — kelvie
- [jackun/IT8297-rgb-controller](https://github.com/jackun/IT8297-rgb-controller)
- [Hoff Industries — Reversing the G1980TI](https://www.hoff.industries/files/reversing-the-g1980ti.pdf)

## Licencja

MIT — patrz [LICENSE](LICENSE).