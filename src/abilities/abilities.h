/*
 * Special abilities: earned by playing, activated from the web panel (never by
 * the reaction button).
 */
#pragma once

#include "../settings/params.h"

namespace cy {

class Engine;

enum AbilityError : uint8_t {
  ABERR_OK,
  ABERR_DISABLED,
  ABERR_NOT_PLAYING,
  ABERR_PLAYER,
  ABERR_NOT_YOUR_TURN,
  ABERR_CHARGES,
  ABERR_COOLDOWN,
  ABERR_NO_TIMER,
  ABERR_LIMIT,
};
const char *abilityErrorText(uint8_t err);

/* Enabled in the profile and compatible with the current mode. */
bool abilityAvailable(Engine &e, uint8_t ability);
uint8_t activateAbility(Engine &e, uint8_t ability, int player);

}  // namespace cy
