/* Basic types, constants, math, colour and string helpers. */
#pragma once

#include "cy_platform.h"

#define CY_VERSION "3.0.0"

namespace cy {

constexpr int RING_LEDS = 24;     // main game ring
constexpr int STRIP_LEDS = 6;     // progress / status strip
constexpr int MAX_PLAYERS = 8;
constexpr int NAME_LEN = 17;      // player name incl. terminator
constexpr int PRESET_NAME_LEN = 32;

/* ---------- small math ---------- */
template <typename T> inline T minOf(T a, T b) { return a < b ? a : b; }
template <typename T> inline T maxOf(T a, T b) { return a > b ? a : b; }
template <typename T> inline T clampOf(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }
template <typename T> inline T absOf(T v) { return v < 0 ? -v : v; }

/* Wrap any integer onto the ring. */
inline int wrapRing(int p) {
  p %= RING_LEDS;
  return p < 0 ? p + RING_LEDS : p;
}
/* Shortest distance between two ring positions (0..12). */
inline int ringDistance(int a, int b) {
  int d = wrapRing(a - b);
  return d > RING_LEDS / 2 ? RING_LEDS - d : d;
}
/* Is pos inside the zone [start, start + width) on the ring? */
inline bool inZone(int pos, int start, int width) { return wrapRing(pos - start) < width; }

/* ---------- memory / strings (no libc) ---------- */
inline void memCopy(void *dst, const void *src, size_t n) {
  uint8_t *d = static_cast<uint8_t *>(dst);
  const uint8_t *s = static_cast<const uint8_t *>(src);
  while (n--) *d++ = *s++;
}
inline void memZero(void *dst, size_t n) {
  uint8_t *d = static_cast<uint8_t *>(dst);
  while (n--) *d++ = 0;
}
inline size_t strLen(const char *s) {
  size_t n = 0;
  while (s[n]) n++;
  return n;
}
inline bool strEq(const char *a, const char *b) {
  while (*a && *a == *b) { a++; b++; }
  return *a == *b;
}
inline bool strStarts(const char *s, const char *prefix) {
  while (*prefix) {
    if (*s++ != *prefix++) return false;
  }
  return true;
}
/* Bounded copy that always terminates. */
inline void strCopy(char *dst, const char *src, size_t cap) {
  if (!cap) return;
  size_t i = 0;
  while (src[i] && i + 1 < cap) { dst[i] = src[i]; i++; }
  dst[i] = 0;
}
inline void strAppend(char *dst, const char *src, size_t cap) {
  size_t n = strLen(dst);
  if (n < cap) strCopy(dst + n, src, cap - n);
}
inline void strAppendUint(char *dst, uint32_t v, size_t cap, int minDigits = 1) {
  char tmp[12];
  int n = 0;
  do { tmp[n++] = '0' + (v % 10); v /= 10; } while (v);
  while (n < minDigits && n < 11) tmp[n++] = '0';
  size_t len = strLen(dst);
  while (n && len + 1 < cap) dst[len++] = tmp[--n];
  dst[len] = 0;
}
/* Strict decimal integer parse ("-12", "40"). */
inline bool parseInt(const char *s, int32_t &out) {
  if (!s || !*s) return false;
  bool neg = false;
  if (*s == '-') { neg = true; s++; }
  if (!*s) return false;
  int32_t v = 0;
  int digits = 0;
  while (*s) {
    if (*s < '0' || *s > '9' || ++digits > 9) return false;
    v = v * 10 + (*s++ - '0');
  }
  out = neg ? -v : v;
  return true;
}
inline int hexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}
/* "#rrggbb" -> 0xRRGGBB */
inline bool parseHexColor(const char *s, int32_t &out) {
  if (!s || s[0] != '#' || strLen(s) != 7) return false;
  int32_t v = 0;
  for (int i = 1; i < 7; i++) {
    int d = hexDigit(s[i]);
    if (d < 0) return false;
    v = (v << 4) | d;
  }
  out = v;
  return true;
}

