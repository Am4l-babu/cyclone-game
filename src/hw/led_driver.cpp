#ifdef ARDUINO

#include "led_driver.h"

namespace {
constexpr uint32_t MIN_GAP_MS = 2;     // keeps the WS2812 latch time
constexpr uint32_t ANIM_GAP_MS = 16;   // enough for smooth effects
constexpr uint32_t REFRESH_MS = 100;   // repairs a pixel upset by noise
}  // namespace

void LedDriver::begin() {
  ringOut_ = &FastLED.addLeds<WS2812B, RING_PIN, CY_COLOR_ORDER>(ring_, cy::RING_LEDS);
  stripOut_ = &FastLED.addLeds<WS2812B, STRIP_PIN, CY_COLOR_ORDER>(strip_, cy::STRIP_LEDS);
  /* Temporal dithering flickers at the frame rates used here. */
  ringOut_->setDither(DISABLE_DITHER);
  stripOut_->setDither(DISABLE_DITHER);
  FastLED.clear(true);
}

bool LedDriver::show(const cy::Frame &frame, uint8_t ringBrightness, uint8_t stripBrightness,
                     uint32_t now, bool urgent) {
  if (now - lastShow_ < (urgent ? MIN_GAP_MS : ANIM_GAP_MS)) return false;
  bool changed = ringBrightness != lastRing_ || stripBrightness != lastStrip_;
  for (int i = 0; i < cy::RING_LEDS; i++) {
    const CRGB c(frame.ring[i].r, frame.ring[i].g, frame.ring[i].b);
    if (ring_[i] != c) {
      ring_[i] = c;
      changed = true;
    }
  }
  for (int i = 0; i < cy::STRIP_LEDS; i++) {
    const CRGB c(frame.strip[i].r, frame.strip[i].g, frame.strip[i].b);
    if (strip_[i] != c) {
      strip_[i] = c;
      changed = true;
    }
  }
  if (!changed && now - lastShow_ < REFRESH_MS) return true;
  ringOut_->showLeds(ringBrightness);
  stripOut_->showLeds(stripBrightness);
  lastRing_ = ringBrightness;
  lastStrip_ = stripBrightness;
  lastShow_ = now;
  return true;
}

#endif
