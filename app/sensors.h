#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "modbus_rtu.h"

typedef struct {
    uint16_t raw[4];          // senast lästa råvärden (register 0..3)
    float    temp[4];         // °C inklusive offset
    bool     valid[4];        // värdet är inom rimligt område
    bool     comm_ok;         // kommunikationen fungerar (färre än N fel i rad)
    bool     have_data;       // minst en lyckad läsning sedan start
    uint32_t ok_count;
    uint32_t err_count;
    uint32_t fails_in_row;
    mb_result_t last_result;
    uint32_t last_ok_ms;
} sensors_t;

extern sensors_t g_sensors;

void sensors_init(void);
// Anropas ofta från huvudloopen; pollar givarmodulen med jämna mellanrum.
// Returnerar true när en ny läsning (lyckad eller misslyckad) har gjorts.
bool sensors_poll(uint32_t now_ms);
