/*
 * Persistent configuration.
 *
 *   /cy/meta.bin      schema version, selected mode
 *   /cy/m00..m13.bin  one profile per game mode (only non-default values)
 *   /cy/p00..p29.bin  custom presets
 *   /cy/players.bin   player names
 *   /cy/stats.bin     records and recent results
 *   /cy/wifi.bin      access point password
 *
 * Every file is length checked and CRC protected; a bad file means "use the
 * defaults". Slider changes are debounced before they reach flash.
 */
#pragma once

#include "../game/stats.h"
#include "profile.h"

namespace cy {

class Storage {
 public:
  /* Returns the number of bytes read, or -1 when the file is missing/too big. */
  virtual int read(const char *path, uint8_t *buf, int cap) = 0;
  /* Must replace the file atomically. */
  virtual bool write(const char *path, const uint8_t *data, int len) = 0;
  virtual void remove(const char *path) = 0;
};

constexpr int MAX_PRESETS = 30;
constexpr int LEGACY_SLOTS = 5;
constexpr int WIFI_PASS_LEN = 65;
extern const char *const DEFAULT_WIFI_PASS;

constexpr uint32_t SAVE_DEBOUNCE_MS = 1500;
constexpr uint32_t SAVE_MAX_DELAY_MS = 30000;

struct PresetInfo {
  uint8_t mode;
  int8_t slot;  // legacy slot 0-4, -1 for presets created through the new API
  bool speedsOnly;
  uint16_t count;
  char name[PRESET_NAME_LEN];
};

/* Trims and strips control characters; false when nothing usable remains. */
bool cleanName(const char *in, char *out, int cap);

class Store {
 public:
  /* legacyEeprom: the 512-byte v1 EEPROM image, or nullptr. Read only. */
  void begin(Storage &storage, const uint8_t *legacyEeprom);

  /* ---- profiles ---- */
  Profile &activeProfile() { return slots_[0].profile; }
  uint8_t currentMode() const { return slots_[0].profile.mode; }
  void selectMode(uint8_t mode);
  /* The returned reference is valid until the next call for another mode. */
  Profile &profile(uint8_t mode);
  void markDirty(uint8_t mode, uint32_t now);
  void restoreDefaults(uint8_t mode, uint32_t now);
  void tick(uint32_t now, bool playing);
  void flush();
  bool pending() const { return slots_[0].dirty || slots_[1].dirty; }

  /* ---- custom presets ---- */
  bool presetInfo(int id, PresetInfo &out);
  /* Pairs stay valid until the next Store call that touches flash. */
  const uint8_t *presetPairs(int id, PresetInfo &out);
  int presetCreate(const char *name, const Profile &from, bool speedsOnly, int slot);
  int presetCreateRaw(const char *name, uint8_t mode, bool speedsOnly, int slot,
                      const uint8_t *pairs, int count);
  /* Two step form for the importer, which builds the pairs in place: find a free
     id, fill pairBuffer(), then write. No other Store call may come between. */
  int presetFreeId();
  uint8_t *pairBuffer();
  bool presetWriteBuffered(int id, const PresetInfo &info, int count);
  bool presetApply(int id, uint32_t now);
  bool presetRename(int id, const char *name);
  bool presetUpdate(int id);  // overwrite with the mode's current settings
  bool presetSetValue(int id, uint16_t param, int32_t value);
  int presetDuplicate(int id, const char *name);
  bool presetDelete(int id);
  int presetBySlot(int slot);
  int presetCount();

  /* ---- players, statistics, Wi-Fi ---- */
  const char *playerName(int i) const { return names_[i]; }
  bool setPlayerName(int i, const char *name);  // empty restores the default
  void savePlayers();
  Stats stats;
  void saveStats();
  void resetStats();
  const char *wifiPassword() const { return wifiPass_; }
  bool wifiPasswordIsDefault() const { return strEq(wifiPass_, DEFAULT_WIFI_PASS); }
  bool setWifiPassword(const char *pass);
  void resetWifiPassword();

  /* Restores game configuration. Statistics and Wi-Fi settings are kept. */
  void factoryReset();
  bool migratedLegacy() const { return migrated_; }
  /* Changes whenever stored configuration changes, so open pages can refresh. */
  uint32_t revision() const { return revision_; }

 private:
  struct Slot {
    Profile profile;
    bool loaded = false, dirty = false;
    uint32_t dirtySince = 0, touched = 0;
  };

  void loadSlot(Slot &s, uint8_t mode);
  void saveSlot(Slot &s);
  void saveMeta();
  bool loadBlob(const char *path, const char *magic, uint8_t *out, int len);
  void saveBlob(const char *path, const char *magic, const uint8_t *data, int len);
  void defaultPlayers();
  bool writePreset(int id, const PresetInfo &info, const uint8_t *pairs, int count);

  Storage *fs_ = nullptr;
  Slot slots_[2];
  char names_[MAX_PLAYERS][NAME_LEN];
  char wifiPass_[WIFI_PASS_LEN];
  bool migrated_ = false;
  uint32_t revision_ = 1;
  uint8_t buf_[PROFILE_FILE_MAX + 64];
};

}  // namespace cy
