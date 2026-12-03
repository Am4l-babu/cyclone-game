/*
 * Parameter schema: every configurable value of every game mode.
 *
 * A mode profile is simply one int32 per parameter id. The schema gives each id
 * a stable string key (used by the API, storage and JSON files), a range, a
 * default per mode and the set of modes it applies to. The web panel and the
 * simulator are generated from this table, so there is a single source of truth.
 */
#pragma once

#include "../core/cy_types.h"

namespace cy {

/* ---------- game modes ---------- */
enum ModeId : uint8_t {
  MODE_CLASSIC,
  MODE_ENDLESS,
  MODE_SUDDEN,
  MODE_PRECISION,
  MODE_MEMORY,
  MODE_RUSH,
  MODE_SAFE,
  MODE_REVERSE,
  MODE_BOMB,
  MODE_HUNT,
  MODE_COMBO,
  MODE_VERSUS,
  MODE_PASS,
  MODE_TEAM,
  MODE_COUNT
};

constexpr uint16_t M_CL = 1u << MODE_CLASSIC;
constexpr uint16_t M_EN = 1u << MODE_ENDLESS;
constexpr uint16_t M_SD = 1u << MODE_SUDDEN;
constexpr uint16_t M_PR = 1u << MODE_PRECISION;
constexpr uint16_t M_ME = 1u << MODE_MEMORY;
constexpr uint16_t M_RU = 1u << MODE_RUSH;
constexpr uint16_t M_SF = 1u << MODE_SAFE;
constexpr uint16_t M_RV = 1u << MODE_REVERSE;
constexpr uint16_t M_BO = 1u << MODE_BOMB;
constexpr uint16_t M_HU = 1u << MODE_HUNT;
constexpr uint16_t M_CO = 1u << MODE_COMBO;
constexpr uint16_t M_VS = 1u << MODE_VERSUS;
constexpr uint16_t M_PB = 1u << MODE_PASS;
constexpr uint16_t M_TM = 1u << MODE_TEAM;
constexpr uint16_t M_ALL = (1u << MODE_COUNT) - 1;
constexpr uint16_t M_NC = M_ALL & ~M_CL;              // all but Classic
constexpr uint16_t M_PLAY = M_NC & ~M_PB;             // modes with a hit/miss cursor game
constexpr uint16_t M_LIVES = M_EN | M_PR | M_ME | M_RU | M_SF | M_RV | M_HU | M_CO | M_TM;
constexpr uint16_t M_TIMED = M_EN | M_SD | M_PR | M_ME | M_SF | M_RV | M_HU | M_CO | M_TM;
constexpr uint16_t M_LEVELS = M_EN | M_SD | M_PR | M_ME | M_SF | M_RV | M_HU | M_CO | M_TM;
constexpr uint16_t M_SHRINK = M_EN | M_SD | M_ME | M_RU | M_RV | M_HU | M_CO | M_TM;
constexpr uint16_t M_COMBO = M_EN | M_SD | M_PR | M_RU | M_SF | M_RV | M_HU | M_CO | M_TM;
constexpr uint16_t M_POWER = M_PLAY;                  // power-up / ability capable
constexpr uint16_t M_NAMES = M_VS | M_PB | M_TM;

const char *modeKey(uint8_t mode);
int findMode(const char *key);  // accepts a key ("classic") or a number

/* ---------- parameter groups (web panel sections) ---------- */
enum ParamGroup : uint8_t {
  G_SPEED,
  G_GAME,
  G_SCORE,
  G_RULES,
  G_PLAYERS,
  G_LED,
  G_COLOR,
  G_EFFECT,
  G_POWER,
  G_ABILITY,
  G_HIDDEN,
  G_COUNT
};
enum ParamType : uint8_t { PT_INT, PT_BOOL, PT_ENUM, PT_COLOR };

/* ---------- fixed parameters: X(id, key, group, type, min, max, default, modes) ---------- */
#define CY_PARAM_LIST(X)                                                              \
  X(PRESET, "preset", G_HIDDEN, PT_ENUM, 0, 10, 6, M_ALL)                             \
  X(L1, "speed.l1", G_SPEED, PT_INT, 5, 250, 50, M_CL)                                \
  X(L2, "speed.l2", G_SPEED, PT_INT, 5, 250, 40, M_CL)                                \
  X(L3, "speed.l3", G_SPEED, PT_INT, 5, 250, 30, M_CL)                                \
  X(L4, "speed.l4", G_SPEED, PT_INT, 5, 250, 20, M_CL)                                \
  X(L5, "speed.l5", G_SPEED, PT_INT, 5, 250, 14, M_CL)                                \
  X(L6, "speed.l6", G_SPEED, PT_INT, 5, 250, 7, M_CL)                                 \
  X(SPEED_START, "speed.start", G_SPEED, PT_INT, 5, 500, 90, M_PLAY)                  \
  X(SPEED_MIN, "speed.min", G_SPEED, PT_INT, 5, 500, 25, M_PLAY)                      \
  X(SPEED_RAMP, "speed.ramp", G_SPEED, PT_INT, 0, 30, 6, M_PLAY &~M_BO)               \
  X(DIR, "dir", G_SPEED, PT_ENUM, 0, 2, 0, M_PLAY)                                    \
  X(WIDTH, "target.width", G_GAME, PT_INT, 1, 7, 3,                                   \
    M_EN | M_SD | M_ME | M_RU | M_RV | M_BO | M_HU | M_CO | M_VS | M_TM)              \
  X(WIDTH_MIN, "target.min", G_GAME, PT_INT, 1, 7, 1, M_SHRINK)                       \
  X(WIDTH_EVERY, "target.shrink", G_GAME, PT_INT, 0, 20, 3, M_SHRINK)                 \
  X(LIVES, "lives", G_GAME, PT_INT, 1, 9, 3, M_LIVES)                                 \
  X(LIVES_MAX, "lives.max", G_GAME, PT_INT, 1, 9, 5, M_LIVES)                         \
  X(LEVEL_HITS, "level.hits", G_GAME, PT_INT, 1, 50, 3, M_LEVELS)                     \
  X(LAPS, "laps", G_GAME, PT_INT, 0, 20, 0, M_PLAY &~(M_RU | M_SF | M_BO))            \
  X(COUNTDOWN, "countdown", G_GAME, PT_INT, 0, 5000, 1500, M_ALL)                     \
  X(DURATION, "duration", G_GAME, PT_INT, 0, 600, 0, M_TIMED)                         \
  X(HIT_PAUSE, "hit.pause", G_GAME, PT_INT, 0, 2000, 200, M_ALL &~M_PB)               \
  X(POINTS, "points", G_SCORE, PT_INT, 1, 1000, 100, M_PLAY)                          \
  X(PENALTY, "penalty", G_SCORE, PT_INT, 0, 1000, 0, M_PLAY &~M_SD)                   \
  X(COMBO_STEP, "combo.step", G_SCORE, PT_INT, 0, 50, 5, M_COMBO)                     \
  X(COMBO_MAX, "combo.max", G_SCORE, PT_INT, 1, 10, 3, M_COMBO)                       \
  X(WIN_SCORE, "win.score", G_SCORE, PT_INT, 0, 100000, 0, M_PLAY &~M_VS)             \
  X(PREC_WINDOW, "prec.window", G_RULES, PT_INT, 20, 1000, 180, M_PR)                 \
  X(PREC_MINWIN, "prec.minwindow", G_RULES, PT_INT, 20, 1000, 50, M_PR)               \
  X(PREC_SHRINK, "prec.shrink", G_RULES, PT_INT, 0, 30, 6, M_PR)                      \
  X(PREC_PERFECT, "prec.perfect", G_RULES, PT_INT, 5, 90, 35, M_PR)                   \
  X(PREC_BONUS, "prec.bonus", G_SCORE, PT_INT, 0, 200, 100, M_PR)                     \
  X(PREC_MULT, "prec.mult", G_SCORE, PT_INT, 1, 5, 2, M_PR)                           \
  X(MEM_SHOW, "memory.show", G_RULES, PT_INT, 100, 5000, 1500, M_ME)                  \
  X(MEM_SHOWMIN, "memory.showmin", G_RULES, PT_INT, 100, 5000, 400, M_ME)             \
  X(MEM_RAMP, "memory.ramp", G_RULES, PT_INT, 0, 30, 12, M_ME)                        \
  X(MEM_DECOYS, "memory.decoys", G_RULES, PT_INT, 0, 4, 0, M_ME)                      \
  X(RUSH_TARGETS, "rush.targets", G_RULES, PT_INT, 1, 4, 2, M_RU)                     \
  X(RUSH_SEQ, "rush.sequence", G_RULES, PT_INT, 1, 30, 5, M_RU)                       \
  X(RUSH_LIFE, "rush.life", G_RULES, PT_INT, 500, 15000, 6000, M_RU)                  \
  X(RUSH_LIFEMIN, "rush.lifemin", G_RULES, PT_INT, 500, 15000, 2500, M_RU)            \
  X(RUSH_RAMP, "rush.ramp", G_RULES, PT_INT, 0, 30, 10, M_RU)                         \
  X(RUSH_TIME, "rush.time", G_RULES, PT_INT, 5, 120, 30, M_RU)                        \
  X(RUSH_BONUS, "rush.bonus", G_SCORE, PT_INT, 0, 5000, 500, M_RU)                    \
  X(RUSH_PERFECT, "rush.perfect", G_SCORE, PT_INT, 0, 5000, 250, M_RU)                \
  X(SAFE_COUNT, "safe.count", G_RULES, PT_INT, 1, 4, 2, M_SF)                         \
  X(SAFE_SIZE, "safe.size", G_RULES, PT_INT, 1, 8, 5, M_SF)                           \
  X(SAFE_MIN, "safe.min", G_RULES, PT_INT, 1, 8, 2, M_SF)                             \
  X(HAZ_COUNT, "hazard.count", G_RULES, PT_INT, 0, 4, 2, M_SF)                        \
  X(HAZ_MAX, "hazard.max", G_RULES, PT_INT, 0, 6, 4, M_SF)                            \
  X(HAZ_SIZE, "hazard.size", G_RULES, PT_INT, 1, 6, 3, M_SF)                          \
  X(ZONE_MOVE, "zone.move", G_RULES, PT_INT, 1000, 20000, 6000, M_SF)                 \
  X(CAPTURE, "zone.capture", G_RULES, PT_INT, 0, 30, 8, M_SF)                         \
  X(REV_MODE, "reverse.mode", G_RULES, PT_ENUM, 0, 2, 2, M_RV)                        \
  X(REV_MIN, "reverse.min", G_RULES, PT_INT, 200, 10000, 1500, M_RV)                  \
  X(REV_MAX, "reverse.max", G_RULES, PT_INT, 200, 10000, 4000, M_RV)                  \
  X(REV_RAPID, "reverse.rapid", G_RULES, PT_INT, 0, 100, 15, M_RV)                    \
  X(REV_RAMP, "reverse.ramp", G_RULES, PT_INT, 0, 30, 10, M_RV)                       \
  X(REV_WARN, "reverse.warn", G_RULES, PT_INT, 0, 1000, 150, M_RV)                    \
  X(FUSE, "fuse", G_RULES, PT_INT, 5, 180, 30, M_BO)                                  \
  X(FUSE_MAX, "fuse.max", G_RULES, PT_INT, 5, 300, 60, M_BO)                          \
  X(FUSE_ADD, "fuse.add", G_RULES, PT_INT, 0, 30, 3, M_BO)                            \
  X(FUSE_SUB, "fuse.sub", G_RULES, PT_INT, 0, 30, 5, M_BO)                            \
  X(FUSE_HITS, "fuse.captures", G_RULES, PT_INT, 0, 100, 15, M_BO)                    \
  X(FUSE_WARN, "fuse.warn", G_RULES, PT_INT, 1, 60, 10, M_BO)                         \
  X(HUNT_MOVE, "hunt.move", G_RULES, PT_INT, 200, 10000, 2500, M_HU)                  \
  X(HUNT_MOVEMIN, "hunt.movemin", G_RULES, PT_INT, 200, 10000, 700, M_HU)             \
  X(HUNT_RAMP, "hunt.ramp", G_RULES, PT_INT, 0, 30, 10, M_HU)                         \
  X(HUNT_STYLE, "hunt.style", G_RULES, PT_ENUM, 0, 1, 0, M_HU)                        \
  X(HUNT_MISSLIFE, "hunt.misslife", G_RULES, PT_BOOL, 0, 1, 1, M_HU)                  \
  X(COMBO_MISSLIFE, "combo.misslife", G_RULES, PT_BOOL, 0, 1, 1, M_CO)                \
  X(MATCH_TYPE, "match.type", G_PLAYERS, PT_ENUM, 0, 1, 0, M_VS)                      \
  X(MATCH_ROUNDS, "match.rounds", G_PLAYERS, PT_INT, 1, 9, 3, M_VS)                   \
  X(MATCH_ATTEMPTS, "match.attempts", G_PLAYERS, PT_INT, 1, 20, 5, M_VS)              \
  X(MATCH_WINS, "match.wins", G_PLAYERS, PT_INT, 0, 9, 0, M_VS)                       \
  X(MATCH_DECIDE, "match.decide", G_PLAYERS, PT_ENUM, 0, 1, 0, M_VS)                  \
  X(PLAYERS, "players", G_PLAYERS, PT_INT, 1, 8, 2, M_PB | M_TM)                      \
  X(BOMB_MIN, "bomb.min", G_RULES, PT_INT, 3, 60, 8, M_PB)                            \
  X(BOMB_MAX, "bomb.max", G_RULES, PT_INT, 3, 120, 25, M_PB)                          \
  X(BOMB_LOCK, "bomb.lock", G_RULES, PT_INT, 0, 3000, 500, M_PB)                      \
  X(TEAM_TURN, "team.turn", G_PLAYERS, PT_INT, 0, 20, 3, M_TM)                        \
  X(TEAM_HANDOFF, "team.handoff", G_PLAYERS, PT_BOOL, 0, 1, 1, M_TM)                  \
  X(TEAM_BONUS, "team.bonus", G_SCORE, PT_INT, 0, 5000, 250, M_TM)                    \
  X(BR_RING, "bright.ring", G_LED, PT_INT, 5, 255, 55, M_ALL)                         \
  X(BR_STRIP, "bright.strip", G_LED, PT_INT, 5, 255, 55, M_ALL)                       \
  X(ANIM_SPEED, "anim.speed", G_LED, PT_INT, 25, 400, 100, M_ALL)                     \
  X(ANIM_INTENSITY, "anim.intensity", G_LED, PT_INT, 10, 100, 100, M_ALL)             \
  X(TRAIL, "trail", G_LED, PT_INT, 0, 8, 0, M_ALL)                                    \
  X(TARGET_STYLE, "target.style", G_LED, PT_ENUM, 0, 2, 0, (M_PLAY &~M_SF) | M_CL)      \
  X(PROG_STYLE, "progress.style", G_LED, PT_ENUM, 0, 1, 0, M_CL | M_EN)               \
  X(C_CURSOR, "color.cursor", G_COLOR, PT_COLOR, 0, 0xFFFFFF, 0xFF0000, M_ALL)        \
  X(C_TARGET, "color.target", G_COLOR, PT_COLOR, 0, 0xFFFFFF, 0x00FF00,               \
    M_ALL &~(M_SF | M_PB | M_VS))                                                     \
  X(C_BG, "color.background", G_COLOR, PT_COLOR, 0, 0xFFFFFF, 0x000000, M_ALL)        \
  X(C_SAFE, "color.safe", G_COLOR, PT_COLOR, 0, 0xFFFFFF, 0x00FF00, M_SF)             \
  X(C_DANGER, "color.danger", G_COLOR, PT_COLOR, 0, 0xFFFFFF, 0xFF0000, M_SF)         \
  X(C_MEMORY, "color.memory", G_COLOR, PT_COLOR, 0, 0xFFFFFF, 0x00FFFF, M_ME)         \
  X(C_DECOY, "color.decoy", G_COLOR, PT_COLOR, 0, 0xFFFFFF, 0xFF00FF, M_ME)           \
  X(C_REVERSE, "color.reverse", G_COLOR, PT_COLOR, 0, 0xFFFFFF, 0xFF8000, M_RV)       \
  X(C_PERFECT, "color.perfect", G_COLOR, PT_COLOR, 0, 0xFFFFFF, 0xFFC000, M_PR)       \
  X(C_ABILITY, "color.ability", G_COLOR, PT_COLOR, 0, 0xFFFFFF, 0x8000FF, M_POWER)    \
  X(C_PROGRESS, "color.progress", G_COLOR, PT_COLOR, 0, 0xFFFFFF, 0x00FF00,           \
    M_ALL &~M_NAMES)                                                                  \
  X(C_P1, "color.player1", G_COLOR, PT_COLOR, 0, 0xFFFFFF, 0x0050FF, M_NC)            \
  X(C_P2, "color.player2", G_COLOR, PT_COLOR, 0, 0xFFFFFF, 0xFF8000, M_NAMES)         \
  X(C_P3, "color.player3", G_COLOR, PT_COLOR, 0, 0xFFFFFF, 0x00FF00, M_PB | M_TM)     \
  X(C_P4, "color.player4", G_COLOR, PT_COLOR, 0, 0xFFFFFF, 0xFF00FF, M_PB | M_TM)     \
  X(C_P5, "color.player5", G_COLOR, PT_COLOR, 0, 0xFFFFFF, 0xFFFF00, M_PB | M_TM)     \
  X(C_P6, "color.player6", G_COLOR, PT_COLOR, 0, 0xFFFFFF, 0x00FFFF, M_PB | M_TM)     \
  X(C_P7, "color.player7", G_COLOR, PT_COLOR, 0, 0xFFFFFF, 0xFFFFFF, M_PB | M_TM)     \
  X(C_P8, "color.player8", G_COLOR, PT_COLOR, 0, 0xFFFFFF, 0xFF2040, M_PB | M_TM)     \
  X(PU_ENABLE, "powerup.enable", G_POWER, PT_BOOL, 0, 1, 1, M_POWER)                  \
  X(PU_EVERY, "powerup.every", G_POWER, PT_INT, 2, 60, 8, M_POWER)                    \
  X(PU_MAX, "powerup.max", G_POWER, PT_INT, 1, 4, 2, M_POWER)                         \
  X(PU_WIDTH, "powerup.width", G_POWER, PT_INT, 1, 3, 2, M_POWER)                     \
  X(PU_LIFE, "powerup.life", G_POWER, PT_INT, 2, 30, 8, M_POWER)                      \
  X(AB_ENABLE, "ability.enable", G_ABILITY, PT_BOOL, 0, 1, 1, M_POWER)                \
  X(AB_EVERY, "ability.every", G_ABILITY, PT_INT, 1, 50, 5, M_POWER)                  \
  X(AB_LEVEL, "ability.level", G_ABILITY, PT_INT, 0, 3, 1, M_POWER)                   \
  X(AB_MAX, "ability.max", G_ABILITY, PT_INT, 1, 9, 3, M_POWER)                       \
  X(AB_START, "ability.start", G_ABILITY, PT_INT, 0, 9, 0, M_POWER)

enum StaticParam : uint16_t {
#define CY_ENUM(id, key, group, type, lo, hi, def, modes) P_##id,
  CY_PARAM_LIST(CY_ENUM)
#undef CY_ENUM
      P_STATIC_COUNT
};

/* ---------- effects: one (style, source, colour, duration) block per event ---------- */
enum FxEvent : uint8_t {
  FX_START, FX_TARGET, FX_HIT, FX_MISS, FX_LEVEL, FX_WIN, FX_OVER, FX_RECORD,
  FX_COMBO, FX_PUSPAWN, FX_PUGET, FX_ABILITY, FX_LIFE, FX_WARN, FX_BOOM, FX_WINNER,
  FX_COUNT
};
enum FxStyle : uint8_t {
  FXS_NONE, FXS_BLINK, FXS_RIPPLE, FXS_SPARKLE, FXS_RAINBOW, FXS_SPIN, FXS_FILL,
  FXS_CHASE, FXS_PULSE, FXS_COMET, FXS_SWEEP, FXS_FLASH, FXS_WARNING, FXS_EXPLOSION,
  FXS_CELEBRATE, FXS_COUNT
};
enum FxSource : uint8_t { SRC_CUSTOM, SRC_CURSOR, SRC_TARGET, SRC_PLAYER, SRC_AUTO, SRC_COUNT };
enum FxField : uint8_t { FXF_STYLE, FXF_SRC, FXF_COLOR, FXF_MS, FXF_COUNT };

/* ---------- power-ups ---------- */
enum PuType : uint8_t {
  PU_DOUBLE, PU_SLOW, PU_SHIELD, PU_LIFE, PU_PRECISION, PU_TIME, PU_COMBO, PU_FREEZE,
  PU_COUNT
};
enum PuField : uint8_t {
  PUF_ON, PUF_CHANCE, PUF_DUR, PUF_STR, PUF_COLOR, PUF_ANIM, PUF_FX, PUF_BONUS, PUF_COUNT
};
enum PuAnim : uint8_t {
  PA_SOLID, PA_BLINK_FAST, PA_BLINK_SLOW, PA_PULSE, PA_TWIN, PA_SPARKLE, PA_RAINBOW,
  PA_HEARTBEAT, PA_COUNT
};

/* ---------- abilities ---------- */
enum AbType : uint8_t { AB_SLOW, AB_SHIELD, AB_FOCUS, AB_BOOST, AB_TIME, AB_COMBO, AB_COUNT };
enum AbField : uint8_t { ABF_ON, ABF_COST, ABF_COOLDOWN, ABF_DUR, ABF_STR, ABF_COUNT };

constexpr uint16_t P_FX0 = P_STATIC_COUNT;
constexpr uint16_t P_PU0 = P_FX0 + FX_COUNT * FXF_COUNT;
constexpr uint16_t P_AB0 = P_PU0 + PU_COUNT * PUF_COUNT;
constexpr uint16_t PARAM_COUNT = P_AB0 + AB_COUNT * ABF_COUNT;

inline uint16_t fxParam(uint8_t ev, uint8_t field) { return P_FX0 + ev * FXF_COUNT + field; }
inline uint16_t puParam(uint8_t t, uint8_t field) { return P_PU0 + t * PUF_COUNT + field; }
inline uint16_t abParam(uint8_t a, uint8_t field) { return P_AB0 + a * ABF_COUNT + field; }

struct ParamInfo {
  char key[24];
  uint8_t group, type;
  uint16_t modes;
  int32_t min, max, def;  // def is the base default; see paramDefault()
};

void paramInfo(uint16_t id, ParamInfo &out);
int findParam(const char *key);  // -1 when unknown
bool paramInMode(uint8_t mode, uint16_t id);
int32_t paramDefault(uint8_t mode, uint16_t id);

const char *fxEventKey(uint8_t ev);
const char *puKey(uint8_t t);
const char *abKey(uint8_t a);
uint16_t fxEventModes(uint8_t ev);
uint16_t puModes(uint8_t t);
uint16_t abModes(uint8_t a);

/* ---------- difficulty presets ---------- */
enum PresetId : uint8_t {
  PR_EASY, PR_MEDIUM, PR_HARD, PR_INSANE, PR_BEGINNER, PR_CASUAL, PR_ARCADE, PR_PRECISION,
  PR_SPEED, PR_SURVIVAL, PR_CUSTOM, PRESET_COUNT
};
const char *presetName(uint8_t p);
bool presetInMode(uint8_t mode, uint8_t p);
/* Does changing this parameter turn the preset into "Custom"? */
bool isDifficultyParam(uint16_t id);
/* Value of a difficulty parameter under a preset. */
int32_t presetValue(uint8_t mode, uint8_t preset, uint16_t id);
/* Classic level speeds for a preset (only valid when presetInMode(CLASSIC, p)). */
void classicPresetSpeeds(uint8_t preset, uint8_t out[6]);

}  // namespace cy
