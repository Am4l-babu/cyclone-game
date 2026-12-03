/* Collectible power-ups: they appear on the ring and are caught with the button. */
#pragma once

#include "../settings/params.h"

namespace cy {

class Engine;

struct Pickup {
  bool active;
  uint8_t type, pos, width;
  uint32_t born, life;  // game clock
};

/* Enabled in the profile, compatible with the mode and useful right now. */
bool powerupUsable(Engine &e, uint8_t type);
bool spawnPickup(Engine &e, uint8_t type);
void tickPowerups(Engine &e);
/* Is the cursor on the pickup right now? */
bool pickupUnderCursor(Engine &e);
/* Gives the pickup's effect to the player and removes it. */
void collectPickup(Engine &e, uint8_t player);
void renderPickup(Engine &e, Frame &frame);

}  // namespace cy
