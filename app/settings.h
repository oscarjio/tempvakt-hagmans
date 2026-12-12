#pragma once
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    float    tank_limit;        // larmgräns tank (°C)
    float    amb_limit;         // larmgräns omgivning (°C)
    float    hysteresis;        // larmet går tillbaka när temp < gräns - hysteres
    uint16_t alarm_delay_s;     // gränsen ska vara överskriden så här länge innan larm
    bool     tank_dual;         // två givare i tanken (kanal 1 + 3)
    bool     amb_dual;          // två givare för omgivning (kanal 2 + 4)
    float    deviation_limit;   // max skillnad mellan A och B innan servicelarm
    uint16_t deviation_delay_s;
    bool     feedback_enabled;  // kontrollera reläernas återföring på DI0/DI1
    float    offset[4];         // kalibreringsoffset per kanal (°C)
    uint8_t  slave_addr;        // Modbus-adress på PTA8C04
    uint16_t pin;               // PIN-kod för inställningar
} settings_t;

extern settings_t g_settings;
extern bool g_settings_defaulted;

void settings_defaults(settings_t *s);
void settings_load(void);           // läser från flash, standardvärden om inget finns
bool settings_save(void);           // skriver g_settings till flash
void settings_clamp(settings_t *s); // håller värdena inom rimliga gränser
