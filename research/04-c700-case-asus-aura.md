# Gigabyte Aorus C700 Case + ASUS AURA RGB

## Obudowa Aorus C700 Glass (GB-AC700G)

- **Pełna wieża** (Full Tower) z hartowanym szkłem
- **Wbudowany hub ARGB+PWM**: 3x złącza 5V ARGB, 5x PWM dla wentylatorów
- **Wentylatory**: 3x 120mm ARGB front + 2x 120mm ARGB+PWM tył
- **Panel przedni**: przyciski RGB SW i fan-speed → podłączane do USB 2.0 header na płycie głównej
- **RGB**: Hub ARGB pasywnie dystrybuuje sygnał z header ARGB płyty głównej

### Jak działa RGB w C700

```
Panel przedni C700 (przyciski) ──USB 2.0 header──▶ Płyta główna
                                                       │
Hub ARGB w C700 ◀──5V ARGB header (3-pin)──▶ ASUS AURA Controller
    │                                                (0b05:19af)
    ├── Wentylator ARGB 1 (front)                   /dev/hidraw0
    ├── Wentylator ARGB 2 (front)
    ├── Wentylator ARGB 3 (front)
    ├── Wentylator ARGB 4 (tył)
    └── Pasek LED obudowy
```

**Wniosek**: Na Linuxie, sterowanie RGB obudowy C700 odbywa się przez kontroler
**ASUS AURA** na płycie głównej. Hub ARGB w obudowie jest tylko dystrybutorem
sygnału — nie ma własnego kontrolera USB.

Przyciski na panelu przednim działają niezależnie (przełączają tryby/kolory bez
oprogramowania), ale do pełnej kontroli potrzebny jest dostęp do ASUS AURA.

## ASUS AURA LED Controller (0b05:19af)

- **VID**: 0x0B05 (ASUSTek Computer Inc.)
- **PID**: 0x19AF (AURA LED Controller)
- **Ścieżka**: `/dev/hidraw0`
- **Usage Page**: 0xFF72
- **Interface 0**: Vendor Specific Class
- **Interface 2**: HID (32-bajtowe raporty)

### Raport deskryptor HID

```
06 72 ff    Usage Page: ff72 (vendor)
09 a1       Usage: a1
a1 01       Collection: Application
  85 ec     Report ID: ec
  09 10     Usage: 10
  15 00     Logical Min: 0
  26 ff 00  Logical Max: 255
  75 08     Report Size: 8
  95 40     Report Count: 64
  81 02     Input
  09 11     Usage: 11
  ...
  91 02     Output
c0
```

### Obsługa w OpenRGB

OpenRGB ma pełne wsparcie dla ASUS AURA przez:
- `Controllers/AsusAuraUSBController/`
- `Controllers/AsusAuraCoreController/`
- `RGBController_AsusAuraUSB.*`

### Alternatywy Linux

| Narzędzie | Wsparcie ASUS AURA |
|---|---|
| **OpenRGB** | ✅ Pełne (efekty, per-header, ARGB) |
| **liquidctl** | ✅ (`aura_led` driver) |
| **asusctl** | ✅ (laptopy ROG) |

## Plan kontroli RGB C700

1. Do sterowania LED obudowy C700 → użyć ASUS AURA przez `src/rgb_aura.py`
2. Do sterowania LED monitora → użyć ITE 8595 przez `src/rgb_ite8595.py`
3. Do ustawień OSD monitora → użyć DDC/CI przez `src/monitor_ddc.py`
   lub Realtek HID przez `src/realtek_hid.py`

## AURA SDK / Reverse Engineering

- AURA SDK jest dostępny od ASUS dla developerów
- OpenRGB ma kompletny protokół: [AsusAuraUSBController](https://gitlab.com/CalcProgrammer1/OpenRGB/-/tree/master/Controllers/AsusAuraUSBController)
- Format raportów: Report ID 0xEC, 65 bajtów
- Strefy LED są mapowane na podstawie DMI (nazwa płyty)
