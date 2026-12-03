/*
 * The HTTP API, independent of any web server. The firmware feeds it requests
 * from ESP8266WebServer; the browser simulator calls it directly through
 * WebAssembly. Routes are documented in the API section of README.md.
 */
#pragma once

#include "../game/game_engine.h"

namespace cy {

constexpr int API_MAX_ARGS = 64;

struct ApiArg {
  const char *name;
  const char *value;
};

struct ApiRequest {
  bool post = false;
  const char *path = "";
  ApiArg args[API_MAX_ARGS];
  int argCount = 0;
  const char *body = nullptr;
  int bodyLen = 0;

  const char *get(const char *name) const {
    for (int i = 0; i < argCount; i++) {
      if (strEq(args[i].name, name)) return args[i].value;
    }
    return nullptr;
  }
};

/* begin() is called exactly once, before the first write(). */
class ApiReply : public Sink {
 public:
  virtual void begin(int status, const char *contentType) = 0;
};

/* What only the hosting platform knows or can do. */
class SystemHooks {
 public:
  virtual void describe(JsonWriter &w) = 0;  // members of the system object
  virtual void requestReboot() = 0;
};

class Api {
 public:
  void begin(Engine &engine, Store &store, SystemHooks &hooks) {
    engine_ = &engine;
    store_ = &store;
    hooks_ = &hooks;
  }
  void handle(const ApiRequest &req, ApiReply &reply, uint32_t now);

 private:
  void error(ApiReply &reply, int status, const char *message, const char *detail = nullptr);
  void ok(ApiReply &reply);
  bool legacy(const ApiRequest &req, ApiReply &reply);
  int modeArg(const ApiRequest &req);  // current mode when absent, -1 when bad

  void state(const ApiRequest &req, ApiReply &reply);
  void schema(ApiReply &reply);
  void getSettings(ApiReply &reply, int mode);
  void setSettings(const ApiRequest &req, ApiReply &reply);
  void preset(const ApiRequest &req, ApiReply &reply);
  void presetList(ApiReply &reply);
  void presetDetail(const ApiRequest &req, ApiReply &reply);
  void difficulty(const ApiRequest &req, ApiReply &reply);
  void ability(const ApiRequest &req, ApiReply &reply);
  void powerup(const ApiRequest &req, ApiReply &reply);
  void scores(const ApiRequest &req, ApiReply &reply);
  void players(const ApiRequest &req, ApiReply &reply);
  void importRoute(const ApiRequest &req, ApiReply &reply);
  void system(const ApiRequest &req, ApiReply &reply);

  Engine *engine_ = nullptr;
  Store *store_ = nullptr;
  SystemHooks *hooks_ = nullptr;
  uint32_t now_ = 0;
};

}  // namespace cy
