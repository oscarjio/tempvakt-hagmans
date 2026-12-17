#include "pio_rgb.h"
#include "pio_rgb.pio.h"

#include "hardware/pio.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/irq.h"
#include "hardware/sync.h"
#include "hardware/xip_cache.h"
#include "hardware/structs/busctrl.h"
#include "hardware/structs/xip.h"
#include "hardware/structs/xip_aux.h"
#include "tv_disp_config.h"
#include <string.h>

#define RGB_SYNC_PIO pio1
#define RGB_COLOR_DATA_PIO pio2
#define RGB_PIO_BASE_PIN 16

static uint vsync_sm;
static uint hsync_sm;

static uint rgb_de_sm;
static uint rgb_sm;

static int rgb_dma_chan;

static pio_rgb_info_t *g_pio_rgb_info;
static uint16_t *buffer;

#if TV_SCANOUT_LEGACY
uint16_t test_count = 0;
void __no_inline_not_in_flash_func(dma_complete_handler)(void)
{

    test_count = (test_count + 1) % g_pio_rgb_info->transfer_index_max;
    // 双缓存模式 double buffer mode
    if (g_pio_rgb_info->mode.double_buffer)
    {
        if (g_pio_rgb_info->mode.enabled_transfer)
        {
            // 更新 transfer_index
            g_pio_rgb_info->transfer_index = (g_pio_rgb_info->transfer_index + 1) % g_pio_rgb_info->transfer_index_max;

            // 获取当前帧缓冲区指针
            uint16_t *transfer_buffer_p = &g_pio_rgb_info->_framebuffer[g_pio_rgb_info->transfer_index * g_pio_rgb_info->transfer_size];

            if (g_pio_rgb_info->mode.enabled_psram) // 使用psram
            {
                // 根据奇偶选择缓冲区
                uint16_t *dma_buffer = (g_pio_rgb_info->transfer_index % 2)
                                           ? g_pio_rgb_info->transfer_buffer1
                                           : g_pio_rgb_info->transfer_buffer2;

                uint16_t *cp_buffer = (g_pio_rgb_info->transfer_index % 2)
                                          ? g_pio_rgb_info->transfer_buffer2
                                          : g_pio_rgb_info->transfer_buffer1;
                // 设置 DMA 读取地址
                dma_channel_set_read_addr(rgb_dma_chan, dma_buffer, true);

                // 将数据拷贝到 transfer_buffer
                // memcmp(cp_buffer, transfer_buffer_p, g_pio_rgb_info->transfer_size * sizeof(uint16_t));
                for (size_t i = 0; i < g_pio_rgb_info->transfer_size; i++)
                {
                    cp_buffer[i] = transfer_buffer_p[i];
                }
            }
            else // 使用sram不使用psram
            {
                dma_channel_set_read_addr(rgb_dma_chan, transfer_buffer_p, true);
            }
            // 刷新完成
            if (g_pio_rgb_info->change_framebuffer_flag && (g_pio_rgb_info->transfer_index == g_pio_rgb_info->transfer_index_max - 1))
            {
                g_pio_rgb_info->change_framebuffer_flag = false;
                // 切换缓冲区
                g_pio_rgb_info->_framebuffer = (g_pio_rgb_info->_framebuffer == g_pio_rgb_info->framebuffer1)
                                                   ? g_pio_rgb_info->framebuffer2
                                                   : g_pio_rgb_info->framebuffer1;

                if (g_pio_rgb_info->dma_flush_done_cb)
                {
                    g_pio_rgb_info->dma_flush_done_cb();
                }
            }
        }
        else
        {
            dma_channel_set_read_addr(rgb_dma_chan, g_pio_rgb_info->_framebuffer, true);
            if (g_pio_rgb_info->change_framebuffer_flag)
            {
                g_pio_rgb_info->change_framebuffer_flag = false;
                if (g_pio_rgb_info->dma_flush_done_cb)
                {
                    g_pio_rgb_info->dma_flush_done_cb();
                }
            }
        }
    }
    else // 单缓存模式，enabled_transfer
    {
        if (g_pio_rgb_info->mode.enabled_transfer)
        {

            if (g_pio_rgb_info->mode.enabled_psram) // 使用psram
            {
                // 更新 transfer_index
                g_pio_rgb_info->transfer_index = (g_pio_rgb_info->transfer_index + 1) % g_pio_rgb_info->transfer_index_max;
                // 获取当前帧缓冲区指针
                uint16_t *transfer_buffer_p = &g_pio_rgb_info->_framebuffer[g_pio_rgb_info->transfer_index * g_pio_rgb_info->transfer_size];
                // 根据奇偶选择缓冲区
                uint16_t *dma_buffer = (g_pio_rgb_info->transfer_index % 2)
                                           ? g_pio_rgb_info->transfer_buffer1
                                           : g_pio_rgb_info->transfer_buffer2;

                uint16_t *cp_buffer = (g_pio_rgb_info->transfer_index % 2)
                                          ? g_pio_rgb_info->transfer_buffer2
                                          : g_pio_rgb_info->transfer_buffer1;
                // 设置 DMA 读取地址
                dma_channel_set_read_addr(rgb_dma_chan, dma_buffer, true);

                for (size_t i = 0; i < g_pio_rgb_info->transfer_size; i++)
                {
                    cp_buffer[i] = transfer_buffer_p[i];
                }
            }
            else
            {
                uint16_t *transfer_buffer_p = &g_pio_rgb_info->_framebuffer[g_pio_rgb_info->transfer_index * g_pio_rgb_info->transfer_size];
                g_pio_rgb_info->transfer_index = (g_pio_rgb_info->transfer_index + 1) % g_pio_rgb_info->transfer_index_max;
                // 设置 DMA 读取地址
                dma_channel_set_read_addr(rgb_dma_chan, transfer_buffer_p, true);
            }
            // 刷新完成
            if ((g_pio_rgb_info->transfer_index == g_pio_rgb_info->transfer_index_max - 1) && g_pio_rgb_info->dma_flush_done_cb)
            {
                g_pio_rgb_info->dma_flush_done_cb();
            }
        }
        else
        {
            dma_channel_set_read_addr(rgb_dma_chan, g_pio_rgb_info->_framebuffer, true);
            if (g_pio_rgb_info->dma_flush_done_cb)
            {
                g_pio_rgb_info->dma_flush_done_cb();
            }
        }
    }
}

