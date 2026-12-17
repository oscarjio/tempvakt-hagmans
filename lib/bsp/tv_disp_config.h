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

/* Scan-out chunk size in display lines (480 / lines must be an EVEN integer). */
#ifndef TV_DISP_CHUNK_LINES
#define TV_DISP_CHUNK_LINES 16
#endif

/* LVGL partial-render buffer height in lines (two buffers, SRAM). */
#ifndef TV_DISP_DRAW_LINES
#define TV_DISP_DRAW_LINES 40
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

#endif
