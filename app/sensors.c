#include "sensors.h"
#include "config.h"
#include "settings.h"
#include <string.h>
#include <stdio.h>

sensors_t g_sensors;
static uint32_t next_poll_ms;

void sensors_init(void)
{
    memset(&g_sensors, 0, sizeof(g_sensors));
    mb_init();
    next_poll_ms = 0;
}

bool sensors_poll(uint32_t now_ms)
{
    static uint16_t regs[CFG_MB_TEMP_COUNT];
#if TV_TEST_NO_MODBUS
    (void)now_ms; (void)regs;
    return false;       // testbygge: ingen RS485-trafik alls (felsökning av skärmstörning)
#endif
    if (!mb_busy()) {
        if ((int32_t)(now_ms - next_poll_ms) < 0)
            return false;
        next_poll_ms = now_ms + CFG_MB_POLL_INTERVAL_MS;
        mb_read_start(g_settings.slave_addr, CFG_MB_TEMP_REG, CFG_MB_TEMP_COUNT);
        return false;
    }
    mb_result_t r;
    if (!mb_read_poll(regs, &r))
        return false;                    // svar inte klart än, skärmen fortsätter jobba
    g_sensors.last_result = r;

    if (r == MB_OK) {
        g_sensors.ok_count++;
        g_sensors.fails_in_row = 0;
        g_sensors.comm_ok = true;
        g_sensors.have_data = true;
        g_sensors.last_ok_ms = now_ms;
        for (int i = 0; i < 4; i++) {
            g_sensors.raw[i] = regs[i];
            float t = (float)(int16_t)regs[i] * CFG_MB_TEMP_SCALE + g_settings.offset[i];
            g_sensors.temp[i] = t;
            g_sensors.valid[i] = (t >= CFG_TEMP_VALID_MIN && t <= CFG_TEMP_VALID_MAX);
        }
    } else {
        g_sensors.err_count++;
        g_sensors.fails_in_row++;
        if (g_sensors.fails_in_row >= CFG_MB_FAILS_BEFORE_ALARM) {
            g_sensors.comm_ok = false;
            for (int i = 0; i < 4; i++)
                g_sensors.valid[i] = false;
        }
        // Skriv bara ut när felet börjar, inte varje sekund (USB-utskrift stör skärmen)
        if (g_sensors.fails_in_row == 1 || g_sensors.fails_in_row == CFG_MB_FAILS_BEFORE_ALARM)
            printf("Modbus: %s (%lu i rad)\n", mb_result_str(r), (unsigned long)g_sensors.fails_in_row);
    }
    return true;
}
