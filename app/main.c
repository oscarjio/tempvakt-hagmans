// Temperaturövervakning för påfyllning av spolarvätska
// Waveshare RP2350-Touch-LCD-4.3B + PTA8C04 (4 x PT100, Modbus RTU)
#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "hardware/watchdog.h"

#include "lvgl.h"
#include "bsp_i2c.h"
#include "lv_port_disp.h"
#include "lv_port_indev.h"

#include "config.h"
#include "settings.h"
#include "sensors.h"
#include "alarm.h"
#include "relays.h"
#include "ui.h"

#define LVGL_TICK_MS 5

static void set_cpu_clock(uint32_t mhz)
{
    set_sys_clock_khz(mhz * 1000, true);
    clock_configure(clk_peri, 0, CLOCKS_CLK_PERI_CTRL_AUXSRC_VALUE_CLKSRC_PLL_SYS,
                    mhz * 1000 * 1000, mhz * 1000 * 1000);
}

static bool lvgl_tick_cb(struct repeating_timer *t)
{
    (void)t;
    lv_tick_inc(LVGL_TICK_MS);
    return true;
}

int main(void)
{
    // Reläerna först, så att de är släppta (= larm) direkt vid uppstart
    relays_init();
    watchdog_enable(8000, true);        // lång tid under uppstart (skärm/PSRAM)

    set_cpu_clock(CFG_SYS_CLOCK_MHZ);
    stdio_init_all();

    bool wd_reset = watchdog_caused_reboot();
    printf("\nTempvakt %s startar%s\n", TEMPVAKT_VERSION, wd_reset ? " (efter watchdog-omstart)" : "");

    settings_load();
    sensors_init();
    alarm_init();
    if (g_settings_defaulted)
        alarm_log(0, "Inga sparade inställningar - standard används");

    bsp_i2c_init();
    lv_init();
    lv_port_disp_init();
    lv_port_indev_init();

    static struct repeating_timer tick_timer;
    add_repeating_timer_ms(LVGL_TICK_MS, lvgl_tick_cb, NULL, &tick_timer);

    ui_init();

    watchdog_enable(CFG_WATCHDOG_MS, true);   // normal drift

    uint32_t next_ui = 0;
    while (true) {
        uint32_t now = to_ms_since_boot(get_absolute_time());

        if (sensors_poll(now))
            alarm_update(now);
        relays_update(now, g_settings.feedback_enabled);

        if ((int32_t)(now - next_ui) >= 0) {
            next_ui = now + 250;
            alarm_update(now);          // fördröjningar räknas även mellan mätningar
            ui_refresh(now);
        }

        lv_timer_handler();
        watchdog_update();
        sleep_ms(5);
    }
}
