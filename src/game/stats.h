/* Per-mode records, multiplayer tallies and a short history of recent games. */
#pragma once

#include "../settings/params.h"

namespace cy {

enum ResultKind : uint8_t {
  RES_NONE,
  RES_WIN,      // objective reached
  RES_LOSE,     // out of lives / mistake / fuse
  RES_TIMEUP,   // timed game finished
  RES_PLAYER,   // multiplayer: `winner` holds the player index
  RES_DRAW,
  RES_STOPPED,  // aborted; never recorded
  RES_COUNT
};
const char *resultKey(uint8_t r);

struct ModeStats {
  uint32_t games, wins;
  uint32_t bestScore, bestLevel, bestStreak;
  uint32_t bestAccuracy;  // percent, games with 5+ attempts
  uint32_t bestTimeMs;    // longest game; Time Bomb: fastest defusal
  uint32_t extra;         // Rush: best sequences; Time Bomb: defusals
  uint32_t hits, attempts;
};

struct RecentResult {
  uint32_t seq;
  uint8_t mode, result;
  int8_t winner;
  uint8_t reserved;
  uint32_t score, score2, timeMs;
  uint16_t level, streak, accuracy, reserved2;
  char name[NAME_LEN];
  char pad[3];
};

constexpr int RECENT_COUNT = 10;

struct Stats {
  ModeStats mode[MODE_COUNT];
  RecentResult recent[RECENT_COUNT];  // newest first
  uint32_t seq;
  uint32_t versusP1, versusP2, versusDraws;
  uint32_t passWins[MAX_PLAYERS];

  void clear() { memZero(this, sizeof(*this)); }
};

struct GameRecord {
  uint8_t mode, result;
  int8_t winner;
  uint32_t score, score2, timeMs, extra;
  uint16_t level, streak, hits, attempts, accuracy;
  const char *name;  // winner's name or nullptr
};

/* Folds a finished game into the statistics. Returns true for a new record. */
bool recordGame(Stats &s, const GameRecord &g);

}  // namespace cy
