/*
 * Non-blocking game engine shared by the firmware and the simulator.
 *
 * Call press() / update() as often as possible with a millisecond counter and
 * show frame() on the LEDs. Nothing in here waits: every pause and animation is
 * a phase with a start time, compared with rollover-safe unsigned subtraction.
 *
 *   ATTRACT -> (PROMPT) -> COUNTDOWN -> PLAY <-> FREEZE / FX -> ... -> ATTRACT
 *
 * Gameplay timers run on `clock`, which only advances in PLAY, so a pause or an
 * animation can never eat into them and nothing leaks between rounds.
 */
#pragma once

#include "../abilities/abilities.h"
#include "../core/cy_json.h"
#include "../effects/led_effects.h"
#include "../powerups/modifiers.h"
#include "../powerups/powerups.h"
#include "../settings/store.h"

namespace cy {

enum Phase : uint8_t { PH_ATTRACT, PH_COUNTDOWN, PH_PLAY, PH_FREEZE, PH_FX, PH_PROMPT, PH_COUNT };
const char *phaseKey(uint8_t p);

/* What happens when a freeze or transition effect finishes. */
enum Next : uint8_t { NX_PLAY, NX_ROUND, NX_MODE, NX_PROMPT, NX_RECORD, NX_ATTRACT };

enum EventId : uint8_t {
  EV_START, EV_HIT, EV_PERFECT, EV_MISS, EV_LEVEL, EV_WIN, EV_OVER, EV_RECORD, EV_COMBO,
  EV_PUSPAWN, EV_PUGET, EV_ABILITY, EV_LIFE, EV_BOOM, EV_WINNER, EV_PASS, EV_STOP,
  EV_REVERSE, EV_PROMPT, EV_SHIELD, EV_COUNT
};
const char *eventKey(uint8_t e);

enum MissFlags : uint8_t { MISS_NONE = 0, MISS_LIFE = 1, MISS_PENALTY = 2 };

constexpr int MAX_TARGETS = 8;
constexpr int MAX_OVERLAYS = 4;
constexpr int EVENT_LOG = 24;

struct Player {
  int32_t score;
  uint16_t streak, bestStreak, hits, attempts;
  uint32_t accSum;
  uint8_t lives, charges, chargeProgress, roundsWon;
  bool alive;
  uint32_t abilityReady[AB_COUNT];  // game clock when usable again
  Modifiers mods;
};

struct Target {
  bool active;
  uint8_t start, width, owner;
  uint32_t born, life;
};

/* The pressable area of a target right now. */
struct Zone {
  int start, width;
};

struct Overlay {
  bool active;
  uint8_t key, style, origin;  // key: a newer effect of the same event replaces it
  Rgb color;
  uint16_t ms;
  uint32_t start;  // real time
};

struct GameEvent {
  uint32_t seq;
  uint8_t id, player;
};

/* The most recent timed press, for precision feedback. */
struct Shot {
  bool valid, hit, perfect;
  int16_t deltaMs;
  uint8_t accuracy;
  uint32_t at;  // real time
};

class Engine;

class GameMode {
 public:
  virtual void gameStart(Engine &) {}
  virtual void roundStart(Engine &) = 0;
  virtual bool startsWithPrompt(Engine &) { return false; }
  /* Milliseconds per cursor step before slow-motion. */
  virtual uint32_t period(Engine &e);
  virtual void tick(Engine &, uint32_t /*dt*/) {}
  virtual void step(Engine &) {}
  virtual void press(Engine &e, uint8_t player, uint32_t pressClock, bool collected) = 0;
  virtual void resume(Engine &, uint8_t /*code*/) {}
  /* Game elements drawn over the background and effect overlays. */
  virtual void render(Engine &e, Frame &f);
  virtual void strip(Engine &e, Frame &f) = 0;
  /* Countdown relevant to this mode, in ms; -1 when there is none. */
  virtual int32_t timeLeft(Engine &e);
  virtual const char *timerKind(Engine &e);
  virtual bool addTime(Engine &e, uint32_t ms);
  virtual bool allowPickups(Engine &) { return true; }
  /* Extra value stored with the result (Target Rush: sequences). */
  virtual uint32_t recordExtra(Engine &) { return 0; }
  virtual void status(Engine &, JsonWriter &) {}
};
GameMode &gameMode(uint8_t id);

class Engine {
 public:
  /* ---- public control interface ---- */
  void begin(Store &store, uint32_t seed, uint32_t now);
  bool selectMode(uint8_t mode, uint32_t now);
  bool start(uint32_t now);
  void stop(uint32_t now);
  void reset(uint32_t now);
  /* source: -1 for the physical button, 0..7 for a virtual player button.
     pressedAt: when the contact closed (may be slightly before `now`). */
  bool press(uint32_t now, uint32_t pressedAt, int source);
  uint8_t useAbility(uint32_t now, uint8_t ability, int player);
  bool demoPickup(uint32_t now, uint8_t type);
  /* Re-reads the selected mode after the stored configuration was replaced. */
  void reload(uint32_t now);
  void update(uint32_t now);
  const Frame &frame() const { return frame_; }

  /* ---- state read by modes, status and tests ---- */
  Store *store = nullptr;
  uint8_t mode = MODE_CLASSIC;
  Phase phase = PH_ATTRACT;
  bool active = false;  // a game is in progress
  uint32_t now = 0;     // real time of the last call
  uint32_t clock = 0;   // game time

