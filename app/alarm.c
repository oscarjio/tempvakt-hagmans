// Larmlogik. Reläerna släpper (larm) vid:
//  - hög temperatur i tank eller omgivning (efter fördröjning, med hysteres)
//  - givarfel (ingen giltig givare för en mätpunkt)
//  - ingen kommunikation med givarmodulen
//  - reläfel (återföringen stämmer inte)
//  - uppstart innan första godkända mätning
// Servicelarm (reläerna påverkas inte): en av två givare fel, givaravvikelse.
#include "alarm.h"
#include "config.h"
#include "settings.h"
#include "sensors.h"
#include "relays.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>

alarm_state_t g_alarm;

static void fmt_c(char *b, int n, float v)
{
    snprintf(b, n, "%.1f", (double)v);
    for (char *p = b; *p; p++) if (*p == '.') *p = ',';
}

void alarm_log(uint32_t now_ms, const char *txt)
{
    if (g_alarm.log_count == EVENT_LOG_LEN) {
        memmove(&g_alarm.log[0], &g_alarm.log[1], sizeof(event_t) * (EVENT_LOG_LEN - 1));
        g_alarm.log_count--;
    }
    event_t *e = &g_alarm.log[g_alarm.log_count++];
    e->t_ms = now_ms;
    snprintf(e->text, sizeof(e->text), "%s", txt);
    printf("Händelse: %s\n", txt);
}

void alarm_init(void)
{
    memset(&g_alarm, 0, sizeof(g_alarm));
    g_alarm.pt[0].name = "Tank";
    g_alarm.pt[1].name = "Omgivning";
    g_alarm.starting = true;
    g_alarm.any_alarm = true;
}

static void update_point(point_t *p, int ch_a, int ch_b, bool dual, float limit, uint32_t now_ms)
{
    const settings_t *s = &g_settings;
    bool comm = g_sensors.comm_ok && g_sensors.have_data;
    p->dual = dual;
    p->limit = limit;
    p->a = g_sensors.temp[ch_a];
    p->b = g_sensors.temp[ch_b];
    p->a_valid = comm && g_sensors.valid[ch_a];
    p->b_valid = comm && dual && g_sensors.valid[ch_b];

    if (!comm) {
        // Kommunikationslarmet tar hand om reläerna. 'high' och fördröjningstimern
        // behålls, så att larmet inte "släpper" bara för att kommunikationen kommer tillbaka.
        p->value_valid = false;
        p->sensor_fault = false;
        p->partial_fault = false;
        p->deviation = false;
        p->dev_pending = false;
        return;
    }

    if (dual) {
        p->sensor_fault  = !p->a_valid && !p->b_valid;
        p->partial_fault = p->a_valid != p->b_valid;
        if (p->a_valid && p->b_valid) p->value = fmaxf(p->a, p->b);
        else if (p->a_valid)          p->value = p->a;
        else                          p->value = p->b;
    } else {
        p->sensor_fault  = !p->a_valid;
        p->partial_fault = false;
        p->value = p->a;
    }
    p->value_valid = !p->sensor_fault;

    // Hög temperatur med fördröjning och hysteres. Jämförs i hela tiondelar
    // så att t.ex. 26,3 alltid räknas som >= 26,3.
    long v10 = lroundf(p->value * 10.0f);
    long l10 = lroundf(limit * 10.0f);
    long h10 = lroundf(s->hysteresis * 10.0f);
    if (p->value_valid) {
        if (!p->high) {
            if (v10 >= l10) {
                if (!p->over_pending) { p->over_pending = true; p->over_since_ms = now_ms; }
                if (now_ms - p->over_since_ms >= (uint32_t)s->alarm_delay_s * 1000u)
                    p->high = true;
            } else {
                p->over_pending = false;
            }
        } else if (v10 < l10 - h10) {
            p->high = false;
            p->over_pending = false;
        }
    }
    // Vid givarfel behålls 'high' och timern; givarfelet larmar dessutom i sig.

    // Avvikelse mellan givare A och B
    if (dual && p->a_valid && p->b_valid &&
        labs(lroundf(p->a * 10.0f) - lroundf(p->b * 10.0f)) > lroundf(s->deviation_limit * 10.0f)) {
        if (!p->dev_pending) { p->dev_pending = true; p->dev_since_ms = now_ms; }
        if (now_ms - p->dev_since_ms >= (uint32_t)s->deviation_delay_s * 1000u)
            p->deviation = true;
    } else {
        p->dev_pending = false;
        p->deviation = false;
    }
}

