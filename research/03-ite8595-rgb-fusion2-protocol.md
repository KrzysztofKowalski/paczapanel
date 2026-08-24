# ITE 8595 RGB Fusion 2.0 — Protokół USB HID

## Urządzenie

- **VID**: 0x048D (Integrated Technology Express, Inc.)
- **PID**: 0x8295 (ITE Device 8595)
- **Ścieżka**: `/dev/hidraw10`
- **Usage Page**: 0xFF89 (vendor-specific)
- **Usage**: 0xCC (RGB control)
- **Firmware**: 0.0.4.0
- **Lokalizacja**: Za hubem Realtek RTS5411 (prawdopodobnie w monitorze)

## Kompatybilność

Ten sam protokół jest używany przez kontrolery:

| PID | Chip | Występowanie |
|---|---|---|
| 0x8295 | ITE 8595 | Monitor FO32U2P (RGB LED) |
| 0x8297 | ITE 8297 | Płyty główne X570/B550 Aorus |
| 0x5702 | ITE 5702 | Płyty główne Z490/B760M Aorus |
| 0x5711 | ITE 5711 | Nowsze płyty Aorus |
| 0x8950 | ITE 8950 | Niektóre płyty |
| 0xA100 | GC-USB | Akcesorium Gigabyte (VID 0x0414) |

## Źródła