#endif /* TV_SCANOUT_LEGACY */

/**
 * @brief 切换帧缓冲区
 */
void pio_rgb_change_framebuffer(void)
{
    g_pio_rgb_info->change_framebuffer_flag = true;
}

/**
 * @brief 获取空闲的帧缓冲区
 */

uint16_t *pio_rgb_get_free_framebuffer(void)
{
    if (g_pio_rgb_info->mode.double_buffer)
    {
        return (g_pio_rgb_info->_framebuffer == g_pio_rgb_info->framebuffer1) ? g_pio_rgb_info->framebuffer2 : g_pio_rgb_info->framebuffer1;
    }
    return g_pio_rgb_info->_framebuffer;
}

#if TV_SCANOUT_LEGACY
/**
 * @brief 更新帧缓冲区的内容
 */
void pio_rgb_update_framebuffer(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t *color_p)
{
    size_t color_width = (x2 - x1 + 1);
    size_t color_height = (y2 - y1 + 1);
    for (size_t i = 0; i < color_height; i++)
    {
        // uint16_t index =  (i + y1) / (g_pio_rgb_info->transfer_size / g_pio_rgb_info->width);
        // uint16_t index_next = (index + 1) % g_pio_rgb_info->transfer_index_max;
        // do
        // {
        //     if (g_pio_rgb_info->transfer_index != index_next && g_pio_rgb_info->transfer_index != index)
        //     {
        //         break;
        //     }
        //     sleep_us(1);
        // } while (1);
        
        for (size_t j = 0; j < color_width; j++)
        {
            g_pio_rgb_info->_framebuffer[(i + y1) * g_pio_rgb_info->width + (j + x1)] = color_p[i * color_width + j];
        }
    }
}

#endif /* TV_SCANOUT_LEGACY */

