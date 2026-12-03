/* Shared base for the modes built around one target, and the mode registry. */
#pragma once

#include "game_engine.h"

namespace cy {

enum ModeCode : uint8_t {
  CODE_TARGET,       // show the next target
  CODE_LEVEL,        // play the level effect
  CODE_NEXT,         // start the next round
  CODE_HIT,          // Classic: successful press
  CODE_FAIL,         // Classic: missed
  CODE_TURN,         // hand over to the next player
  CODE_TURN_END,     // Head-to-Head: a hot-seat turn is complete
  CODE_ROUND_END,    // Head-to-Head: both players are done
  CODE_AFTER_ROUND,  // Head-to-Head / Pass the Bomb: after the round effect
};

class SingleTargetMode : public GameMode {
 public:
  void roundStart(Engine &e) override { newTarget(e); }
  void step(Engine &e) override;
  void press(Engine &e, uint8_t player, uint32_t pressClock, bool collected) override;
  void resume(Engine &e, uint8_t code) override;

 protected:
  uint32_t lapSteps_ = 0;  // cursor steps since the target appeared

  virtual void newTarget(Engine &e);
  virtual int32_t basePoints(Engine &e) { return e.cfg(P_POINTS); }
  virtual uint8_t missFlags(Engine &) { return MISS_LIFE | MISS_PENALTY; }
  virtual void onHit(Engine &e, uint8_t player);
  virtual void onLevel(Engine &e);
  virtual void fail(Engine &e, uint8_t player);
  /* The lap allowance ran out. */
  virtual void timeout(Engine &e) { fail(e, e.current); }
  /* Pause on the result, then continue with `code`. */
  void settle(Engine &e, uint8_t code) { e.freeze(e.cfg(P_HIT_PAUSE), NX_MODE, code); }
};

GameMode &classicMode();
GameMode &endlessMode();
GameMode &suddenMode();
GameMode &precisionMode();
GameMode &memoryMode();
GameMode &rushMode();
GameMode &safeMode();
GameMode &reverseMode();
GameMode &bombMode();
GameMode &huntMode();
GameMode &comboMode();
GameMode &versusMode();
GameMode &passMode();
GameMode &teamMode();

}  // namespace cy