void alarm_update(uint32_t now_ms)
{
    const settings_t *s = &g_settings;
    point_t old[2] = { g_alarm.pt[0], g_alarm.pt[1] };
    bool old_comm = g_alarm.comm_alarm, old_relay = g_alarm.relay_alarm;

    update_point(&g_alarm.pt[0], CH_TANK_A, CH_TANK_B, s->tank_dual, s->tank_limit, now_ms);
    update_point(&g_alarm.pt[1], CH_AMB_A, CH_AMB_B, s->amb_dual, s->amb_limit, now_ms);

    g_alarm.starting    = !g_sensors.have_data && g_sensors.fails_in_row < CFG_MB_FAILS_BEFORE_ALARM;
    g_alarm.comm_alarm  = !g_alarm.starting && !g_sensors.comm_ok;
    g_alarm.relay_alarm = relays_fault();

    bool alarm = g_alarm.starting || g_alarm.comm_alarm || g_alarm.relay_alarm;
    bool warn = false;
    for (int i = 0; i < 2; i++) {
        point_t *p = &g_alarm.pt[i];
        alarm |= p->high || p->sensor_fault;
        warn  |= p->partial_fault || p->deviation;
    }
    g_alarm.any_alarm = alarm;
    g_alarm.any_warning = warn;

    // Händelselogg och okvitterade larm (positiva flanker)
    char t[64], v[16];
    for (int i = 0; i < 2; i++) {
        point_t *p = &g_alarm.pt[i];
        if (p->high && !old[i].high) {
            fmt_c(v, sizeof v, p->value);
            snprintf(t, sizeof t, "LARM %s: %s °C", p->name, v);
            alarm_log(now_ms, t); g_alarm.unacked = true;
        }
        if (!p->high && old[i].high) {
            snprintf(t, sizeof t, "%s åter under gräns", p->name);
            alarm_log(now_ms, t);
        }
        if (p->sensor_fault && !old[i].sensor_fault) {
            snprintf(t, sizeof t, "LARM givarfel %s", p->name);
            alarm_log(now_ms, t); g_alarm.unacked = true;
        }
        if (p->partial_fault && !old[i].partial_fault) {
            snprintf(t, sizeof t, "Service: en givare fel (%s)", p->name);
            alarm_log(now_ms, t); g_alarm.unacked = true;
        }
        if (p->deviation && !old[i].deviation) {
            snprintf(t, sizeof t, "Service: givaravvikelse %s", p->name);
            alarm_log(now_ms, t); g_alarm.unacked = true;
        }
    }
    if (g_alarm.comm_alarm && !old_comm) {
        alarm_log(now_ms, "LARM ingen kontakt med givarmodul");
        g_alarm.unacked = true;
    }
    if (!g_alarm.comm_alarm && old_comm)
        alarm_log(now_ms, "Kontakt med givarmodul åter");
    if (g_alarm.relay_alarm && !old_relay) {
        snprintf(t, sizeof t, "LARM reläfel K%d", relays_fault_relay());
        alarm_log(now_ms, t); g_alarm.unacked = true;
    }

    relays_command(!g_alarm.any_alarm);
}

void alarm_ack(void)
{
    g_alarm.unacked = false;
    // Reläfel kvitteras här; finns felet kvar kommer det tillbaka efter en halv sekund.
    if (relays_fault())
        relays_clear_fault();
}

void alarm_describe(char *buf, int len)
{
    buf[0] = 0;
    int n = 0;
    char v[16], l[16];
#define ADD(...) do { if (n < len - 1) n += snprintf(buf + n, len - n, __VA_ARGS__); \
                          if (n > len - 1) n = len - 1; } while (0)
    if (g_alarm.starting) ADD("Startar - väntar på givarmodulen...\n");
    if (g_alarm.comm_alarm) ADD("LARM: Ingen kontakt med givarmodulen (%s)\n", mb_result_str(g_sensors.last_result));
    if (g_alarm.relay_alarm) ADD("LARM: Reläfel K%d - återföringen stämmer inte\n", relays_fault_relay());
    for (int i = 0; i < 2; i++) {
        point_t *p = &g_alarm.pt[i];
        if (p->high && p->value_valid) {
            fmt_c(v, sizeof v, p->value); fmt_c(l, sizeof l, p->limit);
            ADD("LARM: %s %s °C - över gränsen %s °C\n", p->name, v, l);
        } else if (p->high) {
            ADD("LARM: %s var över gränsen\n", p->name);
        }
        if (p->sensor_fault) ADD("LARM: Givarfel %s\n", p->name);
        if (p->partial_fault) ADD("Service: En av givarna för %s är trasig\n", p->name);
        if (p->deviation) ADD("Service: Givarna för %s visar olika\n", p->name);
    }
    if (!g_alarm.any_alarm && !g_alarm.any_warning && g_alarm.unacked)
        ADD("Larm har varit aktivt - tryck Kvittera\n");
    if (n == 0) ADD("Allt normalt\n");
    if (n > 0 && buf[n - 1] == '\n') buf[n - 1] = 0;
#undef ADD
}
