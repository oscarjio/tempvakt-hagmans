# Inkoppling

> Kontrollera plintmärkningen på ditt kort mot Waveshares schema
> (`RP2350-Touch-LCD-4.3B.pdf` på Waveshares wiki) innan spänningssättning.

## Översikt

```
          24 V DC
     +--------+--------------------+-----------------+
     |        |                    |                 |
  [Skärm VIN] [PTA8C04 VIN]     K1 spole +       K2 spole +
     |        |                    |                 |
  Skärm GND   PTA8C04 GND       K1 spole - -> DO0  K2 spole - -> DO1
     |        |
     +--- 0 V +---------- (gemensam 0 V / GND)

  Skärm RS485 A  ---------  PTA8C04 A+
  Skärm RS485 B  ---------  PTA8C04 B-     (partvinnad, skärmad kabel)

  PT100 tank      -> PTA8C04 kanal 1 (P1+, P1-, G)
  PT100 omgivning -> PTA8C04 kanal 2 (P2+, P2-, G)

  Larmkrets till kund:  K1 slutande  ---  K2 slutande   (i serie)
                        Sluten = OK, bruten = LARM

  Återföring (valfritt):  +24 V -> K1 hjälpkontakt (slutande) -> DI0
                          +24 V -> K2 hjälpkontakt (slutande) -> DI1
```

## Utgångar DO0 / DO1

- Optoisolerade, **sänkande** (open drain), 5–36 V, max 450 mA per kanal.
- Koppla reläspolen mellan **+24 V** och **DO**. Använd relä med inbyggd
  frihjulsdiod eller sätt en diod över spolen.
- Relä: 24 V DC-spole, 2 växlande kontakter (en till larmkretsen, en till återföringen),
  t.ex. Finder 40.52 med sockel.
- Firmware drar båda reläerna när allt är normalt. Vid larm, fel, spänningsbortfall eller
  programhäng släpper de.

## Ingångar DI0 / DI1

- Optoisolerade, 5–36 V. Matas via reläets hjälpkontakt från +24 V.
- Återföringskontrollen är **avslagen** från början. Slå på den under
  Inställningar → Reläåterföring när den är inkopplad och testad.

## RS485

- A till A+, B till B−. Gemensam 0 V mellan skärm och PTA8C04 (de matas från samma nätdel).
- Kort kabel i skåpet behöver ingen terminering. Vid längre kabel: 120 Ω i bussens ändar.

## PT100

- 3-tråd hela vägen ut till givaren. Skärmen på givarkabeln jordas i skåpet.
- Tanken: givaren i dykrör med värmeledande pasta.
- Omgivning: i skugga, inte nära skåp eller värmekällor.
