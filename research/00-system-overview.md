# System Overview — Debian RGB Project

## Sprzęt

| Komponent | Model | Interfejs |
|---|---|---|
| Monitor | **Gigabyte Aorus FO32U2P** (QD-OLED, 32", 4K, 240Hz, **DP 2.1 UHBR20**) | DP 2.1, HDMI 2.1, USB-C (DP Alt + 65W PD), USB Hub, KVM |
| Płyta główna | **ASUS Z690 (z WiFi)** | LGA1700, DDR5, PCIe 5.0, WiFi 6E |
| Obudowa | **Gigabyte Aorus C700** | Full Tower, RGB |
| GPU | **Sapphire AMD Radeon RX 6900 XT** (Navi 21, 16GB VRAM) | PCIe 4.0, PCI ID: 1002:73BF, Subsystem: 1DA2:440E |
| System | **Debian 13 Trixie** | Kernel 6.12.101+deb13-amd64 |

## Wykryte urządzenia USB (istotne dla projektu)

```
  (0b05:19af) ASUS AURA LED Controller    → płyta główna RGB
  (0bda:5411) Realtek RTS5411 Hub         → hub USB w monitorze
  ├─ (048d:8295) ITE Device(8595)         → RGB LED monitora
  └─ (0bda:1100) Realtek HID Device       → OSD monitora (Sidekick)
```

## Magistrale I2C (DDC/CI)

Numeracja busów I2C zależy od systemu — monitor FO32U2P pojawia się na jednym
z busów AMDGPU DM (np. `/dev/i2c-11`). Identyfikuj go przez:

```bash
sudo ddcutil detect    # pokaże, na którym /dev/i2c-N jest monitor
```

## Architektura kontroli

```
┌─────────────────────────────────────────────────────┐
│ Monitor FO32U2P                                     │
│                                                     │
│  ┌──────────────────┐  ┌──────────────────────────┐ │
│  │ Ustawienia OSD   │  │ RGB LED (tył monitora)   │ │
│  │ (jasność, kontrast│  │                          │ │
│  │  ostrość, itp.)  │  │ ITE 8595 (048d:8295)    │ │
│  │                  │  │ /dev/hidraw10            │ │
│  │ DDC/CI: I2C 0x37│  │ Protokół: RGB Fusion 2  │ │
│  │ /dev/i2c-11      │  │ Usage: 0xFF89:0xCC      │ │
│  └──────────────────┘  └──────────────────────────┘ │
│                                                     │
│  ┌──────────────────────────────────────────────┐   │
│  │ Zaawansowane OSD + Firmware                   │   │
│  │ Realtek HID (0bda:1100) /dev/hidraw11        │   │
│  │ Protokół gbmonctl: 192-byte HID reports      │   │
│  └──────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────┘

┌─────────────────────────────────────────────────────┐
│ Obudowa C700 + Płyta ASUS Z690                      │
│                                                     │
│  ┌──────────────────────────────────────────────┐   │
│  │ RGB wentylatory + LED obudowy                 │   │
│  │ → Podłączone do header ARGB na płycie         │   │
│  │ → Kontroler ASUS AURA (0b05:19af)            │   │
│  │ /dev/hidraw0                                  │   │
│  └──────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────┘
```
