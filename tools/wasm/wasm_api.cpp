/*
 * WebAssembly entry points. Used by docs/simulator.html, the control panel dev
 * server and the host tests. The game, settings and API code behind these calls
 * is exactly what runs on the ESP8266.
 */
#include "game/button.h"
#include "settings/migration.h"
#include "web/api.h"
#include "web/captive.h"

#define CY_EXPORT(name) extern "C" __attribute__((export_name(#name)))
#define CY_IMPORT(name) __attribute__((import_module("env"), import_name(#name)))

extern "C" {
void __wasm_call_ctors();
CY_IMPORT(fs_read) int host_fs_read(const char *path, int pathLen, uint8_t *buf, int cap);
CY_IMPORT(fs_write) int host_fs_write(const char *path, int pathLen, const uint8_t *buf, int len);
CY_IMPORT(fs_remove) void host_fs_remove(const char *path, int pathLen);

/* The compiler may emit these even in a freestanding build. */
void *memcpy(void *d, const void *s, size_t n) {
  volatile uint8_t *a = static_cast<uint8_t *>(d);
  const uint8_t *b = static_cast<const uint8_t *>(s);
  while (n--) *a++ = *b++;
  return d;
}
void *memset(void *d, int v, size_t n) {
  volatile uint8_t *a = static_cast<uint8_t *>(d);
  while (n--) *a++ = static_cast<uint8_t>(v);
  return d;
}
void *memmove(void *d, const void *s, size_t n) {
  volatile uint8_t *a = static_cast<uint8_t *>(d);
  const uint8_t *b = static_cast<const uint8_t *>(s);
  if (a < b) {
    while (n--) *a++ = *b++;
  } else {
    while (n--) a[n] = b[n];
  }
  return d;
}
void __cxa_pure_virtual() { __builtin_trap(); }
}

namespace {

using namespace cy;

class HostStorage : public Storage {
 public:
  int read(const char *path, uint8_t *buf, int cap) override {
    return host_fs_read(path, strLen(path), buf, cap);
  }
  bool write(const char *path, const uint8_t *data, int len) override {
    return host_fs_write(path, strLen(path), data, len) != 0;
  }
  void remove(const char *path) override { host_fs_remove(path, strLen(path)); }
};

constexpr int IN_CAP = 64 * 1024;
constexpr int OUT_CAP = 160 * 1024;
char inBuf[IN_CAP];
char outBuf[OUT_CAP];
int outLen = 0;
int outStatus = 0;
bool rebootAsked = false;

class BufferReply : public ApiReply {
 public:
  void begin(int status, const char *) override {
    outStatus = status;
    outLen = 0;
  }
  void write(const char *data, int len) override {
    if (len > OUT_CAP - outLen) len = OUT_CAP - outLen;
    memCopy(outBuf + outLen, data, len);
    outLen += len;
  }
};

/* The dev server asks to look like real hardware so the whole panel shows. */
bool pretendDevice = false;

class SimHooks : public SystemHooks {
 public:
  void describe(JsonWriter &w) override {
    w.str("ssid", "CycloneGame");
    w.str("ip", "192.168.4.1");
    w.boolean("portal", pretendDevice);
    w.boolean("simulator", !pretendDevice);
  }
  void requestReboot() override { rebootAsked = true; }
};

HostStorage storage;
Store store;
Engine engine;
Api api;
SimHooks hooks;
BufferReply reply;
ApiRequest request;
Button button;
uint8_t legacyImage[LEGACY_EEPROM_SIZE];

/* application/x-www-form-urlencoded, decoded in place. */
void parseQuery(char *q, ApiRequest &req) {
  req.argCount = 0;
  while (*q && req.argCount < API_MAX_ARGS) {
    char *name = q, *out = q, *value = nullptr;
    while (*q && *q != '&') {
      char c = *q++;
      if (c == '=' && !value) {
        *out++ = 0;
        value = out;
        continue;
      }
      if (c == '+') {
        c = ' ';
      } else if (c == '%' && hexDigit(q[0]) >= 0 && hexDigit(q[1]) >= 0) {
        c = static_cast<char>((hexDigit(q[0]) << 4) | hexDigit(q[1]));
        q += 2;
      }
      *out++ = c;
    }
    const bool more = *q == '&';
    if (more) q++;
    *out = 0;
    req.args[req.argCount].name = name;
    req.args[req.argCount].value = value ? value : out;
    req.argCount++;
    if (!more) break;
  }
}

}  // namespace

