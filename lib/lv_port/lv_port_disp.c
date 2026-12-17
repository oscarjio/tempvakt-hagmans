/**
 * @file lv_port_disp_templ.c
 *
 */

/*Copy this file as "lv_port_disp.c" and set this value to "1" to enable content*/
#if 1

/*********************
 *      INCLUDES
 *********************/
#include "lv_port_disp.h"
#include <stdbool.h>
#include "pio_rgb.h"
#include "bsp_st7262.h"
#include "rp_pico_alloc.h"
#include "tv_disp_config.h"

#define MY_DISP_HOR_RES (800)
#define MY_DISP_VER_RES (480)


static lv_color_t *buf_1;
static lv_color_t *buf_2;

static lv_area_t last_area;

static lv_disp_drv_t disp_drv;                         /*Descriptor of a display driver*/

#if !TV_DISP_LEGACY
#if TV_DISP_HYBRID
_Static_assert((MY_DISP_VER_RES % TV_HYBRID_CHUNK_LINES) == 0, "TV_HYBRID_CHUNK_LINES must divide 480");
#define TV_CHUNK_LINES TV_HYBRID_CHUNK_LINES
#elif TV_DISP_SRAM8
_Static_assert((MY_DISP_VER_RES % TV_SRAM8_CHUNK_LINES) == 0 && ((MY_DISP_VER_RES / TV_SRAM8_CHUNK_LINES) % 2) == 0,
               "TV_SRAM8_CHUNK_LINES must divide 480 into an even number of chunks");
_Static_assert(LV_COLOR_DEPTH == 8, "SRAM8 mode needs LV_COLOR_DEPTH 8");
#define TV_CHUNK_LINES TV_SRAM8_CHUNK_LINES
#else
_Static_assert((MY_DISP_VER_RES % TV_DISP_CHUNK_LINES) == 0 && ((MY_DISP_VER_RES / TV_DISP_CHUNK_LINES) % 2) == 0,
               "TV_DISP_CHUNK_LINES must divide 480 into an even number of chunks");
#define TV_CHUNK_LINES TV_DISP_CHUNK_LINES
#endif

/* Partial rendering: copy the rendered area from the SRAM draw buffer into the single PSRAM framebuffer */
static void disp_flush(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_p)
{
    bsp_display_interface_t *display_if = (bsp_display_interface_t *)drv->user_data;
    bsp_display_area_t a = {
        .x1 = (uint16_t)area->x1,
        .y1 = (uint16_t)area->y1,
        .x2 = (uint16_t)area->x2,
        .y2 = (uint16_t)area->y2,
    };
    display_if->flush_dma(&a, (uint16_t *)color_p);
    lv_disp_flush_ready(drv);
}

/* Even x1 / odd x2 so rows are copied with aligned 32-bit accesses into PSRAM */
static void disp_rounder(lv_disp_drv_t *drv, lv_area_t *area)
{
    (void)drv;
    area->x1 &= ~1;
    area->x2 |= 1;
}
#else
static void disp_flush(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_p)
{
    bsp_display_interface_t *display_if = (bsp_display_interface_t *)drv->user_data;
#if 1
    display_if->flush_dma(NULL, NULL);
#else

    uint16_t *framebuffer = pio_rgb_get_free_framebuffer();
    
    lv_color_t *color_last_p = (color_p == buf_1) ? buf_2 : buf_1;


    uint16_t full_width = (last_area.x2 - last_area.x1) + 1;
    uint16_t full_height = (last_area.y2 - last_area.y1) + 1;

    for (size_t i = 0; i < full_height; i++)
    {
        for (size_t j = 0; j < full_width; j++)
        {
            framebuffer[(i + last_area.y1) * MY_DISP_HOR_RES + j + last_area.x1] = lv_color_to16(color_last_p[i * full_width + j]);
        }
    }

    full_width = (area->x2 - area->x1) + 1;
    full_height = (area->y2 - area->y1) + 1;

    for (size_t i = 0; i < full_height; i++)
    {
        for (size_t j = 0; j < full_width; j++)
        {
            framebuffer[(i + area->y1) * MY_DISP_HOR_RES + j + area->x1] = lv_color_to16(color_p[i * full_width + j]);
        }
    }

    display_if->flush_dma(NULL, NULL);
    drv->draw_buf->buf1 = color_last_p;
    // 保存上一帧
    memcpy(&last_area, area, sizeof(lv_area_t));
    // lv_disp_flush_ready(drv);
#endif
}


static void disp_flush_done(void)
{
    lv_disp_flush_ready(&disp_drv);
}

#endif /* !TV_DISP_LEGACY */

