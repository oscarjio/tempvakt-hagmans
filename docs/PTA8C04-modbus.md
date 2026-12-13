# PTA8C04 – 4 kanaler PT100, RS485 Modbus RTU

Givarmodulen (Eletechsup/Eujgoov m.fl., "4ch PT100 RTD Temperature Sensor Module",
variant **A220 DC24V** med DIN-skenehållare).

Källa: tillverkarens dokument *"PTA8C04 4CH PT100 RS485 sensor protocol"* och
*"PTA8C04 4CH PT100 RS485 sensor Instructions"* (finns på Scribd), samt
[lamaPLC](https://www.lamaplc.com/doku.php?id=sensor%3Apta8c04_pt100_modbus_modul).

Data enligt tillverkaren: 12/24 V DC, 14–18 mA, mätnoggrannhet 1 %, mätområde
A-version −40…+220 °C, B-version −40…+500 °C, mått 93 × 87 × 41 mm (med DIN-hållare UM72), 122 g.

## Kommunikation

| Parameter | Standard |
|---|---|
| Gränssnitt | RS485, 2-tråd (A+, B−) |
| Slavadress | 1 |
| Hastighet | 9600 baud, 8 databitar, ingen paritet, 1 stoppbit |
| Funktionskoder | 03 (läs holding), 06 (skriv ett), 16 (skriv flera) |
| Matning | 8–25 V DC (24 V-varianten) |
| Mått | 93 × 87 × 41 mm med UM72-hållare (DIN35/C45), kortbredd 72 mm |

## Registerkarta (holdingregister)

| Adress | Antal | Innehåll | Skalning | R/W |
|---|---|---|---|---|
| 0–3 | 4 | Temperatur kanal 1–4 | 0,1 °C, signed int16 (0x00DB = 21,9 °C, 0xFF90 = −11,2 °C) | R |
| 32–35 | 4 | PT100-resistans kanal 1–4 | 0,1 Ω (1081 = 108,1 Ω) | R |
| 64–67 | 4 | Temperaturkorrigering kanal 1–4: skriv **rätt temperatur** så korrigerar modulen (läsning ger 0xFFFF) | 0,1 °C | W |
| 96–99 | 4 | Resistanskorrigering kanal 1–4: skriv **rätt resistans** (läsning ger 0xFFFF) | 0,1 Ω | W |
| 250 | 1 | Automatisk sändning, intervall | s (0 = bara på förfrågan, standard) | R/W |
| 251 | 1 | Fabriksåterställning: skicka `FF 06 00 FB 00 00 ED E5` | – | W |
| 252 | 1 | Svarsfördröjning | ms (0–1000) | R/W |
| 253 | 1 | Slavadress. Läs med broadcast `FF 03 00 FD 00 01 00 24` (bara en modul på bussen) | 1–254 | R/W |
| 254 | 1 | Baudrate: 0=1200, 1=2400, 2=4800, 3=9600 (std), 4=19200, 5=38400, 6=57600, 7=115200, 8=fabriksåterställning | – | R/W |
| 255 | 1 | Paritet | 0=ingen (std), 1=jämn, 2=udda | R/W |

Firmware använder **egna** justeringar per kanal (Inställningar → Justering kanal X), inte
modulens korrigeringsregister.

**Ej dokumenterat:** värdet vid avbrott eller kortslutning i givaren. Firmware räknar
allt utanför −40…150 °C som givarfel (`CFG_TEMP_VALID_MIN/MAX` i `app/config.h`).

## Exempelramar (adress 1)

Läs temperatur kanal 1–4:

```
Fråga:  01 03 00 00 00 04 44 09
Svar:   01 03 08 00 D6 00 C6 xx xx xx xx CRC CRC
        -> kanal 1 = 0x00D6 = 214 = 21,4 °C, kanal 2 = 0x00C6 = 198 = 19,8 °C
```

Läs kanal 1 (tillverkarens exempel):

```
Fråga:  01 03 00 00 00 01 84 0A
Svar:   01 03 02 00 DB F8 1F     -> 0x00DB = 219 = 21,9 °C
```

Byt slavadress till 3 (tillverkarens exempel):

```
01 06 00 FD 00 03 58 3B
```

## Inkoppling av PT100

| Givartyp | P+ | P− | G |
|---|---|---|---|
| 3-tråd | Röd | En av de två likfärgade | Den andra likfärgade |
| 2-tråd | Röd | Blå (bygla P− och G) | – |
| 4-tråd | Röd | En likfärgad | En likfärgad (fjärde ledaren isoleras) |

Kanal 1 = tank, kanal 2 = omgivning. Kanal 3 och 4 används om "Dubbla givare" slås på
(3 = tank B, 4 = omgivning B).

## Fungerar med

PT100 (platina, 100 Ω vid 0 °C, IEC 60751), klass A eller B, 2-, 3- eller 4-tråd kopplad
som 3-tråd. **Inte** PT1000, NTC, termoelement eller givare med inbyggd 4–20 mA-transmitter.
