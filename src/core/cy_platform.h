/*
 * Platform shim for the portable core.
 *
 * Everything under core/, game/, effects/, powerups/, abilities/, settings/,
 * web/api + web/captive and ui/game_status is plain C++ with no Arduino or C
 * library dependency. The same files are compiled into the ESP8266 firmware and
 * into the WebAssembly module used by docs/simulator.html and the host tests.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef ARDUINO
#include <pgmspace.h>
#define CY_PROGMEM PROGMEM
#define CY_MEMCPY_P(dst, src, n) memcpy_P((dst), (src), (n))
#else
#define CY_PROGMEM
#define CY_MEMCPY_P(dst, src, n) cy::memCopy((dst), (src), (n))
#endif