static inline void hsync_program_init(PIO pio, uint sm, uint offset, uint pin, float div)
{
    // creates state machine configuration object c, sets
    // to default configurations. I believe this function is auto-generated
    // and gets a name of <program name>_program_get_default_config
    pio_sm_config c = hsync_program_get_default_config(offset);
    sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_TX);
    // Map the state machine's SET pin group to one pin, namely the `pin`
    // parameter to this function.
    sm_config_set_sideset_pins(&c, pin);

    // Set clock division (div by 5 for 25 MHz state machine)
    sm_config_set_clkdiv(&c, div);

    // Set this pin's GPIO function (connect PIO to the pad)
    pio_gpio_init(pio, pin);
    pio_gpio_init(pio, pin + 1);

    // Set the pin direction to output at the PIO
    pio_sm_set_consecutive_pindirs(pio, sm, pin, 2, true);

    // Load our configuration, and jump to the start of the program
    pio_sm_init(pio, sm, offset, &c);

    // Set the state machine running (commented out so can be synchronized w/ vsync)
    // pio_sm_set_enabled(pio, sm, true);
}

static inline void vsync_program_init(PIO pio, uint sm, uint offset, uint pin, float div)
{

    // creates state machine configuration object c, sets
    // to default configurations. I believe this function is auto-generated
    // and gets a name of <program name>_program_get_default_config
    pio_sm_config c = vsync_program_get_default_config(offset);
    sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_TX);
    // Map the state machine's SET pin group to one pin, namely the `pin`
    // parameter to this function.
    sm_config_set_sideset_pins(&c, pin);

    // Set clock division (div by 5 for 25 MHz state machine)
    sm_config_set_clkdiv(&c, div);

    // Set this pin's GPIO function (connect PIO to the pad)
    pio_gpio_init(pio, pin);

    // Set the pin direction to output at the PIO
    pio_sm_set_consecutive_pindirs(pio, sm, pin, 1, true);

    // Load our configuration, and jump to the start of the program
    pio_sm_init(pio, sm, offset, &c);

    // Set the state machine running (commented out so can be synchronized with hsync)
    // pio_sm_set_enabled(pio, sm, true);
}

static inline void rgb_de_program_init(PIO pio, uint sm, uint offset, uint pin, float div)
{

    // creates state machine configuration object c, sets
    // to default configurations. I believe this function is auto-generated
    // and gets a name of <program name>_program_get_default_config
    pio_sm_config c = rgb_de_program_get_default_config(offset);
    sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_TX);
    // Map the state machine's SET pin group to one pin, namely the `pin`
    // parameter to this function.
    sm_config_set_sideset_pins(&c, pin);

    // Set clock division (div by 5 for 25 MHz state machine)
    sm_config_set_clkdiv(&c, div);

    // Set this pin's GPIO function (connect PIO to the pad)
    pio_gpio_init(pio, pin);

    // Set the pin direction to output at the PIO
    pio_sm_set_consecutive_pindirs(pio, sm, pin, 1, true);

    // Load our configuration, and jump to the start of the program
    pio_sm_init(pio, sm, offset, &c);

    // Set the state machine running (commented out so can be synchronized with hsync)
    // pio_sm_set_enabled(pio, sm, true);
}

static inline void rgb_program_init(PIO pio, uint sm, uint offset, uint pin, float div)
{

    // creates state machine configuration object c, sets
    // to default configurations. I believe this function is auto-generated
    // and gets a name of <program name>_program_get_default_config
    pio_sm_config c = rgb_program_get_default_config(offset);
    // sm_config_set_out_shift(&c, true, false, 32);
    // Map the state machine's SET and OUT pin group to 16 pins, the `pin`
    // parameter to this function is the lowest one. These groups overlap.
    // sm_config_set_set_pins(&c, pin, 16);
    // 设置out的引脚
    sm_config_set_out_pins(&c, pin, 16);
    // // 设置sideset的引脚
    // sm_config_set_sideset_pins(&c, pin + 16);

    // Set clock division (Commented out, this one runs at full speed)
    // 设置分频系数
    sm_config_set_clkdiv(&c, div);

    // Set this pin's GPIO function (connect PIO to the pad)
    // 设置引脚为pio引脚
    for (int i = 0; i < 16; i++)
    {
        pio_gpio_init(pio, pin + i);
        gpio_pull_up(pin + i);
    }

    // Set the pin direction to output at the PIO (4 pins)
    // 设置输出的引脚
    pio_sm_set_consecutive_pindirs(pio, sm, pin, 16, true);

    // Load our configuration, and jump to the start of the program
    // 初始化状态机
    pio_sm_init(pio, sm, offset, &c);

    // Set the state machine running (commented out, I'll start this in the C)
    // pio_sm_set_enabled(pio, sm, true);
}

