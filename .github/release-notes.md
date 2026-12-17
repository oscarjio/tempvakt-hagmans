## Nytt i 1.1.1
- Rättning av skärmen (1.1.0 gav svart eller trasig bild): bildbufferten läses nu från PSRAM med RP2350:s XIP-streaming, som läser i full fart i bakgrunden. Vanlig DMA-läsning av PSRAM hann inte med.
- Pixelklocka 16 MHz (som Waveshares ESP32-versioner av samma skärm) för mer marginal

## Nytt i 1.1.0
- **Ny skärmdrivrutin:** bara det som ändras ritas om (t.ex. temperatursiffrorna), i snabbt internminne. Kopieringen från PSRAM till skärmen görs av DMA i stället för processorn, och skärmens avbrott har högsta prioritet. Ska ta bort både segheten och strecket över skärmen.
- **Inställningar i fyra flikar** utan scrollning: Larmgränser, Givare, Justering, Service
- Enklare tema utan animationer, genomskinlighet eller skuggor
- Ingen USB-utskrift varje sekund vid Modbus-fel
- Diagnossidan visar "Skärmfel (DMA)" – ska stå kvar på 0

## Filer
- **tempvakt.uf2** – använd den här
- tempvakt-reserv-20mhz.uf2 – samma som ovan men pixelklocka 20 MHz, om skärmen inte gillar 16 MHz
- tempvakt-reserv-original-skarm.uf2 – reserv med Waveshares ursprungliga skärmdrivrutin (långsam, men bevisat fungerande)

Tempvakt för **Waveshare RP2350-Touch-LCD-4.3B** + givarmodul **PTA8C04** (PT100, Modbus RTU).

## Ladda in
1. Ladda ner **tempvakt.uf2** nedan.
2. Håll in **BOOT** på kortet och anslut USB-C till datorn. Enheten **RP2350** dyker upp.
3. Dra `tempvakt.uf2` till enheten. Kortet startar om av sig självt.

Standard-PIN för inställningar: **1234**.

## Innehåll
- Två mätpunkter: Tank och Omgivning, med inställbara larmgränser, hysteres och fördröjning
- Tydligt larm på skärmen (rött, statusfält, klartext, kvittering)
- Två fail-safe-reläer på DO0/DO1: dragna vid normal drift, släpper vid larm, givarfel, kommunikationsfel, reläfel, watchdog eller strömavbrott
- Valfri reläåterföring på DI0/DI1 och larmtest från skärmen
- Förberett för dubbla givare (kanal 3 och 4) med avvikelselarm
- Diagnossida med Modbus-status, råvärden, in-/utgångar och händelselogg

## Kontrollera vid första test
Se [docs/test.md](docs/test.md): utgångarnas och ingångarnas polaritet samt PTA8C04:s felvärde vid givarbrott. Firmwaren är byggd och granskad men ännu inte provkörd på hårdvaran.

Byggd med Pico SDK 2.1.1 och LVGL 8.4.
