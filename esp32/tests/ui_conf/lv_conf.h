/* LVGL for the box's screens built on a computer; the board sets the same in sdkconfig.defaults */
#ifndef LV_CONF_H
#define LV_CONF_H

#define LV_COLOR_DEPTH              16
#define LV_USE_STDLIB_MALLOC        LV_STDLIB_CLIB
#define LV_USE_STDLIB_STRING        LV_STDLIB_CLIB
#define LV_USE_STDLIB_SPRINTF       LV_STDLIB_CLIB
#define LV_DEF_REFR_PERIOD          20
#define LV_FONT_MONTSERRAT_20       1       /* the keyboard's symbols */
#endif
