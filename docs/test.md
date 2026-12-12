# Test på bänken

Gör stegen i ordning första gången kortet och givarmodulen är på plats.

## 1. Bara skärmen

1. Flasha `firmware/tempvakt.uf2` (BOOT + USB, kopiera filen).
2. Skärmen ska visa "Temperaturövervakning", status **STARTAR** och sedan
   **LARM: Ingen kontakt med givarmodulen**. Rätt – ingen modul är kopplad.
3. Tryck på kugghjulet, ange PIN **1234**. Inställningssidan ska öppnas.
4. Diagnos: "Senast: Inget svar", felräknaren ökar varje sekund.

Fungerar inte touch eller bild: testa Waveshares egna `lvgl_example.uf2` för att utesluta hårdvarufel.

## 2. Givarmodulen

1. Koppla 24 V och RS485 (A–A+, B–B−) till PTA8C04 och en PT100 på kanal 1 och 2.
2. Inom ett par sekunder ska båda värdena visas och status bli **OK**.
3. Diagnos: "Senast: OK", OK-räknaren ökar, råvärden för kanal 1–2 ser rimliga ut.

Om "Inget svar": byt A och B, kontrollera 9600 baud / adress 1 (se PTA8C04-modbus.md).
Har modulen annan adress: ändra "Modbus-adress givarmodul" i inställningarna.

## 3. Givarfel – notera modulens felvärde

1. Lossa givaren på kanal 1 (avbrott). Notera råvärdet på Diagnos.
2. Kortslut P1+ och P1−. Notera råvärdet.
3. Båda ska ge **LARM: Givarfel Tank**. Om ett felvärde råkar hamna inom −40…150 °C:
   justera `CFG_TEMP_VALID_MIN/MAX` i `app/config.h`, bygg om och rapportera värdet.

## 4. Larmgräns

1. Sätt larmgräns tank till t.ex. 1 °C över rumstemperatur och spara.
2. Värm givaren i handen. Efter fördröjningen (5 s) ska tanken bli röd och blinka,
   status **LARM** och reläerna släppa.
3. Släpp givaren. När temperaturen är under gräns − hysteres går reläerna tillbaka,
   status blir **KVITTERA** tills du trycker Kvittera.

## 5. Utgångar och reläer

1. Koppla reläspolarna till DO0/DO1. Vid status OK ska båda vara dragna.
2. **Om de är släppta vid OK och dragna vid larm:** polariteten är omvänd. Ändra
   `CFG_DO_ACTIVE_HIGH` i `app/config.h` och bygg om.
3. Inställningar → **Testa larm**: K1 släpper 1,5 s, sedan K2. Kontrollera att kundens
   larm kommer fram båda gångerna.

## 6. Återföring (om inkopplad)

1. Koppla hjälpkontakterna till DI0/DI1. Diagnos ska visa "Återföring: till" när reläet är draget.
2. **Om det visar tvärtom:** ändra `CFG_DI_ACTIVE_LOW` i `app/config.h`.
3. Slå på "Reläåterföring" i inställningarna och spara. Kör **Testa larm** – ska bli "Godkänt".
4. Lossa en återföringsledning: inom en halv sekund ska **LARM: Reläfel** visas och båda reläerna släppa.

## 7. Kalibrering vid driftsättning

Jämför varje givare mot en referenstermometer (gärna isvatten 0 °C och rumstemperatur).
Lägg in skillnaden under "Justering kanal X" och spara.

## 8. Strömavbrott och omstart

Bryt matningen: reläerna släpper. Slå på: "Startar", sedan OK efter första mätningen.
Inställningarna ska finnas kvar.