void lv_port_disp_init(void)
{
    bsp_display_interface_t *display_if;
    pio_rgb_info_t rgb_info;
    rgb_info.width = MY_DISP_HOR_RES;
    rgb_info.height = MY_DISP_VER_RES;
#if TV_DISP_LEGACY
    rgb_info.pclk_freq = BSP_LCD_PCLK_FREQ;
#else
    rgb_info.pclk_freq = TV_DISP_PCLK_HZ;
#endif
    rgb_info.mode.enabled_transfer = true;
    rgb_info.mode.enabled_psram = true;
#if TV_DISP_LEGACY
    rgb_info.transfer_size = MY_DISP_HOR_RES * 120;
    rgb_info.mode.double_buffer = true;
    rgb_info.framebuffer1 = rp_mem_malloc(MY_DISP_HOR_RES * MY_DISP_VER_RES * sizeof(uint16_t));
    rgb_info.framebuffer2 = rp_mem_malloc(MY_DISP_HOR_RES * MY_DISP_VER_RES * sizeof(uint16_t));
    rgb_info.transfer_buffer1 = malloc(rgb_info.transfer_size * sizeof(uint16_t));
    rgb_info.transfer_buffer2 = malloc(rgb_info.transfer_size * sizeof(uint16_t));
    rgb_info.dma_flush_done_cb = disp_flush_done;
#else
    rgb_info.transfer_size = MY_DISP_HOR_RES * TV_CHUNK_LINES;
    rgb_info.mode.double_buffer = false;
    /* One framebuffer. 32 bytes of padding before/after keep it off the allocator's
     * bookkeeping cache lines in PSRAM (see pio_rgb.c, XIP cache notes). */
#if TV_DISP_SRAM8
    rgb_info.framebuffer1 = pio_rgb_sram8_framebuffer();   /* 8-bit framebuffer in SRAM */
#else
    uint8_t *fb_raw = rp_mem_malloc(MY_DISP_HOR_RES * MY_DISP_VER_RES * sizeof(uint16_t) + 64);
    rgb_info.framebuffer1 = fb_raw ? (uint16_t *)(((uintptr_t)fb_raw + 32 + 7) & ~(uintptr_t)7) : NULL;
#endif
    rgb_info.framebuffer2 = NULL;
    rgb_info.transfer_buffer1 = malloc(rgb_info.transfer_size * sizeof(uint16_t));
    rgb_info.transfer_buffer2 = malloc(rgb_info.transfer_size * sizeof(uint16_t));
    rgb_info.dma_flush_done_cb = NULL;   /* flush_cb calls lv_disp_flush_ready itself */
#endif

    bsp_display_info_t display_info;
    display_info.width = MY_DISP_HOR_RES;
    display_info.height = MY_DISP_VER_RES;
    display_info.brightness = 100;
    display_info.dma_flush_done_cb = NULL;
    display_info.user_data = &rgb_info;

    bsp_display_new_st7262(&display_if, &display_info);
    display_if->init();

    static lv_disp_draw_buf_t draw_buf_dsc_1;
#if TV_DISP_LEGACY
    lv_disp_draw_buf_init(&draw_buf_dsc_1, rgb_info.framebuffer2, rgb_info.framebuffer1, MY_DISP_HOR_RES * MY_DISP_VER_RES);   /*Initialize the display buffer*/
#else
    /* Small SRAM draw buffers, double buffered, partial rendering */
    buf_1 = malloc(MY_DISP_HOR_RES * TV_DISP_DRAW_LINES * sizeof(lv_color_t));
    buf_2 = malloc(MY_DISP_HOR_RES * TV_DISP_DRAW_LINES * sizeof(lv_color_t));
    lv_disp_draw_buf_init(&draw_buf_dsc_1, buf_1, buf_2, MY_DISP_HOR_RES * TV_DISP_DRAW_LINES);
#endif
    /*-----------------------------------
     * Register the display in LVGL
     *----------------------------------*/


    lv_disp_drv_init(&disp_drv);                    /*Basic initialization*/

    /*Set up the functions to access to your display*/

    /*Set the resolution of the display*/
    disp_drv.hor_res = MY_DISP_HOR_RES;
    disp_drv.ver_res = MY_DISP_VER_RES;

    /*Used to copy the buffer's content to the display*/
    disp_drv.flush_cb = disp_flush;
    disp_drv.user_data = display_if;

    /*Set a display buffer*/
    disp_drv.draw_buf = &draw_buf_dsc_1;

    /*Required for Example 3)*/
#if TV_DISP_LEGACY
    disp_drv.full_refresh = 1;
#else
    disp_drv.full_refresh = 0;
    disp_drv.rounder_cb = disp_rounder;
#endif
    /*Finally register the driver*/
    lv_disp_drv_register(&disp_drv);
}


#endif
