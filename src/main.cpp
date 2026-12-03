/*
 * CYCLONE GAME v3 - ESP8266 LED arcade with a web control panel
 *
 * Hardware (unchanged from v1):
 *   24 x WS2812B game ring   D4 / GPIO2
 *    6 x WS2812B strip       D5 / GPIO14
 *   momentary push button    D6 / GPIO12 to GND
 *
 * Wi-Fi: "CycloneGame" / "12345678"  ->  http://192.168.4.1
 *
 * This file only wires the hardware to the portable core:
 *   game/      engine and the 14 modes     settings/  profiles, presets, storage
 *   effects/   LED effects                 web/       API, captive portal, server
 *   powerups/  abilities/                  hw/        LEDs and flash
 */
#include <Arduino.h>

#include "game/button.h"
#include "game/game_engine.h"
#include "hw/flash_storage.h"
#include "hw/led_driver.h"
#include "settings/migration.h"
#include "web/web_server.h"

namespace {

constexpr uint8_t BUTTON_PIN = 12;  // D6 / GPIO12
constexpr uint32_t RECOVERY_HOLD_MS = 5000;

FlashStorage flash;
cy::Store store;
cy::Engine engine;
cy::Button button;
LedDriver leds;
WebPortal web;

/* The interrupt only notes that the contact closed, so a tap that happens while
   the loop is busy serving a page is not lost. */
volatile bool edgeSeen = false;
volatile uint32_t edgeAt = 0;

IRAM_ATTR void onButtonEdge() {
  if (!edgeSeen) {
    edgeAt = millis();
    edgeSeen = true;
  }
}

/* Holding the button through power-up for 5 s restores the default Wi-Fi
   password. This runs once, before the game starts. */
void wifiRecovery() {
  if (digitalRead(BUTTON_PIN) != LOW) return;
  const uint32_t from = millis();
  cy::Frame frame;
  cy::memZero(&frame, sizeof(frame));
  while (digitalRead(BUTTON_PIN) == LOW) {
    const uint32_t held = millis() - from;
    cy::Engine::stripBar(frame, held, RECOVERY_HOLD_MS, cy::rgb(255, 160, 0));
    leds.show(frame, 55, 55, millis(), false);
    if (held >= RECOVERY_HOLD_MS) {
      store.resetWifiPassword();
      Serial.println(F("Wi-Fi password restored to the default"));
      cy::Engine::stripFill(frame, cy::rgb(0, 255, 0));
      delay(5);
      leds.show(frame, 55, 55, millis(), true);
      delay(1000);
      return;
    }
    delay(10);
  }
}

void showLeds() {
  static int lastCursor = -1;
  static uint8_t lastPhase = 255;
  static bool urgent = false;
  if (engine.cursor != lastCursor || engine.phase != lastPhase) urgent = true;
  lastCursor = engine.cursor;
  lastPhase = engine.phase;
  if (leds.show(engine.frame(), engine.cfg(cy::P_BR_RING), engine.cfg(cy::P_BR_STRIP), millis(),
                urgent))
    urgent = false;
}

void logEvents() {
  static uint32_t seen = 0;
  if (engine.eventSeq < seen) seen = 0;
  while (seen < engine.eventSeq) {
    if (engine.eventSeq - seen > cy::EVENT_LOG) seen = engine.eventSeq - cy::EVENT_LOG;
    const cy::GameEvent &e = engine.events[seen % cy::EVENT_LOG];
    seen++;
    Serial.printf_P(PSTR("%s: %s (level %u, player %u)\n"), cy::modeKey(engine.mode),
                    cy::eventKey(e.id), engine.level, e.player + 1);
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  Serial.println(F("\nCyclone Game v" CY_VERSION));

  leds.begin();
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  if (!flash.begin()) Serial.println(F("storage unavailable: using defaults"));
  {
    /* Only needed while the store starts, so it is not kept in RAM. */
    uint8_t *legacy = new uint8_t[cy::LEGACY_EEPROM_SIZE];
    readLegacyEeprom(legacy, cy::LEGACY_EEPROM_SIZE);
    store.begin(flash, legacy);
    delete[] legacy;
  }
  wifiRecovery();

  engine.begin(store, ESP.random(), millis());
  web.begin(engine, store);
  attachInterrupt(digitalPinToInterrupt(BUTTON_PIN), onButtonEdge, FALLING);
}

void loop() {
  /* Input first: the press is judged against the LEDs the player is seeing. */
  const uint32_t now = millis();
  noInterrupts();
  const bool latched = edgeSeen;
  const uint32_t latchedAt = edgeAt;
  edgeSeen = false;
  interrupts();
  uint32_t pressedAt;
  if (button.update(now, digitalRead(BUTTON_PIN) == LOW, latched, latchedAt, pressedAt))
    engine.press(now, pressedAt, -1);

  engine.update(millis());
  showLeds();

  web.loop(millis());
  store.tick(millis(), engine.active);
  logEvents();
}
