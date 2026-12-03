/*
 * Edge-triggered button with debounce.
 *
 * A press is reported on the very first contact, so reaction time is not delayed.
 * The button must then stay released for RELEASE_MS before it can fire again,
 * which swallows contact bounce on both edges and ignores a held button.
 */
#pragma once

#include "../core/cy_types.h"

namespace cy {

class Button {
 public:
  static constexpr uint32_t RELEASE_MS = 30;

  /* down: contact closed right now. latched/latchedAt: a falling edge seen by an
     interrupt since the last call. Returns true once per physical press. */
  bool update(uint32_t now, bool down, bool latched, uint32_t latchedAt, uint32_t &pressedAt) {
    if (armed_) {
      if (!down && !latched) return false;
      armed_ = false;
      releasing_ = false;
      pressedAt = latched ? latchedAt : now;
      return true;
    }
    if (down || latched) {
      releasing_ = false;
    } else if (!releasing_) {
      releasing_ = true;
      releasedAt_ = now;
    } else if (now - releasedAt_ >= RELEASE_MS) {
      armed_ = true;
    }
    return false;
  }

 private:
  bool armed_ = false;  // a button held during boot does nothing until released
  bool releasing_ = false;
  uint32_t releasedAt_ = 0;
};

}  // namespace cy
