#include "led_effects.h"

namespace cy {
namespace {

uint32_t hashPixel(uint32_t a, uint32_t b) {
  uint32_t h = a * 2654435761u ^ (b + 0x9E3779B9u) * 2246822519u;
  h ^= h >> 15;
  h *= 3266489917u;
  return h ^ (h >> 13);
}

/* 0..255..0 triangle wave. */
uint8_t triangle(uint32_t t, uint32_t period) {
  const uint32_t x = (t % period) * 510 / period;
  return x <= 255 ? x : 510 - x;
}

}  // namespace

Rgb effectPixel(const FxDraw &fx, int i) {
  const uint32_t t = fx.t;
  const uint32_t s = t * fx.speed / 100;  // speed-adjusted time
  const uint32_t dur = fx.duration ? fx.duration : 1;
  Rgb c = fx.color;
  int level = 0;  // 0..255

  switch (fx.style) {
    case FXS_BLINK:
      level = (s / 100) % 2 == 0 ? 255 : 0;
      break;
    case FXS_RIPPLE: {
      const int d = ringDistance(i, fx.origin);
      for (int wave = 0; wave < 2; wave++) {
        const int radius = static_cast<int>((s / 45 + wave * 7) % 14);
        const int gap = absOf(d - radius);
        const int l = gap == 0 ? 255 : (gap == 1 ? 90 : 0);
        level = maxOf(level, l);
      }
      break;
    }
    case FXS_SPARKLE:
      level = hashPixel(i, s / 60) % 100 < 28 ? 255 : 0;
      break;
    case FXS_RAINBOW:
      c = hsvRainbow(static_cast<uint8_t>(i * 256 / RING_LEDS + s / 5), 255, 255);
      level = 255;
      break;
    case FXS_SPIN: {
      const int d = wrapRing(static_cast<int>((s / 45) % RING_LEDS) - i) % 8;
      level = d == 0 ? 255 : (d == 1 ? 120 : (d == 2 ? 40 : 0));
      break;
    }
    case FXS_FILL:
      level = static_cast<uint32_t>(wrapRing(i - fx.origin)) <= t * RING_LEDS / dur ? 255 : 0;
      break;
    case FXS_CHASE:
      level = (i + s / 90) % 3 == 0 ? 255 : 0;
      break;
    case FXS_PULSE:
      level = triangle(s, 700);
      break;
    case FXS_COMET: {
      const int d = wrapRing(static_cast<int>((s / 30) % RING_LEDS) - i);
      level = d < 8 ? 255 - d * 32 : 0;
      break;
    }
    case FXS_SWEEP: {
      /* Two bands travel from the origin to the far side. */
      const int front = static_cast<int>(t * 18 / dur);
      const int behind = front - ringDistance(i, fx.origin);
      level = (behind >= 0 && behind < 6) ? 255 - behind * 40 : 0;
      break;
    }
    case FXS_FLASH:
      /* Three on/off cycles over the duration (v1: 500 ms on, 500 ms off). */
      level = (t * 6 / dur) % 2 == 0 ? 255 : 0;
      break;
    case FXS_WARNING:
      level = ((i / 4 + s / 160) % 2 == 0) ? triangle(s, 320) : 0;
      break;
    case FXS_EXPLOSION: {
      const uint32_t flash = dur / 8 + 1;
      if (t < flash) {
        c = Rgb{255, 255, 220};
        level = 255;
        break;
      }
      const int d = ringDistance(i, fx.origin);
      const int front = static_cast<int>((t - flash) * 16 / (dur / 3 + 1));
      if (d <= front) {
        const uint32_t left = t < dur ? (dur - t) * 255 / dur : 0;
        const bool spark = hashPixel(i, s / 50) % 100 < 35;
        if (spark && d < front) c = Rgb{255, 200, 60};
        level = static_cast<int>(left * (spark ? 255 : 150) / 255);
        if (d == front) level = 255;
      }
      break;
    }
    case FXS_CELEBRATE: {
      const uint32_t h = hashPixel(i, s / 90);
      if (h % 100 < 30) {
        c = hsvRainbow(static_cast<uint8_t>(h >> 8), 255, 255);
        level = 255;
      } else if ((i + s / 60) % 6 < 2) {
        level = 200;
      }
      break;
    }
    default:
      break;
  }
  level = clampOf(level, 0, 255) * fx.intensity / 100;
  return dim(c, static_cast<uint8_t>(level));
}

void renderEffect(const FxDraw &fx, Rgb ring[RING_LEDS], bool overlay) {
  if (fx.style == FXS_NONE) return;
  for (int i = 0; i < RING_LEDS; i++) {
    const Rgb p = effectPixel(fx, i);
    ring[i] = overlay ? brighten(ring[i], p) : p;
  }
}

void renderEffectStrip(const FxDraw &fx, Rgb strip[STRIP_LEDS]) {
  for (int i = 0; i < STRIP_LEDS; i++) strip[i] = effectPixel(fx, i * RING_LEDS / STRIP_LEDS);
}

}  // namespace cy
