#include "game_engine.h"

namespace cy {

const char *phaseKey(uint8_t p) {
  static const char *const KEYS[PH_COUNT] = {"attract", "countdown", "play",
                                             "freeze",  "effect",    "prompt"};
  return KEYS[p < PH_COUNT ? p : 0];
}

const char *eventKey(uint8_t e) {
  static const char *const KEYS[EV_COUNT] = {
      "start",   "hit",    "perfect", "miss",   "level", "win",    "over",
      "record",  "combo",  "puspawn", "puget",  "ability", "life", "boom",
      "winner",  "pass",   "stop",    "reverse", "prompt", "shield"};
  return KEYS[e < EV_COUNT ? e : 0];
}

/* ================================================================== control */

void Engine::begin(Store &s, uint32_t seed, uint32_t t) {
  store = &s;
  rng.seed(seed);
  mode = s.currentMode();
  now = lastNow_ = t;
  eventSeq = 0;
  memZero(events, sizeof(events));
  memZero(&frame_, sizeof(frame_));
  rainbowHue_ = 0;
  rainbowRem_ = 0;
  resetGameState();
  phase = PH_ATTRACT;
  render();
}

void Engine::resetGameState() {
  memZero(players, sizeof(players));
  playerCount = 1;
  current = 0;
  simultaneous = false;
  level = 1;
  levelHits = 0;
  durationBonus = 0;
  durationOverride = 0;
  clock = 0;
  tickedClock_ = 0;
  cursor = 0;
  dir = 1;
  lastStep = 0;
  steps = 0;
  clearTargets();
  memZero(&pickup, sizeof(pickup));
  lastSpawn = 0;
  memZero(&shot, sizeof(shot));
  lifeWasLost = false;
  clearOverlays();
  active = false;
  lastResult = RES_NONE;
  lastWinner = -1;
  newRecord = false;
}

bool Engine::selectMode(uint8_t m, uint32_t t) {
  if (m >= MODE_COUNT) return false;
  if (m == mode) return true;
  stop(t);
  store->selectMode(m);
  mode = m;
  resetGameState();
  render();
  return true;
}

bool Engine::start(uint32_t t) {
  syncClock(t);
  if (active) return false;
  resetGameState();
  active = true;
  const uint8_t lives = hasParam(P_LIVES) ? cfg(P_LIVES) : 0;
  const uint8_t charges = hasParam(P_AB_ENABLE) && cfg(P_AB_ENABLE)
                              ? minOf(cfg(P_AB_START), cfg(P_AB_MAX)) : 0;
  for (Player &p : players) {
    p.alive = true;
    p.lives = lives;
    p.charges = charges;
  }
  resetDirection();
  cursor = dir > 0 ? 0 : RING_LEDS - 1;
  GameMode &m = gameMode(mode);
  m.gameStart(*this);
  emit(EV_START, current);
  if (m.startsWithPrompt(*this)) prompt(current);
  else beginCountdown();
  return true;
}

void Engine::stop(uint32_t t) {
  syncClock(t);
  if (!active && phase == PH_ATTRACT) return;
  if (active) {
    lastResult = RES_STOPPED;
    lastWinner = -1;
  }
  active = false;
  phase = PH_ATTRACT;
  clearOverlays();
  clearTargets();
  pickup.active = false;
  for (Player &p : players) p.mods.clear();
  emit(EV_STOP);
}

void Engine::reset(uint32_t t) {
  stop(t);
  resetGameState();
  render();
}

void Engine::reload(uint32_t t) {
  stop(t);
  mode = store->currentMode();
  resetGameState();
  render();
}

int Engine::actorFor(int source) const {
  if (source >= MAX_PLAYERS) return -1;
  if (simultaneous) {
    if (source < 0) return 0;
    return source < 2 ? source : -1;
  }
  if (mode == MODE_VERSUS || mode == MODE_PASS || mode == MODE_TEAM) {
    /* One shared button: a virtual button only counts on its owner's turn. */
    if (source < 0 || source == current) return current;
    return -1;
  }
  return 0;
}

bool Engine::press(uint32_t t, uint32_t pressedAt, int source) {
  syncClock(t);
  switch (phase) {
    case PH_ATTRACT:
      return start(t);
    case PH_PROMPT:
      if (actorFor(source) < 0) return false;
      beginCountdown();
      return true;
    case PH_PLAY: {
      const int actor = actorFor(source);
      if (actor < 0) return false;
      /* Slightly negative: the simulator reports presses that fall between two
         frames. Anything else out of range is a stale timestamp. */
      int32_t late = static_cast<int32_t>(t - pressedAt);
      if (late > 250 || late < -50) late = 0;
      const uint32_t pressClock =
          late <= static_cast<int32_t>(clock) ? clock - late : 0;
      /* The press is judged first, so a new effect never changes its result. */
      const bool onPickup = pickupUnderCursor(*this);
      gameMode(mode).press(*this, actor, pressClock, onPickup);
      if (onPickup) collectPickup(*this, actor);
      return true;
    }
    default:
      return false;  // countdowns and animations ignore the button, as in v1
  }
}

uint8_t Engine::useAbility(uint32_t t, uint8_t ability, int player) {
  syncClock(t);
  return activateAbility(*this, ability, player);
}

bool Engine::demoPickup(uint32_t t, uint8_t type) {
  syncClock(t);
  return phase == PH_PLAY && type < PU_COUNT && spawnPickup(*this, type);
}

/* ================================================================== timing */

void Engine::syncClock(uint32_t t) {
  uint32_t dt = t - lastNow_;  // rollover safe
  lastNow_ = now = t;
  if (phase == PH_ATTRACT) {
    rainbowRem_ += minOf<uint32_t>(dt, 1000);
    rainbowHue_ += rainbowRem_ / 21;  // v1: one hue step per ~21 ms frame
    rainbowRem_ %= 21;
  }
  if (phase == PH_PLAY) clock += minOf<uint32_t>(dt, 500);
}

void Engine::update(uint32_t t) {
  syncClock(t);
  switch (phase) {
    case PH_COUNTDOWN:
      if (now - phaseStart_ >= phaseDur_) beginRound();
      break;
    case PH_FREEZE:
    case PH_FX:
      if (now - phaseStart_ >= phaseDur_) runNext(next_, nextCode_);
      break;
    case PH_PLAY: {
      for (Player &p : players) p.mods.expire(clock);
      tickPowerups(*this);
      GameMode &m = gameMode(mode);
      const uint32_t dt = clock - tickedClock_;
      tickedClock_ = clock;
      m.tick(*this, dt);
      if (phase != PH_PLAY) break;
      const uint32_t limit =
          durationOverride ? durationOverride : (hasParam(P_DURATION) ? cfg(P_DURATION) : 0);
      if (limit && clock >= limit * 1000 + durationBonus) {
        endGame(RES_TIMEUP);
        break;
      }
      const uint32_t period = periodNow();
      const uint32_t elapsed = clock - lastStep;
      /* v1 stepped when strictly more than the period had passed. */
      if (mode == MODE_CLASSIC ? elapsed > period : elapsed >= period) {
        cursor = wrapRing(cursor + dir);
        lastStep = clock;
        steps++;
        m.step(*this);
      }
      break;
    }
    default:
      break;
  }
  render();
}

/* ================================================================== phases */

void Engine::beginCountdown() {
  const uint32_t ms = cfg(P_COUNTDOWN);
  if (!ms) {
    beginRound();
    return;
  }
  phase = PH_COUNTDOWN;
  phaseStart_ = now;
  phaseDur_ = ms;
}

void Engine::beginRound() {
  if (!active) return;
  phase = PH_PLAY;
  lastStep = clock;
  tickedClock_ = clock;
  clearOverlays();
  gameMode(mode).roundStart(*this);
}

void Engine::prompt(uint8_t player) {
  if (!active) return;
  current = player;
  phase = PH_PROMPT;
  phaseStart_ = now;
  clearOverlays();
  emit(EV_PROMPT, player);
}

void Engine::resumePlay() {
  if (!active) return;
  phase = PH_PLAY;
  lastStep = clock;
}

void Engine::freeze(uint32_t ms, Next next, uint8_t code) {
  if (!active) return;
  if (!ms) {
    /* "No pause, keep playing" must not restart the step timer. */
    if (next != NX_PLAY || phase != PH_PLAY) runNext(next, code);
    return;
  }
  phase = PH_FREEZE;
  phaseStart_ = now;
  phaseDur_ = ms;
  next_ = next;
  nextCode_ = code;
}

void Engine::playFx(uint8_t event, Next next, uint8_t code, int playerColour) {
  const uint8_t style = cfg(fxParam(event, FXF_STYLE));
  const uint32_t ms = cfg(fxParam(event, FXF_MS));
  if (style == FXS_NONE || !ms) {
    runNext(next, code);
    return;
  }
  phase = PH_FX;
  phaseStart_ = now;
  phaseDur_ = ms;
  next_ = next;
  nextCode_ = code;
  fxEvent_ = event;
  fxPlayer_ = playerColour;
  clearOverlays();
}

void Engine::runNext(Next next, uint8_t code) {
  switch (next) {
    case NX_PLAY:
      resumePlay();
      break;
    case NX_ROUND:
      beginRound();
      break;
    case NX_MODE:
      if (active) gameMode(mode).resume(*this, code);
      break;
    case NX_PROMPT:
      prompt(current);
      break;
    case NX_RECORD:
      if (newRecord) {
        emit(EV_RECORD);
        playFx(FX_RECORD, NX_ATTRACT);
      } else {
        runNext(NX_ATTRACT, 0);
      }
      break;
    case NX_ATTRACT:
      phase = PH_ATTRACT;
      clearOverlays();
      clearTargets();
      break;
  }
}

/* ================================================================== scoring */

int32_t Engine::hit(uint8_t player, int32_t basePoints, int origin) {
  Player &actor = players[player];
  Player &owner = pool(player);
  Modifiers &mods = modsFor(player);
  actor.hits++;
  actor.attempts++;
  owner.streak++;
  owner.bestStreak = maxOf(owner.bestStreak, owner.streak);

  const int step = hasParam(P_COMBO_STEP) ? cfg(P_COMBO_STEP) : 0;
  int multiplier = 1;
  if (step) multiplier = minOf<int>(cfg(P_COMBO_MAX), 1 + (owner.streak - 1) / step);
  multiplier *= mods.scoreMultiplier();
  mods.spendScoringHit();
  const int32_t points = basePoints * multiplier;
  owner.score += points;

  if (hasParam(P_AB_ENABLE) && cfg(P_AB_ENABLE) && ++actor.chargeProgress >= cfg(P_AB_EVERY)) {
    actor.chargeProgress = 0;
    addCharges(player, 1);
  }
  overlay(FX_HIT, origin, player);
  emit(EV_HIT, player);
  if (step && owner.streak % step == 0) {
    overlay(FX_COMBO, origin, player);
    emit(EV_COMBO, player);
  }
  return points;
}

bool Engine::miss(uint8_t player, uint8_t flags, int origin) {
  Player &actor = players[player];
  Player &owner = pool(player);
  Modifiers &mods = modsFor(player);
  actor.attempts++;
  if (mods.consume(MK_SHIELD)) {
    overlay(FX_ABILITY, origin, player, cfg(puParam(PU_SHIELD, PUF_COLOR)));
    emit(EV_SHIELD, player);
    return false;
  }
  if (!mods.consume(MK_COMBOSAVE)) owner.streak = 0;
  if ((flags & MISS_PENALTY) && hasParam(P_PENALTY))
    owner.score = maxOf<int32_t>(0, owner.score - cfg(P_PENALTY));
  emit(EV_MISS, player);
  if ((flags & MISS_LIFE) && hasParam(P_LIVES)) {
    if (owner.lives) owner.lives--;
    lifeWasLost = true;
    lifeLostAt = now;
    emit(EV_LIFE, player);
    overlay(FX_MISS, origin, player);
    overlay(FX_LIFE, origin, player);
    if (!owner.lives) endGame(RES_LOSE);
  } else {
    overlay(FX_MISS, origin, player);
  }
  return true;
}

bool Engine::levelProgress() {
  if (++levelHits < cfg(P_LEVEL_HITS)) return false;
  levelHits = 0;
  level++;
  emit(EV_LEVEL, current);
  if (hasParam(P_AB_LEVEL)) addCharges(current, cfg(P_AB_LEVEL));
  return true;
}

void Engine::addCharges(uint8_t player, int n) {
  if (!hasParam(P_AB_ENABLE) || !cfg(P_AB_ENABLE) || n <= 0) return;
  players[player].charges = minOf<int>(players[player].charges + n, cfg(P_AB_MAX));
}

bool Engine::checkWinScore(uint8_t player) {
  if (!active || !hasParam(P_WIN_SCORE)) return false;
  const int32_t target = cfg(P_WIN_SCORE);
  if (!target || pool(player).score < target) return false;
  endGame(RES_WIN);
  return true;
}

void Engine::endGame(uint8_t result, int winner, int fxEvent) {
  if (!active) return;
  active = false;
  lastResult = result;
  lastWinner = winner;

  GameRecord rec;
  memZero(&rec, sizeof(rec));
  rec.mode = mode;
  rec.result = result;
  rec.winner = winner;
  uint32_t accSum = 0;
  for (int i = 0; i < playerCount; i++) {
    rec.hits += players[i].hits;
    rec.attempts += players[i].attempts;
    accSum += players[i].accSum;
    rec.streak = maxOf(rec.streak, players[i].bestStreak);
  }
  if (rec.attempts) {
    rec.accuracy = (mode == MODE_PRECISION || mode == MODE_VERSUS)
                       ? accSum / rec.attempts
                       : rec.hits * 100u / rec.attempts;
  }
  rec.score = players[mode == MODE_PASS && winner >= 0 ? winner : 0].score;
  rec.score2 = mode == MODE_VERSUS ? players[1].score : 0;
  rec.level = level;
  if (mode == MODE_CLASSIC) rec.level = players[0].score;  // levels completed
  if (mode == MODE_ENDLESS) rec.level = level - 1;
  rec.timeMs = clock;
  rec.extra = gameMode(mode).recordExtra(*this);
  if (winner >= 0 && winner < MAX_PLAYERS) rec.name = store->playerName(winner);
  newRecord = recordGame(store->stats, rec);
  store->saveStats();

  uint8_t fx = FX_OVER, ev = EV_OVER;
  if (result == RES_PLAYER || result == RES_DRAW) {
    fx = FX_WINNER;
    ev = EV_WINNER;
  } else if (result == RES_WIN) {
    fx = FX_WIN;
    ev = EV_WIN;
  }
  if (fxEvent >= 0) fx = fxEvent;
  if (fx == FX_BOOM) ev = EV_BOOM;
  emit(ev, winner >= 0 ? winner : current);
  pickup.active = false;
  playFx(fx, NX_RECORD, 0, result == RES_DRAW ? -2 : winner);
}

/* ================================================================== helpers */

bool Engine::frozen() const {
  const int owner = mode == MODE_TEAM ? 0 : current;
  return players[owner].mods.has(MK_FREEZE);
}

uint32_t Engine::ramp(uint32_t start, uint32_t floor, int percent, uint32_t n) {
  floor = minOf(floor, start);
  uint32_t v = start << 8;
  for (uint32_t i = 0; i < n && i < 300 && v > (floor << 8); i++) v = v * (100 - percent) / 100;
  return maxOf(v >> 8, floor);
}

uint32_t Engine::rampPeriod(uint32_t n) const {
  return ramp(cfg(P_SPEED_START), cfg(P_SPEED_MIN), cfg(P_SPEED_RAMP), n);
}

uint32_t Engine::periodNow() {
  uint32_t base = gameMode(mode).period(*this);
  int slow = currentMods().strongest(MK_SLOW);
  if (simultaneous)
    slow = maxOf(players[0].mods.strongest(MK_SLOW), players[1].mods.strongest(MK_SLOW));
  base = base * (100 + slow) / 100;
  return clampOf<uint32_t>(base, 5, 2000);
}

int Engine::effectiveWidth() {
  int w = cfg(P_WIDTH);
  if (hasParam(P_WIDTH_EVERY) && cfg(P_WIDTH_EVERY)) {
    const int smallest = minOf<int>(cfg(P_WIDTH_MIN), w);
    w = maxOf(w - (level - 1) / static_cast<int>(cfg(P_WIDTH_EVERY)), smallest);
  }
  return clampOf(w, 1, 12);
}

Zone Engine::zoneOf(const Target &t) {
  const int bonus = modsFor(t.owner < playerCount && simultaneous ? t.owner : current)
                        .strongest(MK_PRECISION);
  const int width = minOf(t.width + bonus, maxOf<int>(t.width, 12));
  return Zone{wrapRing(t.start - (width - t.width) / 2), width};
}

void Engine::drawTarget(Frame &f, const Target &t, Rgb c) {
  const Zone z = zoneOf(t);
  drawZone(f, z.start, z.width, c, 150, 150);
}

void Engine::resetCursor(int pos) {
  cursor = wrapRing(pos);
  lastStep = clock;
  steps = 0;
}

void Engine::resetDirection() {
  const int d = hasParam(P_DIR) ? cfg(P_DIR) : 0;
  dir = d == 1 ? -1 : (d == 2 && rng.chance(50) ? -1 : 1);
}

bool Engine::zoneFree(int start, int width) const {
  for (int j = -1; j <= width; j++) {
    const int p = wrapRing(start + j);
    for (const Target &t : targets) {
      if (t.active && inZone(p, t.start, t.width)) return false;
    }
    if (pickup.active && inZone(p, pickup.pos, pickup.width)) return false;
  }
  return true;
}

int Engine::placeZone(int width, int lead) {
  for (int tries = 0; tries < 60; tries++) {
    const int s = rng.below(RING_LEDS);
    const int ahead = dir > 0 ? wrapRing(s - cursor) : wrapRing(cursor - (s + width - 1));
    if (ahead < lead || ahead > RING_LEDS - width - 1) continue;
    if (zoneFree(s, width)) return s;
  }
  for (int k = lead; k < RING_LEDS; k++) {
    const int s = dir > 0 ? wrapRing(cursor + k) : wrapRing(cursor - k - width + 1);
    if (zoneFree(s, width)) return s;
  }
  return wrapRing(cursor + dir * lead);
}

void Engine::setTarget(int i, int start, int width, int owner, uint32_t life) {
  Target &t = targets[i];
  t.active = true;
  t.start = wrapRing(start);
  t.width = width;
  t.owner = owner;
  t.born = clock;
  t.life = life;
}

void Engine::emit(uint8_t event, uint8_t player) {
  GameEvent &e = events[eventSeq % EVENT_LOG];
  e.seq = ++eventSeq;
  e.id = event;
  e.player = player;
}

/* ================================================================== drawing */

Rgb Engine::playerColor(int p) const { return color(P_C_P1 + clampOf(p, 0, MAX_PLAYERS - 1)); }

bool Engine::blinkOn(uint32_t halfPeriodMs) const {
  const uint64_t t = static_cast<uint64_t>(now) * cfg(P_ANIM_SPEED) / 100;
  return (t / halfPeriodMs) % 2 == 0;
}

Rgb Engine::styled(Rgb c) const {
  const int style = hasParam(P_TARGET_STYLE) ? cfg(P_TARGET_STYLE) : 0;
  if (style == 1) return blinkOn(180) ? c : dim(c, 30);
  if (style == 2) {
    const uint32_t t = static_cast<uint32_t>(static_cast<uint64_t>(now) * cfg(P_ANIM_SPEED) / 100);
    const uint32_t x = (t % 800) * 390 / 800;
    return dim(c, 60 + (x <= 195 ? x : 390 - x));
  }
  return c;
}

void Engine::drawZone(Frame &f, int start, int width, Rgb c, uint8_t leftDim,
                      uint8_t rightDim) const {
  for (int k = 0; k < width; k++) {
    Rgb p = c;
    if (width >= 3 && k == 0) p = dim(c, leftDim);
    else if (width >= 3 && k == width - 1) p = dim(c, rightDim);
    f.ring[wrapRing(start + k)] = p;
  }
}

void Engine::drawCursor(Frame &f, Rgb c) const {
  const int trail = cfg(P_TRAIL);
  for (int k = trail; k >= 1; k--) {
    if (static_cast<uint32_t>(k) > steps) continue;
    const int pos = wrapRing(cursor - dir * k);
    f.ring[pos] = brighten(f.ring[pos], dim(c, (trail - k + 1) * 180 / (trail + 1)));
  }
  f.ring[cursor] = c;
}

void Engine::stripFill(Frame &f, Rgb c) {
  for (Rgb &s : f.strip) s = c;
}
void Engine::stripPips(Frame &f, int count, Rgb c) {
  for (int i = 0; i < STRIP_LEDS; i++) f.strip[i] = i < count ? c : Rgb{0, 0, 0};
}
void Engine::stripBar(Frame &f, uint32_t value, uint32_t max, Rgb c) {
  const int lit =
      max ? static_cast<int>((static_cast<uint64_t>(value) * STRIP_LEDS + max - 1) / max) : 0;
  stripPips(f, minOf(lit, STRIP_LEDS), c);
}

void Engine::stripLives(Frame &f, uint8_t player, Rgb c) {
  const int lives = pool(player).lives;
  if (recentLifeLoss()) c = Rgb{255, 0, 0};
  stripPips(f, minOf(lives, STRIP_LEDS), c);
}

Rgb Engine::levelColor(int lv) const {
  const int hue = (clampOf(lv, 1, 6) - 1) * -96 / 5 + 96;
  return hsvRainbow(hue, 255, 255);
}

FxDraw Engine::fxFor(uint8_t event, uint32_t t, int playerColour, int32_t autoColour) const {
  FxDraw fx;
  fx.style = cfg(fxParam(event, FXF_STYLE));
  fx.t = t;
  fx.duration = cfg(fxParam(event, FXF_MS));
  fx.speed = cfg(P_ANIM_SPEED);
  fx.intensity = cfg(P_ANIM_INTENSITY);
  fx.origin = cursor;
  fx.color = color(fxParam(event, FXF_COLOR));
  switch (cfg(fxParam(event, FXF_SRC))) {
    case SRC_CURSOR: fx.color = color(P_C_CURSOR); break;
    case SRC_TARGET:
      /* In a match every player has a target in their own colour. */
      if (mode == MODE_VERSUS) fx.color = playerColor(playerColour >= 0 ? playerColour : current);
      else fx.color = color(P_C_TARGET);
      break;
    case SRC_PLAYER:
      if (playerColour == -2) fx.color = Rgb{255, 255, 255};
      else fx.color = playerColor(playerColour >= 0 ? playerColour : current);
      break;
    case SRC_AUTO:
      if (autoColour >= 0) fx.color = rgbFrom(autoColour);
      break;
    default: break;
  }
  return fx;
}

void Engine::overlayRaw(uint8_t style, Rgb c, uint16_t ms, int origin, uint8_t slotKey) {
  if (style == FXS_NONE || !ms) return;
  Overlay *slot = nullptr;
  for (Overlay &o : overlays_) {
    if (o.active && o.key == slotKey) slot = &o;
  }
  for (Overlay &o : overlays_) {
    if (!slot && !o.active) slot = &o;
  }
  if (!slot) {
    slot = &overlays_[0];
    for (Overlay &o : overlays_) {
      if (now - o.start > now - slot->start) slot = &o;
    }
  }
  slot->active = true;
  slot->key = slotKey;
  slot->style = style;
  slot->color = c;
  slot->ms = ms;
  slot->origin = wrapRing(origin);
  slot->start = now;
}

void Engine::overlay(uint8_t event, int origin, int player, int32_t autoColour) {
  const FxDraw fx = fxFor(event, 0, player, autoColour);
  overlayRaw(fx.style, fx.color, fx.duration, origin, event);
}

void Engine::renderOverlays(Rgb ring[RING_LEDS]) {
  for (Overlay &o : overlays_) {
    if (!o.active) continue;
    if (now - o.start >= o.ms) {
      o.active = false;
      continue;
    }
    FxDraw fx;
    fx.style = o.style;
    fx.color = o.color;
    fx.t = now - o.start;
    fx.duration = o.ms;
    fx.speed = cfg(P_ANIM_SPEED);
    /* Held back so the cursor and targets stay readable on top. */
    fx.intensity = cfg(P_ANIM_INTENSITY) * 45 / 100;
    fx.origin = o.origin;
    renderEffect(fx, ring, true);
  }
}

/* Time Bomb and Pass the Bomb draw their own warnings; capture deadlines are
   too short to warn about. */
void Engine::renderTimeWarning(Rgb ring[RING_LEDS]) {
  if (mode == MODE_BOMB || mode == MODE_PASS || !hasParam(fxParam(FX_WARN, FXF_STYLE))) return;
  GameMode &m = gameMode(mode);
  const int32_t left = m.timeLeft(*this);
  if (left < 0 || left > 5000 || strEq(m.timerKind(*this), "capture")) return;
  FxDraw fx = fxFor(FX_WARN, 0, -1, -1);
  if (!fx.duration) return;
  fx.t = clock % fx.duration;
  fx.intensity = fx.intensity * 30 / 100;
  renderEffect(fx, ring, true);
}

void Engine::render() {
  const uint32_t elapsed = now - phaseStart_;
  /* Classic has no start effect: the last frame is held, as v1 did. */
  if (phase == PH_COUNTDOWN && cfg(fxParam(FX_START, FXF_STYLE)) == FXS_NONE) return;

  if (phase == PH_ATTRACT) {  // v1 waving rainbow
    for (int i = 0; i < RING_LEDS; i++)
      frame_.ring[i] = hsvRainbow(static_cast<uint8_t>(rainbowHue_ + i * 10), 240, 255);
    for (int i = 0; i < STRIP_LEDS; i++)
      frame_.strip[i] = hsvRainbow(static_cast<uint8_t>(rainbowHue_ + i * 40), 240, 255);
    return;
  }

  const Rgb background = color(P_C_BG);
  GameMode &m = gameMode(mode);

  if (phase == PH_FREEZE || phase == PH_PLAY || phase == PH_PROMPT || phase == PH_COUNTDOWN) {
    for (Rgb &p : frame_.ring) p = background;
    stripFill(frame_, Rgb{0, 0, 0});
  }

  if (phase == PH_COUNTDOWN) {
    FxDraw fx = fxFor(FX_START, elapsed, current, -1);
    fx.duration = phaseDur_;
    renderEffect(fx, frame_.ring, true);
    stripPips(frame_, STRIP_LEDS - static_cast<int>(elapsed * STRIP_LEDS / phaseDur_),
              playerColor(current));
    return;
  }

  if (phase == PH_FX) {
    FxDraw fx = fxFor(fxEvent_, elapsed, fxPlayer_, -1);
    fx.duration = phaseDur_;
    for (Rgb &p : frame_.ring) p = background;
    renderEffect(fx, frame_.ring, true);
    stripFill(frame_, Rgb{0, 0, 0});
    if (fx.style == FXS_FLASH) {
      /* v1 kept the progress strip lit during the first flash only. */
      if (elapsed < phaseDur_ / 6) m.strip(*this, frame_);
    } else {
      renderEffectStrip(fx, frame_.strip);
    }
    return;
  }

  if (phase == PH_PROMPT) {
    const Rgb c = playerColor(current);
    const uint32_t x = (elapsed % 1200) * 200 / 1200;
    const uint8_t glow = 20 + (x <= 100 ? x : 200 - x);
    for (Rgb &p : frame_.ring) p = brighten(p, dim(c, glow));
    for (int i = 0; i <= current; i++) frame_.ring[i * 2] = c;  // player number
    m.strip(*this, frame_);
    return;
  }

  renderOverlays(frame_.ring);
  if (phase == PH_PLAY) renderTimeWarning(frame_.ring);
  m.render(*this, frame_);
  renderPickup(*this, frame_);
  m.strip(*this, frame_);
}

/* ================================================================== mode defaults */

uint32_t GameMode::period(Engine &e) { return e.rampPeriod(e.level - 1); }

void GameMode::render(Engine &e, Frame &f) {
  for (const Target &t : e.targets) {
    if (t.active) e.drawTarget(f, t, e.styled(e.color(P_C_TARGET)));
  }
  e.drawCursor(f, e.color(P_C_CURSOR));
}

int32_t GameMode::timeLeft(Engine &e) {
  const uint32_t limit =
      e.durationOverride ? e.durationOverride : (e.hasParam(P_DURATION) ? e.cfg(P_DURATION) : 0);
  if (!limit) return -1;
  const uint32_t total = limit * 1000 + e.durationBonus;
  return e.clock < total ? total - e.clock : 0;
}

const char *GameMode::timerKind(Engine &) { return "time"; }

bool GameMode::addTime(Engine &e, uint32_t ms) {
  if (timeLeft(e) < 0) return false;
  e.durationBonus += ms;
  return true;
}

}  // namespace cy
