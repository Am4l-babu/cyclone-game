/*
 * Event effects. Every effect is a pure function of elapsed time, so drawing one
 * never blocks and can be layered over a running game.
 */
#pragma once

#include "../settings/params.h"

namespace cy {

struct FxDraw {
  uint8_t style = FXS_NONE;
  Rgb color{255, 255, 255};
  uint32_t t = 0;          // ms since the effect started
  uint32_t duration = 1;   // ms
  uint16_t speed = 100;    // percent
  uint8_t intensity = 100; // percent
  uint8_t origin = 0;      // ring position the effect radiates from
};

Rgb effectPixel(const FxDraw &fx, int led);
/* Draws onto a ring. Overlay keeps whatever is brighter underneath. */
void renderEffect(const FxDraw &fx, Rgb ring[RING_LEDS], bool overlay);
/* Samples the same effect across the six strip LEDs. */
void renderEffectStrip(const FxDraw &fx, Rgb strip[STRIP_LEDS]);

}  // namespace cy
