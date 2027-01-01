# The screens, with the pedal's fonts (they have the accented letters LVGL's own lack)
set(FONTS "${CMAKE_CURRENT_LIST_DIR}/../../src/ui/fonts")
idf_component_register(SRCS "ui.c" "ui_net.c" "ui_look.c" "picture.c" "${FONTS}/font_body_16.c" "${FONTS}/font_value_20.c" "${FONTS}/font_value_26.c"
                            "${FONTS}/font_title_40.c" "${FONTS}/font_hero_76.c"
                       INCLUDE_DIRS "."
                       REQUIRES lvgl
                       PRIV_REQUIRES core)
target_compile_definitions(${COMPONENT_LIB} PRIVATE LV_LVGL_H_INCLUDE_SIMPLE)