CY_EXPORT(cy_legacy) uint8_t *cy_legacy() { return legacyImage; }
CY_EXPORT(cy_in) char *cy_in() { return inBuf; }
CY_EXPORT(cy_in_cap) int cy_in_cap() { return IN_CAP; }
CY_EXPORT(cy_out) const char *cy_out() { return outBuf; }
CY_EXPORT(cy_out_len) int cy_out_len() { return outLen; }

/* (Re)starts the "device": loads storage and enters attract mode. */
CY_EXPORT(cy_boot) void cy_boot(uint32_t seed, uint32_t now, int hasLegacy) {
  store = Store();
  store.begin(storage, hasLegacy ? legacyImage : nullptr);
  engine = Engine();
  engine.begin(store, seed, now);
  api.begin(engine, store, hooks);
  button = Button();
  rebootAsked = false;
}
CY_EXPORT(cy_init) void cy_init() { __wasm_call_ctors(); }

CY_EXPORT(cy_update) void cy_update(uint32_t now) {
  engine.update(now);
  store.tick(now, engine.active);
}
CY_EXPORT(cy_press) int cy_press(uint32_t now, uint32_t pressedAt, int source) {
  return engine.press(now, pressedAt, source);
}
/* The debouncer used on the device; returns 1 when a press is registered. */
CY_EXPORT(cy_button)
int cy_button(uint32_t now, int down, int latched, uint32_t latchedAt) {
  uint32_t at = 0;
  if (!button.update(now, down, latched, latchedAt, at)) return 0;
  engine.press(now, at, -1);
  return 1;
}

/* cy_in() holds: path '\0' query '\0' body */
CY_EXPORT(cy_request)
int cy_request(int post, uint32_t now, int pathLen, int queryLen, int bodyLen) {
  if (pathLen < 0 || queryLen < 0 || bodyLen < 0 || pathLen + queryLen + bodyLen + 3 > IN_CAP)
    return 413;
  char *path = inBuf;
  char *query = path + pathLen + 1;
  char *body = query + queryLen + 1;
  path[pathLen] = 0;
  query[queryLen] = 0;
  request.post = post != 0;
  request.path = path;
  request.body = body;
  request.bodyLen = bodyLen;
  parseQuery(query, request);
  outStatus = 0;
  outLen = 0;
  api.handle(request, reply, now);
  return outStatus;
}

/* cy_in() holds: host '\0' path '\0' */
CY_EXPORT(cy_portal) int cy_portal(int hostLen) {
  inBuf[IN_CAP - 1] = 0;
  return portalRoute(inBuf, inBuf + hostLen + 1, "192.168.4.1");
}

/* Frame as 30 RGB triplets: 24 ring then 6 strip. */
CY_EXPORT(cy_frame) const uint8_t *cy_frame() {
  return reinterpret_cast<const uint8_t *>(&engine.frame());
}
CY_EXPORT(cy_flush) void cy_flush() { store.flush(); }
CY_EXPORT(cy_pretend_device) void cy_pretend_device(int on) { pretendDevice = on != 0; }
CY_EXPORT(cy_reboot_requested) int cy_reboot_requested() { return rebootAsked; }

/* Read-only look at engine state, for the renderer and the tests. */
CY_EXPORT(cy_peek) int cy_peek(int what, int i) {
  const int t = clampOf(i, 0, MAX_TARGETS - 1);
  const int p = clampOf(i, 0, MAX_PLAYERS - 1);
  switch (what) {
    case 0: return engine.cursor;
    case 1: return engine.dir;
    case 2: return engine.phase;
    case 3: return engine.clock;
    case 4: return engine.level;
    case 5: return engine.targets[t].active;
    case 6: return engine.targets[t].start;
    case 7: return engine.targets[t].width;
    case 8: return engine.current;
    case 9: return engine.pickup.active ? engine.pickup.type : -1;
    case 10: return engine.pickup.pos;
    case 11: return engine.pickup.width;
    case 12: return engine.cfg(P_BR_RING);
    case 13: return engine.cfg(P_BR_STRIP);
    case 14: return engine.active;
    case 15: return engine.players[p].score;
    case 16: return engine.players[p].lives;
    case 17: return engine.players[p].alive;
    case 18: return engine.eventSeq;
    case 19: return engine.lastResult;
    case 20: return engine.periodNow();
    case 21: return engine.targets[t].owner;
    case 22: return gameMode(engine.mode).timeLeft(engine);
    case 23: return engine.lastStep;
    case 24: return engine.lastWinner;
    case 25: return engine.players[p].charges;
    case 26: return engine.players[p].streak;
    case 27: return engine.mode;
    case 28: return store.pending();
    default: return 0;
  }
}
