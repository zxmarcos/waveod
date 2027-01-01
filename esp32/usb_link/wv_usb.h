/*
 * The board as USB host of the pedal's MIDI port. A wv_port for the core: whole SysEx both ways.
 */
#pragma once

#include "wv_pedal.h"
#include <stdbool.h>

/* start the USB host and its tasks; devices are found and lost by themselves */
void wv_usb_start(void);
bool wv_usb_connected(void);
void wv_usb_port(struct wv_port *port);
