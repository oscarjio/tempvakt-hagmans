# Tempvakt – temperaturövervakning vid påfyllning av spolarvätska

Firmware för **Waveshare RP2350-Touch-LCD-4.3B** (4,3" pekskärm, 7–36 V) som läser två
PT100-givare via givarmodulen **PTA8C04** (RS485 / Modbus RTU) och larmar via två
fail-safe-reläer.

- Två mätpunkter: **Tank** (dykrör) och **Omgivning**
- Larmgränser, hysteres och fördröjning ställs in på skärmen (PIN-skyddat)
- Tydligt larm på skärmen: röd ruta, statusfält och klartext
- Två reläutgångar (DO0/DO1) som är **dragna vid normal drift** och **släpper vid larm**,
  givarfel, kommunikationsfel, reläfel eller programfel (watchdog)
- Valfri återföring från reläerna (DI0/DI1) och larmtest från skärmen
- Förberett för **dubbla givare** per mätpunkt (kanal 3 och 4) med avvikelselarm
- Diagnossida med Modbus-status, råvärden, in-/utgångar och händelselogg

## Så ser det ut

| Normal drift | Larm – tanken över gränsen |
|---|---|
| ![Normal drift](docs/bilder/01_normal.png) | ![Larm tank](docs/bilder/02_larm_tank.png) |

| Larm har varit aktivt – kvittera | Servicelarm (dubbla givare visar olika) |
|---|---|
| ![Kvittera](docs/bilder/03_kvittera.png) | ![Service](docs/bilder/04_service_avvikelse.png) |

| Ingen kontakt med givarmodulen | PIN-kod för inställningar |
|---|---|
| ![Kommunikationsfel](docs/bilder/05_kommunikationsfel.png) | ![PIN](docs/bilder/06_pin.png) |

Inställningarna är uppdelade på fyra sidor utan rullning (flikar överst, Spara/Avbryt alltid synliga längst ned):

| Larmgränser | Givare |
|---|---|
| ![Larmgränser](docs/bilder/07_installningar_1_larmgranser.png) | ![Givare](docs/bilder/07_installningar_2_givare.png) |

| Justering | Service |
|---|---|
| ![Justering](docs/bilder/07_installningar_3_justering.png) | ![Service](docs/bilder/07_installningar_4_service.png) |

| Diagnos |
|---|
| ![Diagnos](docs/bilder/08_diagnos.png) |

Bilderna är renderade på PC med exakt samma UI-kod och LVGL-version som körs på
skärmen (se `sim/`). På den riktiga skärmen kan färger och kantutjämning skilja lite.

## Snabbstart – ladda in firmware

1. Håll inne **BOOT**-knappen på kortet och anslut USB-C till datorn (eller tryck
   RESET medan BOOT hålls in). En USB-enhet som heter **RP2350** dyker upp.
2. Ladda ner **`tempvakt.uf2`** från senaste [release](https://github.com/oscarjio/tempvakt-hagmans/releases/latest)
   (finns även i [`firmware/`](firmware/tempvakt.uf2)) och kopiera den till enheten.
3. Kortet startar om av sig självt och visar huvudsidan. Utan givarmodul visas
   först "Startar", sedan **LARM: Ingen kontakt med givarmodulen** – det är rätt.

Standard-PIN för inställningar: **1234** (byt under Inställningar → Byt PIN).

Loggutskrifter finns på USB-serieporten (valfritt terminalprogram, t.ex. PuTTY).

## Inkoppling

Se **[docs/koppling.md](docs/koppling.md)**. Kort version:

| Från | Till |
|---|---|
| 24 V DC + / 0 V | Skärmens VIN/GND och PTA8C04 VIN/GND |
| PTA8C04 A+ / B− | Skärmens RS485 A / B (partvinnad kabel, gemensam GND) |
| PT100 tank (3-tråd) | PTA8C04 kanal 1 (P1+, P1−, G) |
| PT100 omgivning (3-tråd) | PTA8C04 kanal 2 (P2+, P2−, G) |
| DO0 / DO1 | Spolarna på relä K1 / K2 (24 V) |
| DI0 / DI1 (valfritt) | Hjälpkontakt på K1 / K2 (återföring) |

## Funktion

| Händelse | Reläer | Skärm |
|---|---|---|
| Allt normalt | Dragna | Grönt "OK" |
| Temperatur ≥ gräns i minst *fördröjning* sekunder | Släpper | Rött, "LARM" |
| Temperaturen under *gräns − hysteres* | Drar igen | Orange "KVITTERA" tills någon kvitterar |
| Givarfel (avbrott, kortslutning, orimligt värde) | Släpper | "LARM: Givarfel …" |
| Inget svar från PTA8C04 tre gånger i rad | Släpper | "LARM: Ingen kontakt …" |
| Återföringen stämmer inte (om påslagen) | Båda släpper | "LARM: Reläfel K1/K2" |
| Programmet hänger sig | Watchdog startar om → släpper | – |
| Spänningsbortfall | Släpper | – |
| Dubbla givare: en givare fel | Påverkas inte | Gult "SERVICE" |
| Dubbla givare: A och B skiljer mer än avvikelsegränsen | Påverkas inte | Gult "SERVICE" |

Med dubbla givare larmar mätpunkten på det **högsta** av de giltiga värdena.

### Inställningar (sparas i flash)

| Inställning | Standard |
|---|---|
| Larmgräns tank | 25,0 °C |
| Larmgräns omgivning | 26,0 °C |
| Hysteres | 0,5 °C |
| Larmfördröjning | 5 s |
| Dubbla givare tank / omgivning | Av |
| Avvikelsegräns / fördröjning | 1,0 °C / 60 s |
| Reläåterföring (DI0/DI1) | Av – slå på när återföringen är inkopplad |
| Justering kanal 1–4 | 0,0 °C |
| Modbus-adress givarmodul | 1 |

## Test på bänken

Se **[docs/test.md](docs/test.md)** – steg för steg, inklusive vad som ska kontrolleras
första gången (polaritet på utgångar/ingångar och PTA8C04:s felvärde vid givarbrott).

## Givarmodulen PTA8C04

Registerkarta och inställningar: **[docs/PTA8C04-modbus.md](docs/PTA8C04-modbus.md)**.

## Bygga själv

Kräver Pico SDK **2.1.0 eller senare** och ARM GCC (t.ex. VS Code + Raspberry Pi Pico-tillägget).

```bash
export PICO_SDK_PATH=/sökväg/till/pico-sdk
cmake -S . -B build -G Ninja
cmake --build build
# resultat: build/tempvakt.uf2
```

Det mesta som rör hårdvaran (pinnar, polaritet, Modbus-register, klockfrekvens) finns i
[`app/config.h`](app/config.h).

### Skärmbilder på PC

```bash
cmake -S sim -B build-sim && cmake --build build-sim
./build-sim/tempvakt_sim docs/bilder   # skriver .rgb-filer
python3 sim/to_png.py docs/bilder
```

## Projektstruktur

```
app/          firmware: main, Modbus RTU, givare, larmlogik, reläer, inställningar, UI
app/fonts/    typsnitt med å, ä, ö och °  (Montserrat, genererade med lv_font_conv)
lib/          Waveshares BSP (skärm, touch, RS485), LVGL 8.4, PSRAM, FatFS
boards/       kortdefinition för Pico SDK
sim/          PC-simulator för skärmbilder
firmware/     färdigbyggd tempvakt.uf2
docs/         inkoppling, test, PTA8C04-dokumentation, bilder
```

## Att tänka på

- Lösningen är robust och självövervakande men **inte en certifierad säkerhetsfunktion**
  (SIL/PL). Placering och eventuell Ex-klassning avgörs av kundens riskbedömning.
- Skärmdrivrutin, touch och RS485 kommer från Waveshares exempelkod för kortet
  (`lib/bsp`, `lib/lv_port`).