#if TV_SCANOUT_LEGACY
void pio_rgb_dma_init(pio_rgb_info_t *info)
{
    dma_channel_config c0 = dma_channel_get_default_config(rgb_dma_chan);
    channel_config_set_transfer_data_size(&c0, DMA_SIZE_16); // 16-bit transfers
    channel_config_set_read_increment(&c0, true);
    channel_config_set_write_increment(&c0, false);
    channel_config_set_dreq(&c0, pio_get_dreq(RGB_COLOR_DATA_PIO, rgb_sm, true)); // set for pio2 sm 0
    // channel_config_set_chain_to(&c0, rgb_chan_1);

    uint transfer_count = (info->mode.enabled_transfer) ? info->transfer_size : (info->width * info->height);

    dma_channel_configure(
        rgb_dma_chan,
        &c0,
        &RGB_COLOR_DATA_PIO->txf[rgb_sm], // RGB PIO2 TX FIFO
        NULL,                             // frame buffer
        transfer_count,                   // size of frame buffer
        false);
    bsp_dma_channel_irq_add(1, rgb_dma_chan, dma_complete_handler);
}

#endif /* TV_SCANOUT_LEGACY */

#if !TV_SCANOUT_LEGACY
#if TV_DISP_SRAM8
/* ------------------------------------------------------------------------
 * SRAM8 scan-out: 8-bit RGB332 framebuffer in internal SRAM.
 *
 * rgb_dma_chan sends an RGB565 chunk buffer (TV_SRAM8_CHUNK_LINES lines) to the
 * PIO. When it completes, the IRQ starts the next (already converted) buffer and
 * then converts chunk k+2 from the 8-bit framebuffer into the buffer that was
 * just sent, via a 256-entry table. Everything is in SRAM: no PSRAM, no cache,
 * so drawing can never starve the panel. ~70 us of CPU per 8 lines.
 * ---------------------------------------------------------------------- */
#define FB8_W 800
#define FB8_H 480
static uint8_t fb8[FB8_W * FB8_H] __attribute__((aligned(4)));
static uint16_t lut565[256];
static uint16_t cur_chunk;
volatile uint32_t pio_rgb_underruns;       /* IRQ came too late (DMA had to wait) */

uint16_t *pio_rgb_sram8_framebuffer(void) { return (uint16_t *)fb8; }

static inline uint16_t *chunk_buf(uint16_t chunk)
{
    return (chunk & 1) ? g_pio_rgb_info->transfer_buffer1 : g_pio_rgb_info->transfer_buffer2;
}

static void __no_inline_not_in_flash_func(sram8_convert)(uint16_t *dst, uint16_t chunk)
{
    const size_t n = g_pio_rgb_info->transfer_size;              /* pixels, multiple of 4 */
    const uint32_t *s = (const uint32_t *)&fb8[(size_t)chunk * n];
    uint32_t *d = (uint32_t *)dst;
    const uint16_t *lut = lut565;
    for (size_t i = 0; i < n / 4; i++)
    {
        uint32_t w = s[i];
        d[2 * i]     = (uint32_t)lut[w & 0xff] | ((uint32_t)lut[(w >> 8) & 0xff] << 16);
        d[2 * i + 1] = (uint32_t)lut[(w >> 16) & 0xff] | ((uint32_t)lut[w >> 24] << 16);
    }
}

