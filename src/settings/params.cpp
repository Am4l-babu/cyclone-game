#include "params.h"

namespace cy {
namespace {

struct Row {
  char key[20];
  uint8_t group, type;
  uint16_t modes;
  int32_t min, max, def;
};

const Row ROWS[] CY_PROGMEM = {
#define CY_ROW(id, key, group, type, lo, hi, def, modes) \
  {key, group, type, static_cast<uint16_t>(modes), lo, hi, def},
    CY_PARAM_LIST(CY_ROW)
#undef CY_ROW
};

/* Per-mode default overrides (everything else uses the base default above). */
struct Override {
  uint8_t mode;
  uint16_t id;
  int32_t value;
};
#define OV(m, p, v) {MODE_##m, P_##p, v}
const Override OVERRIDES[] CY_PROGMEM = {
    OV(CLASSIC, PRESET, PR_INSANE), OV(CLASSIC, COUNTDOWN, 500), OV(CLASSIC, HIT_PAUSE, 300),

    OV(ENDLESS, SPEED_MIN, 15), OV(ENDLESS, SPEED_RAMP, 8), OV(ENDLESS, LIVES, 1),
    OV(ENDLESS, LIVES_MAX, 3), OV(ENDLESS, LEVEL_HITS, 1), OV(ENDLESS, HIT_PAUSE, 300),
    OV(ENDLESS, C_TARGET, 0x00FF00),

    OV(SUDDEN, SPEED_START, 80), OV(SUDDEN, SPEED_MIN, 15), OV(SUDDEN, SPEED_RAMP, 4),
    OV(SUDDEN, LEVEL_HITS, 5), OV(SUDDEN, HIT_PAUSE, 150), OV(SUDDEN, PU_ENABLE, 0),
    OV(SUDDEN, AB_ENABLE, 0),

    OV(PRECISION, SPEED_START, 70), OV(PRECISION, SPEED_RAMP, 3), OV(PRECISION, LEVEL_HITS, 5),
    OV(PRECISION, HIT_PAUSE, 500), OV(PRECISION, COMBO_MAX, 4), OV(PRECISION, COMBO_STEP, 3),

    OV(MEMORY, SPEED_START, 100), OV(MEMORY, SPEED_MIN, 40), OV(MEMORY, SPEED_RAMP, 5),
    OV(MEMORY, LEVEL_HITS, 1), OV(MEMORY, LAPS, 5), OV(MEMORY, HIT_PAUSE, 700),

    OV(RUSH, SPEED_START, 80), OV(RUSH, SPEED_MIN, 30), OV(RUSH, SPEED_RAMP, 8),
    OV(RUSH, WIDTH, 2), OV(RUSH, HIT_PAUSE, 0),

    OV(SAFE, SPEED_START, 100), OV(SAFE, SPEED_MIN, 35), OV(SAFE, LEVEL_HITS, 4),
    OV(SAFE, PENALTY, 25), OV(SAFE, HIT_PAUSE, 150), OV(SAFE, C_CURSOR, 0xFFFFFF),

    OV(REVERSE, SPEED_MIN, 30), OV(REVERSE, SPEED_RAMP, 7), OV(REVERSE, HIT_PAUSE, 200),

    OV(BOMB, HIT_PAUSE, 0),

    OV(HUNT, SPEED_START, 70), OV(HUNT, SPEED_MIN, 30), OV(HUNT, WIDTH, 2),
    OV(HUNT, WIDTH_EVERY, 4), OV(HUNT, LAPS, 4), OV(HUNT, COMBO_STEP, 3),

    OV(COMBO, SPEED_MIN, 20), OV(COMBO, SPEED_RAMP, 3), OV(COMBO, LEVEL_HITS, 5),
    OV(COMBO, WIDTH_EVERY, 0), OV(COMBO, COMBO_STEP, 3), OV(COMBO, COMBO_MAX, 5),
    OV(COMBO, HIT_PAUSE, 100),

    OV(VERSUS, SPEED_START, 70), OV(VERSUS, SPEED_RAMP, 5), OV(VERSUS, LAPS, 4),
    OV(VERSUS, HIT_PAUSE, 400), OV(VERSUS, PU_ENABLE, 0), OV(VERSUS, AB_ENABLE, 0),

    OV(PASS, PLAYERS, 3), OV(PASS, COUNTDOWN, 1000), OV(PASS, C_CURSOR, 0xFFFFFF),

    OV(TEAM, SPEED_RAMP, 7), OV(TEAM, LIVES, 5), OV(TEAM, LIVES_MAX, 7),
    OV(TEAM, LEVEL_HITS, 5), OV(TEAM, LAPS, 4),
};
#undef OV

const char *const MODE_KEYS[MODE_COUNT] = {
    "classic", "endless", "sudden",  "precision", "memory", "rush",    "safe",
    "reverse", "bomb",    "hunt",    "combo",     "versus", "passbomb", "team"};

const char *const FX_KEYS[FX_COUNT] = {"start",   "target", "hit",  "miss",    "level",
                                       "win",     "over",   "record", "combo", "puspawn",
                                       "puget",   "ability", "life", "warn",   "boom",
                                       "winner"};
const char *const FX_FIELDS[FXF_COUNT] = {"style", "source", "color", "ms"};
const char *const PU_KEYS[PU_COUNT] = {"double", "slow", "shield",     "life",
                                       "precision", "time", "combo", "freeze"};
const char *const PU_FIELDS[PUF_COUNT] = {"on",    "chance", "duration", "strength",
                                          "color", "anim",   "effect",   "bonus"};
const char *const AB_KEYS[AB_COUNT] = {"slow", "shield", "focus", "boost", "time", "combo"};
const char *const AB_FIELDS[ABF_COUNT] = {"on", "cost", "cooldown", "duration", "strength"};
const char *const PRESET_NAMES[PRESET_COUNT] = {
    "Easy",   "Medium", "Hard",      "Insane",      "Beginner", "Casual",
    "Arcade", "Precision", "Speed Demon", "Survival", "Custom"};

struct FxDef {
  uint8_t style, src;
  int32_t color;
  uint16_t ms;
};
const FxDef FX_DEFAULTS[FX_COUNT] CY_PROGMEM = {
    {FXS_FILL, SRC_PLAYER, 0x0050FF, 1000},     // start
    {FXS_NONE, SRC_TARGET, 0x00FF00, 250},      // target
    {FXS_SPARKLE, SRC_TARGET, 0x00FF00, 350},   // hit
    {FXS_BLINK, SRC_CUSTOM, 0xFF0000, 500},     // miss
    {FXS_SWEEP, SRC_TARGET, 0x00FF00, 900},     // level
    {FXS_CELEBRATE, SRC_CUSTOM, 0x00FF40, 3000},// win
    {FXS_FLASH, SRC_CUSTOM, 0xFF0000, 2000},    // over
    {FXS_RAINBOW, SRC_CUSTOM, 0xFFFFFF, 2000},  // record
    {FXS_RIPPLE, SRC_CUSTOM, 0xFFC000, 600},    // combo
    {FXS_RIPPLE, SRC_AUTO, 0xFFFFFF, 400},      // puspawn
    {FXS_SPARKLE, SRC_AUTO, 0xFFFFFF, 500},     // puget
    {FXS_SPIN, SRC_AUTO, 0x8000FF, 600},        // ability
    {FXS_BLINK, SRC_CUSTOM, 0xFF2000, 600},     // life
    {FXS_WARNING, SRC_CUSTOM, 0xFF0000, 600},   // warn
    {FXS_EXPLOSION, SRC_CUSTOM, 0xFF6000, 2500},// boom
    {FXS_CELEBRATE, SRC_PLAYER, 0x00FF40, 3500},// winner
};

struct PuDef {
  uint8_t chance, anim, fx;
  int32_t color, dur, str, durMin, durMax, strMin, strMax;
};
const PuDef PU_DEFAULTS[PU_COUNT] CY_PROGMEM = {
    /* double    */ {30, PA_TWIN, FXS_SPARKLE, 0xFFB000, 3, 2, 1, 20, 2, 5},
    /* slow      */ {25, PA_PULSE, FXS_RIPPLE, 0x0040FF, 5000, 60, 500, 60000, 10, 200},
    /* shield    */ {20, PA_BLINK_SLOW, FXS_PULSE, 0x00FFFF, 20000, 1, 0, 60000, 1, 3},
    /* life      */ {10, PA_HEARTBEAT, FXS_PULSE, 0xFF0080, 0, 1, 0, 60000, 1, 3},
    /* precision */ {20, PA_BLINK_FAST, FXS_CHASE, 0xA000FF, 6000, 2, 500, 60000, 1, 4},
    /* time      */ {25, PA_SPARKLE, FXS_SPIN, 0xFFFFFF, 0, 5, 0, 60000, 1, 30},
    /* combo     */ {20, PA_RAINBOW, FXS_RAINBOW, 0xFF5000, 20000, 1, 0, 60000, 1, 3},
    /* freeze    */ {20, PA_SOLID, FXS_SWEEP, 0x80C0FF, 4000, 100, 500, 60000, 1, 100},
};

struct AbDef {
  uint8_t cost, cooldown;
  int32_t dur, str, strMin, strMax;
};
const AbDef AB_DEFAULTS[AB_COUNT] CY_PROGMEM = {
    /* slow   */ {1, 20, 5000, 60, 10, 200},
    /* shield */ {2, 30, 15000, 1, 1, 3},
    /* focus  */ {1, 20, 8000, 2, 1, 4},
    /* boost  */ {2, 30, 8000, 2, 2, 5},
    /* time   */ {2, 30, 0, 10, 1, 30},
    /* combo  */ {1, 20, 15000, 1, 1, 3},
};

struct Rule {
  uint8_t speed;
  int8_t width, lives;
  uint8_t ramp, time;
  int8_t hazard;
};
const Rule RULES[PRESET_COUNT] = {
    /* easy      */ {160, 1, 2, 50, 140, -1},
    /* medium    */ {125, 1, 1, 75, 120, 0},
    /* hard      */ {85, 0, -1, 125, 85, 1},
    /* insane    */ {65, -1, -2, 150, 70, 2},
    /* beginner  */ {190, 2, 3, 40, 170, -1},
    /* casual    */ {130, 1, 1, 75, 125, 0},
    /* arcade    */ {100, 0, 0, 100, 100, 0},
    /* precision */ {110, -2, 0, 75, 70, 0},
    /* speed     */ {55, 1, 0, 175, 100, 0},
    /* survival  */ {115, 0, 3, 50, 110, 0},
    /* custom    */ {100, 0, 0, 100, 100, 0},
};

const uint8_t CLASSIC_SPEEDS[PRESET_COUNT][6] = {
    {160, 140, 120, 100, 80, 60},  // Easy      (v1)
    {120, 100, 80, 60, 40, 30},    // Medium    (v1)
    {80, 65, 50, 35, 25, 18},      // Hard      (v1)
    {50, 40, 30, 20, 14, 7},       // Insane    (v1, fresh-install default)
    {200, 175, 150, 130, 110, 90}, // Beginner
    {140, 120, 100, 85, 65, 50},   // Casual
    {70, 55, 45, 32, 22, 12},      // Arcade
    {50, 40, 30, 20, 14, 7},       // (Precision: not offered for Classic)
    {35, 28, 20, 14, 9, 5},        // Speed Demon
    {50, 40, 30, 20, 14, 7},       // (Survival: not offered for Classic)
    {50, 40, 30, 20, 14, 7},       // (Custom)
};

enum DiffKind : uint8_t { DK_NONE, DK_SPEED, DK_WIDTH, DK_LIVES, DK_RAMP, DK_TIME, DK_HAZARD };

DiffKind diffKind(uint16_t id) {
  switch (id) {
    case P_SPEED_START: case P_SPEED_MIN: return DK_SPEED;
    case P_WIDTH: case P_WIDTH_MIN: case P_SAFE_SIZE: case P_SAFE_MIN: return DK_WIDTH;
    case P_LIVES: return DK_LIVES;
    case P_SPEED_RAMP: case P_PREC_SHRINK: case P_MEM_RAMP: case P_RUSH_RAMP:
    case P_REV_RAMP: case P_HUNT_RAMP: return DK_RAMP;
    case P_PREC_WINDOW: case P_PREC_MINWIN: case P_MEM_SHOW: case P_MEM_SHOWMIN:
    case P_RUSH_LIFE: case P_RUSH_LIFEMIN: case P_RUSH_TIME: case P_ZONE_MOVE:
    case P_CAPTURE: case P_REV_MIN: case P_REV_MAX: case P_FUSE: case P_FUSE_ADD:
    case P_HUNT_MOVE: case P_HUNT_MOVEMIN: case P_BOMB_MIN: case P_BOMB_MAX:
    case P_LAPS: return DK_TIME;
    case P_HAZ_COUNT: case P_HAZ_MAX: return DK_HAZARD;
    default: return DK_NONE;
  }
}

void joinKey(char *out, size_t cap, const char *prefix, const char *mid, const char *field) {
  strCopy(out, prefix, cap);
  strAppend(out, mid, cap);
  strAppend(out, ".", cap);
  strAppend(out, field, cap);
}

}  // namespace

const char *modeKey(uint8_t mode) { return MODE_KEYS[mode < MODE_COUNT ? mode : 0]; }

int findMode(const char *key) {
  if (!key) return -1;
  for (int i = 0; i < MODE_COUNT; i++) {
    if (strEq(key, MODE_KEYS[i])) return i;
  }
  int32_t n;
  return (parseInt(key, n) && n >= 0 && n < MODE_COUNT) ? n : -1;
}

const char *fxEventKey(uint8_t ev) { return FX_KEYS[ev]; }
const char *puKey(uint8_t t) { return PU_KEYS[t]; }
const char *abKey(uint8_t a) { return AB_KEYS[a]; }
const char *presetName(uint8_t p) { return PRESET_NAMES[p < PRESET_COUNT ? p : PR_CUSTOM]; }

uint16_t fxEventModes(uint8_t ev) {
  switch (ev) {
    case FX_TARGET: case FX_MISS: return M_ALL & ~M_PB;
    case FX_LEVEL: return M_CL | M_LEVELS | M_RU | M_VS;  // match: round won
    case FX_WIN: return M_CL | (M_PLAY & ~M_VS);
    case FX_COMBO: return M_COMBO;
    case FX_PUSPAWN: case FX_PUGET: case FX_ABILITY: return M_POWER;
    case FX_LIFE: return M_LIVES;
    case FX_WARN: return M_BO | M_PB | M_RU | M_TIMED;
    case FX_BOOM: return M_BO | M_PB;
    case FX_WINNER: return M_VS | M_PB;
    /* A match ends with the winner effect and keeps no personal best. */
    case FX_OVER: case FX_RECORD: return M_ALL & ~(M_VS | M_PB);
    default: return M_ALL;
  }
}

uint16_t puModes(uint8_t t) {
  constexpr uint16_t scoring = M_EN | M_SD | M_PR | M_ME | M_RU | M_SF | M_RV | M_BO | M_HU |
                               M_CO | M_VS | M_TM;
  switch (t) {
    case PU_SHIELD: return M_EN | M_PR | M_ME | M_RU | M_SF | M_RV | M_BO | M_HU | M_CO | M_TM;
    case PU_LIFE: return M_LIVES;
    case PU_TIME: return M_TIMED | M_RU | M_BO;
    case PU_COMBO: return M_COMBO & ~M_SD;
    case PU_FREEZE: return M_ME | M_RU | M_SF | M_HU;
    default: return scoring;  // double, slow, precision
  }
}

uint16_t abModes(uint8_t a) {
  static const uint8_t AS_PU[AB_COUNT] = {PU_SLOW, PU_SHIELD, PU_PRECISION,
                                          PU_DOUBLE, PU_TIME, PU_COMBO};
  return puModes(AS_PU[a]);
}

void paramInfo(uint16_t id, ParamInfo &out) {
  if (id < P_FX0) {
    Row row;
    CY_MEMCPY_P(&row, &ROWS[id], sizeof(Row));
    strCopy(out.key, row.key, sizeof(out.key));
    out.group = row.group;
    out.type = row.type;
    out.modes = row.modes;
    out.min = row.min;
    out.max = row.max;
    out.def = row.def;
  } else if (id < P_PU0) {
    const uint8_t ev = (id - P_FX0) / FXF_COUNT, f = (id - P_FX0) % FXF_COUNT;
    FxDef d;
    CY_MEMCPY_P(&d, &FX_DEFAULTS[ev], sizeof(d));
    joinKey(out.key, sizeof(out.key), "fx.", FX_KEYS[ev], FX_FIELDS[f]);
    out.group = G_EFFECT;
    out.modes = fxEventModes(ev);
    out.type = f == FXF_COLOR ? PT_COLOR : (f == FXF_MS ? PT_INT : PT_ENUM);
    out.min = 0;
    out.max = f == FXF_STYLE ? FXS_COUNT - 1
              : f == FXF_SRC ? SRC_COUNT - 1
              : f == FXF_COLOR ? 0xFFFFFF : 5000;
    out.def = f == FXF_STYLE ? d.style : f == FXF_SRC ? d.src : f == FXF_COLOR ? d.color : d.ms;
  } else if (id < P_AB0) {
    const uint8_t t = (id - P_PU0) / PUF_COUNT, f = (id - P_PU0) % PUF_COUNT;
    PuDef d;
    CY_MEMCPY_P(&d, &PU_DEFAULTS[t], sizeof(d));
    joinKey(out.key, sizeof(out.key), "pu.", PU_KEYS[t], PU_FIELDS[f]);
    out.group = G_POWER;
    out.modes = puModes(t);
    out.type = PT_INT;
    out.min = 0;
    switch (f) {
      case PUF_ON: out.type = PT_BOOL; out.max = 1; out.def = 1; break;
      case PUF_CHANCE: out.max = 100; out.def = d.chance; break;
      case PUF_DUR: out.min = d.durMin; out.max = d.durMax; out.def = d.dur; break;
      case PUF_STR: out.min = d.strMin; out.max = d.strMax; out.def = d.str; break;
      case PUF_COLOR: out.type = PT_COLOR; out.max = 0xFFFFFF; out.def = d.color; break;
      case PUF_ANIM: out.type = PT_ENUM; out.max = PA_COUNT - 1; out.def = d.anim; break;
      case PUF_FX: out.type = PT_ENUM; out.max = FXS_COUNT - 1; out.def = d.fx; break;
      default: out.max = 1000; out.def = 50; break;
    }
  } else {
    const uint8_t a = (id - P_AB0) / ABF_COUNT, f = (id - P_AB0) % ABF_COUNT;
    AbDef d;
    CY_MEMCPY_P(&d, &AB_DEFAULTS[a], sizeof(d));
    joinKey(out.key, sizeof(out.key), "ab.", AB_KEYS[a], AB_FIELDS[f]);
    out.group = G_ABILITY;
    out.modes = abModes(a);
    out.type = PT_INT;
    out.min = 0;
    switch (f) {
      case ABF_ON: out.type = PT_BOOL; out.max = 1; out.def = 1; break;
      case ABF_COST: out.min = 1; out.max = 9; out.def = d.cost; break;
      case ABF_COOLDOWN: out.max = 120; out.def = d.cooldown; break;
      case ABF_DUR: out.max = 60000; out.def = d.dur; break;
      default: out.min = d.strMin; out.max = d.strMax; out.def = d.str; break;
    }
  }
}

int findParam(const char *key) {
  ParamInfo info;
  for (uint16_t i = 0; i < PARAM_COUNT; i++) {
    paramInfo(i, info);
    if (strEq(info.key, key)) return i;
  }
  return -1;
}

/* Called from render paths, so it must not build the key string. */
bool paramInMode(uint8_t mode, uint16_t id) {
  if (mode >= MODE_COUNT || id >= PARAM_COUNT) return false;
  uint16_t modes;
  if (id < P_FX0) CY_MEMCPY_P(&modes, &ROWS[id].modes, sizeof(modes));
  else if (id < P_PU0) modes = fxEventModes((id - P_FX0) / FXF_COUNT);
  else if (id < P_AB0) modes = puModes((id - P_PU0) / PUF_COUNT);
  else modes = abModes((id - P_AB0) / ABF_COUNT);
  return modes & (1u << mode);
}

int32_t paramDefault(uint8_t mode, uint16_t id) {
  /* Classic keeps the original v1 look: flash in the target colour on a level,
     flash in the running colour on a miss, nothing else. */
  if (mode == MODE_CLASSIC && id >= P_FX0 && id < P_PU0) {
    const uint8_t ev = (id - P_FX0) / FXF_COUNT, f = (id - P_FX0) % FXF_COUNT;
    if (ev == FX_LEVEL || ev == FX_OVER) {
      if (f == FXF_STYLE) return FXS_FLASH;
      if (f == FXF_SRC) return ev == FX_LEVEL ? SRC_TARGET : SRC_CURSOR;
      if (f == FXF_MS) return 3000;
    } else if (f == FXF_STYLE) {
      return FXS_NONE;
    }
  }
  /* Pass the Bomb: a quick chase in the new holder's colour on every pass. */
  if (mode == MODE_PASS && id == fxParam(FX_HIT, FXF_STYLE)) return FXS_CHASE;
  if (mode == MODE_PASS && id == fxParam(FX_HIT, FXF_SRC)) return SRC_PLAYER;

  /* Match rounds are celebrated in the round winner's colour. */
  if (mode == MODE_VERSUS && id == fxParam(FX_LEVEL, FXF_SRC)) return SRC_PLAYER;

  Override o;
  for (const Override &row : OVERRIDES) {
    CY_MEMCPY_P(&o, &row, sizeof(Override));
    if (o.mode == mode && o.id == id) return o.value;
  }
  ParamInfo info;
  paramInfo(id, info);
  return info.def;
}

bool presetInMode(uint8_t mode, uint8_t p) {
  if (p >= PRESET_COUNT || mode >= MODE_COUNT) return false;
  if (p == PR_CUSTOM) return true;
  if (mode == MODE_CLASSIC) return p != PR_PRECISION && p != PR_SURVIVAL;
  if (mode == MODE_PASS) return p != PR_PRECISION && p != PR_SURVIVAL;
  if (mode == MODE_VERSUS) return p != PR_SURVIVAL;
  return true;
}

bool isDifficultyParam(uint16_t id) { return (id >= P_L1 && id <= P_L6) || diffKind(id) != DK_NONE; }

void classicPresetSpeeds(uint8_t preset, uint8_t out[6]) {
  memCopy(out, CLASSIC_SPEEDS[preset < PRESET_COUNT ? preset : PR_INSANE], 6);
}

int32_t presetValue(uint8_t mode, uint8_t preset, uint16_t id) {
  if (preset >= PRESET_COUNT) preset = PR_CUSTOM;
  if (id >= P_L1 && id <= P_L6) return CLASSIC_SPEEDS[preset][id - P_L1];
  const int32_t def = paramDefault(mode, id);
  ParamInfo info;
  paramInfo(id, info);
  const Rule &r = RULES[preset];
  int32_t v = def;
  switch (diffKind(id)) {
    case DK_SPEED: v = def * r.speed / 100; break;
    case DK_WIDTH: v = def + r.width; break;
    case DK_LIVES: v = def + r.lives; break;
    case DK_RAMP: v = def * r.ramp / 100; break;
    case DK_TIME: v = def ? maxOf<int32_t>(1, def * r.time / 100) : 0; break;
    case DK_HAZARD: v = def + r.hazard; break;
    default: break;
  }
  return clampOf(v, info.min, info.max);
}

}  // namespace cy
