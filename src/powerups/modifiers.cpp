#include "modifiers.h"

namespace cy {

const char *modKey(uint8_t kind) {
  static const char *const KEYS[MK_COUNT] = {"double",    "boost", "slow",  "shield",
                                             "precision", "combo", "freeze"};
  return KEYS[kind < MK_COUNT ? kind : 0];
}

void Modifiers::add(uint8_t kind, bool fromPickup, uint8_t uses, uint32_t durationMs,
                    int strength, uint32_t clock) {
  Modifier *slot = nullptr;
  for (Modifier &x : m) {
    if (x.active && x.kind == kind && x.fromPickup == fromPickup) {
      slot = &x;
      break;
    }
    if (!x.active && !slot) slot = &x;
  }
  if (!slot) slot = &m[0];
  slot->active = true;
  slot->kind = kind;
  slot->fromPickup = fromPickup;
  slot->uses = uses;
  slot->timed = durationMs > 0;
  slot->until = clock + durationMs;
  slot->strength = strength;
}

void Modifiers::expire(uint32_t clock) {
  for (Modifier &x : m) {
    if (x.active && x.timed && static_cast<int32_t>(clock - x.until) >= 0) x.active = false;
  }
}

bool Modifiers::has(uint8_t kind) const {
  for (const Modifier &x : m) {
    if (x.active && x.kind == kind) return true;
  }
  return false;
}

int Modifiers::strongest(uint8_t kind) const {
  int best = 0;
  for (const Modifier &x : m) {
    if (x.active && x.kind == kind) best = maxOf<int>(best, x.strength);
  }
  return best;
}

bool Modifiers::consume(uint8_t kind) {
  for (Modifier &x : m) {
    if (x.active && x.kind == kind) {
      if (x.uses <= 1) x.active = false;
      else x.uses--;
      return true;
    }
  }
  return false;
}

int Modifiers::scoreMultiplier() const {
  const int d = strongest(MK_DOUBLE), b = strongest(MK_BOOST);
  return (d > 1 ? d : 1) * (b > 1 ? b : 1);
}

void Modifiers::spendScoringHit() {
  for (Modifier &x : m) {
    if (x.active && x.kind == MK_DOUBLE && x.uses) {
      if (--x.uses == 0) x.active = false;
    }
  }
}

int Modifiers::pickupCount() const {
  int n = 0;
  for (const Modifier &x : m) n += (x.active && x.fromPickup) ? 1 : 0;
  return n;
}

}  // namespace cy