static void __no_inline_not_in_flash_func(dma_complete_handler_fast)(void)
{
    const uint16_t max = g_pio_rgb_info->transfer_index_max;
    const uint16_t sent = cur_chunk;
    const uint16_t next = (sent + 1 == max) ? 0 : sent + 1;
    const uint16_t fill = (next + 1 == max) ? 0 : next + 1;

    /* 1. start the next, already converted, chunk right away */
    dma_channel_set_read_addr(rgb_dma_chan, chunk_buf(next), true);
    cur_chunk = next;

    /* 2. convert chunk next+1 into the buffer that has just been sent */
    sram8_convert(chunk_buf(sent), fill);

    if (next == 0 && g_pio_rgb_info->dma_flush_done_cb)
    {
        g_pio_rgb_info->dma_flush_done_cb();
    }
}

/* LVGL flush: color_p is LV_COLOR_DEPTH 8 (RGB332), one byte per pixel */
void pio_rgb_update_framebuffer(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t *color_p)
{
    const uint8_t *src = (const uint8_t *)color_p;
    size_t w = (size_t)(x2 - x1 + 1);
    size_t h = (size_t)(y2 - y1 + 1);
    for (size_t i = 0; i < h; i++)
    {
        memcpy(&fb8[(size_t)(i + y1) * FB8_W + x1], &src[i * w], w);
    }
}

void pio_rgb_dma_init(pio_rgb_info_t *info)
{
    rgb_dma_chan = dma_claim_unused_channel(true);
    dma_channel_config c0 = dma_channel_get_default_config(rgb_dma_chan);
    channel_config_set_transfer_data_size(&c0, DMA_SIZE_16);
    channel_config_set_read_increment(&c0, true);
    channel_config_set_write_increment(&c0, false);
    channel_config_set_dreq(&c0, pio_get_dreq(RGB_COLOR_DATA_PIO, rgb_sm, true));
    dma_channel_configure(rgb_dma_chan, &c0, &RGB_COLOR_DATA_PIO->txf[rgb_sm], NULL, info->transfer_size, false);
    bsp_dma_channel_irq_add(1, rgb_dma_chan, dma_complete_handler_fast);
}

static void pio_rgb_fast_prepare(void)
{
    for (int v = 0; v < 256; v++)
    {
        /* LVGL lv_color8_t: blue bits 0-1, green bits 2-4, red bits 5-7 */
        uint32_t r3 = (v >> 5) & 7, g3 = (v >> 2) & 7, b2 = v & 3;
        uint32_t r5 = (r3 << 2) | (r3 >> 1);
        uint32_t g6 = (g3 << 3) | g3;
        uint32_t b5 = (b2 << 3) | (b2 << 1) | (b2 >> 1);
        lut565[v] = (uint16_t)((r5 << 11) | (g6 << 5) | b5);
    }
    memset(fb8, 0, sizeof fb8);
    sram8_convert(g_pio_rgb_info->transfer_buffer2, 0);
    sram8_convert(g_pio_rgb_info->transfer_buffer1, 1);
    cur_chunk = 0;
}

#else /* !TV_DISP_SRAM8: PSRAM framebuffer, DMA/stream copy */
/* ------------------------------------------------------------------------
 * Fast scan-out path (single PSRAM framebuffer, DMA PSRAM -> SRAM -> PIO)
 *
 * rgb_dma_chan : SRAM chunk buffer -> PIO TX FIFO (paced by PIO DREQ)
 * rgb_copy_chan: PSRAM framebuffer chunk -> SRAM chunk buffer (memory to memory)
 *
 * Chunk k is sent from buffer (k & 1). When its DMA completes the IRQ
 *   1. immediately starts chunk k+1 from the other buffer (already filled),
 *   2. starts the copy DMA that refills the just-sent buffer with chunk k+2.
 * The copy has one full chunk period to finish. The IRQ does no per-pixel work.
 * The chunk boundary is a line boundary, so the PIO has the horizontal
 * blanking time (~5 us) as slack for the IRQ latency.
 * ---------------------------------------------------------------------- */
static int rgb_copy_chan = -1;
static uint16_t cur_chunk;                 /* chunk currently being sent */
static uint16_t *fb_scan;                  /* framebuffer as seen by DMA */
static uint16_t *fb_write;                 /* framebuffer as seen by CPU */
volatile uint32_t pio_rgb_underruns;       /* copy DMA not finished in time */

