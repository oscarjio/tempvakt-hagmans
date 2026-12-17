# PC-simulator för skärmbilder (bygger LVGL och UI-koden för Linux/Windows-PC).
#   cmake -S sim -B build-sim && cmake --build build-sim && ./build-sim/tempvakt_sim docs/bilder
cmake_minimum_required(VERSION 3.13)
project(tempvakt_sim C)
set(CMAKE_C_STANDARD 11)

set(ROOT ${CMAKE_CURRENT_LIST_DIR}/..)
file(GLOB_RECURSE LVGL_SRC ${ROOT}/lib/lvgl/src/*.c)

add_executable(tempvakt_sim
    sim_main.c
    ${ROOT}/app/ui.c
    ${ROOT}/app/alarm.c
    ${ROOT}/app/fonts/font_sv_20.c
    ${ROOT}/app/fonts/font_sv_28.c
    ${ROOT}/app/fonts/font_big_96.c
    ${LVGL_SRC}
)
target_include_directories(tempvakt_sim PRIVATE ${ROOT}/app ${ROOT}/lib/lvgl ${ROOT}/lib)
target_compile_definitions(tempvakt_sim PRIVATE UI_SIM LV_CONF_INCLUDE_SIMPLE TEMPVAKT_VERSION="1.1.0")
target_link_libraries(tempvakt_sim m)
