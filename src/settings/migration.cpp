#include "migration.h"

namespace cy {
namespace {

bool allBytes(const uint8_t *p, int n, uint8_t value) {
  for (int i = 0; i < n; i++) {
    if (p[i] != value) return false;
  }
  return true;
}

int32_t colorAt(const uint8_t *p) { return (int32_t(p[0]) << 16) | (p[1] << 8) | p[2]; }

}  // namespace

bool migrateLegacy(const uint8_t *ee, Store &store) {
  if (!ee) return false;
  bool imported = false;
  Profile &classic = store.profile(MODE_CLASSIC);

  /* Settings block. A blank block (erased flash) means v1 never saved here. */
  const bool blank = allBytes(ee, 17, 0xFF) || allBytes(ee, 17, 0x00);
  if (!blank) {
    for (int i = 0; i < 6; i++) {
      /* v1 rejected values below 10 on load even though its own default final
         speed is 7. The shared lower limit is now 5. */
      if (ee[i] >= 5 && ee[i] <= 250) classic.set(P_L1 + i, ee[i]);
    }
    const int32_t run = colorAt(ee + 11), target = colorAt(ee + 14);
    /* Both colours identical white (never written) or black (invisible) cannot
       have been a playable choice, so the defaults are kept. */
    const bool unusable = run == target && (run == 0xFFFFFF || run == 0);
    /* v1 committed the whole block on any change, leaving untouched bytes at
       0xFF. A 255 brightness beside never-saved colours was never chosen. */
    if (ee[10] >= 5 && !(ee[10] == 0xFF && unusable)) {
      classic.set(P_BR_RING, ee[10]);
      classic.set(P_BR_STRIP, ee[10]);
    }
    if (!unusable) {
      classic.set(P_C_CURSOR, run);
      classic.set(P_C_TARGET, target);
    }
    classic.detectClassicPreset();
    imported = true;
  }
  store.markDirty(MODE_CLASSIC, 0);

  for (int slot = 0; slot < LEGACY_SLOTS; slot++) {
    const uint8_t *rec = ee + 20 + slot * 36;
    if (rec[0] != 1) continue;  // v1 always wrote exactly 1
    if (store.presetBySlot(slot) >= 0) continue;

    char raw[21];
    int n = 0;
    while (n < 19 && rec[1 + n] >= 0x20 && rec[1 + n] != 0xFF) {
      raw[n] = static_cast<char>(rec[1 + n]);
      n++;
    }
    raw[n] = 0;
    char name[PRESET_NAME_LEN];
    if (!cleanName(raw, name, sizeof(name))) {
      strCopy(name, "Preset ", sizeof(name));
      strAppendUint(name, slot + 1, sizeof(name));
    }

    uint8_t pairs[6 * PAIR_SIZE];
    ParamInfo info;
    for (int i = 0; i < 6; i++) {
      paramInfo(P_L1 + i, info);
      putU32(pairs + i * PAIR_SIZE, fnv1a(info.key));
      putU32(pairs + i * PAIR_SIZE + 4, clampOf<int32_t>(rec[21 + i], info.min, info.max));
    }
    if (store.presetCreateRaw(name, MODE_CLASSIC, true, slot, pairs, 6) >= 0) imported = true;
  }

  store.flush();
  return imported;
}

}  // namespace cy
