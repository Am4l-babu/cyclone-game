#ifdef ARDUINO

#include "flash_storage.h"

#include <EEPROM.h>
#include <LittleFS.h>

bool FlashStorage::begin() { return LittleFS.begin(); }

int FlashStorage::read(const char *path, uint8_t *buf, int cap) {
  if (!LittleFS.exists(path)) return -1;
  File f = LittleFS.open(path, "r");
  if (!f) return -1;
  const int size = f.size();
  const int got = size <= cap ? f.read(buf, size) : -1;
  f.close();
  return got == size ? size : -1;
}

/* Write a temporary file, then rename over the old one: a power cut leaves
   either the previous contents or the new ones. */
bool FlashStorage::write(const char *path, const uint8_t *data, int len) {
  char temp[32];
  snprintf_P(temp, sizeof(temp), PSTR("%s.tmp"), path);
  File f = LittleFS.open(temp, "w");
  if (!f) return false;
  const bool complete = f.write(data, len) == static_cast<size_t>(len);
  f.close();
  if (!complete || !LittleFS.rename(temp, path)) {
    LittleFS.remove(temp);
    Serial.printf_P(PSTR("storage: could not write %s\n"), path);
    return false;
  }
  return true;
}

void FlashStorage::remove(const char *path) { LittleFS.remove(path); }

void readLegacyEeprom(uint8_t *out, int len) {
  EEPROM.begin(len);
  for (int i = 0; i < len; i++) out[i] = EEPROM.read(i);
  EEPROM.end();  // nothing was changed, so nothing is committed
}

#endif
