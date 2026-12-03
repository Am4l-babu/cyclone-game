#include "profile.h"

namespace cy {

void Profile::loadDefaults(uint8_t m) {
  mode = m < MODE_COUNT ? m : MODE_CLASSIC;
  for (uint16_t i = 0; i < PARAM_COUNT; i++) put(i, paramDefault(mode, i));
}

bool Profile::set(uint16_t id, int32_t value) {
  if (id >= PARAM_COUNT) return false;
  ParamInfo info;
  paramInfo(id, info);
  if (!(info.modes & (1u << mode))) return false;
  if (value < info.min || value > info.max) return false;
  if (id == P_PRESET && !presetInMode(mode, value)) return false;
  put(id, value);
  return true;
}

bool Profile::edit(uint16_t id, int32_t value) {
  if (id >= PARAM_COUNT) return false;
  const bool changed = get(id) != value;
  if (!set(id, value)) return false;
  if (changed && isDifficultyParam(id)) put(P_PRESET, PR_CUSTOM);
  return true;
}

bool Profile::applyDifficulty(uint8_t preset) {
  if (!presetInMode(mode, preset)) return false;
  if (preset != PR_CUSTOM) {
    for (uint16_t i = 0; i < P_STATIC_COUNT; i++) {
      if (isDifficultyParam(i) && paramInMode(mode, i)) put(i, presetValue(mode, preset, i));
    }
  }
  put(P_PRESET, preset);
  return true;
}

void Profile::detectClassicPreset() {
  if (mode != MODE_CLASSIC) return;
  /* v1's own presets first so they win over any later table with equal values. */
  static const uint8_t ORDER[] = {PR_INSANE, PR_EASY, PR_MEDIUM, PR_HARD,
                                  PR_BEGINNER, PR_CASUAL, PR_ARCADE, PR_SPEED};
  for (uint8_t p : ORDER) {
    uint8_t s[6];
    classicPresetSpeeds(p, s);
    bool same = true;
    for (int i = 0; i < 6; i++) same = same && get(P_L1 + i) == s[i];
    if (same) {
      put(P_PRESET, p);
      return;
    }
  }
  put(P_PRESET, PR_CUSTOM);
}

int encodePairs(const Profile &p, uint8_t *out, int cap, bool onlyChanged, bool speedsOnly) {
  int count = 0;
  ParamInfo info;
  for (uint16_t i = 0; i < PARAM_COUNT; i++) {
    if (speedsOnly && !(i >= P_L1 && i <= P_L6)) continue;
    paramInfo(i, info);
    if (!(info.modes & (1u << p.mode))) continue;
    if (onlyChanged && p.get(i) == paramDefault(p.mode, i)) continue;
    if ((count + 1) * PAIR_SIZE > cap) break;
    putU32(out + count * PAIR_SIZE, fnv1a(info.key));
    putU32(out + count * PAIR_SIZE + 4, static_cast<uint32_t>(p.get(i)));
    count++;
  }
  return count;
}

void applyPairs(Profile &p, const uint8_t *pairs, int count) {
  ParamInfo info;
  for (uint16_t i = 0; i < PARAM_COUNT; i++) {
    paramInfo(i, info);
    const uint32_t h = fnv1a(info.key);
    for (int k = 0; k < count; k++) {
      if (getU32(pairs + k * PAIR_SIZE) == h) {
        p.set(i, static_cast<int32_t>(getU32(pairs + k * PAIR_SIZE + 4)));
        break;
      }
    }
  }
}

/* "CYPF" | version | mode | count(u16) | pairs | crc32 */
int profileEncode(const Profile &p, uint8_t *out, int cap) {
  if (cap < 12) return 0;
  memCopy(out, "CYPF", 4);
  out[4] = 1;
  out[5] = p.mode;
  const int count = encodePairs(p, out + 8, cap - 12, true, false);
  putU16(out + 6, count);
  const int body = 8 + count * PAIR_SIZE;
  putU32(out + body, crc32(out, body));
  return body + 4;
}

bool profileDecode(Profile &p, uint8_t mode, const uint8_t *in, int len) {
  p.loadDefaults(mode);
  if (len < 12 || in[0] != 'C' || in[1] != 'Y' || in[2] != 'P' || in[3] != 'F') return false;
  if (in[4] != 1 || in[5] != mode) return false;
  const int count = getU16(in + 6);
  const int body = 8 + count * PAIR_SIZE;
  if (body + 4 != len || getU32(in + body) != crc32(in, body)) return false;
  applyPairs(p, in + 8, count);
  return true;
}

}  // namespace cy
