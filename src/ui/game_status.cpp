#include "game_status.h"

namespace cy {
namespace {

void writePlayer(Engine &e, JsonWriter &w, int i) {
  const Player &p = e.players[i];
  w.beginObject();
  w.str("name", e.store->playerName(i));
  w.num("score", p.score);
  w.num("lives", p.lives);
  w.boolean("alive", p.alive);
  w.num("charges", p.charges);
  w.num("streak", p.streak);
  w.num("hits", p.hits);
  w.num("attempts", p.attempts);
  w.num("roundsWon", p.roundsWon);
  w.beginArray("effects");
  for (const Modifier &m : p.mods.m) {
    if (!m.active) continue;
    w.beginObject();
    w.str("kind", modKey(m.kind));
    w.str("from", m.fromPickup ? "powerup" : "ability");
    if (m.timed) w.num("ms", maxOf<int32_t>(0, static_cast<int32_t>(m.until - e.clock)));
    if (m.uses) w.num("uses", m.uses);
    w.endObject();
  }
  w.endArray();
  w.beginArray("cooldown");  // ms until each ability is usable
  for (int a = 0; a < AB_COUNT; a++)
    w.num(nullptr, maxOf<int32_t>(0, static_cast<int32_t>(p.abilityReady[a] - e.clock)));
  w.endArray();
  w.endObject();
}

}  // namespace

void writeStatus(Engine &e, JsonWriter &w, uint32_t sinceEvent, bool withFrame) {
  GameMode &m = gameMode(e.mode);
  Player &pool = e.pool(e.current);

  w.beginObject();
  w.str("version", CY_VERSION);
  w.num("mode", e.mode);
  w.str("modeKey", modeKey(e.mode));
  w.str("phase", phaseKey(e.phase));
  w.boolean("active", e.active);
  w.num("preset", e.cfg(P_PRESET));
  w.unum("rev", e.store->revision());
  w.num("level", e.level);
  w.num("score", pool.score);
  /* Between games the mode's running state is stale: report the starting speed. */
  w.num("speed", e.active ? e.periodNow()
                          : e.cfg(e.mode == MODE_CLASSIC ? P_L1 : P_SPEED_START));
  if (e.hasParam(P_LIVES))
    w.num("lives", e.active || e.lastResult != RES_NONE ? pool.lives : e.cfg(P_LIVES));
  else
    w.null("lives");
  w.num("streak", pool.streak);
  w.num("bestStreak", pool.bestStreak);

  int multiplier = e.modsFor(e.current).scoreMultiplier();
  const int step = e.hasParam(P_COMBO_STEP) ? e.cfg(P_COMBO_STEP) : 0;
  if (step && pool.streak)
    multiplier *= minOf<int>(e.cfg(P_COMBO_MAX), 1 + (pool.streak - 1) / step);
  w.num("multiplier", multiplier);

  const int32_t left = e.active ? m.timeLeft(e) : -1;
  if (left >= 0) {
    w.num("timeLeft", left);
    w.str("timeKind", m.timerKind(e));
  } else {
    w.null("timeLeft");
  }

  w.num("current", e.current);
  w.num("playerCount", e.playerCount);
  w.beginArray("players");
  for (int i = 0; i < e.playerCount; i++) writePlayer(e, w, i);
  w.endArray();

  if (e.pickup.active) {
    w.beginObject("pickup");
    w.str("type", puKey(e.pickup.type));
    w.num("pos", e.pickup.pos);
    w.num("width", e.pickup.width);
    w.num("ms", maxOf<int32_t>(
                    0, static_cast<int32_t>(e.pickup.born + e.pickup.life - e.clock)));
    w.endObject();
  } else {
    w.null("pickup");
  }

  w.beginArray("abilities");
  for (int a = 0; a < AB_COUNT; a++) {
    if (!abilityAvailable(e, a)) continue;
    if (a == AB_TIME && e.active && m.timeLeft(e) < 0) continue;
    w.beginObject();
    w.num("id", a);
    w.str("key", abKey(a));
    w.num("cost", e.cfg(abParam(a, ABF_COST)));
    w.endObject();
  }
  w.endArray();

  w.beginObject("result");
  w.str("kind", resultKey(e.lastResult));
  w.num("winner", e.lastWinner);
  if (e.lastWinner >= 0) w.str("winnerName", e.store->playerName(e.lastWinner));
  w.boolean("record", e.newRecord);
  w.endObject();

  if (e.shot.valid) {
    w.beginObject("shot");
    w.boolean("hit", e.shot.hit);
    w.boolean("perfect", e.shot.perfect);
    w.num("deltaMs", e.shot.deltaMs);
    w.num("accuracy", e.shot.accuracy);
    w.endObject();
  } else {
    w.null("shot");
  }

  w.beginObject("extra");
  if (e.active) m.status(e, w);
  w.endObject();

  w.unum("seq", e.eventSeq);
  w.beginArray("events");
  const uint32_t oldest = e.eventSeq > EVENT_LOG ? e.eventSeq - EVENT_LOG : 0;
  for (uint32_t s = maxOf(sinceEvent, oldest) + 1; s <= e.eventSeq; s++) {
    const GameEvent &ev = e.events[(s - 1) % EVENT_LOG];
    w.beginArray();
    w.unum(nullptr, ev.seq);
    w.str(nullptr, eventKey(ev.id));
    w.num(nullptr, ev.player);
    w.endArray();
  }
  w.endArray();

  if (withFrame) {
    static const char HEXD[] = "0123456789abcdef";
    char hex[(RING_LEDS + STRIP_LEDS) * 6 + 1];
    const Frame &f = e.frame();
    int n = 0;
    for (int i = 0; i < RING_LEDS + STRIP_LEDS; i++) {
      const Rgb c = i < RING_LEDS ? f.ring[i] : f.strip[i - RING_LEDS];
      const uint8_t parts[3] = {c.r, c.g, c.b};
      for (uint8_t v : parts) {
        hex[n++] = HEXD[v >> 4];
        hex[n++] = HEXD[v & 15];
      }
    }
    hex[n] = 0;
    w.str("frame", hex);
    w.num("brightRing", e.cfg(P_BR_RING));
    w.num("brightStrip", e.cfg(P_BR_STRIP));
  }
  w.endObject();
}

}  // namespace cy
