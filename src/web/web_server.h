/* Wi-Fi access point, captive portal DNS and the HTTP front end (ESP8266). */
#pragma once

#ifdef ARDUINO

#include <DNSServer.h>
#include <ESP8266WebServer.h>
#include <ESP8266WiFi.h>

#include "api.h"

class WebPortal : public cy::SystemHooks {
 public:
  void begin(cy::Engine &engine, cy::Store &store);
  /* Never blocks waiting for a client. */
  void loop(uint32_t now);

  void describe(cy::JsonWriter &w) override;
  void requestReboot() override;

 private:
  void handle();
  void handleApi(const String &path);

  ESP8266WebServer server_{80};
  DNSServer dns_;
  cy::Api api_;
  cy::ApiRequest request_;  // kept off the 4 KB stack
  cy::Store *store_ = nullptr;
  bool rebootPending_ = false;
  uint32_t rebootAskedAt_ = 0;
};

#endif
