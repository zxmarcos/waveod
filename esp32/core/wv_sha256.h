/* SHA-256 (FIPS 180-4), for pairing codes and token hashes: small, and the same on the box and in the tests. */
#pragma once

#include <stddef.h>
#include <stdint.h>

struct wv_sha256 {
    uint32_t h[8];
    uint64_t n;
    uint8_t block[64];
};

void wv_sha256_init(struct wv_sha256 *s);
void wv_sha256_add(struct wv_sha256 *s, const void *data, size_t n);
void wv_sha256_end(struct wv_sha256 *s, uint8_t out[32]);
