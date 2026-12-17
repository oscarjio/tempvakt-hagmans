#ifndef TV_DISP_CONFIG_H
#define TV_DISP_CONFIG_H

/*
 * Compile-time switches for the RGB display path.
 *
 * TV_DISP_LEGACY = 1 restores Waveshare's original behaviour exactly:
 *   two full-screen RGB565 framebuffers in PSRAM, LVGL full_refresh, and a CPU
 *   copy loop in the DMA IRQ (PSRAM -> SRAM transfer buffers, 120 lines each).
 *
 * TV_DISP_LEGACY = 0 (default): single PSRAM framebuffer scanned out via DMA
 *   (PSRAM -> SRAM chunk buffers by a second DMA channel), LVGL partial
 *   rendering into small SRAM draw buffers, DMA IRQ at highest priority.
 */
#ifndef TV_DISP_LEGACY
#define TV_DISP_LEGACY 0
#endif

/*
 * TV_DISP_HYBRID = 1: Waveshare's proven scan-out (CPU copies PSRAM -> SRAM in
 * the DMA IRQ) but with ONE framebuffer and LVGL partial rendering, so only
 * changed areas are drawn. Ignored when TV_DISP_LEGACY = 1.
 */
#ifndef TV_DISP_HYBRID
#define TV_DISP_HYBRID 0
#endif
#if TV_DISP_LEGACY
#undef TV_DISP_HYBRID
#define TV_DISP_HYBRID 0
#endif
/*
 * TV_DISP_SRAM8 = 1 (default): the framebuffer is 8-bit RGB332 (384 kB) in
 * internal SRAM. The DMA IRQ converts 8 lines at a time to RGB565 through a
 * 256-entry table into small SRAM chunk buffers. PSRAM is not used by the display
 * at all, so LVGL redraws can never starve the panel (the cause of the jumps and
 * flicker in 1.0.x-1.1.x). LVGL renders with LV_COLOR_DEPTH 8.
 * Ignored when TV_DISP_LEGACY or TV_DISP_HYBRID is 1.
 */
#ifndef TV_DISP_SRAM8
#define TV_DISP_SRAM8 1
#endif
#if TV_DISP_LEGACY || TV_DISP_HYBRID
#undef TV_DISP_SRAM8
#define TV_DISP_SRAM8 0
#endif
#ifndef TV_SRAM8_CHUNK_LINES
#define TV_SRAM8_CHUNK_LINES 8
#endif

/* Waveshare's scan-out code is used in both legacy and hybrid mode */
#define TV_SCANOUT_LEGACY (TV_DISP_LEGACY || TV_DISP_HYBRID)

/* Scan-out chunk size in hybrid mode (CPU copy, 480 / lines must be an integer) */
#ifndef TV_HYBRID_CHUNK_LINES
#define TV_HYBRID_CHUNK_LINES 40
#endif

/* Scan-out chunk size in display lines (480 / lines must be an EVEN integer). */
#ifndef TV_DISP_CHUNK_LINES
#define TV_DISP_CHUNK_LINES 16
#endif

/* LVGL partial-render buffer height in lines (two buffers, SRAM). */
#ifndef TV_DISP_DRAW_LINES
#if TV_DISP_SRAM8
#define TV_DISP_DRAW_LINES 24   /* 8-bit: 2 x 19 kB in SRAM */
#else
#define TV_DISP_DRAW_LINES 40
#endif
#endif

/*
 * 1: framebuffer is written by the CPU and read by DMA exclusively through the
 *    XIP_NOCACHE_NOALLOC alias (0x15xxxxxx for PSRAM on QMI M1). The XIP cache
 *    (16 KB, write-back for PSRAM) is never populated by framebuffer traffic,
 *    so there is no stale/dirty-line hazard and the cache keeps the flash code.
 * 0: use the normal cached window (0x11xxxxxx) for both. Coherent as well
 *    (DMA reads go through the same XIP cache) but streaming the frame through
 *    the 16 KB cache evicts code on every refresh.
 */
#ifndef TV_FB_UNCACHED_ALIAS
#define TV_FB_UNCACHED_ALIAS 1
#endif

/*
 * 1 (default): the chunk copy reads PSRAM with the RP2350 XIP streaming FIFO
 *    (DREQ_XIP_STREAM), which does back-to-back QMI reads in the background.
 *    CPU writes go through the cache and each flushed row is cleaned.
 *    Plain DMA reads of PSRAM (cached or uncached) were far too slow on hardware.
 */
#ifndef TV_FB_STREAM
#define TV_FB_STREAM 1
#endif

/* Pixel clock for the fast path (Waveshare's ESP32-S3 4.3" boards run this panel at 16 MHz) */
#ifndef TV_DISP_PCLK_HZ
#define TV_DISP_PCLK_HZ (20 * 1000 * 1000)
#endif

#endif