static inline uint16_t *tv_fb_alias(uint16_t *p)
{
#if TV_FB_STREAM
    return p;   /* stream mode: CPU writes through the cache, cleaned per flushed row */
#elif TV_FB_UNCACHED_ALIAS
    uintptr_t a = (uintptr_t)p;
    if (a >= XIP_BASE && a < XIP_END)
    {
        a += XIP_NOCACHE_NOALLOC_BASE - XIP_BASE;
    }
    return (uint16_t *)a;
#else
    return p;
#endif
}

static inline uint16_t *chunk_buf(uint16_t chunk)
{
    return (chunk & 1) ? g_pio_rgb_info->transfer_buffer1 : g_pio_rgb_info->transfer_buffer2;
}

static void __no_inline_not_in_flash_func(dma_complete_handler_fast)(void)
{
    const uint16_t max = g_pio_rgb_info->transfer_index_max;
    const uint16_t sent = cur_chunk;
    const uint16_t next = (sent + 1 == max) ? 0 : sent + 1;
    const uint16_t fill = (next + 1 == max) ? 0 : next + 1;
    uint16_t *free_buf = chunk_buf(sent);

    /* 1. start the next, already prepared, chunk right away */
    dma_channel_set_read_addr(rgb_dma_chan, chunk_buf(next), true);
    cur_chunk = next;

    /* 2. refill the buffer that has just been sent */
    if (dma_channel_is_busy(rgb_copy_chan))
    {
        pio_rgb_underruns++;
        dma_channel_abort(rgb_copy_chan);
#if TV_FB_STREAM
        xip_ctrl_hw->stream_ctr = 0;                       /* halt the stream */
        while (!(xip_ctrl_hw->stat & XIP_STAT_FIFO_EMPTY_BITS))
            (void)xip_ctrl_hw->stream_fifo;                /* drain */
#endif
    }
    const uint16_t *src = &fb_scan[(size_t)fill * g_pio_rgb_info->transfer_size];
#if !TV_FB_STREAM
    dma_channel_set_read_addr(rgb_copy_chan, src, false);
#endif
    dma_channel_set_write_addr(rgb_copy_chan, free_buf, false);
    dma_channel_set_trans_count(rgb_copy_chan, g_pio_rgb_info->transfer_size / 2, true);  /* waits for DREQ */
#if TV_FB_STREAM
    /* XIP streaming: QMI reads the block back-to-back in the background */
    xip_ctrl_hw->stream_addr = (uint32_t)(uintptr_t)src;
    xip_ctrl_hw->stream_ctr = g_pio_rgb_info->transfer_size / 2;
#endif

    if (next == 0 && g_pio_rgb_info->dma_flush_done_cb)
    {
        g_pio_rgb_info->dma_flush_done_cb();
    }
}

/* Row copy into the (uncached) framebuffer using 32-bit accesses where possible */
static void tv_copy_row(uint16_t *dst, const uint16_t *src, size_t n)
{
    if (n && (((uintptr_t)dst) & 2))
    {
        *dst++ = *src++;
        n--;
    }
    if ((((uintptr_t)src) & 2) == 0)
    {
        uint32_t *d32 = (uint32_t *)dst;
        const uint32_t *s32 = (const uint32_t *)src;
        for (size_t i = 0; i < n / 2; i++)
        {
            d32[i] = s32[i];
        }
        dst += n & ~(size_t)1;
        src += n & ~(size_t)1;
        n &= 1;
    }
    for (size_t i = 0; i < n; i++)
    {
        dst[i] = src[i];
    }
}

void pio_rgb_update_framebuffer(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t *color_p)
{
    size_t w = (size_t)(x2 - x1 + 1);
    size_t h = (size_t)(y2 - y1 + 1);
    for (size_t i = 0; i < h; i++)
    {
        uint16_t *row = &fb_write[(size_t)(i + y1) * g_pio_rgb_info->width + x1];
        tv_copy_row(row, &color_p[i * w], w);
#if TV_FB_STREAM
        /* The stream reads PSRAM directly (not via the cache): write the row back now */
        uintptr_t a = ((uintptr_t)row - XIP_BASE) & ~(uintptr_t)(XIP_CACHE_LINE_SIZE - 1);
        uintptr_t e = ((uintptr_t)(row + w) - XIP_BASE + XIP_CACHE_LINE_SIZE - 1) & ~(uintptr_t)(XIP_CACHE_LINE_SIZE - 1);
        xip_cache_clean_range(a, e - a);
#endif
    }
    __dmb();
}

