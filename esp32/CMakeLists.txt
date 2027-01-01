# The box's firmware (specs/011-esp32-bridge), for ESP32-S3 boards with ESP-IDF:
#
#   idf.py -C esp32 set-target esp32s3 build
#
# LVGL is the pedal's submodule (git submodule update --init), or a copy named with -DLVGL_DIR=...
cmake_minimum_required(VERSION 3.20)

# -DWV_BOARD=<a folder of boards/>; else the Waveshare 7 inch board. One with a pins.h has no screen and no LVGL.
if(NOT WV_BOARD)
    set(WV_BOARD waveshare_lcd7)
endif()
set(ENV{WV_BOARD} "${WV_BOARD}")        # main/CMakeLists.txt is also read by a second cmake
set(EXTRA_COMPONENT_DIRS core usb_link "boards/${WV_BOARD}")
set(SDKCONFIG_DEFAULTS "${CMAKE_CURRENT_LIST_DIR}/sdkconfig.defaults"
                       "${CMAKE_CURRENT_LIST_DIR}/boards/${WV_BOARD}/sdkconfig.defaults")
if(NOT EXISTS "${CMAKE_CURRENT_LIST_DIR}/boards/${WV_BOARD}/pins.h")
    if(NOT LVGL_DIR)
        set(LVGL_DIR "${CMAKE_CURRENT_LIST_DIR}/../third_party/lvgl")
    endif()
    if(NOT EXISTS "${LVGL_DIR}/lvgl.h")
        message(FATAL_ERROR "LVGL is missing: git submodule update --init, or -DLVGL_DIR=<a copy>")
    endif()
    list(APPEND EXTRA_COMPONENT_DIRS ui "${LVGL_DIR}")
endif()
set(PROJECT_VER "0.1.0")              # with the image's own hash, what the pages show as the version
set(COMPONENTS main)                    # and what it requires
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(waveod_box_${WV_BOARD})       # the name an update must carry (main/update.c)
