/*
 * What the box keeps in its flash (NVS): whole texts and blobs by name, at most 15 characters.
 */
#pragma once

#include "wv_box.h"

void store_init(void);
const struct wv_store *store_box(void);                     /* for the core */
/* a blob, malloc'd with a 0 after it; NULL = none */
void *store_get(const char *name, size_t *n);
int store_put(const char *name, const void *data, size_t n);
/* everything goes: key, certificate, pairings, layouts and the Wi-Fi password (FR-015) */
void store_erase(void);
