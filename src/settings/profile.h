/*
 * A mode profile: one value per parameter, plus a compact binary form that
 * stores only the values which differ from the defaults, keyed by a hash of the
 * parameter name so files survive firmware updates that add parameters.
 */
#pragma once

#include "params.h"

namespace cy {

struct Profile {
  uint8_t mode = MODE_CLASSIC;
  /* Every value is 0..0xFFFFFF, so three bytes each saves scarce RAM. */
  uint8_t raw[PARAM_COUNT * 3];

  void loadDefaults(uint8_t m);
  int32_t get(uint16_t id) const {
    const uint8_t *p = raw + id * 3;
    return p[0] | (static_cast<int32_t>(p[1]) << 8) | (static_cast<int32_t>(p[2]) << 16);
  }
  /* Rejects ids that do not apply to the mode and values outside the range. */
  bool set(uint16_t id, int32_t value);
  /* set() plus "edited, so the difficulty preset is now Custom". */
  bool edit(uint16_t id, int32_t value);
  bool applyDifficulty(uint8_t preset);
  /* Classic only: which built-in speed table matches the current speeds? */
  void detectClassicPreset();

 private:
  void put(uint16_t id, int32_t value) {
    uint8_t *p = raw + id * 3;
    p[0] = value & 255;
    p[1] = (value >> 8) & 255;
    p[2] = (value >> 16) & 255;
  }
};

constexpr int PAIR_SIZE = 8;
constexpr int PROFILE_FILE_MAX = 12 + PARAM_COUNT * PAIR_SIZE;

inline void putU16(uint8_t *p, uint16_t v) { p[0] = v & 255; p[1] = v >> 8; }
inline void putU32(uint8_t *p, uint32_t v) {
  for (int i = 0; i < 4; i++) p[i] = (v >> (8 * i)) & 255;
}
inline uint16_t getU16(const uint8_t *p) { return p[0] | (p[1] << 8); }
inline uint32_t getU32(const uint8_t *p) {
  uint32_t v = 0;
  for (int i = 0; i < 4; i++) v |= static_cast<uint32_t>(p[i]) << (8 * i);
  return v;
}

int profileEncode(const Profile &p, uint8_t *out, int cap);
/* Loads defaults for `mode`, then applies the file. False if the file is bad. */
bool profileDecode(Profile &p, uint8_t mode, const uint8_t *in, int len);

/* Writes [hash, value] pairs for every parameter of the mode matching `filter`. */
int encodePairs(const Profile &p, uint8_t *out, int cap, bool onlyChanged, bool speedsOnly);
/* Applies pairs to a profile; unknown or invalid entries are skipped. */
void applyPairs(Profile &p, const uint8_t *pairs, int count);

}  // namespace cy
