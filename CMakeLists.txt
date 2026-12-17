cmake_minimum_required(VERSION 3.13)

# Kortet: Waveshare RP2350-Touch-LCD-4.3B (RP2350B, 16 MB flash, 2 MB PSRAM)
set(PICO_BOARD_HEADER_DIRS ${CMAKE_CURRENT_LIST_DIR}/boards)
set(PICO_BOARD waveshare_rp2350_touch_lcd_4.3b CACHE STRING "Board type")
set(PICO_PLATFORM rp2350 CACHE STRING "Platform")

include(pico_sdk_import.cmake)

project(tempvakt C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

if (PICO_SDK_VERSION_STRING VERSION_LESS "2.1.0")
    message(FATAL_ERROR "Pico SDK 2.1.0 eller senare krävs (du har ${PICO_SDK_VERSION_STRING})")
endif()

pico_sdk_init()

add_compile_definitions(PICO_XOSC_STARTUP_DELAY_MULTIPLIER=64)
add_compile_options(-Wall -Wno-format -Wno-unused-function)
if (CMAKE_C_COMPILER_ID STREQUAL "GNU")
    add_compile_options(-Wno-maybe-uninitialized)
endif()

# Bibliotek från Waveshares demo (BSP, LVGL 8.4, PSRAM, FatFS som BSP:n länkar)
add_subdirectory(lib/no-OS-FatFS-SD-SDIO-SPI-RPi-Pico/src)
# Skärmläge (se lib/bsp/tv_disp_config.h). Används för reservvarianterna i releasen.
set(TV_DISP_LEGACY 0 CACHE STRING "1 = Waveshares ursprungliga skärmdrivrutin")
set(TV_DISP_SRAM8 1 CACHE STRING "1 = 8-bitars bildbuffert i SRAM")
set(TV_DISP_HYBRID 0 CACHE STRING "1 = Waveshares överföring men bara ändrade ytor ritas")
set(TV_FB_UNCACHED_ALIAS 1 CACHE STRING "1 = bildbufferten via ocachat PSRAM-alias")
set(TV_TEST_NO_MODBUS 0 CACHE STRING "1 = testbygge utan Modbus-trafik")
set(TV_DISP_PCLK_HZ 20000000 CACHE STRING "Pixelklocka i nya skärmläget")
add_compile_definitions(TV_TEST_NO_MODBUS=${TV_TEST_NO_MODBUS} TV_DISP_LEGACY=${TV_DISP_LEGACY} TV_DISP_HYBRID=${TV_DISP_HYBRID} TV_DISP_SRAM8=${TV_DISP_SRAM8} TV_FB_UNCACHED_ALIAS=${TV_FB_UNCACHED_ALIAS} TV_DISP_PCLK_HZ=${TV_DISP_PCLK_HZ})

add_subdirectory(lib/bsp)
add_subdirectory(lib/lvgl)
add_subdirectory(lib/psramlib)
# LVGL lägger sina objekt i PSRAM i SRAM8-läget (lv_conf.h)
target_include_directories(lvgl PRIVATE ${CMAKE_CURRENT_LIST_DIR}/lib/psramlib)

# Firmwareversion visas på diagnossidan
set(TEMPVAKT_VERSION "1.2.0")

add_executable(tempvakt
    app/main.c
    app/modbus_rtu.c
    app/sensors.c
    app/alarm.c
    app/relays.c
    app/settings.c
    app/ui.c
    app/fonts/font_sv_20.c
    app/fonts/font_sv_28.c
    app/fonts/font_big_96.c
    lib/lv_port/lv_port_disp.c
    lib/lv_port/lv_port_indev.c
)

target_include_directories(tempvakt PRIVATE app lib/lv_port)
target_compile_definitions(tempvakt PRIVATE
    PICO_EMBED_XIP_SETUP=1
    TEMPVAKT_VERSION="${TEMPVAKT_VERSION}"
)

# USB-serie för loggutskrifter (115200, valfritt terminalprogram)
pico_enable_stdio_usb(tempvakt 1)
pico_enable_stdio_uart(tempvakt 0)

target_link_libraries(tempvakt
    pico_stdlib
    pico_flash
    hardware_flash
    hardware_watchdog
    hardware_uart
    hardware_gpio
    psramlib
    bsp
    lvgl
)

pico_add_extra_outputs(tempvakt)
