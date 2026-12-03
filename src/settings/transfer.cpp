#include "transfer.h"

namespace cy {
namespace {

constexpr int CONFIG_VERSION = 3;

void fail(ImportResult &r, const char *what, const char *detail = nullptr) {
  strCopy(r.error, what, sizeof(r.error));
  if (detail) {
    strAppend(r.error, ": ", sizeof(r.error));
    strAppend(r.error, detail, sizeof(r.error));
  }
}

/* Reads "mode" as a key or number. */
int modeOf(const JsonValue &obj) {
  char key[16];
  const JsonValue v = obj.member("mode");
  int32_t n;
  if (v.getString(key, sizeof(key))) return findMode(key);
  if (v.getInt(n) && n >= 0 && n < MODE_COUNT) return n;
  return -1;
}

bool jsonParamValue(const ParamInfo &info, const JsonValue &v, int32_t &out) {
  if (v.isString()) {
    char text[10];
    return info.type == PT_COLOR && v.getString(text, sizeof(text)) && parseHexColor(text, out);
  }
  return v.getInt(out) && out >= info.min && out <= info.max;
}

/* Validates a "values" object and returns the number of values, or -1. Each one
   is also set on `apply` and/or written to `pairs` when those are given. */
int readValues(const JsonValue &obj, uint8_t mode, bool speedsOnly, Profile *apply,
               uint8_t *pairs, ImportResult &r) {
  const JsonValue values = obj.member("values");
  if (!values.isObject()) {
    fail(r, "missing values object", modeKey(mode));
    return -1;
  }
  JsonIter it(values);
  char key[26];
  JsonValue v;
  int count = 0;
  while (it.next(key, sizeof(key), v)) {
    const int id = findParam(key);
    if (id < 0) {
      fail(r, "unknown setting", key);
      return -1;
    }
    if (!paramInMode(mode, id) || (speedsOnly && !(id >= P_L1 && id <= P_L6))) {
      fail(r, "setting not used here", key);
      return -1;
    }
    ParamInfo info;
    paramInfo(id, info);
    int32_t value;
    if (!jsonParamValue(info, v, value) || (id == P_PRESET && !presetInMode(mode, value))) {
      fail(r, "invalid value", key);
      return -1;
    }
    if (count >= PARAM_COUNT) {
      fail(r, "too many values", modeKey(mode));
      return -1;
    }
    if (pairs) {
      putU32(pairs + count * PAIR_SIZE, fnv1a(info.key));
      putU32(pairs + count * PAIR_SIZE + 4, static_cast<uint32_t>(value));
    }
    count++;
    if (apply) apply->set(id, value);
  }
  return count;
}

bool handleProfile(Store &store, const JsonValue &obj, bool dryRun, uint32_t now,
                   ImportResult &r) {
  const int mode = modeOf(obj);
  if (mode < 0) {
    fail(r, "profile has an unknown mode");
    return false;
  }
  Profile *target = nullptr;
  if (!dryRun) {
    store.restoreDefaults(mode, now);  // the section describes the whole profile
    target = &store.profile(mode);
  }
  if (readValues(obj, mode, false, target, nullptr, r) < 0) return false;
  if (!dryRun) {
    store.markDirty(mode, now);
    store.flush();
  }
  r.profiles++;
  return true;
}

/* A preset with the same name and mode is replaced, so re-importing is safe. */
int findPreset(Store &store, uint8_t mode, const char *name) {
  PresetInfo info;
  for (int id = 0; id < MAX_PRESETS; id++) {
    if (store.presetInfo(id, info) && info.mode == mode && strEq(info.name, name)) return id;
  }
  return -1;
}

bool handlePreset(Store &store, const JsonValue &obj, bool dryRun, int &newSlots,
                  ImportResult &r) {
  const int mode = modeOf(obj);
  char raw[PRESET_NAME_LEN * 2], name[PRESET_NAME_LEN];
  if (mode < 0) {
    fail(r, "preset has an unknown mode");
    return false;
  }
  if (!obj.member("name").getString(raw, sizeof(raw)) || !cleanName(raw, name, sizeof(name))) {
    fail(r, "preset needs a name");
    return false;
  }
  int32_t speedsOnly = 0, slot = -1;
  obj.member("speedsOnly").getInt(speedsOnly);
  obj.member("slot").getInt(slot);
  if (speedsOnly && mode != MODE_CLASSIC) {
    fail(r, "speedsOnly is for classic presets", name);
    return false;
  }
  if (slot < -1 || slot >= LEGACY_SLOTS) {
    fail(r, "invalid preset slot", name);
    return false;
  }
  if (readValues(obj, mode, speedsOnly, nullptr, nullptr, r) < 0) return false;

  const int existing = findPreset(store, mode, name);
  if (existing < 0) newSlots++;
  if (!dryRun) {
    if (existing >= 0) store.presetDelete(existing);
    if (slot >= 0 && store.presetBySlot(slot) >= 0) slot = -1;
    PresetInfo info;
    strCopy(info.name, name, sizeof(info.name));
    info.mode = mode;
    info.slot = slot;
    info.speedsOnly = speedsOnly;
    const int id = store.presetFreeId();
    const int count =
        id < 0 ? -1 : readValues(obj, mode, speedsOnly, nullptr, store.pairBuffer(), r);
    if (count < 0 || !store.presetWriteBuffered(id, info, count)) {
      fail(r, "could not save preset", name);
      return false;
    }
  }
  r.presets++;
  return true;
}

bool handlePlayers(Store &store, const JsonValue &list, bool dryRun, ImportResult &r) {
  if (!list.isArray()) {
    fail(r, "players must be a list of names");
    return false;
  }
  JsonIter it(list);
  JsonValue v;
  int i = 0;
  while (it.next(nullptr, 0, v)) {
    char name[NAME_LEN * 2];
    if (i >= MAX_PLAYERS || !v.getString(name, sizeof(name))) {
      fail(r, "players must be up to 8 short names");
      return false;
    }
    if (!dryRun) store.setPlayerName(i, name);
    i++;
  }
  if (!dryRun) store.savePlayers();
  r.players = true;
  return true;
}

bool run(Store &store, const JsonValue &root, bool dryRun, uint32_t now, ImportResult &r) {
  r.profiles = r.presets = 0;
  r.players = false;
  r.selectMode = -1;
  if (!root.isObject()) {
    fail(r, "expected a JSON object");
    return false;
  }
  int newSlots = 0;
  char type[12];
  if (root.member("type").getString(type, sizeof(type))) {
    if (strEq(type, "profile")) {
      if (!handleProfile(store, root, dryRun, now, r)) return false;
    } else if (strEq(type, "preset")) {
      if (!handlePreset(store, root, dryRun, newSlots, r)) return false;
    } else if (strEq(type, "players")) {
      if (!handlePlayers(store, root.member("players"), dryRun, r)) return false;
    } else if (strEq(type, "mode")) {
      r.selectMode = modeOf(root);
      if (r.selectMode < 0) {
        fail(r, "unknown mode");
        return false;
      }
    } else {
      fail(r, "unknown section type", type);
      return false;
    }
  } else {
    char format[20];
    int32_t version = 0;
    if (!root.member("format").getString(format, sizeof(format)) ||
        !strEq(format, "cyclone-config")) {
      fail(r, "not a Cyclone configuration file");
      return false;
    }
    if (!root.member("version").getInt(version) || version != CONFIG_VERSION) {
      fail(r, "unsupported configuration version");
      return false;
    }
    const JsonValue players = root.member("players");
    if (players.valid() && !handlePlayers(store, players, dryRun, r)) return false;
    JsonValue item;
    JsonIter profiles(root.member("profiles"));
    while (profiles.next(nullptr, 0, item)) {
      if (!handleProfile(store, item, dryRun, now, r)) return false;
    }
    JsonIter presets(root.member("presets"));
    while (presets.next(nullptr, 0, item)) {
      if (!handlePreset(store, item, dryRun, newSlots, r)) return false;
    }
    if (root.member("mode").valid()) {
      r.selectMode = modeOf(root);
      if (r.selectMode < 0) {
        fail(r, "unknown mode");
        return false;
      }
    }
  }
  if (dryRun && newSlots > MAX_PRESETS - store.presetCount()) {
    fail(r, "not enough free preset slots");
    return false;
  }
  return true;
}

}  // namespace

void writeValue(JsonWriter &w, const ParamInfo &info, int32_t value) {
  if (info.type == PT_COLOR) w.color(info.key, value);
  else w.num(info.key, value);
}

bool parseValue(const ParamInfo &info, const char *text, int32_t &out) {
  if (info.type == PT_COLOR && text[0] == '#') return parseHexColor(text, out);
  if (info.type == PT_BOOL) {
    if (strEq(text, "true")) { out = 1; return true; }
    if (strEq(text, "false")) { out = 0; return true; }
  }
  return parseInt(text, out) && out >= info.min && out <= info.max;
}

void exportConfig(Store &store, JsonWriter &w, bool full) {
  ParamInfo info;
  w.beginObject();
  w.str("format", "cyclone-config");
  w.num("version", CONFIG_VERSION);
  w.str("firmware", CY_VERSION);
  w.str("mode", modeKey(store.currentMode()));

  w.beginArray("players");
  for (int i = 0; i < MAX_PLAYERS; i++) w.str(nullptr, store.playerName(i));
  w.endArray();

  w.beginArray("profiles");
  for (int m = 0; m < MODE_COUNT; m++) {
    const Profile &p = store.profile(m);
    w.beginObject();
    w.str("mode", modeKey(m));
    w.beginObject("values");
    for (uint16_t i = 0; i < PARAM_COUNT; i++) {
      paramInfo(i, info);
      if (!(info.modes & (1u << m))) continue;
      if (!full && p.get(i) == paramDefault(m, i)) continue;
      writeValue(w, info, p.get(i));
    }
    w.endObject();
    w.endObject();
  }
  w.endArray();

  w.beginArray("presets");
  for (int id = 0; id < MAX_PRESETS; id++) {
    PresetInfo preset;
    const uint8_t *pairs = store.presetPairs(id, preset);
    if (!pairs) continue;
    w.beginObject();
    w.str("name", preset.name);
    w.str("mode", modeKey(preset.mode));
    w.boolean("speedsOnly", preset.speedsOnly);
    if (preset.slot >= 0) w.num("slot", preset.slot);
    w.beginObject("values");
    for (uint16_t i = 0; i < PARAM_COUNT; i++) {
      paramInfo(i, info);
      const uint32_t hash = fnv1a(info.key);
      for (int k = 0; k < preset.count; k++) {
        if (getU32(pairs + k * PAIR_SIZE) != hash) continue;
        writeValue(w, info, static_cast<int32_t>(getU32(pairs + k * PAIR_SIZE + 4)));
        break;
      }
    }
    w.endObject();
    w.endObject();
  }
  w.endArray();
  w.endObject();
}

bool importConfig(Store &store, const JsonValue &root, bool dryRun, uint32_t now,
                  ImportResult &r) {
  r.error[0] = 0;
  if (!run(store, root, true, now, r)) return false;
  if (dryRun) return true;
  return run(store, root, false, now, r);
}

}  // namespace cy
