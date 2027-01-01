/*
 * New firmware over the network, into the other of the two app slots (partitions.csv). The window and the code are
 * the core's (wv_listen.h); this writes the image. A new image that does not stay up is rolled back.
 */
#pragma once

#include "wv_listen.h"

const struct wv_update *update_sink(void);
/* the running image works: keep it. Call once it has been up for a while. */
void update_confirm(void);
