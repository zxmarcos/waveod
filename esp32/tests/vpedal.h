/*
 * A pedal without hardware: waveod's own host build (the application, the USB stack, a flash made from the
 * firmware update file), driven as a USB host drives it. Nothing outside this process is touched.
 */
#pragma once

#include "wv_pedal.h"

int vpedal_start(const char *firmware);             /* 0 = enumerated */
void vpedal_port(struct wv_port *port);
void vpedal_run(uint32_t ms);                       /* the pedal's time */
