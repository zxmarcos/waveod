# The box's core on the PC: no hardware, no ESP-IDF. A virtual pedal (waveod's host build) answers it.
#
#   cmake -S esp32/tests -B build-esp32 [-DLVGL_DIR=...] && cmake --build build-esp32
#   ctest --test-dir build-esp32 --output-on-failure
cmake_minimum_required(VERSION 3.20)
project(waveod_box C)
enable_testing()

get_filename_component(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(CORE "${ROOT}/esp32/core")
set(LVGL_DIR "${ROOT}/third_party/lvgl" CACHE PATH "LVGL's source (the pedal's host build draws with it)")

file(GLOB_RECURSE LVGL_SOURCES CONFIGURE_DEPENDS "${LVGL_DIR}/src/*.c")
if(NOT LVGL_SOURCES)
    message(FATAL_ERROR "LVGL is missing: git submodule update --init, or -DLVGL_DIR=<a copy>")
endif()

include("${ROOT}/cmake/sources.cmake")
list(REMOVE_ITEM WAVEOD_HOST_SOURCES host/main_host.c)
list(TRANSFORM WAVEOD_APP_SOURCES PREPEND "${ROOT}/src/")
list(TRANSFORM WAVEOD_HOST_SOURCES PREPEND "${ROOT}/src/")
list(TRANSFORM WAVEOD_VERSION_SOURCES PREPEND "${ROOT}/src/")

set(VERSION_H "${CMAKE_BINARY_DIR}/generated/waveod_version.h")
execute_process(COMMAND "${CMAKE_COMMAND}" -DSRC=${ROOT} -DOUT=${VERSION_H} -P "${ROOT}/cmake/version.cmake")
set_source_files_properties(${WAVEOD_VERSION_SOURCES} PROPERTIES COMPILE_OPTIONS "-include;${VERSION_H}")

option(BOX_SANITIZE "address and undefined behaviour checks in the box's code" OFF)
if(BOX_SANITIZE)
    set(SAN -fsanitize=address,undefined -fno-sanitize-recover=all)
    add_link_options(${SAN})
endif()

set(FLAGS -std=gnu11 -fno-strict-aliasing -ffp-contract=off -DLV_CONF_INCLUDE_SIMPLE -DLV_LVGL_H_INCLUDE_SIMPLE
    -DWAVEOD_HOST)

add_library(lvgl_host STATIC ${LVGL_SOURCES})
target_include_directories(lvgl_host PRIVATE "${ROOT}/config" "${LVGL_DIR}" "${ROOT}/src/ui")
target_compile_options(lvgl_host PRIVATE -O2 -w ${FLAGS})

add_library(pedal_host STATIC ${WAVEOD_APP_SOURCES} ${WAVEOD_HOST_SOURCES})
target_include_directories(pedal_host PUBLIC "${ROOT}/src" "${ROOT}/config" "${LVGL_DIR}")
target_compile_options(pedal_host PRIVATE -O2 -w ${FLAGS})
target_link_libraries(pedal_host PUBLIC lvgl_host m)

# the core takes only LZO from the pedal's sources; in this program the pedal's build already has it
file(GLOB CORE_SOURCES CONFIGURE_DEPENDS "${CORE}/*.c")
add_library(box_core STATIC ${CORE_SOURCES})
target_include_directories(box_core PUBLIC "${CORE}" "${ROOT}/src")
target_compile_options(box_core PRIVATE -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-parameter
    -Wno-string-concatenation ${SAN})

add_library(vpedal STATIC vpedal.c)
target_include_directories(vpedal PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" "${ROOT}/src" "${CORE}")
target_compile_options(vpedal PRIVATE ${FLAGS} -Wall)
target_link_libraries(vpedal PUBLIC box_core pedal_host)

set(FIRMWARE "${ROOT}/blobs/QME-200_FW_USB_V1.2.2.bin")

add_executable(test_core test_core.c)
target_compile_options(test_core PRIVATE ${SAN} -std=gnu11 -g -Wall -Wextra -Wno-unused-parameter)
target_link_libraries(test_core PRIVATE vpedal)
add_test(NAME core COMMAND test_core "${FIRMWARE}")
set_tests_properties(core PROPERTIES SKIP_RETURN_CODE 77)

add_executable(box_host box_host.c)
target_compile_definitions(box_host PRIVATE PAGE="${ROOT}/esp32/web/index.html")
target_compile_options(box_host PRIVATE ${SAN} -std=gnu11 -g -Wall -Wextra -Wno-unused-parameter)
target_link_libraries(box_host PRIVATE vpedal)
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
    add_test(NAME box COMMAND Python3::Interpreter -B "${CMAKE_CURRENT_SOURCE_DIR}/test_box.py" $<TARGET_FILE:box_host>
             "${FIRMWARE}")
    set_tests_properties(box PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)
endif()

# the box's screens, with an LVGL of their own (ui_conf/lv_conf.h; the pedal's build has another)
add_library(lvgl_box STATIC ${LVGL_SOURCES})
target_include_directories(lvgl_box PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/ui_conf" "${LVGL_DIR}")
target_compile_definitions(lvgl_box PUBLIC LV_CONF_INCLUDE_SIMPLE LV_LVGL_H_INCLUDE_SIMPLE)
target_compile_options(lvgl_box PRIVATE -O2 -w)

file(GLOB UI_FONTS "${ROOT}/src/ui/fonts/font_body_16.c" "${ROOT}/src/ui/fonts/font_value_20.c"
     "${ROOT}/src/ui/fonts/font_value_26.c" "${ROOT}/src/ui/fonts/font_title_40.c"
     "${ROOT}/src/ui/fonts/font_hero_76.c")
add_executable(ui_shot ui_shot.c "${ROOT}/esp32/ui/ui.c" "${ROOT}/esp32/ui/ui_net.c" "${ROOT}/esp32/ui/ui_look.c"
               "${ROOT}/esp32/ui/picture.c" "${CORE}/wv_json.c" "${CORE}/wv_text.c"
               "${CORE}/wv_text_table.c" "${ROOT}/src/host/png.c" ${UI_FONTS})
target_include_directories(ui_shot PRIVATE "${ROOT}/esp32/ui" "${CORE}" "${ROOT}/src")
target_compile_options(ui_shot PRIVATE ${SAN} -std=gnu11 -g -Wall -Wextra -Wno-unused-parameter
    -Wno-string-concatenation -DWAVEOD_HOST)
target_link_libraries(ui_shot PRIVATE lvgl_box m)
if(Python3_FOUND)
    add_test(NAME ui COMMAND Python3::Interpreter -B "${CMAKE_CURRENT_SOURCE_DIR}/test_ui.py" $<TARGET_FILE:box_host>
             $<TARGET_FILE:ui_shot> "${FIRMWARE}" "${CMAKE_BINARY_DIR}/screens")
    set_tests_properties(ui PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)
endif()

if(Python3_FOUND)
    add_test(NAME web COMMAND Python3::Interpreter -B "${CMAKE_CURRENT_SOURCE_DIR}/test_web.py" $<TARGET_FILE:box_host>
             "${FIRMWARE}")
    set_tests_properties(web PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)
endif()

if(Python3_FOUND)
    add_test(NAME mcp COMMAND Python3::Interpreter -B "${CMAKE_CURRENT_SOURCE_DIR}/test_mcp.py" $<TARGET_FILE:box_host>
             "${FIRMWARE}")
    set_tests_properties(mcp PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)
endif()
