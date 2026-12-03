/*
 * Temporary effects on a player. Power-ups and abilities both feed this list, so
 * game modes only ever ask "how wide", "how slow", "am I shielded".
 * All times are in game-clock milliseconds, which only advances during play.
 */
#pragma once

#include "../core/cy_types.h"

namespace cy {

enum ModKind : uint8_t {
  MK_DOUBLE,     // score multiplier, limited number of hits
  MK_BOOST,      // score multiplier, limited time
  MK_SLOW,       // cursor slower by strength percent
  MK_SHIELD,     // absorbs misses
  MK_PRECISION,  // wider target by strength LEDs
  MK_COMBOSAVE,  // keeps the streak through a miss
  MK_FREEZE,     // stops target movement / expiry
  MK_COUNT
};
const char *modKey(uint8_t kind);

constexpr int MODIFIERS_PER_PLAYER = 8;

struct Modifier {
  bool active;
  uint8_t kind;
  bool fromPickup;
  uint8_t uses;    // 0 = not limited by uses
  bool timed;
  uint32_t until;
  int16_t strength;
};

struct Modifiers {
  Modifier m[MODIFIERS_PER_PLAYER];

  void clear() { memZero(m, sizeof(m)); }
  /* Re-collecting the same effect from the same source refreshes it. */
  void add(uint8_t kind, bool fromPickup, uint8_t uses, uint32_t durationMs, int strength,
           uint32_t clock);
  void expire(uint32_t clock);
  bool has(uint8_t kind) const;
  int strongest(uint8_t kind) const;
  /* Spends one use of an effect; false when none is active. */
  bool consume(uint8_t kind);
  int scoreMultiplier() const;
  void spendScoringHit();  // counts down hit-limited double score
  int pickupCount() const;
};

}  // namespace cy
