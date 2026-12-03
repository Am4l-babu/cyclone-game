#ifdef ARDUINO

#include "web_server.h"

#include "../ui/web_ui.h"
#include "captive.h"

namespace {

const char AP_SSID[] = "CycloneGame";
const char AP_IP_TEXT[] = "192.168.4.1";
const IPAddress AP_IP(192, 168, 4, 1);
constexpr size_t MAX_BODY = 12 * 1024;

/* Streams an API reply with chunked transfer encoding. */
class ChunkedReply : public cy::ApiReply {
 public:
  explicit ChunkedReply(ESP8266WebServer &server) : server_(server) {}
  void begin(int status, const char *contentType) override {
    server_.sendHeader(F("Cache-Control"), F("no-store"));
    if (!server_.chunkedResponseModeStart(status, contentType)) {  // HTTP/1.0
      server_.setContentLength(CONTENT_LENGTH_UNKNOWN);
      server_.send(status, contentType, "");
    }
  }
  void write(const char *data, int len) override {
    if (len > 0) server_.sendContent(data, len);  // an empty chunk would end the reply
  }
  void finish() { server_.chunkedResponseFinalize(); }

 private:
  ESP8266WebServer &server_;
};

}  // namespace

void WebPortal::begin(cy::Engine &engine, cy::Store &store) {
  store_ = &store;
  api_.begin(engine, store, *this);

  WiFi.persistent(false);  // the password lives in LittleFS
  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(AP_IP, AP_IP, IPAddress(255, 255, 255, 0));
  WiFi.softAP(AP_SSID, store.wifiPassword());

  /* Every name resolves to this device; that is what triggers the portal. */
  dns_.setErrorReplyCode(DNSReplyCode::NoError);
  dns_.setTTL(0);
  dns_.start(53, "*", AP_IP);

  server_.onNotFound([this]() { handle(); });  // all routing happens in handle()
  server_.begin();
}

void WebPortal::loop(uint32_t now) {
  dns_.processNextRequest();
  server_.handleClient();
  if (rebootPending_ && now - rebootAskedAt_ >= 500) {  // let the reply leave first
    store_->flush();
    ESP.restart();
  }
}

void WebPortal::handle() {
  const String &path = server_.uri();
  switch (cy::portalRoute(server_.hostHeader().c_str(), path.c_str(), AP_IP_TEXT)) {
    case cy::PORTAL_UI:
      server_.sendHeader(F("Content-Encoding"), F("gzip"));
      server_.sendHeader(F("Cache-Control"), F("no-store"));
      server_.send_P(200, PSTR("text/html; charset=utf-8"),
                     reinterpret_cast<PGM_P>(WEB_UI_GZ), WEB_UI_GZ_LEN);
      break;
    case cy::PORTAL_API:
      handleApi(path);
      break;
    case cy::PORTAL_REDIRECT:
      server_.sendHeader(F("Location"), F("http://192.168.4.1/"));
      server_.sendHeader(F("Cache-Control"), F("no-store"));
      server_.send(302, F("text/html"),
                   F("<!doctype html><a href=\"http://192.168.4.1/\">Open the Cyclone control "
                     "panel</a>"));
      break;
    default:
      server_.send(404, F("text/plain"), F("Not found"));
      break;
  }
}

void WebPortal::handleApi(const String &path) {
  request_.post = server_.method() == HTTP_POST;
  request_.path = path.c_str();
  request_.argCount = 0;
  request_.body = nullptr;
  request_.bodyLen = 0;
  for (int i = 0; i < server_.args(); i++) {
    /* The core exposes a non-form request body as the argument "plain". */
    if (server_.argName(i) == F("plain")) {
      request_.body = server_.arg(i).c_str();
      request_.bodyLen = server_.arg(i).length();
    } else if (request_.argCount < cy::API_MAX_ARGS) {
      request_.args[request_.argCount].name = server_.argName(i).c_str();
      request_.args[request_.argCount].value = server_.arg(i).c_str();
      request_.argCount++;
    }
  }
  if (static_cast<size_t>(request_.bodyLen) > MAX_BODY) {
    server_.send(413, F("application/json"),
                 F("{\"ok\":false,\"error\":\"request body too large\"}"));
    return;
  }
  ChunkedReply reply(server_);
  api_.handle(request_, reply, millis());
  reply.finish();
}

void WebPortal::describe(cy::JsonWriter &w) {
  w.str("ssid", AP_SSID);
  w.str("ip", WiFi.softAPIP().toString().c_str());
  w.boolean("portal", true);
  w.boolean("simulator", false);
  w.num("clients", WiFi.softAPgetStationNum());
  w.unum("freeHeap", ESP.getFreeHeap());
  w.unum("uptime", millis() / 1000);
}

void WebPortal::requestReboot() {
  rebootPending_ = true;
  rebootAskedAt_ = millis();
}

#endif
