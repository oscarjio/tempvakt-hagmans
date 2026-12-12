// Inställningar sparas i sista sektorn i flashminnet (4 kB) med magiskt tal och CRC.
#include "settings.h"
#include "config.h"
#include "modbus_rtu.h"   // mb_crc16 återanvänds som kontrollsumma
#include <string.h>
#include <math.h>
#include "pico/stdlib.h"
#include "pico/flash.h"
#include "hardware/flash.h"

#define SETTINGS_MAGIC    0x54564B31u   // "TVK1"
#define SETTINGS_VERSION  1
#define SETTINGS_OFFSET   (PICO_FLASH_SIZE_BYTES - FLASH_SECTOR_SIZE)

typedef struct {
    uint32_t   magic;
    uint16_t   version;
    uint16_t   size;
    settings_t s;
    uint16_t   crc;
} stored_t;

settings_t g_settings;
bool g_settings_defaulted;   // true om inget giltigt sparat fanns vid start

void settings_defaults(settings_t *s)
{
    memset(s, 0, sizeof(*s));
    s->tank_limit        = 25.0f;
    s->amb_limit         = 26.0f;
    s->hysteresis        = 0.5f;
    s->alarm_delay_s     = 5;
    s->tank_dual         = false;
    s->amb_dual          = false;
    s->deviation_limit   = 1.0f;
    s->deviation_delay_s = 60;
    s->feedback_enabled  = false;   // slå på när återföringen är inkopplad
    s->slave_addr        = CFG_MB_DEFAULT_SLAVE;
    s->pin               = CFG_DEFAULT_PIN;
}

static float clampf(float v, float lo, float hi) { if (isnan(v)) return lo; return v < lo ? lo : (v > hi ? hi : v); }

void settings_clamp(settings_t *s)
{
    s->tank_limit      = clampf(s->tank_limit, -20.0f, 80.0f);
    s->amb_limit       = clampf(s->amb_limit, -20.0f, 80.0f);
    s->hysteresis      = clampf(s->hysteresis, 0.1f, 5.0f);
    s->deviation_limit = clampf(s->deviation_limit, 0.2f, 10.0f);
    if (s->alarm_delay_s > 600) s->alarm_delay_s = 600;
    if (s->deviation_delay_s < 5) s->deviation_delay_s = 5;
    if (s->deviation_delay_s > 3600) s->deviation_delay_s = 3600;
    for (int i = 0; i < 4; i++)
        s->offset[i] = clampf(s->offset[i], -5.0f, 5.0f);
    if (s->slave_addr < 1 || s->slave_addr > 247) s->slave_addr = CFG_MB_DEFAULT_SLAVE;
    if (s->pin > 9999) s->pin = CFG_DEFAULT_PIN;
}

void settings_load(void)
{
    const stored_t *st = (const stored_t *)(XIP_BASE + SETTINGS_OFFSET);
    if (st->magic == SETTINGS_MAGIC && st->version == SETTINGS_VERSION &&
        st->size == sizeof(settings_t) &&
        st->crc == mb_crc16((const uint8_t *)&st->s, sizeof(settings_t))) {
        g_settings = st->s;
        settings_clamp(&g_settings);
        g_settings_defaulted = false;
    } else {
        settings_defaults(&g_settings);
        g_settings_defaulted = true;
    }
}

static uint8_t page_buf[FLASH_SECTOR_SIZE] __attribute__((aligned(4)));

static void do_flash_write(void *param)
{
    (void)param;
    flash_range_erase(SETTINGS_OFFSET, FLASH_SECTOR_SIZE);
    flash_range_program(SETTINGS_OFFSET, page_buf, FLASH_SECTOR_SIZE);
}

bool settings_save(void)
{
    settings_clamp(&g_settings);
    memset(page_buf, 0xFF, sizeof(page_buf));
    stored_t st;
    memset(&st, 0, sizeof(st));
    st.magic   = SETTINGS_MAGIC;
    st.version = SETTINGS_VERSION;
    st.size    = sizeof(settings_t);
    st.s       = g_settings;
    st.crc     = mb_crc16((const uint8_t *)&st.s, sizeof(settings_t));
    memcpy(page_buf, &st, sizeof(st));

    // flash_safe_execute stänger av avbrott under skrivningen. SDK 2.1+ återställer
    // PSRAM-inställningarna (QMI CS1) efteråt. Skärmen kan blinka till en gång.
    int rc = flash_safe_execute(do_flash_write, NULL, 1000);
    if (rc != PICO_OK)
        return false;

    const stored_t *chk = (const stored_t *)(XIP_BASE + SETTINGS_OFFSET);
    return memcmp(chk, &st, sizeof(st)) == 0;
}
