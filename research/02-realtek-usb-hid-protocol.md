# Realtek USB HID — Protokół kontroli monitora (gbmonctl)

## Urządzenie

- **VID**: 0x0BDA (Realtek Semiconductor Corp.)
- **PID**: 0x1100 (HID Device)
- **Ścieżka**: `/dev/hidraw11`
- **Usage Page**: 0xFFDA (vendor-specific)
- **Usage**: 0xDA

## Źródło

Protokół został zreverse-engineeringowany przez **kelvie** w projekcie
[gbmonctl](https://github.com/kelvie/gbmonctl) dla monitora Gigabyte M32U.
FO32U2P używa tego samego układu Realtek i tego samego protokołu.

## Format pakietu

- **Długość**: 193 bajty (1 bajt paddingu + 192 bajty danych)
- **Typ**: HID report (SET_REPORT, bRequest=0x09, wValue=0x0200)

```
Offset  Rozmiar  Wartość        Opis
------  ------   --------       ----
0x00    1        0x00           Report ID / padding
0x01    2        0x40 0xC6      Magic header
0x03    4        ??             (unknown)
0x07    5        0x20 0x00      Fixed values
                 0x6E 0x00
                 0x80
0x0C    52       ??             (unknown / padding)
0x40    1        0x51           Preamble byte 1
0x41    1        0x81+N         Preamble byte 2 (długość wiadomości + 0x81)
0x42    1        0x03           Preamble byte 3 (write = 0x03, read = 0x01)
0x43    N        [property]     Kod właściwości (uint16 big-endian)
                  [value]       Wartość (uint16 big-endian)
koniec  1        checksum       Nibble checksum
```

### Checksum

```python
def checksum(msg: bytes) -> int:
    lower = 0x6
    for b in msg:
        lower ^= b
    lower &= 0xF
    return lower + ((msg[-1] ^ 0xC0) & 0xF0)
```

## Właściwości (Property Codes)

### Standardowe (VCP)

| Kod | Nazwa | Zakres | Opis |
|---|---|---|---|
| 0x10 | brightness | 0–100 | Jasność |
| 0x12 | contrast | 0–100 | Kontrast |
| 0x87 | sharpness | 0–10 | Ostrość |
| 0x62 | volume | 0–100 | Głośność audio |

### Rozszerzone (Gigabyte-specific)

| Kod | Nazwa | Zakres | Opis |
|---|---|---|---|
| 0xE003 | colour-mode | 0–3 | 0=cool, 1=normal, 2=warm, 3=user |
| 0xE004 | rgb-red | 0–100 | Składowa czerwona (tryb user) |
| 0xE005 | rgb-green | 0–100 | Składowa zielona (tryb user) |
| 0xE006 | rgb-blue | 0–100 | Składowa niebieska (tryb user) |
| 0xE00B | low-blue-light | 0–10 | Redukcja niebieskiego światła |
| 0xE022 | refresh-rate | 0–1 | Nakładka częstotliwości |
| 0xE023 | timer | 0–2 | 0=off, 1=start, 2=countdown |
| 0xE026 | timer-set | 0x0000–0x633C | Minuty:Sekundy |
| 0xE027 | timer-pause | 0–1 | Pauza/Wznów |
| 0xE028 | counter | 0–1 | Licznik gamingowy |
| 0xE02A | counter-value | 0–99 | Wartość licznika |
| 0xE02B | timer-location | 0x0000–0x0102 | Pozycja timera |
| 0xE037 | crosshair | 0–4 | Celownik (0=off, 1-4=style) |
| 0xE069 | kvm-switch | 0–1 | Przełącznik KVM |

## Uwagi

- **rgb-red/green/blue** (0xE004-0xE006) to kalibracja kolorów monitora w trybie
  "user-defined", a NIE sterowanie LED RGB na obudowie monitora!
- Do sterowania LED RGB monitora służy kontroler ITE 8595 (osobny protokół).
- Ten protokół zapewnia dostęp do funkcji OSD, które mogą nie być dostępne przez DDC/CI.
- Fizycznie wymaga podłączenia kabla USB upstream z monitora do komputera.
