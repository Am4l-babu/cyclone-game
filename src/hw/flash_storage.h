/* LittleFS storage for settings, plus read-only access to the v1 EEPROM. */
#pragma once

#ifdef ARDUINO

#include "../settings/store.h"

class FlashStorage : public cy::Storage {
 public:
  /* Mounts the file system, formatting it on first use. */
  bool begin();
  int read(const char *path, uint8_t *buf, int cap) override;
  bool write(const char *path, const uint8_t *data, int len) override;
  void remove(const char *path) override;
};

/* Copies the v1 settings area. Never writes to the EEPROM sector. */
void readLegacyEeprom(uint8_t *out, int len);

#endif
