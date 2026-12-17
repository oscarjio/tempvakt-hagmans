## Nytt i 1.2.0
- **Bildbufferten ligger i internminnet (SRAM)** i stället för PSRAM, med 8 bitar per pixel (256 färger). Omvandlingen till skärmens 16-bitarsformat görs via en tabell i snabbt minne. Skärmen läser inte längre från PSRAM alls, så omritningar (tryck, nya värden, Modbus-försök) kan inte få bilden att hoppa eller flimra.
- Färgerna är justerade så att de hamnar exakt på 8-bitarsnivåerna.

## Filer
- **tempvakt.uf2** – använd den här
- tempvakt-test-utan-modbus.uf2 – samma men ingen RS485-trafik (felsökning)
- tempvakt-reserv-original-skarm.uf2 – Waveshares ursprungliga skärmdrivrutin (långsam men fungerar)

## Nytt i 1.1.3
- Pixelklockan tillbaka på Waveshares 20 MHz. 16 MHz (från 1.1.1) gav blinkande och en svag skuggbild av huvudskärmen.

## Nytt i 1.1.2
- Skärmen använder Waveshares beprövade sätt att skicka bilden till panelen, men med **en** bildbuffert och bara ändrade ytor ritas om. 1.1.1 tappade bilddata (Skärmfel ~30/s), vilket gav blinkande och en svag skuggbild.

## Nytt i 1.1.1
- Rättning av skärmen (1.1.0 gav svart eller trasig bild): bildbufferten läses nu från PSRAM med RP2350:s XIP-streaming, som läser i full fart i bakgrunden. Vanlig DMA-läsning av PSRAM hann inte med.
- Pixelklocka 16 MHz (som Waveshares ESP32-versioner av samma skärm) för mer marginal

## Nytt i 1.1.0
- **Ny skärmdrivrutin:** bara det som ändras ritas om (t.ex. temperatursiffrorna), i snabbt internminne. Kopieringen från PSRAM till skärmen görs av DMA i stället för processorn, och skärmens avbrott har högsta prioritet. Ska ta bort både segheten och strecket över skärmen.
- **Inställningar i fyra flikar** utan scrollning: Larmgränser, Givare, Justering, Service
- Enklare tema utan animationer, genomskinlighet eller skuggor
- Ingen USB-utskrift varje sekund vid Modbus-fel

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
