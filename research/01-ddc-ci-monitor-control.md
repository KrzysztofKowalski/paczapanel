# Monitor Control via DDC/CI

## Podstawy

DDC/CI (Display Data Channel/Command Interface) to standard VESA umożliwiający sterowanie
ustawieniami monitora przez kabel wideo (DP/HDMI/DVI/VGA). Komunikacja odbywa się po
magistrali I2C, gdzie monitor nasłuchuje jako slave pod adresem **0x37**.

## ddcutil — główne narzędzie

```bash
sudo apt install ddcutil i2c-tools
sudo modprobe i2c-dev
sudo usermod -a -G i2c $USER
```

### Podstawowe komendy

```bash
ddcutil detect                    # wykryj monitory
ddcutil capabilities              # lista wspieranych VCP kodów
ddcutil getvcp 10                 # odczytaj jasność
ddcutil setvcp 10 75              # ustaw jasność na 75
ddcutil getvcp all                # odczytaj wszystkie wartości
```

## VCP kody dla FO32U2P

| Kod | Funkcja | Wartości | Status |
|---|---|---|---|
| 0x10 | **Brightness** | 0–100 | ✅ działa |
| 0x12 | **Contrast** | 0–100 | ✅ działa |
| 0x14 | **Color Preset** | sRGB, Native, 5000K–9300K, User | ✅ działa |
| 0x16/18/1A | **RGB Gain** (Red/Green/Blue) | 0–100+ | ✅ działa |
| 0x60 | **Input Source** | DP-1, DP-2, HDMI-1, VGA-1, DVI-1 | ✅ działa |
| 0x62 | **Audio Volume** | 0–100 | ✅ działa |
| 0x6C/6E/70 | **Black Level** (R/G/B) | 0–100 | ✅ działa |
| 0x87 | **Sharpness** | Filter function | ✅ działa |
| 0x86 | **Display Scaling** | | ✅ działa |
| 0xCA | **OSD Control** | | ✅ działa |
| 0xCC | **OSD Language** | EN, FR, DE, JP, ES, CN, TW | ✅ działa |
| 0xD6 | **Power Mode** | On, Standby, Off | ✅ działa |
| 0xFD | **Manufacturer Specific** | | ✅ odczyt |
| 0xFF | **Manufacturer Specific** | Unsupported | ❌ |
| 0xC6 | **Application Enable Key** | 0x005A | ✅ |
| 0xC8 | **Display Controller** | RealTek | ✅ |
| 0xC9 | **Firmware Level** | 0.1 | ✅ |

## ddcutil Python API (przez subprocess)

Moduł `src/monitor_ddc.py` zapewnia:

```python
from monitor_ddc import (
    detect_monitors, get_monitor_state,
    set_brightness, set_contrast, set_sharpness,
    set_color_preset, set_rgb_gains, set_input_source,
    ColorPreset, InputSource
)

# Ustaw jasność
set_brightness(75)

# Ustaw preset kolorów
set_color_preset(ColorPreset.K6500)

# Ustaw RGB gains
set_rgb_gains(red=125, green=126, blue=128)
```

## Alternatywy

### ddccontrol + ddccontrol-db

Baza profili monitorów w XML. Dla Gigabyte istnieje tylko jeden profil: **GBT2706.xml**
(Aorus FI27Q). Dla FO32U2P trzeba stworzyć własny profil.

### ddcci-dkms

Sterownik kernela eksponujący zewnętrzne monitory przez standardowy interfejs backlight,
dzięki czemu DE (KDE, GNOME) mogą sterować jasnością bez zewnętrznych narzędzi.

```bash
sudo apt install ddcci-dkms
```

### KDE Plasma 6.2+ natywnie

Plasma 6.2+ ma wbudowaną obsługę DDC/CI przez PowerDevil + libddcutil.
Wymaga: ddcutil + grupa i2c + `POWERDEVIL_NO_DDCUTIL=1` (aby wyłączyć jeśli przeszkadza).

## Źródła

- [ddcutil.com](http://www.ddcutil.com/)
- [github.com/rockowitz/ddcutil](https://github.com/rockowitz/ddcutil)
- [Monitor Control Command Set (MCCS) - Wikipedia](https://en.wikipedia.org/wiki/Monitor_Control_Command_Set)
