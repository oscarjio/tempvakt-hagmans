// Enkel Modbus RTU-master över RS485 (blockerande, används från huvudloopen).
// Kortets RS485-krets byter riktning automatiskt, så ingen DE-pinne behövs.
#include "modbus_rtu.h"
#include "config.h"
#include "pico/stdlib.h"
#include "hardware/uart.h"
#include "hardware/gpio.h"

uint16_t mb_crc16(const uint8_t *buf, int len)
{
    uint16_t crc = 0xFFFF;
    for (int i = 0; i < len; i++) {
        crc ^= buf[i];
        for (int b = 0; b < 8; b++)
            crc = (crc & 1) ? (crc >> 1) ^ 0xA001 : crc >> 1;
    }
    return crc;
}

void mb_init(void)
{
    uart_init(CFG_RS485_UART, CFG_RS485_BAUD);
    uart_set_format(CFG_RS485_UART, 8, 1, UART_PARITY_NONE);
    uart_set_fifo_enabled(CFG_RS485_UART, true);
    gpio_set_function(CFG_RS485_TX_PIN, GPIO_FUNC_UART);
    gpio_set_function(CFG_RS485_RX_PIN, GPIO_FUNC_UART);
}

static void flush_rx(void)
{
    while (uart_is_readable(CFG_RS485_UART))
        (void)uart_getc(CFG_RS485_UART);
}

// Tid för 3,5 tecken (minsta tystnad mellan ramar)
static uint32_t t35_us(void)
{
    uint32_t char_us = 11u * 1000000u / CFG_RS485_BAUD;
    uint32_t t = char_us * 35u / 10u;
    return t < 1750 ? 1750 : t;
}

static void send_frame(uint8_t *frame, int len_without_crc)
{
    uint16_t crc = mb_crc16(frame, len_without_crc);
    frame[len_without_crc]     = crc & 0xFF;
    frame[len_without_crc + 1] = crc >> 8;
    flush_rx();
    sleep_us(t35_us());
    uart_write_blocking(CFG_RS485_UART, frame, len_without_crc + 2);
    uart_tx_wait_blocking(CFG_RS485_UART);
}

// Tar emot exakt 'expect' byte, eller en kortare undantagsram (5 byte).
static mb_result_t receive(uint8_t *buf, int expect, int *got)
{
    absolute_time_t deadline = make_timeout_time_ms(CFG_MB_RESPONSE_TIMEOUT_MS);
    int n = 0;
    while (n < expect) {
        if (uart_is_readable(CFG_RS485_UART)) {
            buf[n++] = (uint8_t)uart_getc(CFG_RS485_UART);
            // Undantagssvar: funktionskod med högsta biten satt, totalt 5 byte
            if (n == 5 && (buf[1] & 0x80))
                break;
            // Efter första byten: kort tidsgräns mellan tecken
            deadline = make_timeout_time_ms(20);
        } else if (absolute_time_diff_us(get_absolute_time(), deadline) <= 0) {
            break;
        }
    }
    *got = n;
    if (n == 0)
        return MB_ERR_TIMEOUT;
    if (n >= 5 && (buf[1] & 0x80)) {
        uint16_t crc = mb_crc16(buf, 3);
        if (buf[3] != (crc & 0xFF) || buf[4] != (crc >> 8))
            return MB_ERR_CRC;
        return MB_ERR_EXCEPTION;
    }
    if (n < expect)
        return MB_ERR_FRAME;
    uint16_t crc = mb_crc16(buf, expect - 2);
    if (buf[expect - 2] != (crc & 0xFF) || buf[expect - 1] != (crc >> 8))
        return MB_ERR_CRC;
    return MB_OK;
}

mb_result_t mb_read_holding(uint8_t slave, uint16_t reg, uint16_t count, uint16_t *out)
{
    if (count == 0 || count > 32)
        return MB_ERR_FRAME;
    uint8_t req[8] = { slave, 0x03, reg >> 8, reg & 0xFF, count >> 8, count & 0xFF };
    send_frame(req, 6);

    uint8_t resp[5 + 2 * 32];
    int expect = 5 + 2 * count, got = 0;
    mb_result_t r = receive(resp, expect, &got);
    if (r != MB_OK)
        return r;
    if (resp[0] != slave || resp[1] != 0x03 || resp[2] != 2 * count)
        return MB_ERR_FRAME;
    for (int i = 0; i < count; i++)
        out[i] = ((uint16_t)resp[3 + 2 * i] << 8) | resp[4 + 2 * i];
    return MB_OK;
}

