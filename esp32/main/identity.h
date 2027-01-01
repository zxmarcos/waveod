/*
 * The box's key and self-signed certificate, made once and kept in flash, and TLS with them. The apps pin the
 * certificate's SHA-256, so a reset unpairs them.
 */
#pragma once

#include "wv_listen.h"

/* load or make them, after the radio is on (it feeds the random generator); 0 = ready */
int identity_start(void);
const uint8_t *identity_fingerprint(void);                  /* 32 bytes, once ready */
const struct wv_tls *identity_tls(void);