/* ---------- hashing ---------- */
inline uint32_t fnv1a(const char *s) {
  uint32_t h = 2166136261u;
  while (*s) { h ^= static_cast<uint8_t>(*s++); h *= 16777619u; }
  return h;
}
inline uint32_t crc32(const uint8_t *p, size_t n) {
  uint32_t c = 0xFFFFFFFFu;
  while (n--) {
    c ^= *p++;
    for (int i = 0; i < 8; i++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1)));
  }
  return ~c;
}

/* ---------- colour ---------- */
struct Rgb {
  uint8_t r, g, b;
};
inline Rgb rgb(uint8_t r, uint8_t g, uint8_t b) { return Rgb{r, g, b}; }
inline Rgb rgbFrom(int32_t v) {
  return Rgb{static_cast<uint8_t>((v >> 16) & 255), static_cast<uint8_t>((v >> 8) & 255),
             static_cast<uint8_t>(v & 255)};
}
inline bool isBlack(const Rgb &c) { return !(c.r | c.g | c.b); }
/* Same rounding as FastLED (FASTLED_SCALE8_FIXED). */
inline uint8_t scale8(uint8_t i, uint8_t s) {
  return static_cast<uint8_t>((static_cast<uint16_t>(i) * (1 + static_cast<uint16_t>(s))) >> 8);
}
inline uint8_t scale8Video(uint8_t i, uint8_t s) {
  return static_cast<uint8_t>(((static_cast<int>(i) * s) >> 8) + ((i && s) ? 1 : 0));
}
inline Rgb dim(const Rgb &c, uint8_t s) { return Rgb{scale8(c.r, s), scale8(c.g, s), scale8(c.b, s)}; }
/* Per-channel maximum: used to layer effects without washing them out. */
inline Rgb brighten(const Rgb &a, const Rgb &b) {
  return Rgb{maxOf(a.r, b.r), maxOf(a.g, b.g), maxOf(a.b, b.b)};
}

/* Port of FastLED's hsv2rgb_rainbow so firmware and simulator match exactly. */
inline Rgb hsvRainbow(uint8_t hue, uint8_t sat, uint8_t val) {
  uint8_t offset8 = static_cast<uint8_t>((hue & 0x1F) << 3);
  uint8_t third = scale8(offset8, 85);
  uint8_t twothirds = scale8(offset8, 170);
  uint8_t r = 0, g = 0, b = 0;
  switch (hue >> 5) {
    case 0: r = 255 - third; g = third; break;
    case 1: r = 171; g = 85 + third; break;
    case 2: r = 171 - twothirds; g = 170 + third; break;
    case 3: g = 255 - third; b = third; break;
    case 4: g = 171 - twothirds; b = 85 + twothirds; break;
    case 5: r = third; b = 255 - third; break;
    case 6: r = 85 + third; b = 171 - third; break;
    default: r = 170 + third; b = 85 - third; break;
  }
  if (sat != 255) {
    if (sat == 0) {
      r = g = b = 255;
    } else {
      uint8_t desat = 255 - sat;
      desat = scale8Video(desat, desat);
      uint8_t satscale = 255 - desat;
      r = scale8(r, satscale) + desat;
      g = scale8(g, satscale) + desat;
      b = scale8(b, satscale) + desat;
    }
  }
  if (val != 255) {
    val = scale8Video(val, val);
    if (val == 0) {
      r = g = b = 0;
    } else {
      r = scale8(r, val);
      g = scale8(g, val);
      b = scale8(b, val);
    }
  }
  return Rgb{r, g, b};
}

struct Frame {
  Rgb ring[RING_LEDS];
  Rgb strip[STRIP_LEDS];
};

/* ---------- random numbers (xorshift32, seedable for fair rounds) ---------- */
struct Rng {
  uint32_t s = 0x2545F491u;
  void seed(uint32_t v) {
    s = v ? v : 0x2545F491u;
    next();
    next();
  }
  uint32_t next() {
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
  }
  /* 0 .. n-1 (0 when n == 0) */
  uint32_t below(uint32_t n) { return n ? (next() >> 8) % n : 0; }
  /* lo .. hi inclusive */
  int range(int lo, int hi) { return hi <= lo ? lo : lo + static_cast<int>(below(hi - lo + 1)); }
  bool chance(int percent) { return static_cast<int>(below(100)) < percent; }
};

}  // namespace cy
