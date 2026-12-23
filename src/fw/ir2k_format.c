#include "fw/ir2k_format.h"
#include "fw/crc32.h"
#include <stddef.h>

uint32_t ir2k_crc(const struct ir2k_header *h)
{
    const uint8_t *p = (const uint8_t *)h;
    const unsigned at = (unsigned)offsetof(struct ir2k_header, crc32);
    uint32_t crc = crc32(0, p, at);
    crc = crc32(crc, p + at + sizeof h->crc32, IR2K_HEADER - at - sizeof h->crc32);
    return crc32(crc, p + IR2K_HEADER, IR2K_TAP_BYTES);
}
