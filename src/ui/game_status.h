/* The live status document polled by the web panel (GET /api/state). */
#pragma once

#include "../game/game_engine.h"

namespace cy {

/* Events newer than `sinceEvent` are listed; `withFrame` adds the LED colours. */
void writeStatus(Engine &e, JsonWriter &w, uint32_t sinceEvent, bool withFrame);

}  // namespace cy
