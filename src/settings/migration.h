/*
 * Import of the v1 EEPROM layout (read only, the EEPROM is never rewritten):
 *   0-5     level speeds (ms)
 *   10      brightness
 *   11-13   running LED colour
 *   14-16   target LED colour
 *   20-199  five custom presets, 36 bytes each:
 *           [0] active flag, [1..20] name, [21..26] level speeds
 */
#pragma once

#include "store.h"

namespace cy {

constexpr int LEGACY_EEPROM_SIZE = 512;

/* Applies valid v1 data to the Classic profile and creates up to five presets.
   Returns true when anything was imported. */
bool migrateLegacy(const uint8_t *eeprom, Store &store);

}  // namespace cy
