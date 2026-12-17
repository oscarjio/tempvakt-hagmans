#pragma once
#include <stdint.h>
#include <stdbool.h>

typedef enum {
    MB_OK = 0,
    MB_ERR_TIMEOUT,
    MB_ERR_CRC,
    MB_ERR_EXCEPTION,
    MB_ERR_FRAME,
} mb_result_t;

void        mb_init(void);
// Läs holdingregister (funktionskod 03). out måste rymma count värden.
mb_result_t mb_read_holding(uint8_t slave, uint16_t reg, uint16_t count, uint16_t *out);

// Icke-blockerande läsning (funktionskod 03), används från huvudloopen så att
// skärmen inte fryser medan vi väntar på svar. Starta med mb_read_start() och
// anropa mb_read_poll() varje varv tills den returnerar true (klar, *res satt).
void        mb_read_start(uint8_t slave, uint16_t reg, uint16_t count);
bool        mb_read_poll(uint16_t *out, mb_result_t *res);
bool        mb_busy(void);
// Skriv ett register (funktionskod 06).
mb_result_t mb_write_single(uint8_t slave, uint16_t reg, uint16_t value);
const char *mb_result_str(mb_result_t r);
uint16_t    mb_crc16(const uint8_t *buf, int len);
