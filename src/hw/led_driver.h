/* WS2812B output through FastLED: the 24 LED ring and the 6 LED strip. */
#pragma once

#ifdef ARDUINO

#include <FastLED.h>

#include "../core/cy_types.h"

/* v1 declared both strips as RGB; keep it so existing builds look the same.
   If red and green appear swapped on your LEDs, build with
   -DCY_COLOR_ORDER=GRB (see platformio.ini). */
#ifndef CY_COLOR_ORDER
#define CY_COLOR_ORDER RGB
#endif

class LedDriver {
 public:
  static constexpr uint8_t RING_PIN = 2;    // D4 / GPIO2
  static constexpr uint8_t STRIP_PIN = 14;  // D5 / GPIO14

  void begin();
  /* Sends the frame when it changed, with separate brightness per strip.
     urgent: the cursor moved or the phase changed, so it must appear at once;
     otherwise (animation) updates are limited to about 60 per second.
     Returns false when the call was too soon and should be repeated. */
  bool show(const cy::Frame &frame, uint8_t ringBrightness, uint8_t stripBrightness,
            uint32_t now, bool urgent);

 private:
  CRGB ring_[cy::RING_LEDS];
  CRGB strip_[cy::STRIP_LEDS];
  CLEDController *ringOut_ = nullptr;
  CLEDController *stripOut_ = nullptr;
  uint8_t lastRing_ = 0, lastStrip_ = 0;
  uint32_t lastShow_ = 0;
};

#endif
