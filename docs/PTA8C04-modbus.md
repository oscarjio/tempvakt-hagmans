# PTA8C04 – 4 kanaler PT100, RS485 Modbus RTU

Givarmodulen (Eletechsup/Eujgoov m.fl., "4ch PT100 RTD Temperature Sensor Module",
variant **A220 DC24V** med DIN-skenehållare).

Källa: [lamaPLC – PTA8C04](https://www.lamaplc.com/doku.php?id=sensor%3Apta8c04_pt100_modbus_modul)
och produktbeskrivningen. Stämmer med Eletechsups övriga PT100-moduler (PTA9B01, PTA8D08).
**Verifiera på bänken** innan driftsättning (se [test.md](test.md)).

## Kommunikation

| Parameter | Standard |
|---|---|
| Gränssnitt | RS485, 2-tråd (A+, B−) |
| Slavadress | 1 |
| Hastighet | 9600 baud, 8 databitar, ingen paritet, 1 stoppbit |
| Funktionskoder | 03 (läs holding), 06 (skriv ett), 16 (skriv flera) |
| Matning | 8–25 V DC (24 V-varianten) |
| Mått | ca 90 × 72 mm, UM72-hållare för DIN35/C45 |

## Registerkarta (holdingregister)

| Adress | Antal | Innehåll | Skalning | R/W |
|---|---|---|---|---|
| 0–3 | 4 | Temperatur kanal 1–4 | 0,1 °C, signed int16 (182 = 18,2 °C) | R |
| 32–35 | 4 | PT100-resistans kanal 1–4 | 0,1 Ω (1081 = 108,1 Ω) | R |
| 64–67 | 4 | Temperaturkorrigering kanal 1–4 | 0,1 °C | R/W |
| 96–99 | 4 | Resistanskorrigering kanal 1–4 | 0,1 Ω | R/W |
| 250 | 1 | Automatisk sändning, intervall | s (0 = bara på förfrågan, standard) | R/W |
| 251 | 1 | Fabriksåterställning | – | W |
| 252 | 1 | Svarsfördröjning | ms (0–1000) | R/W |
| 253 | 1 | Slavadress | 1–247 (läsning ger 0xFFFF) | R/W |
| 254 | 1 | Baudrate | 3 = 9600 (standard) … 7 = 115200, se tillverkarens tabell | R/W |
| 255 | 1 | Paritet | 0=ingen (std), 1=jämn, 2=udda | R/W |

**Ej dokumenterat:** värdet vid avbrott eller kortslutning i givaren. Firmware räknar
allt utanför −40…150 °C som givarfel (`CFG_TEMP_VALID_MIN/MAX` i `app/config.h`).

## Exempelramar (adress 1)

Läs temperatur kanal 1–4:

```
Fråga:  01 03 00 00 00 04 44 09
Svar:   01 03 08 00 D6 00 C6 xx xx xx xx CRC CRC
        -> kanal 1 = 0x00D6 = 214 = 21,4 °C, kanal 2 = 0x00C6 = 198 = 19,8 °C
```

Byt slavadress till 2:

```
01 06 00 FD 00 02 99 FB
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
