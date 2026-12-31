/*
 * The real gear an amp or a cab of the original's is based on ("Marshall JCM800" for Brit 800): the original's names
 * do not say it. The table is generated (tools/gen_gear.py); the Studio shows the same one.
 */
#pragma once

#include <stdint.h>

/* the gear of a catalog item's id, or 0 when there is none to tell */
const char *gear_of(uint32_t id);
