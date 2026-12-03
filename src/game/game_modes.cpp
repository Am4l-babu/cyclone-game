#include "game_modes.h"

namespace cy {

GameMode &gameMode(uint8_t id) {
  switch (id) {
    case MODE_ENDLESS: return endlessMode();
    case MODE_SUDDEN: return suddenMode();
    case MODE_PRECISION: return precisionMode();
    case MODE_MEMORY: return memoryMode();
    case MODE_RUSH: return rushMode();
    case MODE_SAFE: return safeMode();
    case MODE_REVERSE: return reverseMode();
    case MODE_BOMB: return bombMode();
    case MODE_HUNT: return huntMode();
    case MODE_COMBO: return comboMode();
    case MODE_VERSUS: return versusMode();
    case MODE_PASS: return passMode();
    case MODE_TEAM: return teamMode();
    default: return classicMode();
  }
}

void SingleTargetMode::newTarget(Engine &e) {
  e.targets[0].active = false;
  const int width = e.effectiveWidth();
  const int start = e.placeZone(width, 5);
  e.setTarget(0, start, width);
  lapSteps_ = 0;
  e.overlay(FX_TARGET, start);
}

void SingleTargetMode::step(Engine &e) {
  const uint32_t laps = e.hasParam(P_LAPS) ? e.cfg(P_LAPS) : 0;
  if (laps && ++lapSteps_ >= laps * RING_LEDS) {
    lapSteps_ = 0;
    timeout(e);
  }
}

void SingleTargetMode::press(Engine &e, uint8_t player, uint32_t, bool collected) {
  if (e.onTarget(e.targets[0])) onHit(e, player);
  else if (!collected) fail(e, player);
}

void SingleTargetMode::onHit(Engine &e, uint8_t player) {
  e.hit(player, basePoints(e), e.cursor);
  const bool levelled = e.levelProgress();
  if (e.checkWinScore(player)) return;
  if (levelled) onLevel(e);
  else settle(e, CODE_TARGET);
}

void SingleTargetMode::onLevel(Engine &e) {
  e.overlay(FX_LEVEL, e.cursor);
  settle(e, CODE_TARGET);
}

void SingleTargetMode::fail(Engine &e, uint8_t player) {
  e.miss(player, missFlags(e), e.cursor);
  if (e.active) settle(e, CODE_TARGET);
}

void SingleTargetMode::resume(Engine &e, uint8_t code) {
  switch (code) {
    case CODE_LEVEL:
      e.playFx(FX_LEVEL, NX_MODE, CODE_NEXT);
      break;
    case CODE_NEXT:
      e.beginRound();
      break;
    default:
      /* With no pause we never left PLAY and the step timer keeps running. */
      if (e.phase != PH_PLAY) e.resumePlay();
      newTarget(e);
      break;
  }
}

}  // namespace cy
