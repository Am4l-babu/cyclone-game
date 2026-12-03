#include "stats.h"

namespace cy {

const char *resultKey(uint8_t r) {
  static const char *const KEYS[RES_COUNT] = {"none",   "win",  "lose",   "timeup",
                                              "player", "draw", "stopped"};
  return KEYS[r < RES_COUNT ? r : 0];
}

bool recordGame(Stats &s, const GameRecord &g) {
  if (g.mode >= MODE_COUNT || g.result == RES_STOPPED || g.result == RES_NONE) return false;
  ModeStats &m = s.mode[g.mode];
  const bool first = m.games == 0;
  bool record = false;

  m.games++;
  if (g.result == RES_WIN || g.result == RES_PLAYER) m.wins++;
  m.hits += g.hits;
  m.attempts += g.attempts;
  const uint32_t score = g.mode == MODE_VERSUS && g.score2 > g.score ? g.score2 : g.score;
  if (score > m.bestScore) {
    m.bestScore = score;
    record = true;
  }
  if (g.level > m.bestLevel) {
    m.bestLevel = g.level;
    record = true;
  }
  if (g.streak > m.bestStreak) m.bestStreak = g.streak;
  if (g.attempts >= 5 && g.accuracy > m.bestAccuracy) m.bestAccuracy = g.accuracy;

  if (g.mode == MODE_BOMB) {
    if (g.result == RES_WIN) {
      m.extra++;
      if (!m.bestTimeMs || g.timeMs < m.bestTimeMs) {
        m.bestTimeMs = g.timeMs;
        record = true;
      }
    }
  } else {
    if (g.timeMs > m.bestTimeMs) {
      m.bestTimeMs = g.timeMs;
      if (g.mode == MODE_SAFE) record = true;
    }
    if (g.extra > m.extra) {
      m.extra = g.extra;
      if (g.mode == MODE_RUSH) record = true;
    }
  }

  if (g.mode == MODE_VERSUS) {
    if (g.result == RES_DRAW) s.versusDraws++;
    else if (g.winner == 0) s.versusP1++;
    else if (g.winner == 1) s.versusP2++;
  }
  if (g.mode == MODE_PASS && g.winner >= 0 && g.winner < MAX_PLAYERS) s.passWins[g.winner]++;

  for (int i = RECENT_COUNT - 1; i > 0; i--) s.recent[i] = s.recent[i - 1];
  RecentResult &r = s.recent[0];
  memZero(&r, sizeof(r));
  r.seq = ++s.seq;
  r.mode = g.mode;
  r.result = g.result;
  r.winner = g.winner;
  r.score = g.score;
  r.score2 = g.score2;
  r.timeMs = g.timeMs;
  r.level = g.level;
  r.streak = g.streak;
  r.accuracy = g.accuracy;
  if (g.name) strCopy(r.name, g.name, sizeof(r.name));

  /* The very first game cannot beat anything; multiplayer has no personal best. */
  return record && !first && g.mode != MODE_VERSUS && g.mode != MODE_PASS;
}

}  // namespace cy