mb_result_t mb_write_single(uint8_t slave, uint16_t reg, uint16_t value)
{
    uint8_t req[8] = { slave, 0x06, reg >> 8, reg & 0xFF, value >> 8, value & 0xFF };
    send_frame(req, 6);
    uint8_t resp[8];
    int got = 0;
    mb_result_t r = receive(resp, 8, &got);
    if (r != MB_OK)
        return r;
    for (int i = 0; i < 6; i++)
        if (resp[i] != req[i])
            return MB_ERR_FRAME;
    return MB_OK;
}

// ---------------------------------------------------------------- icke-blockerande läsning
static struct {
    bool busy;
    uint8_t slave;
    uint16_t count;
    int expect, n;
    uint8_t buf[5 + 2 * 32];
    absolute_time_t deadline;
} rd;

bool mb_busy(void) { return rd.busy; }

void mb_read_start(uint8_t slave, uint16_t reg, uint16_t count)
{
    if (count == 0 || count > 32) count = 1;
    uint8_t req[8] = { slave, 0x03, reg >> 8, reg & 0xFF, count >> 8, count & 0xFF };
    send_frame(req, 6);          // ca 10 ms vid 9600 baud
    rd.busy = true;
    rd.slave = slave;
    rd.count = count;
    rd.expect = 5 + 2 * count;
    rd.n = 0;
    rd.deadline = make_timeout_time_ms(CFG_MB_RESPONSE_TIMEOUT_MS);
}

static bool rd_finish(mb_result_t r, mb_result_t *res)
{
    rd.busy = false;
    *res = r;
    return true;
}

bool mb_read_poll(uint16_t *out, mb_result_t *res)
{
    if (!rd.busy)
        return false;
    while (rd.n < rd.expect && uart_is_readable(CFG_RS485_UART)) {
        rd.buf[rd.n++] = (uint8_t)uart_getc(CFG_RS485_UART);
        rd.deadline = make_timeout_time_ms(20);      // tidsgräns mellan tecken
        if (rd.n == 5 && (rd.buf[1] & 0x80))
            break;
    }
    bool exc = rd.n >= 5 && (rd.buf[1] & 0x80);
    if (!exc && rd.n < rd.expect) {
        if (absolute_time_diff_us(get_absolute_time(), rd.deadline) > 0)
            return false;                            // vänta vidare
        return rd_finish(rd.n == 0 ? MB_ERR_TIMEOUT : MB_ERR_FRAME, res);
    }
    if (exc) {
        uint16_t crc = mb_crc16(rd.buf, 3);
        if (rd.buf[3] != (crc & 0xFF) || rd.buf[4] != (crc >> 8))
            return rd_finish(MB_ERR_CRC, res);
        return rd_finish(MB_ERR_EXCEPTION, res);
    }
    uint16_t crc = mb_crc16(rd.buf, rd.expect - 2);
    if (rd.buf[rd.expect - 2] != (crc & 0xFF) || rd.buf[rd.expect - 1] != (crc >> 8))
        return rd_finish(MB_ERR_CRC, res);
    if (rd.buf[0] != rd.slave || rd.buf[1] != 0x03 || rd.buf[2] != 2 * rd.count)
        return rd_finish(MB_ERR_FRAME, res);
    for (int i = 0; i < rd.count; i++)
        out[i] = ((uint16_t)rd.buf[3 + 2 * i] << 8) | rd.buf[4 + 2 * i];
    return rd_finish(MB_OK, res);
}

const char *mb_result_str(mb_result_t r)
{
    switch (r) {
    case MB_OK:            return "OK";
    case MB_ERR_TIMEOUT:   return "Inget svar";
    case MB_ERR_CRC:       return "CRC-fel";
    case MB_ERR_EXCEPTION: return "Undantag";
    case MB_ERR_FRAME:     return "Felaktig ram";
    }
    return "?";
}
