## Nytt i 1.0.1
- Mycket snabbare gränssnitt: skärmen ritas bara om när något faktiskt ändras
- Modbus-läsningen blockerar inte längre skärmen (tidigare frös allt ~250 ms varje sekund utan givarmodul)
- Inget blinkande vid larm (gav ett streck/ryck över skärmen varje sekund) – fast röd färg i stället
- Dialoger (PIN m.m.) har täckande bakgrund och pausar uppdateringen bakom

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
