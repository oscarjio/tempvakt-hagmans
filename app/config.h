// Fast konfiguration för hårdvaran. Det som kunden ska kunna ändra ligger i settings.c
// (larmgränser m.m. ställs in på skärmen och sparas i flash).
#pragma once

// ---------------------------------------------------------------------------
// Klocka. Waveshares exempel kör 240-260 MHz för att RGB-skärmen ska hinna med.
// ---------------------------------------------------------------------------
#define CFG_SYS_CLOCK_MHZ           240

// ---------------------------------------------------------------------------
// RS485 till givarmodulen PTA8C04 (UART1, GPIO8 = TX, GPIO9 = RX, automatisk riktning)
// ---------------------------------------------------------------------------
#define CFG_RS485_UART              uart1
#define CFG_RS485_TX_PIN            8
#define CFG_RS485_RX_PIN            9
#define CFG_RS485_BAUD              9600        // PTA8C04 standard: 9600 8N1

#define CFG_MB_DEFAULT_SLAVE        1           // PTA8C04 standardadress
#define CFG_MB_TEMP_REG             0           // Holdingregister 0..3 = temperatur kanal 1..4
#define CFG_MB_TEMP_COUNT           4
#define CFG_MB_TEMP_SCALE           0.1f        // 0,1 °C per enhet, signed int16
#define CFG_MB_RESPONSE_TIMEOUT_MS  250
#define CFG_MB_POLL_INTERVAL_MS     1000
#define CFG_MB_FAILS_BEFORE_ALARM   3           // antal missade svar i rad innan kommunikationslarm

// Kanaler på PTA8C04 (0 = kanal 1 på modulen)
#define CH_TANK_A                   0
#define CH_AMB_A                    1
#define CH_TANK_B                   2           // används bara om "dubbla givare tank" är på
#define CH_AMB_B                    3           // används bara om "dubbla givare omgivning" är på

// Rimliga värden. Allt utanför räknas som givarfel (avbrott/kortslutning ger
// normalt orimliga värden på PTA8C04). Verifiera felvärdet på bänken, se docs/test.md.
#define CFG_TEMP_VALID_MIN          (-40.0f)
#define CFG_TEMP_VALID_MAX          (150.0f)

// ---------------------------------------------------------------------------
// Isolerade in- och utgångar (från Waveshares schema)
// DO0 = GPIO45, DO1 = GPIO46, DI0 = GPIO43, DI1 = GPIO44
// ---------------------------------------------------------------------------
#define CFG_DO_K1_PIN               45
#define CFG_DO_K2_PIN               46
#define CFG_DI_FB1_PIN              43          // återföring från relä K1
#define CFG_DI_FB2_PIN              44          // återföring från relä K2

// Polaritet. Om utgången beter sig omvänt vid test: ändra här och bygg om.
#define CFG_DO_ACTIVE_HIGH          1           // 1: GPIO hög = utgång leder = relä draget
#define CFG_DI_ACTIVE_LOW           1           // 1: GPIO låg = ingång aktiv (spänning på ingången)

#define CFG_FEEDBACK_TOLERANCE_MS   500         // återföringen får släpa så här länge

// ---------------------------------------------------------------------------
// Övrigt
// ---------------------------------------------------------------------------
#define CFG_WATCHDOG_MS             3000        // programhäng -> omstart -> reläer släpper
#define CFG_DEFAULT_PIN             1234        // PIN för inställningar (kan ändras på skärmen)
#define CFG_BACKLIGHT_PERCENT       100