- [OpenRGB Wiki: Gigabyte RGB Fusion 2.0](https://gitlab.com/OpenRGBDevelopers/OpenRGB-Wiki/-/blob/stable/Device-Documentation/Gigabyte-RGB-Fusion-2.0.md)
- [jackun/IT8297-rgb-controller](https://github.com/jackun/IT8297-rgb-controller)
- [liquidctl rgb_fusion2 driver](https://github.com/liquidctl/liquidctl/blob/main/liquidctl/driver/rgb_fusion2.py)

## Format komunikacji

- **Typ**: HID Feature Report (Set_Report/Get_Report)
- **Rozmiar**: 65 bajtów (1 bajt Report ID 0xCC + 64 bajty danych)
- **Kierunek**: Host → Device (feature report)

### Inicjalizacja

```
Send: [0xCC, 0x60, 0x00, 0x00, 0x00...]  (65 bajtów)
Recv: [0xCC, product, dev_num, strip_detect,
       fw_ver(4), led_count_high, led_count_low,
       support_cmd_flag, ?, str_product(28),
       cal_spare0(4), cal_strip0(4), cal_strip1(4),
       rgb_cali(4), chip_id(4), cal_spare1(4)]
```

Odpowiedź z ITE 8595 w FO32U2P:
```
cc 03 00 02 00 00 04 00 00 00 00 00 00 00 00 00
00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
00 00 00 00 00 00 00 00 00 00 00 00 01 02 00 00
00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
```

### Struktura IT8297Report

```c
struct IT8297Report {
    uint8_t  report_id;          // 0xCC
    uint8_t  product;            // 0x03
    uint8_t  device_num;         // 0x00
    uint8_t  strip_detect;       // 0x02
    uint32_t fw_ver;             // 0x00040000 → 0.0.4.0
    uint8_t  curr_led_count_high;
    uint8_t  curr_led_count_low;
    uint8_t  strip_ctrl_length1;
    uint8_t  support_cmd_flag;   // 0x00 (brak obsługi zapisu)
    char     str_product[28];    // pusta nazwa
    uint32_t cal_spare0;
    uint32_t cal_strip0;
    uint32_t cal_strip1;
    uint32_t rgb_cali;
    uint32_t chip_id;
    uint32_t cal_spare1;
};
```

## Komendy

### Adresacja kanałów LED

| Kanał | Adres (addr1) | Maska (addr2) |
|---|---|---|
| LED1 (D_LED1 / 5V ARGB) | 0x20 | 0x01 |
| LED2 (D_LED2 / 5V ARGB) | 0x21 | 0x02 |
| LED3 (LED_C1 / 12V RGB) | 0x22 | 0x04 |
| LED4 (LED_C2 / 12V RGB) | 0x23 | 0x08 |
| LED5 (IO LED) | 0x24 | 0x10 |
| LED6 (PCH LED) | 0x25 | 0x20 |
| LED7 (PCI LED) | 0x26 | 0x40 |
| LED8 (PCI LED) | 0x27 | 0x80 |
| SYNC (wszystkie) | wszystkie | 0xFF |

### Komendy sterujące

| Komenda | Opis |
|---|---|
| 0x28 | Apply/Zatwierdź zmiany (z maską 0xFF dla wszystkich) |
| 0x31 | Beat mode (audio sync) |
| 0x32 | Effect disable mask |
| 0x33 | Kalibracja LED |
| 0x34 | LED count configuration |
| 0x47 | Save LED state (persystencja) |
| 0x48 | Lamp Array (MSDL) toggle |
| 0x38+ | Gen2 ARGB scan/info |
| 0x60 | Init/odczyt konfiguracji |
| 0x61 | Odczyt kalibracji (tylko IT5711) |

## Efekty sprzętowe

| Typ | Wartość | Opis |
|---|---|---|
| EFFECT_NONE | 0 | Wyłączony |
| EFFECT_STATIC | 1 | Stały kolor |
| EFFECT_PULSE | 2 | Pulsowanie |
| EFFECT_BLINKING | 3 | Miganie |
| EFFECT_COLORCYCLE | 4 | Cykl kolorów |
| EFFECT_WAVE | 6 | Fala |
| EFFECT_RANDOM | 8 | Losowy |
| EFFECT_DFLASH | 15 | Podwójny błysk |

### Prędkości efektów

| Preset | PULSE (ms) | FLASH (ms) | COLOR_CYCLE (ms) |
|---|---|---|---|
| SLOWEST | 400 | 2400 | 1400/1200 |
| SLOWER | 500 | 2200 | 1150/1050 |
| NORMAL | 600 | 2000 | 850/750 |
| FASTEST | 900 | 1600 | 500/450 |
| LUDICROUS | 800 | 1400 | 400/360 |

## Format pakietu efektu

```
Offset  Rozmiar  Wartość
------  ------   --------
0x00    1        0xCC        Report ID
0x01    1        addr1       Adres kanału (0x20-0x27)
0x02    1        addr2       Maska strefy
0x03    8        0x00        Reserved
0x0B    1        effect_type Tryb efektu
0x0C    1        max_bright  Maks. jasność (0-100)
0x0D    1        min_bright  Min. jasność
0x0E    4        color0      Kolor główny (B, G, R, 0)
0x12    4        color1      Kolor drugi (B, G, R, 0)
0x16    2        period0     Fade in / rising timer
0x18    2        period1     Fade out
0x1A    2        period2     Hold
0x1C    2        period3     (dodatkowy)
0x1E    1        param0      Np. liczba kolorów w cyklu (max 7)
0x1F    1        param1
0x20    1        param2      Np. liczba błysków
0x21    1        param3
0x22    30       padding
```

## Wnioski dla FO32U2P

1. ITE 8595 w monitorze ma firmware 0.0.4.0 i product=3
2. Nazwa urządzenia jest pusta (monitory nie raportują nazwy)
3. `support_cmd_flag = 0x00` — brak obsługi SaveLEDState i LampArray
4. `strip_detect = 0x02` — prawdopodobnie 2 strefy LED (tył monitora)
5. Protokół jest w pełni kompatybilny z OpenRGB/liquidctl

## Bezpieczeństwo

- **UWAGA**: Na płytach głównych, skanowanie SMBus pod adresem 0x68 może
  zablokować/zepsuć kontroler RGB! Ta ścieżka jest wyłączona domyślnie w OpenRGB.
- ITE 8595 w monitorze jest bezpieczny — używa tylko USB HID, nie SMBus.
- Po restarcie/wznowieniu ze snu, kontroler wraca do domyślnego stanu
  (niebieski stały kolor) i wymaga reinicjalizacji.