static void tv_copy_chunk_cpu(uint16_t *dst, uint16_t chunk)
{
    const uint32_t *s = (const uint32_t *)&fb_write[(size_t)chunk * g_pio_rgb_info->transfer_size];
    uint32_t *d = (uint32_t *)dst;
    for (size_t i = 0; i < g_pio_rgb_info->transfer_size / 2; i++)
    {
        d[i] = s[i];
    }
}

void pio_rgb_dma_init(pio_rgb_info_t *info)
{
    rgb_dma_chan = dma_claim_unused_channel(true);
    rgb_copy_chan = dma_claim_unused_channel(true);

    dma_channel_config c0 = dma_channel_get_default_config(rgb_dma_chan);
    channel_config_set_transfer_data_size(&c0, DMA_SIZE_16);
    channel_config_set_read_increment(&c0, true);
    channel_config_set_write_increment(&c0, false);
    channel_config_set_dreq(&c0, pio_get_dreq(RGB_COLOR_DATA_PIO, rgb_sm, true));
    dma_channel_configure(rgb_dma_chan, &c0, &RGB_COLOR_DATA_PIO->txf[rgb_sm], NULL, info->transfer_size, false);

    dma_channel_config c1 = dma_channel_get_default_config(rgb_copy_chan);
    channel_config_set_transfer_data_size(&c1, DMA_SIZE_32);
    channel_config_set_write_increment(&c1, true);
#if TV_FB_STREAM
    /* XIP stream FIFO -> SRAM, paced by the stream */
    channel_config_set_read_increment(&c1, false);
    channel_config_set_dreq(&c1, DREQ_XIP_STREAM);
    dma_channel_configure(rgb_copy_chan, &c1, info->transfer_buffer2, (const void *)&xip_aux_hw->stream, info->transfer_size / 2, false);
#else
    channel_config_set_read_increment(&c1, true);
    channel_config_set_dreq(&c1, DREQ_FORCE);
    dma_channel_configure(rgb_copy_chan, &c1, info->transfer_buffer2, NULL, info->transfer_size / 2, false);
#endif

    bsp_dma_channel_irq_add(1, rgb_dma_chan, dma_complete_handler_fast);
}

/* Make the framebuffer clean in the XIP cache, fill it, prefetch first chunks */
static void pio_rgb_fast_prepare(void)
{
    /* Write back anything dirty from earlier cached accesses, then drop all
     * lines, so that from now on framebuffer bytes live only in PSRAM. */
    xip_cache_clean_all();
    xip_cache_invalidate_all();

    fb_scan = tv_fb_alias(g_pio_rgb_info->framebuffer1);
    fb_write = fb_scan;
    for (size_t i = 0; i < (size_t)g_pio_rgb_info->width * g_pio_rgb_info->height / 2; i++)
    {
        ((uint32_t *)fb_write)[i] = 0xffffffffu;
    }
#if TV_FB_STREAM
    xip_cache_clean_all();      /* the stream reads PSRAM directly */
    xip_ctrl_hw->stream_ctr = 0;
    while (!(xip_ctrl_hw->stat & XIP_STAT_FIFO_EMPTY_BITS))
        (void)xip_ctrl_hw->stream_fifo;
#endif
    __dmb();
    tv_copy_chunk_cpu(g_pio_rgb_info->transfer_buffer2, 0);
    tv_copy_chunk_cpu(g_pio_rgb_info->transfer_buffer1, 1);
    cur_chunk = 0;

    /* The panel refresh must win over CPU/other DMA on the bus fabric */
    busctrl_hw->priority = BUSCTRL_BUS_PRIORITY_DMA_R_BITS | BUSCTRL_BUS_PRIORITY_DMA_W_BITS;
}
#endif /* TV_DISP_SRAM8 */
#endif /* !TV_SCANOUT_LEGACY */

