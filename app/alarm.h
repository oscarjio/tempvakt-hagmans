#pragma once
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    const char *name;        // "Tank" / "Omgivning"
    bool  dual;              // två givare
    float a, b;              // givare A och B
    bool  a_valid, b_valid;
    float value;             // värdet som larmar (högsta giltiga)
    bool  value_valid;
    float limit;
    bool  high;              // över gränsen (efter fördröjning)
    bool  sensor_fault;      // ingen giltig givare -> larm
    bool  partial_fault;     // en av två givare fel -> servicelarm
    bool  deviation;         // A och B skiljer för mycket -> servicelarm
    uint32_t over_since_ms;
    bool     over_pending;
    uint32_t dev_since_ms;
    bool     dev_pending;
} point_t;

#define EVENT_LOG_LEN 8
typedef struct {
    uint32_t t_ms;
    char     text[64];
} event_t;

typedef struct {
    point_t  pt[2];          // 0 = tank, 1 = omgivning
    bool     starting;       // ingen mätning ännu
    bool     comm_alarm;
    bool     relay_alarm;
    bool     any_alarm;      // reläerna ska släppa
    bool     any_warning;    // servicelarm (reläerna påverkas inte)
    bool     unacked;        // larm har inträffat och inte kvitterats
    event_t  log[EVENT_LOG_LEN];
    int      log_count;
} alarm_state_t;

extern alarm_state_t g_alarm;

void alarm_init(void);
void alarm_update(uint32_t now_ms);
void alarm_ack(void);
void alarm_log(uint32_t now_ms, const char *txt);
// Fyller buf med en eller flera rader text om aktuella larm/servicelarm.
void alarm_describe(char *buf, int len);
