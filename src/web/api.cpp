#include "api.h"

#include "../settings/transfer.h"
#include "../ui/game_status.h"
#include "captive.h"

namespace cy {
namespace {

const char *const JSON = "application/json";

bool intArg(const ApiRequest &req, const char *name, int32_t lo, int32_t hi, int32_t &out) {
  const char *v = req.get(name);
  return v && parseInt(v, out) && out >= lo && out <= hi;
}

/* Names that route a request rather than naming a setting. */
bool isControlArg(const char *name) {
  return strEq(name, "mode") || strEq(name, "action") || strEq(name, "id") ||
         strEq(name, "plain");
}

/* First problem with the key=value arguments of a settings change. */
const char *checkValues(const ApiRequest &req, uint8_t mode, const char *&badKey, int &count) {
  count = 0;
  for (int i = 0; i < req.argCount; i++) {
    const char *key = req.args[i].name;
    if (isControlArg(key)) continue;
    badKey = key;
    const int id = findParam(key);
    if (id < 0) return "unknown setting";
    if (id == P_PRESET) return "use /api/difficulty to apply a preset";
    if (!paramInMode(mode, id)) return "setting not used by this mode";
    ParamInfo info;
    paramInfo(id, info);
    int32_t value;
    if (!parseValue(info, req.args[i].value, value)) return "invalid value";
    count++;
  }
  badKey = nullptr;
  return count ? nullptr : "no settings given";
}

}  // namespace

void Api::error(ApiReply &reply, int status, const char *message, const char *detail) {
  reply.begin(status, JSON);
  JsonWriter w(reply);
  w.beginObject();
  w.boolean("ok", false);
  w.str("error", message);
  if (detail) {
    /* Echoed input is clipped to keep replies small. */
    char clipped[40];
    strCopy(clipped, detail, sizeof(clipped));
    w.str("detail", clipped);
  }
  w.endObject();
  w.flush();
}

void Api::ok(ApiReply &reply) {
  reply.begin(200, JSON);
  JsonWriter w(reply);
  w.beginObject();
  w.boolean("ok", true);
  w.endObject();
  w.flush();
}

int Api::modeArg(const ApiRequest &req) {
  const char *v = req.get("mode");
  return v ? findMode(v) : engine_->mode;
}

void Api::handle(const ApiRequest &req, ApiReply &reply, uint32_t now) {
  now_ = now;
  const char *path = req.path;
  if (isLegacyPath(path)) {
    legacy(req, reply);
    return;
  }

  /* Read-only routes. */
  if (!req.post) {
    if (strEq(path, "/api/state")) state(req, reply);
    else if (strEq(path, "/api/schema")) schema(reply);
    else if (strEq(path, "/api/settings") || strEq(path, "/api/mode/profile")) {
      const int m = modeArg(req);
      if (m < 0) error(reply, 400, "unknown mode");
      else getSettings(reply, m);
    } else if (strEq(path, "/api/mode")) {
      reply.begin(200, JSON);
      JsonWriter w(reply);
      w.beginObject();
      w.num("mode", engine_->mode);
      w.str("key", modeKey(engine_->mode));
      w.endObject();
      w.flush();
    } else if (strEq(path, "/api/presets")) presetList(reply);
    else if (strEq(path, "/api/preset")) presetDetail(req, reply);
    else if (strEq(path, "/api/ability")) ability(req, reply);
    else if (strEq(path, "/api/powerup")) powerup(req, reply);
    else if (strEq(path, "/api/scores")) scores(req, reply);
    else if (strEq(path, "/api/players")) players(req, reply);
    else if (strEq(path, "/api/system")) system(req, reply);
    else if (strEq(path, "/api/export")) {
      store_->flush();
      reply.begin(200, JSON);
      JsonWriter w(reply);
      const char *full = req.get("full");
      exportConfig(*store_, w, full && strEq(full, "1"));
      w.flush();
    } else if (strEq(path, "/api/start") || strEq(path, "/api/stop") ||
               strEq(path, "/api/reset") || strEq(path, "/api/press") ||
               strEq(path, "/api/mode/defaults") || strEq(path, "/api/difficulty") ||
               strEq(path, "/api/import")) {
      error(reply, 405, "use POST");
    } else {
      error(reply, 404, "no such route");
    }
    return;
  }

  /* State-changing routes. */
  if (strEq(path, "/api/settings") || strEq(path, "/api/mode/profile")) {
    setSettings(req, reply);
  } else if (strEq(path, "/api/mode")) {
    const char *v = req.get("id") ? req.get("id") : req.get("mode");
    const int m = findMode(v);
    if (m < 0) {
      error(reply, 400, "unknown mode");
      return;
    }
    engine_->selectMode(m, now);
    ok(reply);
  } else if (strEq(path, "/api/mode/defaults")) {
    const int m = modeArg(req);
    if (m < 0) {
      error(reply, 400, "unknown mode");
      return;
    }
    store_->restoreDefaults(m, now);
    ok(reply);
  } else if (strEq(path, "/api/start")) {
    if (engine_->start(now)) ok(reply);
    else error(reply, 409, "a game is already running");
  } else if (strEq(path, "/api/stop")) {
    engine_->stop(now);
    ok(reply);
  } else if (strEq(path, "/api/reset")) {
    engine_->reset(now);
    ok(reply);
  } else if (strEq(path, "/api/press")) {
    int source = -1;
    int32_t player;
    if (req.get("player")) {
      if (!intArg(req, "player", 1, MAX_PLAYERS, player)) {
        error(reply, 400, "player must be 1-8");
        return;
      }
      source = player - 1;
    }
    const bool accepted = engine_->press(now, now, source);
    reply.begin(200, JSON);
    JsonWriter w(reply);
    w.beginObject();
    w.boolean("ok", true);
    w.boolean("accepted", accepted);
    w.endObject();
    w.flush();
  } else if (strEq(path, "/api/difficulty")) {
    difficulty(req, reply);
  } else if (strEq(path, "/api/preset")) {
    preset(req, reply);
  } else if (strEq(path, "/api/ability")) {
    ability(req, reply);
  } else if (strEq(path, "/api/powerup")) {
    powerup(req, reply);
  } else if (strEq(path, "/api/scores")) {
    scores(req, reply);
  } else if (strEq(path, "/api/players")) {
    players(req, reply);
  } else if (strEq(path, "/api/import")) {
    importRoute(req, reply);
  } else if (strEq(path, "/api/system")) {
    system(req, reply);
  } else {
    error(reply, 404, "no such route");
  }
}

/* ---------- v1 routes: they act on Classic and answer "OK" like before ---------- */
bool Api::legacy(const ApiRequest &req, ApiReply &reply) {
  const char *path = req.path;
  Profile &classic = store_->profile(MODE_CLASSIC);
  int32_t a, b, c;
  bool changed = false;

  if (strEq(path, "/speed")) {
    if (intArg(req, "l", 0, 5, a) && intArg(req, "v", 5, 250, b))
      changed = classic.edit(P_L1 + a, b);
  } else if (strEq(path, "/bright")) {
    if (intArg(req, "v", 5, 255, a)) {
      classic.set(P_BR_RING, a);
      changed = classic.set(P_BR_STRIP, a);
    }
  } else if (strEq(path, "/preset")) {
    if (intArg(req, "p", PR_EASY, PR_INSANE, a)) changed = classic.applyDifficulty(a);
  } else if (strEq(path, "/runcolor") || strEq(path, "/targcolor")) {
    if (intArg(req, "r", 0, 255, a) && intArg(req, "g", 0, 255, b) && intArg(req, "b", 0, 255, c))
      changed = classic.set(strEq(path, "/runcolor") ? P_C_CURSOR : P_C_TARGET,
                            (a << 16) | (b << 8) | c);
  } else if (strEq(path, "/addpreset")) {
    const char *name = req.get("n");
    const char *s = req.get("s");
    if (name && s) {
      uint8_t pairs[6 * PAIR_SIZE];
      ParamInfo info;
      int n = 0;
      int32_t v = 0;
      bool digits = false, good = true;
      for (;; s++) {
        if (*s >= '0' && *s <= '9' && v < 1000) {
          v = v * 10 + (*s - '0');
          digits = true;
        } else if (*s == ',' || !*s) {
          if (!digits || n >= 6 || v < 5 || v > 250) {
            good = false;
            break;
          }
          paramInfo(P_L1 + n, info);
          putU32(pairs + n * PAIR_SIZE, fnv1a(info.key));
          putU32(pairs + n * PAIR_SIZE + 4, v);
          n++;
          v = 0;
          digits = false;
          if (!*s) break;
        } else {
          good = false;
          break;
        }
      }
      if (good && n == 6) {
        for (int slot = 0; slot < LEGACY_SLOTS; slot++) {
          if (store_->presetBySlot(slot) >= 0) continue;
          store_->presetCreateRaw(name, MODE_CLASSIC, true, slot, pairs, 6);
          break;
        }
      }
    }
  } else if (strEq(path, "/custompreset")) {
    if (intArg(req, "i", 0, LEGACY_SLOTS - 1, a)) {
      const int id = store_->presetBySlot(a);
      if (id >= 0) store_->presetApply(id, now_);
    }
  } else if (strEq(path, "/delpreset")) {
    if (intArg(req, "i", 0, LEGACY_SLOTS - 1, a)) {
      const int id = store_->presetBySlot(a);
      if (id >= 0) store_->presetDelete(id);
    }
  }
  if (changed) store_->markDirty(MODE_CLASSIC, now_);
  reply.begin(200, "text/plain");
  reply.write("OK", 2);
  return true;
}

void Api::state(const ApiRequest &req, ApiReply &reply) {
  int32_t since = 0;
  intArg(req, "since", 0, 999999999, since);
  const char *frame = req.get("frame");
  reply.begin(200, JSON);
  JsonWriter w(reply);
  writeStatus(*engine_, w, since, frame && strEq(frame, "1"));
  w.flush();
}

void Api::schema(ApiReply &reply) {
  reply.begin(200, JSON);
  JsonWriter w(reply);
  w.beginObject();
  w.str("version", CY_VERSION);
  w.beginArray("modes");
  for (int m = 0; m < MODE_COUNT; m++) {
    w.beginObject();
    w.num("id", m);
    w.str("key", modeKey(m));
    w.beginArray("presets");
    for (int p = 0; p < PRESET_COUNT; p++) {
      if (presetInMode(m, p)) w.num(nullptr, p);
    }
    w.endArray();
    w.endObject();
  }
  w.endArray();
  w.beginArray("presetNames");
  for (int p = 0; p < PRESET_COUNT; p++) w.str(nullptr, presetName(p));
  w.endArray();
  w.beginArray("events");
  for (int i = 0; i < FX_COUNT; i++) w.str(nullptr, fxEventKey(i));
  w.endArray();
  w.beginArray("powerups");
  for (int i = 0; i < PU_COUNT; i++) w.str(nullptr, puKey(i));
  w.endArray();
  w.beginArray("abilities");
  for (int i = 0; i < AB_COUNT; i++) w.str(nullptr, abKey(i));
  w.endArray();
  /* [key, group, type, min, max, mode bit mask] */
  w.beginArray("params");
  ParamInfo info;
  for (uint16_t i = 0; i < PARAM_COUNT; i++) {
    paramInfo(i, info);
    w.beginArray();
    w.str(nullptr, info.key);
    w.num(nullptr, info.group);
    w.num(nullptr, info.type);
    w.num(nullptr, info.min);
    w.num(nullptr, info.max);
    w.num(nullptr, info.modes);
    w.endArray();
  }
  w.endArray();
  w.endObject();
  w.flush();
}

void Api::getSettings(ApiReply &reply, int mode) {
  const Profile &p = store_->profile(mode);
  reply.begin(200, JSON);
  JsonWriter w(reply);
  w.beginObject();
  w.str("mode", modeKey(mode));
  w.num("id", mode);
  w.num("preset", p.get(P_PRESET));
  w.str("presetName", presetName(p.get(P_PRESET)));
  w.beginObject("values");
  ParamInfo info;
  for (uint16_t i = 0; i < PARAM_COUNT; i++) {
    paramInfo(i, info);
    if (info.modes & (1u << mode)) writeValue(w, info, p.get(i));
  }
  w.endObject();
  w.endObject();
  w.flush();
}

/* All-or-nothing: every value is checked before any of them is applied. */
void Api::setSettings(const ApiRequest &req, ApiReply &reply) {
  const int mode = modeArg(req);
  if (mode < 0) {
    error(reply, 400, "unknown mode");
    return;
  }
  const char *bad = nullptr;
  int count = 0;
  const char *problem = checkValues(req, mode, bad, count);
  if (problem) {
    error(reply, 400, problem, bad);
    return;
  }
  Profile &p = store_->profile(mode);
  for (int i = 0; i < req.argCount; i++) {
    if (isControlArg(req.args[i].name)) continue;
    const int id = findParam(req.args[i].name);
    ParamInfo info;
    paramInfo(id, info);
    int32_t value;
    parseValue(info, req.args[i].value, value);
    p.edit(id, value);
  }
  store_->markDirty(mode, now_);
  reply.begin(200, JSON);
  JsonWriter w(reply);
  w.beginObject();
  w.boolean("ok", true);
  w.num("applied", count);
  w.num("preset", p.get(P_PRESET));
  w.endObject();
  w.flush();
}

void Api::difficulty(const ApiRequest &req, ApiReply &reply) {
  const int mode = modeArg(req);
  int32_t p;
  if (mode < 0) error(reply, 400, "unknown mode");
  else if (!intArg(req, "p", 0, PRESET_COUNT - 1, p) || !presetInMode(mode, p))
    error(reply, 400, "preset not available for this mode");
  else {
    store_->profile(mode).applyDifficulty(p);
    store_->markDirty(mode, now_);
    ok(reply);
  }
}

void Api::presetList(ApiReply &reply) {
  reply.begin(200, JSON);
  JsonWriter w(reply);
  w.beginObject();
  w.num("max", MAX_PRESETS);
  w.beginArray("presets");
  PresetInfo info;
  for (int id = 0; id < MAX_PRESETS; id++) {
    if (!store_->presetInfo(id, info)) continue;
    w.beginObject();
    w.num("id", id);
    w.str("name", info.name);
    w.str("mode", modeKey(info.mode));
    w.num("slot", info.slot);
    w.boolean("speedsOnly", info.speedsOnly);
    w.endObject();
  }
  w.endArray();
  w.endObject();
  w.flush();
}

void Api::presetDetail(const ApiRequest &req, ApiReply &reply) {
  int32_t id;
  PresetInfo preset;
  const uint8_t *pairs = nullptr;
  if (intArg(req, "id", 0, MAX_PRESETS - 1, id)) pairs = store_->presetPairs(id, preset);
  if (!pairs) {
    error(reply, 404, "no such preset");
    return;
  }
  reply.begin(200, JSON);
  JsonWriter w(reply);
  w.beginObject();
  w.num("id", id);
  w.str("name", preset.name);
  w.str("mode", modeKey(preset.mode));
  w.boolean("speedsOnly", preset.speedsOnly);
  w.beginObject("values");
  ParamInfo info;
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
  w.flush();
}

void Api::preset(const ApiRequest &req, ApiReply &reply) {
  const char *action = req.get("action");
  if (!action) {
    error(reply, 400, "missing action");
    return;
  }
  if (strEq(action, "builtin")) {
    difficulty(req, reply);
    return;
  }
  const char *name = req.get("name");
  int newId = -1;

  if (strEq(action, "save")) {
    const int mode = modeArg(req);
    const char *scope = req.get("scope");
    const bool speedsOnly = scope && strEq(scope, "speeds");
    char clean[PRESET_NAME_LEN];
    if (mode < 0) error(reply, 400, "unknown mode");
    else if (!name || !cleanName(name, clean, sizeof(clean))) error(reply, 400, "name required");
    else if (speedsOnly && mode != MODE_CLASSIC) error(reply, 400, "speed presets are Classic only");
    else if ((newId = store_->presetCreate(clean, store_->profile(mode), speedsOnly, -1)) < 0)
      error(reply, 507, "preset storage is full");
  } else {
    int32_t id;
    PresetInfo info;
    if (!intArg(req, "id", 0, MAX_PRESETS - 1, id) || !store_->presetInfo(id, info)) {
      error(reply, 404, "no such preset");
      return;
    }
    if (strEq(action, "load")) {
      const char *mode = req.get("mode");
      if (mode && findMode(mode) != info.mode) {
        error(reply, 409, "preset belongs to another mode", modeKey(info.mode));
        return;
      }
      if (!store_->presetApply(id, now_)) error(reply, 500, "could not load preset");
      else newId = id;
    } else if (strEq(action, "rename")) {
      if (!name || !store_->presetRename(id, name)) error(reply, 400, "name required");
      else newId = id;
    } else if (strEq(action, "update")) {
      if (!store_->presetUpdate(id)) error(reply, 500, "could not save preset");
      else newId = id;
    } else if (strEq(action, "set")) {
      /* "name" is a control argument for the other actions only. */
      const char *bad = nullptr;
      int count = 0;
      const char *problem = checkValues(req, info.mode, bad, count);
      for (int i = 0; !problem && i < req.argCount; i++) {
        if (isControlArg(req.args[i].name)) continue;
        const int param = findParam(req.args[i].name);
        if (info.speedsOnly && !(param >= P_L1 && param <= P_L6)) {
          problem = "this preset only holds level speeds";
          bad = req.args[i].name;
        }
      }
      if (problem) {
        error(reply, 400, problem, bad);
        return;
      }
      for (int i = 0; i < req.argCount; i++) {
        if (isControlArg(req.args[i].name)) continue;
        const int param = findParam(req.args[i].name);
        ParamInfo p;
        paramInfo(param, p);
        int32_t value;
        parseValue(p, req.args[i].value, value);
        store_->presetSetValue(id, param, value);
      }
      newId = id;
    } else if (strEq(action, "duplicate")) {
      newId = store_->presetDuplicate(id, name);
      if (newId < 0) error(reply, 507, "preset storage is full");
    } else if (strEq(action, "delete")) {
      store_->presetDelete(id);
      newId = id;
    } else {
      error(reply, 400, "unknown action");
      return;
    }
  }
  if (newId < 0) return;  // the error has been sent
  reply.begin(200, JSON);
  JsonWriter w(reply);
  w.beginObject();
  w.boolean("ok", true);
  w.num("id", newId);
  w.endObject();
  w.flush();
}

void Api::ability(const ApiRequest &req, ApiReply &reply) {
  Engine &e = *engine_;
  if (req.post) {
    int32_t id = -1, player = 0;
    const char *v = req.get("id");
    for (int a = 0; v && a < AB_COUNT; a++) {
      if (strEq(v, abKey(a))) id = a;
    }
    if (id < 0 && !intArg(req, "id", 0, AB_COUNT - 1, id)) {
      error(reply, 400, "unknown ability");
      return;
    }
    if (req.get("player") && !intArg(req, "player", 1, MAX_PLAYERS, player)) {
      error(reply, 400, "player must be 1-8");
      return;
    }
    const uint8_t result = e.useAbility(now_, id, player - 1);
    if (result != ABERR_OK) error(reply, 409, abilityErrorText(result));
    else ok(reply);
    return;
  }
  reply.begin(200, JSON);
  JsonWriter w(reply);
  w.beginObject();
  w.beginArray("abilities");
  for (int a = 0; a < AB_COUNT; a++) {
    w.beginObject();
    w.num("id", a);
    w.str("key", abKey(a));
    w.boolean("available", abilityAvailable(e, a));
    if (paramInMode(e.mode, abParam(a, ABF_COST))) {
      w.num("cost", e.cfg(abParam(a, ABF_COST)));
      w.num("cooldown", e.cfg(abParam(a, ABF_COOLDOWN)));
    }
    w.endObject();
  }
  w.endArray();
  w.beginArray("charges");
  for (int i = 0; i < e.playerCount; i++) w.num(nullptr, e.players[i].charges);
  w.endArray();
  w.endObject();
  w.flush();
}

void Api::powerup(const ApiRequest &req, ApiReply &reply) {
  Engine &e = *engine_;
  if (req.post) {
    /* Practice aid: puts a power-up on the ring. It must still be caught. */
    int32_t type = -1;
    const char *v = req.get("type");
    for (int t = 0; v && t < PU_COUNT; t++) {
      if (strEq(v, puKey(t))) type = t;
    }
    if (type < 0 && !intArg(req, "type", 0, PU_COUNT - 1, type))
      error(reply, 400, "unknown power-up");
    else if (!e.demoPickup(now_, type))
      error(reply, 409, "cannot place that power-up now");
    else ok(reply);
    return;
  }
  reply.begin(200, JSON);
  JsonWriter w(reply);
  w.beginObject();
  if (e.pickup.active) w.str("onRing", puKey(e.pickup.type));
  else w.null("onRing");
  w.beginArray("types");
  for (int t = 0; t < PU_COUNT; t++) {
    w.beginObject();
    w.str("key", puKey(t));
    w.boolean("compatible", puModes(t) & (1u << e.mode));
    w.boolean("usable", powerupUsable(e, t));
    w.endObject();
  }
  w.endArray();
  w.endObject();
  w.flush();
}

void Api::scores(const ApiRequest &req, ApiReply &reply) {
  if (req.post) {
    const char *action = req.get("action");
    if (!action || !strEq(action, "reset")) error(reply, 400, "use action=reset");
    else {
      store_->resetStats();
      ok(reply);
    }
    return;
  }
  const Stats &s = store_->stats;
  reply.begin(200, JSON);
  JsonWriter w(reply);
  w.beginObject();
  w.beginArray("modes");
  for (int m = 0; m < MODE_COUNT; m++) {
    const ModeStats &x = s.mode[m];
    w.beginObject();
    w.str("mode", modeKey(m));
    w.unum("games", x.games);
    w.unum("wins", x.wins);
    w.unum("bestScore", x.bestScore);
    w.unum("bestLevel", x.bestLevel);
    w.unum("bestStreak", x.bestStreak);
    w.unum("bestAccuracy", x.bestAccuracy);
    w.unum("bestTimeMs", x.bestTimeMs);
    w.unum("extra", x.extra);
    w.unum("hits", x.hits);
    w.unum("attempts", x.attempts);
    w.endObject();
  }
  w.endArray();
  w.beginObject("versus");
  w.unum("player1", s.versusP1);
  w.unum("player2", s.versusP2);
  w.unum("draws", s.versusDraws);
  w.endObject();
  w.beginArray("passWins");
  for (uint32_t n : s.passWins) w.unum(nullptr, n);
  w.endArray();
  w.beginArray("recent");
  for (const RecentResult &r : s.recent) {
    if (!r.seq) continue;
    w.beginObject();
    w.unum("seq", r.seq);
    w.str("mode", modeKey(r.mode));
    w.str("result", resultKey(r.result));
    w.num("winner", r.winner);
    if (r.winner >= 0) w.str("name", r.name);
    w.unum("score", r.score);
    w.unum("score2", r.score2);
    w.num("level", r.level);
    w.num("streak", r.streak);
    w.num("accuracy", r.accuracy);
    w.unum("timeMs", r.timeMs);
    w.endObject();
  }
  w.endArray();
  w.endObject();
  w.flush();
}

void Api::players(const ApiRequest &req, ApiReply &reply) {
  if (req.post) {
    bool any = false;
    for (int i = 0; i < MAX_PLAYERS; i++) {
      char key[3] = {'p', static_cast<char>('1' + i), 0};
      const char *name = req.get(key);
      if (name) any = store_->setPlayerName(i, name);
    }
    if (!any) {
      error(reply, 400, "use p1 to p8");
      return;
    }
    store_->savePlayers();
    ok(reply);
    return;
  }
  reply.begin(200, JSON);
  JsonWriter w(reply);
  w.beginObject();
  w.beginArray("players");
  for (int i = 0; i < MAX_PLAYERS; i++) w.str(nullptr, store_->playerName(i));
  w.endArray();
  w.endObject();
  w.flush();
}

void Api::importRoute(const ApiRequest &req, ApiReply &reply) {
  JsonValue root;
  if (!req.body || req.bodyLen <= 0) {
    error(reply, 400, "send the JSON as the request body");
    return;
  }
  if (!jsonValidate(req.body, req.bodyLen, root)) {
    error(reply, 400, "invalid JSON");
    return;
  }
  const char *dry = req.get("dry");
  const bool dryRun = dry && strEq(dry, "1");
  ImportResult r;
  if (!importConfig(*store_, root, dryRun, now_, r)) {
    error(reply, 400, r.error);
    return;
  }
  if (!dryRun && r.selectMode >= 0) engine_->selectMode(r.selectMode, now_);
  reply.begin(200, JSON);
  JsonWriter w(reply);
  w.beginObject();
  w.boolean("ok", true);
  w.boolean("dryRun", dryRun);
  w.num("profiles", r.profiles);
  w.num("presets", r.presets);
  w.boolean("players", r.players);
  w.endObject();
  w.flush();
}

void Api::system(const ApiRequest &req, ApiReply &reply) {
  if (req.post) {
    const char *action = req.get("action");
    if (action && strEq(action, "password")) {
      if (!store_->setWifiPassword(req.get("password")))
        error(reply, 400, "password must be 8-63 printable ASCII characters");
      else ok(reply);  // takes effect after a restart
    } else if (action && strEq(action, "reboot")) {
      store_->flush();
      ok(reply);
      hooks_->requestReboot();
    } else if (action && strEq(action, "factory_reset")) {
      const char *confirm = req.get("confirm");
      if (!confirm || !strEq(confirm, "yes")) {
        error(reply, 400, "add confirm=yes");
        return;
      }
      engine_->stop(now_);
      store_->factoryReset();
      engine_->reload(now_);
      ok(reply);
    } else {
      error(reply, 400, "unknown action");
    }
    return;
  }
  reply.begin(200, JSON);
  JsonWriter w(reply);
  w.beginObject();
  w.str("version", CY_VERSION);
  w.boolean("passwordDefault", store_->wifiPasswordIsDefault());
  w.boolean("migratedFromV1", store_->migratedLegacy());
  w.num("presets", store_->presetCount());
  hooks_->describe(w);
  w.endObject();
  w.flush();
}

}  // namespace cy