void pio_rgb_init(pio_rgb_info_t *info, pio_rgb_pin_t *pin)
{
    static pio_rgb_info_t pio_rgb_info;
    memcpy(&pio_rgb_info, info, sizeof(pio_rgb_info_t));
    g_pio_rgb_info = &pio_rgb_info;
    g_pio_rgb_info->change_framebuffer_flag = false;
    g_pio_rgb_info->_framebuffer = g_pio_rgb_info->framebuffer1;
    g_pio_rgb_info->transfer_index = 0;
    g_pio_rgb_info->transfer_index_max = g_pio_rgb_info->width * g_pio_rgb_info->height / g_pio_rgb_info->transfer_size;
    // printf("transfer_index_max:%d\n", g_pio_rgb_info->transfer_index_max);
    // printf("pio_rgb_init framebuffer1:0x%x\r\n", g_pio_rgb_info->framebuffer1);
    // printf("pio_rgb_init framebuffer2:0x%x\r\n", g_pio_rgb_info->framebuffer2);
    // printf("pio_rgb_init _framebuffer:0x%x\r\n", g_pio_rgb_info->_framebuffer);

#if !TV_SCANOUT_LEGACY
    pio_rgb_fast_prepare();
#endif

    // 获取系统时钟
    float sys_clk = clock_get_hz(clk_sys);
    float pio_freq = sys_clk / ((float)(info->pclk_freq * 2));

    pio_set_gpio_base(RGB_SYNC_PIO, RGB_PIO_BASE_PIN);
    pio_set_gpio_base(RGB_COLOR_DATA_PIO, RGB_PIO_BASE_PIN);
    hsync_sm = pio_claim_unused_sm(RGB_SYNC_PIO, true);
    vsync_sm = pio_claim_unused_sm(RGB_SYNC_PIO, true);
    rgb_de_sm = pio_claim_unused_sm(RGB_COLOR_DATA_PIO, true);
    rgb_sm = pio_claim_unused_sm(RGB_COLOR_DATA_PIO, true);

    // 添加pio 程序
    uint hsync_offset = pio_add_program(RGB_SYNC_PIO, &hsync_program);
    uint vsync_offset = pio_add_program(RGB_SYNC_PIO, &vsync_program);
    uint rgb_de_offset = pio_add_program(RGB_COLOR_DATA_PIO, &rgb_de_program);
    uint rgb_offset = pio_add_program(RGB_COLOR_DATA_PIO, &rgb_program);

    // 初始化pio 程序
    hsync_program_init(RGB_SYNC_PIO, hsync_sm, hsync_offset, pin->hsync_pin, pio_freq);
    vsync_program_init(RGB_SYNC_PIO, vsync_sm, vsync_offset, pin->vsync_pin, 1.0f);
    rgb_de_program_init(RGB_COLOR_DATA_PIO, rgb_de_sm, rgb_de_offset, pin->de_pin, 1.0f);
    rgb_program_init(RGB_COLOR_DATA_PIO, rgb_sm, rgb_offset, pin->data0_pin, 1.0f);

    pio_rgb_dma_init(info);
    pio_sm_put_blocking(RGB_SYNC_PIO, hsync_sm, info->width - 1);

    pio_sm_put_blocking(RGB_SYNC_PIO, vsync_sm, info->height - 1);
    
    pio_sm_put_blocking(RGB_COLOR_DATA_PIO, rgb_de_sm, info->height - 1);
    pio_sm_put_blocking(RGB_COLOR_DATA_PIO, rgb_sm, info->width - 1);

    pio_enable_sm_mask_in_sync(RGB_COLOR_DATA_PIO, ((1u << rgb_de_sm) | (1u << rgb_sm)));
    pio_enable_sm_mask_in_sync(RGB_SYNC_PIO, ((1u << hsync_sm) | (1u << vsync_sm)));

#if TV_SCANOUT_LEGACY
    dma_complete_handler();
#else
    /* kick off scan-out: chunk 0 (chunk 1 is already waiting in the other buffer) */
    dma_channel_set_read_addr(rgb_dma_chan, g_pio_rgb_info->transfer_buffer2, true);
    /* chunk 2 refill is started by the first completion IRQ */
#endif
}
