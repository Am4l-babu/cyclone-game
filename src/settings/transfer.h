/*
 * JSON export and import of the configuration. Wi-Fi settings and statistics are
 * never part of it.
 *
 * Full document:
 *   {"format":"cyclone-config","version":3,"mode":"classic","players":[...],
 *    "profiles":[{"mode":"endless","values":{"speed.start":90}}],
 *    "presets":[{"name":"Mine","mode":"classic","speedsOnly":true,"values":{}}]}
 * One section may also be imported on its own:
 *   {"type":"profile",...} {"type":"preset",...} {"type":"players","players":[]}
 *   {"type":"mode","mode":"safe"}
 */
#pragma once

#include "../core/cy_json.h"
#include "store.h"

namespace cy {

/* full: every value; otherwise only the ones that differ from the defaults. */
void exportConfig(Store &store, JsonWriter &w, bool full);

/* One configuration value. Colours are written as "#rrggbb". */
void writeValue(JsonWriter &w, const ParamInfo &info, int32_t value);
/* Accepts "12", "true" or "#ff8800" according to the parameter type. */
bool parseValue(const ParamInfo &info, const char *text, int32_t &out);

struct ImportResult {
  char error[96];
  int profiles, presets;
  bool players;
  int selectMode;  // -1 when the document does not choose one
};

/* Checks the whole document first, so nothing is applied if any part is bad. */
bool importConfig(Store &store, const JsonValue &root, bool dryRun, uint32_t now,
                  ImportResult &result);

}  // namespace cy