  Player players[MAX_PLAYERS];
  uint8_t playerCount = 1, current = 0;
  bool simultaneous = false;  // browser-assisted match: fixed for the whole game
  uint16_t level = 1, levelHits = 0;
  uint32_t durationBonus = 0;  // ms added to a timed game
  uint16_t durationOverride = 0;

  int cursor = 0, dir = 1;
  uint32_t lastStep = 0, steps = 0;

  Target targets[MAX_TARGETS];
  Pickup pickup;
  uint32_t lastSpawn = 0;
  Shot shot;
  Rng rng;
  bool lifeWasLost = false;
  uint32_t lifeLostAt = 0;  // real time

  uint8_t lastResult = RES_NONE;
  int8_t lastWinner = -1;
  bool newRecord = false;

  GameEvent events[EVENT_LOG];
  uint32_t eventSeq = 0;

  /* ---- helpers for game modes ---- */
  const Profile &profile() const { return store->activeProfile(); }
  int32_t cfg(uint16_t id) const { return store->activeProfile().get(id); }
  bool hasParam(uint16_t id) const { return paramInMode(mode, id); }

  Player &pool(uint8_t p) { return players[mode == MODE_TEAM ? 0 : p]; }
  Modifiers &modsFor(uint8_t p) { return players[mode == MODE_TEAM ? 0 : p].mods; }
  Modifiers &currentMods() { return modsFor(current); }
  bool frozen() const;

  void beginRound();
  void beginCountdown();
  void prompt(uint8_t player);
  void freeze(uint32_t ms, Next next, uint8_t code = 0);
  /* Full-ring effect; the game waits for it but input and web stay live. */
  void playFx(uint8_t event, Next next, uint8_t code = 0, int playerColour = -1);
  void resumePlay();
  /* Short effect drawn underneath the running game. */
  void overlay(uint8_t event, int origin, int player = -1, int32_t autoColour = -1);
  void overlayRaw(uint8_t style, Rgb c, uint16_t ms, int origin, uint8_t slotKey);
  void emit(uint8_t event, uint8_t player = 0);

  /* Records a successful press and returns the points awarded. */
  int32_t hit(uint8_t player, int32_t basePoints, int origin);
  /* Returns false when a shield absorbed it. Ends the game on the last life. */
  bool miss(uint8_t player, uint8_t flags, int origin);
  bool levelProgress();
  void addCharges(uint8_t player, int n);
  bool checkWinScore(uint8_t player);
  void endGame(uint8_t result, int winner = -1, int fxEvent = -1);

  uint32_t rampPeriod(uint32_t n) const;  // speed.start -> speed.min
  static uint32_t ramp(uint32_t start, uint32_t floor, int percent, uint32_t n);
  uint32_t periodNow();
  int effectiveWidth();
  /* A target plus any precision effect its player has running. */
  Zone zoneOf(const Target &t);
  bool onTarget(const Target &t) {
    const Zone z = zoneOf(t);
    return t.active && inZone(cursor, z.start, z.width);
  }
  void drawTarget(Frame &f, const Target &t, Rgb c);
  int widthBonus() { return currentMods().strongest(MK_PRECISION); }
  void resetCursor(int pos);
  void resetDirection();
  /* A free position at least `lead` steps ahead of the cursor. */
  int placeZone(int width, int lead);
  bool zoneFree(int start, int width) const;
  void clearTargets() { memZero(targets, sizeof(targets)); }
  void setTarget(int i, int start, int width, int owner = 0, uint32_t life = 0);

  /* ---- drawing ---- */
  Rgb color(uint16_t id) const { return rgbFrom(cfg(id)); }
  Rgb playerColor(int p) const;
  Rgb styled(Rgb c) const;  // applies the target blink / pulse style
  void drawZone(Frame &f, int start, int width, Rgb c, uint8_t leftDim = 255,
                uint8_t rightDim = 255) const;
  void drawCursor(Frame &f, Rgb c) const;
  static void stripFill(Frame &f, Rgb c);
  static void stripPips(Frame &f, int count, Rgb c);
  static void stripBar(Frame &f, uint32_t value, uint32_t max, Rgb c);
  bool blinkOn(uint32_t halfPeriodMs) const;  // real time, scaled by anim.speed
  Rgb levelColor(int level) const;           // green -> red, as in v1
  /* Strip helpers shared by modes with lives. */
  bool recentLifeLoss() const { return lifeWasLost && now - lifeLostAt < 1200; }
  void stripLives(Frame &f, uint8_t player, Rgb c);

 private:
  void syncClock(uint32_t t);
  void resetGameState();
  void runNext(Next next, uint8_t code);
  int actorFor(int source) const;
  void render();
  void renderOverlays(Rgb ring[RING_LEDS]);
  void renderTimeWarning(Rgb ring[RING_LEDS]);
  void clearOverlays() { memZero(overlays_, sizeof(overlays_)); }
  FxDraw fxFor(uint8_t event, uint32_t t, int playerColour, int32_t autoColour) const;

  Frame frame_;
  uint32_t lastNow_ = 0;
  uint32_t tickedClock_ = 0;  // game time already handed to the mode's tick()
  uint32_t phaseStart_ = 0, phaseDur_ = 0;
  Next next_ = NX_ATTRACT;
  uint8_t nextCode_ = 0;
  uint8_t fxEvent_ = FX_START;
  int fxPlayer_ = -1;
  Overlay overlays_[MAX_OVERLAYS];
  uint8_t rainbowHue_ = 0;
  uint32_t rainbowRem_ = 0;
};

}  // namespace cy
