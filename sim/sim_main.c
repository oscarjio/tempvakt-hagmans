// PC-simulator: kör samma UI- och larmkod som på skärmen, med påhittade mätvärden,
// och sparar skärmbilder (800x480) som används i README.
// Bygg: se sim/CMakeLists.txt. Kör: ./tempvakt_sim <utmapp>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "lvgl.h"
#include "settings.h"
#include "sensors.h"
#include "alarm.h"
#include "relays.h"
#include "ui.h"

// ---- ersättare för hårdvarunära moduler ----
settings_t g_settings;
sensors_t g_sensors;
void settings_defaults(settings_t *s)
{
    memset(s, 0, sizeof(*s));
    s->tank_limit = 25.0f; s->amb_limit = 26.0f; s->hysteresis = 0.5f; s->alarm_delay_s = 5;
    s->deviation_limit = 1.0f; s->deviation_delay_s = 60; s->slave_addr = 1; s->pin = 1234;
}
void settings_clamp(settings_t *s) { (void)s; }
bool settings_save(void) { return true; }
const char *mb_result_str(mb_result_t r) { return r == MB_OK ? "OK" : "Inget svar"; }
static bool sim_relay_fault;
bool relays_out(int i) { (void)i; return !g_alarm.any_alarm; }
bool relays_fb(int i) { (void)i; return !g_alarm.any_alarm; }
bool relays_fault(void) { return sim_relay_fault; }
int  relays_fault_relay(void) { return sim_relay_fault ? 2 : 0; }
void relays_clear_fault(void) { sim_relay_fault = false; }
void relays_command(bool ok) { (void)ok; }
bool relays_test_start(uint32_t n) { (void)n; return true; }
relay_test_state_t relays_test_state(void) { return RTEST_IDLE; }
const char *relays_test_text(void) { return ""; }
void relays_test_reset(void) {}

// ---- display ----
static lv_color_t fb[800 * 480];
static lv_color_t drawbuf[800 * 480];
static void flush(lv_disp_drv_t *d, const lv_area_t *a, lv_color_t *c)
{
    for (int y = a->y1; y <= a->y2; y++)
        for (int x = a->x1; x <= a->x2; x++)
            fb[y * 800 + x] = *c++;
    lv_disp_flush_ready(d);
}

static uint32_t now_ms = 0;
static void run(uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += 10) {
        now_ms += 10;
        lv_tick_inc(10);
        if (now_ms % 250 == 0) { alarm_update(now_ms); ui_refresh(now_ms); }
        lv_timer_handler();
    }
}

static void save(const char *dir, const char *name)
{
    lv_obj_invalidate(lv_scr_act());
    lv_refr_now(NULL);
    char path[512];
    snprintf(path, sizeof path, "%s/%s.rgb", dir, name);
    FILE *f = fopen(path, "wb");
    for (int i = 0; i < 800 * 480; i++) {
#if LV_COLOR_DEPTH == 8
        /* same RGB332 -> RGB565 table as the panel driver (lib/bsp/pio_rgb.c) */
        uint32_t c = fb[i].full, r3 = (c >> 5) & 7, g3 = (c >> 2) & 7, b2 = c & 3;
        uint16_t v = (uint16_t)((((r3 << 2) | (r3 >> 1)) << 11) | (((g3 << 3) | g3) << 5) | ((b2 << 3) | (b2 << 1) | (b2 >> 1)));
#else
        uint16_t v = fb[i].full;
#endif
        uint8_t rgb[3] = { (uint8_t)(((v >> 11) & 0x1F) * 255 / 31),
                           (uint8_t)(((v >> 5) & 0x3F) * 255 / 63),
                           (uint8_t)((v & 0x1F) * 255 / 31) };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    printf("sparade %s\n", path);
}

static void set_temps(float t1, float t2, float t3, float t4)
{
    float t[4] = { t1, t2, t3, t4 };
    for (int i = 0; i < 4; i++) {
        g_sensors.temp[i] = t[i];
        g_sensors.raw[i] = (uint16_t)(int16_t)(t[i] * 10);
        g_sensors.valid[i] = t[i] > -40 && t[i] < 150;
    }
    g_sensors.comm_ok = true; g_sensors.have_data = true; g_sensors.ok_count += 30;
}

// Kör så att blinkande larm visas i sin "röda" fas
static void run_to_red_phase(void) { run(1000); while ((now_ms / 500) % 2 == 0) run(10); run(250 - now_ms % 250); }

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : ".";
    settings_defaults(&g_settings);
    lv_init();
    static lv_disp_draw_buf_t db;
    lv_disp_draw_buf_init(&db, drawbuf, NULL, 800 * 480);
    static lv_disp_drv_t drv;
    lv_disp_drv_init(&drv);
    drv.hor_res = 800; drv.ver_res = 480; drv.flush_cb = flush; drv.draw_buf = &db;
    lv_disp_drv_register(&drv);

    alarm_init();
    ui_init();

    // 1. Normal drift
    set_temps(21.4f, 19.8f, 0, 0);
    run(1500);
    save(dir, "01_normal");

    // 2. Larm: tanken över gränsen
    g_settings.alarm_delay_s = 0;
    set_temps(25.8f, 22.1f, 0, 0);
    run(1500); run_to_red_phase();
    save(dir, "02_larm_tank");

    // 3. Åter under gränsen men inte kvitterat
    set_temps(24.1f, 21.9f, 0, 0);
    run(1500);
    save(dir, "03_kvittera");
    alarm_ack();

    // 4. Dubbla givare med avvikelse (servicelarm)
    g_settings.tank_dual = true; g_settings.amb_dual = true; g_settings.deviation_delay_s = 0;
    set_temps(22.0f, 20.3f, 23.6f, 20.4f);
    run(1500);
    save(dir, "04_service_avvikelse");
    g_settings.tank_dual = false; g_settings.amb_dual = false;
    alarm_ack();

    // 5. Ingen kontakt med givarmodulen
    g_sensors.comm_ok = false; g_sensors.fails_in_row = 5; g_sensors.err_count = 5; g_sensors.last_result = MB_ERR_TIMEOUT;
    for (int i = 0; i < 4; i++) g_sensors.valid[i] = false;
    run(1500); run_to_red_phase();
    save(dir, "05_kommunikationsfel");
    set_temps(21.4f, 19.8f, 0, 0); g_sensors.fails_in_row = 0; g_sensors.last_result = MB_OK;
    run(1000); alarm_ack(); run(500);

    // 6. PIN, inställningar, diagnos
    ui_sim_show(1); run(500); save(dir, "06_pin");
    ui_sim_show(2); run(500); save(dir, "07_installningar_1_larmgranser");
    g_settings.tank_dual = true; g_settings.feedback_enabled = true;   // visa PÅ-läget
    ui_sim_show(3); run(500); save(dir, "07_installningar_2_givare");
    g_settings.tank_dual = false; g_settings.feedback_enabled = false;
    ui_sim_show(4); run(500); save(dir, "07_installningar_3_justering");
    ui_sim_show(5); run(500); save(dir, "07_installningar_4_service");
    ui_sim_show(6); run(800); save(dir, "08_diagnos");
    return 0;
}
