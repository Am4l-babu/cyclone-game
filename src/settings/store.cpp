#include "store.h"

#include "migration.h"

namespace cy {

const char *const DEFAULT_WIFI_PASS = "12345678";

namespace {

constexpr uint8_t META_SCHEMA = 3;
constexpr int PRESET_HEADER = 4 + 4 + PRESET_NAME_LEN + 2;

void numberedPath(char *out, size_t cap, char kind, int n) {
  char prefix[6] = {'/', 'c', 'y', '/', kind, 0};
  strCopy(out, prefix, cap);
  strAppendUint(out, n, cap, 2);
  strAppend(out, ".bin", cap);
}

}  // namespace

bool cleanName(const char *in, char *out, int cap) {
  if (!in || cap < 2) return false;
  while (*in == ' ') in++;
  int n = 0;
  for (; *in && n + 1 < cap; in++) {
    const uint8_t c = static_cast<uint8_t>(*in);
    if (c < 0x20 || c == 0x7F) continue;
    out[n++] = *in;
  }
  /* Do not cut a UTF-8 sequence in half. */
  if (*in && (static_cast<uint8_t>(*in) & 0xC0) == 0x80) {
    while (n && (static_cast<uint8_t>(out[n - 1]) & 0xC0) == 0x80) n--;
    if (n) n--;
  }
  while (n && out[n - 1] == ' ') n--;
  out[n] = 0;
  return n > 0;
}

/* ---------- start-up ---------- */
void Store::begin(Storage &storage, const uint8_t *legacyEeprom) {
  fs_ = &storage;
  slots_[0] = Slot();
  slots_[1] = Slot();
  migrated_ = false;

  defaultPlayers();
  uint8_t names[sizeof(names_)];
  if (loadBlob("/cy/players.bin", "CYPL", names, sizeof(names))) {
    memCopy(names_, names, sizeof(names));
    for (int i = 0; i < MAX_PLAYERS; i++) names_[i][NAME_LEN - 1] = 0;
  }
  stats.clear();
  if (!loadBlob("/cy/stats.bin", "CYST", reinterpret_cast<uint8_t *>(&stats), sizeof(stats)))
    stats.clear();
  strCopy(wifiPass_, DEFAULT_WIFI_PASS, sizeof(wifiPass_));
  char pass[WIFI_PASS_LEN];
  if (loadBlob("/cy/wifi.bin", "CYWF", reinterpret_cast<uint8_t *>(pass), sizeof(pass))) {
    pass[WIFI_PASS_LEN - 1] = 0;
    const size_t n = strLen(pass);
    if (n >= 8 && n <= 63) strCopy(wifiPass_, pass, sizeof(wifiPass_));
  }

  uint8_t meta[4];
  const bool haveMeta = loadBlob("/cy/meta.bin", "CYMT", meta, sizeof(meta)) &&
                        meta[0] == META_SCHEMA;
  const uint8_t mode = haveMeta && meta[1] < MODE_COUNT ? meta[1] : MODE_CLASSIC;
  migrated_ = haveMeta && meta[2];
  loadSlot(slots_[0], mode);

  if (!haveMeta) {
    /* First start of v3. Never overwrite an existing Classic profile. */
    char path[20];
    numberedPath(path, sizeof(path), 'm', MODE_CLASSIC);
    if (fs_->read(path, buf_, sizeof(buf_)) < 0) migrated_ = migrateLegacy(legacyEeprom, *this);
    saveMeta();
  }
}

/* ---------- generic checked blobs: magic | payload | crc32 ---------- */
bool Store::loadBlob(const char *path, const char *magic, uint8_t *out, int len) {
  const int n = fs_->read(path, buf_, sizeof(buf_));
  if (n != len + 8) return false;
  for (int i = 0; i < 4; i++) {
    if (buf_[i] != static_cast<uint8_t>(magic[i])) return false;
  }
  if (getU32(buf_ + 4 + len) != crc32(buf_, 4 + len)) return false;
  memCopy(out, buf_ + 4, len);
  return true;
}

void Store::saveBlob(const char *path, const char *magic, const uint8_t *data, int len) {
  if (len + 8 > static_cast<int>(sizeof(buf_))) return;
  memCopy(buf_, magic, 4);
  memCopy(buf_ + 4, data, len);
  putU32(buf_ + 4 + len, crc32(buf_, 4 + len));
  fs_->write(path, buf_, len + 8);
}

void Store::saveMeta() {
  const uint8_t meta[4] = {META_SCHEMA, currentMode(), static_cast<uint8_t>(migrated_), 0};
  saveBlob("/cy/meta.bin", "CYMT", meta, sizeof(meta));
}

/* ---------- profiles ---------- */
void Store::loadSlot(Slot &s, uint8_t mode) {
  char path[20];
  numberedPath(path, sizeof(path), 'm', mode);
  const int n = fs_->read(path, buf_, sizeof(buf_));
  if (n < 0) s.profile.loadDefaults(mode);
  else profileDecode(s.profile, mode, buf_, n);
  s.loaded = true;
  s.dirty = false;
}

void Store::saveSlot(Slot &s) {
  if (!s.loaded || !s.dirty) return;
  char path[20];
  numberedPath(path, sizeof(path), 'm', s.profile.mode);
  const int n = profileEncode(s.profile, buf_, sizeof(buf_));
  if (n && fs_->write(path, buf_, n)) s.dirty = false;
}

Profile &Store::profile(uint8_t mode) {
  if (mode >= MODE_COUNT) mode = MODE_CLASSIC;
  if (slots_[0].profile.mode == mode) return slots_[0].profile;
  Slot &s = slots_[1];
  if (!s.loaded || s.profile.mode != mode) {
    saveSlot(s);
    loadSlot(s, mode);
  }
  return s.profile;
}

void Store::selectMode(uint8_t mode) {
  if (mode >= MODE_COUNT || mode == currentMode()) return;
  flush();
  slots_[1].loaded = false;  // it may hold the mode that becomes active
  loadSlot(slots_[0], mode);
  saveMeta();
  revision_++;
}

void Store::markDirty(uint8_t mode, uint32_t now) {
  revision_++;
  for (Slot &s : slots_) {
    if (s.loaded && s.profile.mode == mode) {
      if (!s.dirty) s.dirtySince = now;
      s.dirty = true;
      s.touched = now;
      return;
    }
  }
}

void Store::restoreDefaults(uint8_t mode, uint32_t now) {
  profile(mode).loadDefaults(mode);
  markDirty(mode, now);
}

void Store::tick(uint32_t now, bool playing) {
  for (Slot &s : slots_) {
    if (!s.dirty) continue;
    const bool idle = !playing && now - s.touched >= SAVE_DEBOUNCE_MS;
    if (idle || now - s.dirtySince >= SAVE_MAX_DELAY_MS) saveSlot(s);
  }
}

void Store::flush() {
  for (Slot &s : slots_) saveSlot(s);
}

/* ---------- presets: "CYPR" | 1 | mode | slot | flags | name | count | pairs | crc ---------- */
const uint8_t *Store::presetPairs(int id, PresetInfo &out) {
  if (id < 0 || id >= MAX_PRESETS) return nullptr;
  char path[20];
  numberedPath(path, sizeof(path), 'p', id);
  const int n = fs_->read(path, buf_, sizeof(buf_));
  if (n < PRESET_HEADER + 4) return nullptr;
  if (buf_[0] != 'C' || buf_[1] != 'Y' || buf_[2] != 'P' || buf_[3] != 'R' || buf_[4] != 1)
    return nullptr;
  const int count = getU16(buf_ + PRESET_HEADER - 2);
  const int body = PRESET_HEADER + count * PAIR_SIZE;
  if (body + 4 != n || getU32(buf_ + body) != crc32(buf_, body)) return nullptr;
  if (buf_[5] >= MODE_COUNT) return nullptr;
  out.mode = buf_[5];
  out.slot = buf_[6] < LEGACY_SLOTS ? buf_[6] : -1;
  out.speedsOnly = buf_[7] & 1;
  out.count = count;
  memCopy(out.name, buf_ + 8, PRESET_NAME_LEN);
  out.name[PRESET_NAME_LEN - 1] = 0;
  return buf_ + PRESET_HEADER;
}

bool Store::presetInfo(int id, PresetInfo &out) { return presetPairs(id, out) != nullptr; }

bool Store::writePreset(int id, const PresetInfo &info, const uint8_t *pairs, int count) {
  const int body = PRESET_HEADER + count * PAIR_SIZE;
  if (body + 4 > static_cast<int>(sizeof(buf_))) return false;
  /* `pairs` may already point into buf_ (rename keeps them in place). */
  if (pairs != buf_ + PRESET_HEADER) memCopy(buf_ + PRESET_HEADER, pairs, count * PAIR_SIZE);
  memCopy(buf_, "CYPR", 4);
  buf_[4] = 1;
  buf_[5] = info.mode;
  buf_[6] = info.slot < 0 ? 255 : info.slot;
  buf_[7] = info.speedsOnly ? 1 : 0;
  memZero(buf_ + 8, PRESET_NAME_LEN);
  strCopy(reinterpret_cast<char *>(buf_ + 8), info.name, PRESET_NAME_LEN);
  putU16(buf_ + PRESET_HEADER - 2, count);
  putU32(buf_ + body, crc32(buf_, body));
  char path[20];
  numberedPath(path, sizeof(path), 'p', id);
  revision_++;
  return fs_->write(path, buf_, body + 4);
}

int Store::presetCreateRaw(const char *name, uint8_t mode, bool speedsOnly, int slot,
                           const uint8_t *pairs, int count) {
  PresetInfo info;
  if (mode >= MODE_COUNT || !cleanName(name, info.name, sizeof(info.name))) return -1;
  const int id = presetFreeId();
  if (id < 0) return -1;
  info.mode = mode;
  info.slot = slot;
  info.speedsOnly = speedsOnly;
  return writePreset(id, info, pairs, count) ? id : -1;
}

int Store::presetFreeId() {
  PresetInfo existing;
  for (int id = 0; id < MAX_PRESETS; id++) {
    if (!presetInfo(id, existing)) return id;
  }
  return -1;
}

uint8_t *Store::pairBuffer() { return buf_ + PRESET_HEADER; }

bool Store::presetWriteBuffered(int id, const PresetInfo &info, int count) {
  return id >= 0 && id < MAX_PRESETS && writePreset(id, info, buf_ + PRESET_HEADER, count);
}

int Store::presetCreate(const char *name, const Profile &from, bool speedsOnly, int slot) {
  if (speedsOnly && from.mode != MODE_CLASSIC) return -1;
  PresetInfo info;
  if (!cleanName(name, info.name, sizeof(info.name))) return -1;
  const int id = presetFreeId();
  if (id < 0) return -1;
  info.mode = from.mode;
  info.slot = slot;
  info.speedsOnly = speedsOnly;
  const int count = encodePairs(from, buf_ + PRESET_HEADER,
                                sizeof(buf_) - PRESET_HEADER - 4, false, speedsOnly);
  return writePreset(id, info, buf_ + PRESET_HEADER, count) ? id : -1;
}

bool Store::presetApply(int id, uint32_t now) {
  PresetInfo info;
  if (!presetInfo(id, info)) return false;
  Profile &p = profile(info.mode);  // may use buf_, so read the preset afterwards
  const uint8_t *pairs = presetPairs(id, info);
  if (!pairs) return false;
  applyPairs(p, pairs, info.count);
  if (info.speedsOnly) p.detectClassicPreset();
  markDirty(info.mode, now);
  return true;
}

bool Store::presetRename(int id, const char *name) {
  PresetInfo info;
  const uint8_t *pairs = presetPairs(id, info);
  if (!pairs || !cleanName(name, info.name, sizeof(info.name))) return false;
  return writePreset(id, info, pairs, info.count);
}

bool Store::presetUpdate(int id) {
  PresetInfo info;
  if (!presetInfo(id, info)) return false;
  const Profile &p = profile(info.mode);
  const int count = encodePairs(p, buf_ + PRESET_HEADER, sizeof(buf_) - PRESET_HEADER - 4,
                                false, info.speedsOnly);
  return writePreset(id, info, buf_ + PRESET_HEADER, count);
}

bool Store::presetSetValue(int id, uint16_t param, int32_t value) {
  PresetInfo info;
  if (!presetPairs(id, info) || param >= PARAM_COUNT || param == P_PRESET) return false;
  if (info.speedsOnly && !(param >= P_L1 && param <= P_L6)) return false;
  ParamInfo p;
  paramInfo(param, p);
  if (!(p.modes & (1u << info.mode)) || value < p.min || value > p.max) return false;
  const uint32_t wanted = fnv1a(p.key);
  paramInfo(P_PRESET, p);
  const uint32_t presetKey = fnv1a(p.key);

  uint8_t *pairs = buf_ + PRESET_HEADER;
  int count = info.count, at = 0;
  while (at < count && getU32(pairs + at * PAIR_SIZE) != wanted) at++;
  const bool changed =
      at == count || static_cast<int32_t>(getU32(pairs + at * PAIR_SIZE + 4)) != value;
  if (at == count) {
    if (PRESET_HEADER + (count + 1) * PAIR_SIZE + 4 > static_cast<int>(sizeof(buf_))) return false;
    putU32(pairs + at * PAIR_SIZE, wanted);
    count++;
  }
  putU32(pairs + at * PAIR_SIZE + 4, static_cast<uint32_t>(value));
  /* An edited difficulty value makes the stored preset id "Custom". */
  for (int i = 0; changed && isDifficultyParam(param) && i < count; i++) {
    if (getU32(pairs + i * PAIR_SIZE) == presetKey) putU32(pairs + i * PAIR_SIZE + 4, PR_CUSTOM);
  }
  return writePreset(id, info, pairs, count);
}

int Store::presetDuplicate(int id, const char *name) {
  PresetInfo info;
  if (!presetInfo(id, info)) return -1;
  char copyName[PRESET_NAME_LEN];
  if (!name || !cleanName(name, copyName, sizeof(copyName))) {
    strCopy(copyName, info.name, sizeof(copyName) - 5);
    strAppend(copyName, " copy", sizeof(copyName));
  }
  const int target = presetFreeId();
  if (target < 0) return -1;
  const uint8_t *pairs = presetPairs(id, info);
  if (!pairs) return -1;
  strCopy(info.name, copyName, sizeof(info.name));
  info.slot = -1;
  return writePreset(target, info, pairs, info.count) ? target : -1;
}

bool Store::presetDelete(int id) {
  PresetInfo info;
  if (!presetInfo(id, info)) return false;
  char path[20];
  numberedPath(path, sizeof(path), 'p', id);
  fs_->remove(path);
  revision_++;
  return true;
}

int Store::presetBySlot(int slot) {
  PresetInfo info;
  for (int id = 0; id < MAX_PRESETS; id++) {
    if (presetInfo(id, info) && info.slot == slot) return id;
  }
  return -1;
}

int Store::presetCount() {
  PresetInfo info;
  int n = 0;
  for (int id = 0; id < MAX_PRESETS; id++) n += presetInfo(id, info) ? 1 : 0;
  return n;
}

/* ---------- players, statistics, Wi-Fi ---------- */
void Store::defaultPlayers() {
  memZero(names_, sizeof(names_));
  for (int i = 0; i < MAX_PLAYERS; i++) {
    strCopy(names_[i], "Player ", NAME_LEN);
    strAppendUint(names_[i], i + 1, NAME_LEN);
  }
}

bool Store::setPlayerName(int i, const char *name) {
  if (i < 0 || i >= MAX_PLAYERS || !name) return false;
  char clean[NAME_LEN];
  memZero(names_[i], NAME_LEN);
  if (cleanName(name, clean, sizeof(clean))) {
    strCopy(names_[i], clean, NAME_LEN);
  } else {
    strCopy(names_[i], "Player ", NAME_LEN);
    strAppendUint(names_[i], i + 1, NAME_LEN);
  }
  return true;
}

void Store::savePlayers() {
  revision_++;
  saveBlob("/cy/players.bin", "CYPL", reinterpret_cast<const uint8_t *>(names_), sizeof(names_));
}

void Store::saveStats() {
  saveBlob("/cy/stats.bin", "CYST", reinterpret_cast<const uint8_t *>(&stats), sizeof(stats));
}

void Store::resetStats() {
  stats.clear();
  fs_->remove("/cy/stats.bin");
}

bool Store::setWifiPassword(const char *pass) {
  if (!pass) return false;
  const size_t n = strLen(pass);
  if (n < 8 || n > 63) return false;
  for (size_t i = 0; i < n; i++) {
    if (static_cast<uint8_t>(pass[i]) < 0x20 || static_cast<uint8_t>(pass[i]) > 0x7E) return false;
  }
  memZero(wifiPass_, sizeof(wifiPass_));
  strCopy(wifiPass_, pass, sizeof(wifiPass_));
  saveBlob("/cy/wifi.bin", "CYWF", reinterpret_cast<const uint8_t *>(wifiPass_), sizeof(wifiPass_));
  return true;
}

void Store::resetWifiPassword() {
  strCopy(wifiPass_, DEFAULT_WIFI_PASS, sizeof(wifiPass_));
  fs_->remove("/cy/wifi.bin");
}

void Store::factoryReset() {
  char path[20];
  for (int i = 0; i < MODE_COUNT; i++) {
    numberedPath(path, sizeof(path), 'm', i);
    fs_->remove(path);
  }
  for (int i = 0; i < MAX_PRESETS; i++) {
    numberedPath(path, sizeof(path), 'p', i);
    fs_->remove(path);
  }
  fs_->remove("/cy/players.bin");
  defaultPlayers();
  slots_[0] = Slot();
  slots_[1] = Slot();
  loadSlot(slots_[0], MODE_CLASSIC);
  /* Writing the Classic file also guarantees the old EEPROM data stays out,
     even if the metadata file is ever lost. */
  slots_[0].dirty = true;
  saveSlot(slots_[0]);
  migrated_ = true;
  saveMeta();
  revision_++;
}

}  // namespace cy
