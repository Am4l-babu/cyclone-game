#include "powerups.h"

#include "../game/game_engine.h"

namespace cy {

bool powerupUsable(Engine &e, uint8_t type) {
  if (type >= PU_COUNT || !e.hasParam(P_PU_ENABLE) || !e.cfg(P_PU_ENABLE)) return false;
  if (!(puModes(type) & (1u << e.mode)) || !e.cfg(puParam(type, PUF_ON))) return false;
  if (type == PU_TIME && gameMode(e.mode).timeLeft(e) < 0) return false;
  if (type == PU_LIFE &&
      e.pool(e.current).lives >= maxOf(e.cfg(P_LIVES), e.cfg(P_LIVES_MAX)))
    return false;
  return true;
}

bool spawnPickup(Engine &e, uint8_t type) {
  if (e.pickup.active || !powerupUsable(e, type)) return false;
  const int width = e.cfg(P_PU_WIDTH);
  const int pos = e.placeZone(width, 4);
  e.pickup.type = type;
  e.pickup.pos = pos;
  e.pickup.width = width;
  e.pickup.born = e.clock;
  e.pickup.life = e.cfg(P_PU_LIFE) * 1000;
  e.pickup.active = true;
  e.overlay(FX_PUSPAWN, pos, -1, e.cfg(puParam(type, PUF_COLOR)));
  e.emit(EV_PUSPAWN, e.current);
  return true;
}

void tickPowerups(Engine &e) {
  if (!e.hasParam(P_PU_ENABLE) || !e.cfg(P_PU_ENABLE)) {
    e.pickup.active = false;
    return;
  }
  if (e.pickup.active && e.clock - e.pickup.born >= e.pickup.life) e.pickup.active = false;
  if (!gameMode(e.mode).allowPickups(e)) return;
  if (e.clock - e.lastSpawn < static_cast<uint32_t>(e.cfg(P_PU_EVERY)) * 1000) return;
  e.lastSpawn = e.clock;
  if (e.pickup.active) return;

  int running = 0;
  for (const Player &p : e.players) running += p.mods.pickupCount();
  if (running >= e.cfg(P_PU_MAX)) return;

  /* Random starting point so no type is favoured by list order. */
  const int first = e.rng.below(PU_COUNT);
  for (int k = 0; k < PU_COUNT; k++) {
    const uint8_t t = (first + k) % PU_COUNT;
    if (powerupUsable(e, t) && e.rng.chance(e.cfg(puParam(t, PUF_CHANCE)))) {
      spawnPickup(e, t);
      return;
    }
  }
}

bool pickupUnderCursor(Engine &e) {
  return e.pickup.active && inZone(e.cursor, e.pickup.pos, e.pickup.width);
}

void collectPickup(Engine &e, uint8_t player) {
  Pickup &p = e.pickup;
  if (!p.active) return;
  p.active = false;

  const uint8_t type = p.type;
  const uint32_t dur = e.cfg(puParam(type, PUF_DUR));
  const int str = e.cfg(puParam(type, PUF_STR));
  Modifiers &mods = e.modsFor(player);
  Player &owner = e.pool(player);
  switch (type) {
    case PU_DOUBLE: mods.add(MK_DOUBLE, true, dur, 0, str, e.clock); break;
    case PU_SLOW: mods.add(MK_SLOW, true, 0, dur, str, e.clock); break;
    case PU_SHIELD: mods.add(MK_SHIELD, true, str, dur, 1, e.clock); break;
    case PU_LIFE:
      owner.lives = minOf<int>(owner.lives + str, maxOf(e.cfg(P_LIVES), e.cfg(P_LIVES_MAX)));
      break;
    case PU_PRECISION: mods.add(MK_PRECISION, true, 0, dur, str, e.clock); break;
    case PU_TIME: gameMode(e.mode).addTime(e, str * 1000); break;
    case PU_COMBO: mods.add(MK_COMBOSAVE, true, str, dur, 1, e.clock); break;
    case PU_FREEZE: mods.add(MK_FREEZE, true, 0, dur, 1, e.clock); break;
    default: break;
  }
  owner.score += e.cfg(puParam(type, PUF_BONUS));

  /* Per-type collection animation, or the general one when set to "none". */
  const uint8_t style = e.cfg(puParam(type, PUF_FX));
  const int32_t colour = e.cfg(puParam(type, PUF_COLOR));
  if (style != FXS_NONE)
    e.overlayRaw(style, rgbFrom(colour), e.cfg(fxParam(FX_PUGET, FXF_MS)), p.pos, FX_PUGET);
  else
    e.overlay(FX_PUGET, p.pos, player, colour);
  e.emit(EV_PUGET, player);
}

void renderPickup(Engine &e, Frame &f) {
  const Pickup &p = e.pickup;
  if (!p.active) return;
  const Rgb c = e.color(puParam(p.type, PUF_COLOR));
  const uint32_t t =
      static_cast<uint32_t>(static_cast<uint64_t>(e.now) * e.cfg(P_ANIM_SPEED) / 100);
  for (int k = 0; k < p.width; k++) {
    const int pos = wrapRing(p.pos + k);
    if (pos == e.cursor) continue;
    Rgb out = c;
    switch (e.cfg(puParam(p.type, PUF_ANIM))) {
      case PA_BLINK_FAST: if ((t / 100) % 2) out = dim(c, 15); break;
      case PA_BLINK_SLOW: if ((t / 350) % 2) out = dim(c, 15); break;
      case PA_PULSE: {
        const uint32_t x = (t % 900) * 440 / 900;
        out = dim(c, 35 + (x <= 220 ? x : 440 - x));
        break;
      }
      case PA_TWIN: if ((t / 180 + k) % 2) out = Rgb{120, 120, 120}; break;
      case PA_SPARKLE: if ((t / 80 + k * 2) % 3 == 0) out = dim(c, 40); break;
      case PA_RAINBOW: out = hsvRainbow(static_cast<uint8_t>(t / 4 + k * 40), 255, 255); break;
      case PA_HEARTBEAT: {
        const uint32_t x = t % 1000;
        if (!(x < 120 || (x >= 220 && x < 340))) out = dim(c, 30);
        break;
      }
      default: break;
    }
    f.ring[pos] = out;
  }
}

}  // namespace cy
