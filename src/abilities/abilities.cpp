#include "abilities.h"

#include "../game/game_engine.h"

namespace cy {

const char *abilityErrorText(uint8_t err) {
  static const char *const TEXT[] = {
      "ok",
      "ability is not available in this mode",
      "no game is being played",
      "unknown player",
      "it is not that player's turn",
      "not enough charges",
      "ability is cooling down",
      "this game has no timer",
      "too many effects active",
  };
  return TEXT[err <= ABERR_LIMIT ? err : 0];
}

bool abilityAvailable(Engine &e, uint8_t a) {
  return a < AB_COUNT && e.hasParam(P_AB_ENABLE) && e.cfg(P_AB_ENABLE) &&
         (abModes(a) & (1u << e.mode)) && e.cfg(abParam(a, ABF_ON));
}

uint8_t activateAbility(Engine &e, uint8_t a, int player) {
  if (!abilityAvailable(e, a)) return ABERR_DISABLED;
  if (!e.active || (e.phase != PH_PLAY && e.phase != PH_FREEZE)) return ABERR_NOT_PLAYING;
  if (player < 0) player = e.current;
  if (player >= e.playerCount) return ABERR_PLAYER;
  const bool turnBased =
      e.mode == MODE_TEAM || (e.mode == MODE_VERSUS && !e.simultaneous);
  if (turnBased && player != e.current) return ABERR_NOT_YOUR_TURN;
  if (a == AB_TIME && gameMode(e.mode).timeLeft(e) < 0) return ABERR_NO_TIMER;

  Player &p = e.players[player];
  const int cost = e.cfg(abParam(a, ABF_COST));
  if (p.charges < cost) return ABERR_CHARGES;
  if (static_cast<int32_t>(e.clock - p.abilityReady[a]) < 0) return ABERR_COOLDOWN;

  const uint32_t dur = e.cfg(abParam(a, ABF_DUR));
  const uint32_t timed = maxOf<uint32_t>(dur, 1000);
  const int str = e.cfg(abParam(a, ABF_STR));
  Modifiers &mods = e.modsFor(player);
  switch (a) {
    case AB_SLOW: mods.add(MK_SLOW, false, 0, timed, str, e.clock); break;
    case AB_SHIELD: mods.add(MK_SHIELD, false, str, dur, 1, e.clock); break;
    case AB_FOCUS: mods.add(MK_PRECISION, false, 0, timed, str, e.clock); break;
    case AB_BOOST: mods.add(MK_BOOST, false, 0, timed, str, e.clock); break;
    case AB_TIME: gameMode(e.mode).addTime(e, str * 1000); break;
    case AB_COMBO: mods.add(MK_COMBOSAVE, false, str, dur, 1, e.clock); break;
    default: break;
  }
  p.charges -= cost;
  p.abilityReady[a] = e.clock + e.cfg(abParam(a, ABF_COOLDOWN)) * 1000;
  e.overlay(FX_ABILITY, e.cursor, player, e.cfg(P_C_ABILITY));
  e.emit(EV_ABILITY, player);
  return ABERR_OK;
}

}  // namespace cy
