/* Memory Lock, Target Rush, Safe Zone, Reverse, Time Bomb, Target Hunt, Combo. */
#include "game_modes.h"

namespace cy {
namespace {

inline bool reached(uint32_t clock, uint32_t when) {
  return static_cast<int32_t>(clock - when) >= 0;
}

/* ---------------------------------------------------------------- Memory Lock */
/*
 * The target (and any decoys) show briefly, then vanish while the cursor keeps
 * going. Target 0 is the one to remember; targets 1-4 are decoys. Presses made
 * while it is still visible are ignored.
 */
class Memory : public GameMode {
 public:
  void gameStart(Engine &) override { revealing_ = false; }

  void roundStart(Engine &e) override {
    e.clearTargets();
    const int width = e.effectiveWidth();
    const int start = e.placeZone(width, 4);
    e.setTarget(0, start, width);
    for (int i = 1; i <= e.cfg(P_MEM_DECOYS); i++) {
      const int at = e.placeZone(width, 1);
      if (e.zoneFree(at, width)) e.setTarget(i, at, width, 1);
    }
    revealEnd_ = e.clock + Engine::ramp(e.cfg(P_MEM_SHOW), e.cfg(P_MEM_SHOWMIN),
                                        e.cfg(P_MEM_RAMP), e.level - 1);
    revealing_ = true;
    lapSteps_ = 0;
    e.overlay(FX_TARGET, start);
  }

  void tick(Engine &e, uint32_t) override {
    if (revealing_ && reached(e.clock, revealEnd_)) {
      revealing_ = false;
      lapSteps_ = 0;
    }
  }

  void step(Engine &e) override {
    const uint32_t laps = e.cfg(P_LAPS);
    if (!revealing_ && laps && ++lapSteps_ >= laps * RING_LEDS) fail(e, 0);
  }

  void press(Engine &e, uint8_t player, uint32_t, bool collected) override {
    if (revealing_) return;
    if (e.onTarget(e.targets[0])) {
      e.hit(player, e.cfg(P_POINTS), e.cursor);
      const bool levelled = e.levelProgress();
      if (e.checkWinScore(player)) return;
      if (levelled) e.overlay(FX_LEVEL, e.cursor);
      e.freeze(e.cfg(P_HIT_PAUSE), NX_MODE, CODE_NEXT);
    } else if (!collected) {
      fail(e, player);
    }
  }

  void resume(Engine &e, uint8_t) override { e.beginRound(); }
  bool allowPickups(Engine &) override { return !revealing_; }

  void render(Engine &e, Frame &f) override {
    /* The answer shows during the reveal, while frozen and after each press. */
    const bool answer = !revealing_ && (e.frozen() || e.phase == PH_FREEZE);
    e.drawCursor(f, e.color(P_C_CURSOR));
    if (revealing_) {
      for (int i = 1; i < MAX_TARGETS; i++) {
        const Target &d = e.targets[i];
        if (d.active) e.drawZone(f, d.start, d.width, e.color(P_C_DECOY), 150, 150);
      }
    }
    const Target &t = e.targets[0];
    if (t.active && (revealing_ || answer)) {
      e.drawTarget(f, t, e.styled(e.color(P_C_MEMORY)));
      if (answer) f.ring[e.cursor] = e.color(P_C_CURSOR);
    }
  }

  void strip(Engine &e, Frame &f) override { e.stripLives(f, 0, e.color(P_C_PROGRESS)); }

  void status(Engine &, JsonWriter &w) override { w.boolean("revealing", revealing_); }

 private:
  void fail(Engine &e, uint8_t player) {
    e.miss(player, MISS_LIFE | MISS_PENALTY, e.cursor);
    if (e.active) e.freeze(e.cfg(P_HIT_PAUSE) + 100, NX_MODE, CODE_NEXT);
  }

  uint32_t revealEnd_ = 0, lapSteps_ = 0;
  bool revealing_ = false;
};

/* ---------------------------------------------------------------- Target Rush */
class Rush : public GameMode {
 public:
  void gameStart(Engine &) override { sequences_ = 0; }

  void roundStart(Engine &e) override {
    e.clearTargets();
    seqHits_ = 0;
    deadline_ = e.clock + e.cfg(P_RUSH_TIME) * 1000;
    clean_ = true;
    fill(e);
  }

  void tick(Engine &e, uint32_t dt) override {
    const bool frozen = e.frozen();
    for (Target &t : e.targets) {
      if (!t.active) continue;
      if (frozen) {
        t.born += dt;
      } else if (e.clock - t.born >= t.life) {
        t.active = false;
        clean_ = false;
        e.players[0].streak = 0;
        e.emit(EV_MISS);
        e.overlay(FX_MISS, t.start);
      }
    }
    /* The sequence length can be lowered while a wave is running. */
    if (seqHits_ >= e.cfg(P_RUSH_SEQ)) {
      complete(e, 0);
      return;
    }
    fill(e);
    if (reached(e.clock, deadline_)) e.endGame(RES_LOSE);
  }

  void press(Engine &e, uint8_t player, uint32_t, bool collected) override {
    for (Target &t : e.targets) {
      if (!e.onTarget(t)) continue;
      e.hit(player, e.cfg(P_POINTS), e.cursor);
      t.active = false;
      seqHits_++;
      if (e.checkWinScore(player)) return;
      if (seqHits_ >= e.cfg(P_RUSH_SEQ)) complete(e, player);
      else {
        fill(e);
        e.freeze(e.cfg(P_HIT_PAUSE), NX_PLAY);
      }
      return;
    }
    if (collected) return;
    clean_ = false;
    e.miss(player, MISS_LIFE | MISS_PENALTY, e.cursor);
  }

  void resume(Engine &e, uint8_t code) override {
    if (code == CODE_LEVEL) e.playFx(FX_LEVEL, NX_MODE, CODE_NEXT);
    else e.beginRound();
  }

  int32_t timeLeft(Engine &e) override {
    return reached(e.clock, deadline_) ? 0 : static_cast<int32_t>(deadline_ - e.clock);
  }
  const char *timerKind(Engine &) override { return "sequence"; }
  bool addTime(Engine &, uint32_t ms) override {
    deadline_ += ms;
    return true;
  }
  uint32_t recordExtra(Engine &) override { return sequences_; }

  void render(Engine &e, Frame &f) override {
    for (const Target &t : e.targets) {
      if (!t.active) continue;
      Rgb c = e.styled(e.color(P_C_TARGET));
      /* Blink during the last quarter of a target's life. */
      if (e.clock - t.born > t.life - t.life / 4 && !e.blinkOn(100)) c = dim(c, 30);
      e.drawTarget(f, t, c);
    }
    e.drawCursor(f, e.color(P_C_CURSOR));
  }

  void strip(Engine &e, Frame &f) override {
    Engine::stripBar(f, seqHits_, e.cfg(P_RUSH_SEQ), e.color(P_C_PROGRESS));
    const bool low = timeLeft(e) < e.cfg(P_RUSH_TIME) * 250;
    if (low && e.blinkOn(150)) {
      for (Rgb &s : f.strip) {
        if (isBlack(s)) s = Rgb{255, 0, 0};
      }
    }
  }

  void status(Engine &e, JsonWriter &w) override {
    w.num("sequenceHits", seqHits_);
    w.num("sequenceLength", e.cfg(P_RUSH_SEQ));
    w.num("sequences", sequences_);
  }

 private:
  /* Keeps the configured number of targets up, never more than still needed. */
  void fill(Engine &e) {
    const int want = minOf<int>(e.cfg(P_RUSH_TARGETS), e.cfg(P_RUSH_SEQ) - seqHits_);
    int live = 0;
    for (const Target &t : e.targets) live += t.active ? 1 : 0;
    for (int i = 0; i < MAX_TARGETS && live < want; i++) {
      if (e.targets[i].active) continue;
      const int width = e.effectiveWidth();
      const int start = e.placeZone(width, 3);
      const uint32_t life = Engine::ramp(e.cfg(P_RUSH_LIFE), e.cfg(P_RUSH_LIFEMIN),
                                         e.cfg(P_RUSH_RAMP), e.level - 1);
      e.setTarget(i, start, width, 0, life);
      e.overlay(FX_TARGET, start);
      live++;
    }
  }

  void complete(Engine &e, uint8_t player) {
    int32_t bonus = e.cfg(P_RUSH_BONUS) * e.level;
    if (clean_) bonus += e.cfg(P_RUSH_PERFECT);
    e.players[player].score += bonus;
    sequences_++;
    e.level++;
    e.emit(EV_LEVEL, player);
    e.addCharges(player, e.cfg(P_AB_LEVEL));
    e.clearTargets();
    if (e.checkWinScore(player)) return;
    e.freeze(e.cfg(P_HIT_PAUSE), NX_MODE, CODE_LEVEL);
  }

  int seqHits_ = 0;
  uint16_t sequences_ = 0;
  uint32_t deadline_ = 0;
  bool clean_ = true;
};

/* ---------------------------------------------------------------- Safe Zone */
/*
 * Green LEDs are safe, red are dangerous, the rest neutral. A safe press scores,
 * a dangerous one costs a life, a neutral one only breaks the streak. Zones move
 * on a timer and after every capture.
 */
class Safe : public GameMode {
 public:
  enum : uint8_t { NEUTRAL, SAFE, DANGER };

  void gameStart(Engine &) override { memZero(zone_, sizeof(zone_)); }

  void roundStart(Engine &e) override {
    layout(e);
    captureAt_ = e.clock;
  }

  void tick(Engine &e, uint32_t dt) override {
    if (e.frozen()) {
      movedAt_ += dt;
      captureAt_ += dt;
    }
    if (e.clock - movedAt_ >= static_cast<uint32_t>(e.cfg(P_ZONE_MOVE))) layout(e);
    const uint32_t limit = e.cfg(P_CAPTURE) * 1000;
    if (limit && static_cast<int32_t>(e.clock - captureAt_) >= static_cast<int32_t>(limit)) {
      e.miss(0, MISS_LIFE, e.cursor);
      if (!e.active) return;
      captureAt_ = e.clock;
      layout(e);
    }
  }

  void press(Engine &e, uint8_t player, uint32_t, bool collected) override {
    const uint8_t z = zoneAt(e, e.cursor);
    if (z == SAFE) {
      e.hit(player, e.cfg(P_POINTS), e.cursor);
      captureAt_ = e.clock;
      const bool levelled = e.levelProgress();
      if (e.checkWinScore(player)) return;
      if (levelled) e.overlay(FX_LEVEL, e.cursor);
      layout(e);
      e.freeze(e.cfg(P_HIT_PAUSE), NX_PLAY);
    } else if (!collected) {
      e.miss(player, z == DANGER ? (MISS_LIFE | MISS_PENALTY) : MISS_PENALTY, e.cursor);
    }
  }

  int32_t timeLeft(Engine &e) override {
    const int32_t limit = e.cfg(P_CAPTURE) * 1000;
    if (!limit) return GameMode::timeLeft(e);
    return maxOf<int32_t>(0, limit - static_cast<int32_t>(e.clock - captureAt_));
  }
  const char *timerKind(Engine &e) override { return e.cfg(P_CAPTURE) ? "capture" : "time"; }
  bool addTime(Engine &e, uint32_t ms) override {
    bool any = GameMode::addTime(e, ms);
    if (e.cfg(P_CAPTURE)) {
      captureAt_ += ms;
      any = true;
    }
    return any;
  }

  void render(Engine &e, Frame &f) override {
    const uint32_t age = e.clock - movedAt_;
    const bool warning = age + 700 >= static_cast<uint32_t>(e.cfg(P_ZONE_MOVE)) && !e.blinkOn(100);
    for (int i = 0; i < RING_LEDS; i++) {
      const uint8_t z = zoneAt(e, i);
      if (z == SAFE && !warning) f.ring[i] = dim(e.color(P_C_SAFE), 170);
      else if (z == DANGER) f.ring[i] = dim(e.color(P_C_DANGER), 170);
    }
    e.drawCursor(f, e.color(P_C_CURSOR));
  }

  void strip(Engine &e, Frame &f) override {
    e.stripLives(f, 0, e.color(P_C_PROGRESS));
    if (e.cfg(P_CAPTURE) && timeLeft(e) < 2500 && e.blinkOn(120))
      Engine::stripFill(f, Rgb{255, 0, 0});
  }

  void status(Engine &e, JsonWriter &w) override {
    char map[RING_LEDS + 1];
    for (int i = 0; i < RING_LEDS; i++) map[i] = '0' + zoneAt(e, i);
    map[RING_LEDS] = 0;
    w.str("zones", map);
  }

 private:
  /* Precision effects stretch each safe zone clockwise, over hazards if need be. */
  uint8_t zoneAt(Engine &e, int pos) const {
    if (zone_[pos] == SAFE) return SAFE;
    const int extra = e.widthBonus();
    for (int k = 1; k <= extra; k++) {
      if (zone_[wrapRing(pos - k)] == SAFE) return SAFE;
    }
    return zone_[pos];
  }

  bool fits(int start, int size, int gap) const {
    for (int j = -gap; j < size + gap; j++) {
      if (zone_[wrapRing(start + j)] != NEUTRAL) return false;
    }
    return true;
  }

  void place(Engine &e, uint8_t kind, int size, int count, int gap) {
    for (int n = 0; n < count; n++) {
      for (int tries = 0; tries < 60; tries++) {
        const int s = e.rng.below(RING_LEDS);
        if (!fits(s, size, gap)) continue;
        for (int j = 0; j < size; j++) zone_[wrapRing(s + j)] = kind;
        break;
      }
    }
  }

  void layout(Engine &e) {
    memZero(zone_, sizeof(zone_));
    const int grow = (e.level - 1) / 2;
    const int base = e.cfg(P_SAFE_SIZE);
    const int size = maxOf(base - grow, minOf<int>(e.cfg(P_SAFE_MIN), base));
    const int top = maxOf(e.cfg(P_HAZ_MAX), e.cfg(P_HAZ_COUNT));
    const int hazards = minOf<int>(e.cfg(P_HAZ_COUNT) + grow, top);
    place(e, SAFE, size, e.cfg(P_SAFE_COUNT), 1);  // the first always fits
    place(e, DANGER, e.cfg(P_HAZ_SIZE), hazards, 0);
    movedAt_ = e.clock;
    for (int i = 0; i < RING_LEDS; i++) {
      if (zone_[i] == SAFE) {
        e.overlay(FX_TARGET, i);
        break;
      }
    }
  }

  uint8_t zone_[RING_LEDS] = {};
  uint32_t movedAt_ = 0, captureAt_ = 0;
};

/* ---------------------------------------------------------------- Reverse Cyclone */
class Reverse : public SingleTargetMode {
 public:
  void gameStart(Engine &e) override {
    rapidLeft_ = 0;
    flashing_ = false;
    reverseAt_ = interval(e);
  }

  void tick(Engine &e, uint32_t) override {
    if (!timed(e) || !reached(e.clock, reverseAt_)) return;
    turn(e);
    if (rapidLeft_) rapidLeft_--;
    else if (e.rng.chance(e.cfg(P_REV_RAPID))) rapidLeft_ = e.rng.range(1, 2);
    reverseAt_ = e.clock + (rapidLeft_ ? e.rng.range(300, 500) : interval(e));
  }

  void render(Engine &e, Frame &f) override {
    SingleTargetMode::render(e, f);
    const int32_t warn = e.cfg(P_REV_WARN);
    if (timed(e) && warn && static_cast<int32_t>(reverseAt_ - e.clock) <= warn && e.blinkOn(50))
      f.ring[e.cursor] = e.color(P_C_REVERSE);
  }

  void strip(Engine &e, Frame &f) override {
    if (flashing_ && e.now - flashAt_ < 300) Engine::stripFill(f, e.color(P_C_REVERSE));
    else e.stripLives(f, 0, e.color(P_C_PROGRESS));
  }

  void status(Engine &e, JsonWriter &w) override { w.num("direction", e.dir); }

 protected:
  void onHit(Engine &e, uint8_t player) override {
    if (e.cfg(P_REV_MODE) != 0) turn(e);  // "on hit" and "both"
    SingleTargetMode::onHit(e, player);
  }

 private:
  bool timed(Engine &e) const { return e.cfg(P_REV_MODE) != 1; }

  /* Intervals shorten as the level rises. */
  uint32_t interval(Engine &e) {
    const uint32_t lo = Engine::ramp(e.cfg(P_REV_MIN), 200, e.cfg(P_REV_RAMP), e.level - 1);
    const uint32_t hi = Engine::ramp(e.cfg(P_REV_MAX), 200, e.cfg(P_REV_RAMP), e.level - 1);
    return e.rng.range(minOf(lo, hi), maxOf(lo, hi));
  }

  void turn(Engine &e) {
    e.dir = -e.dir;
    e.lastStep = e.clock;
    e.steps = 0;
    flashing_ = true;
    flashAt_ = e.now;
    e.overlayRaw(FXS_RIPPLE, e.color(P_C_REVERSE), 350, e.cursor, 100);
    e.emit(EV_REVERSE);
  }

  uint32_t reverseAt_ = 0, flashAt_ = 0;
  int rapidLeft_ = 0;
  bool flashing_ = false;
};

/* ---------------------------------------------------------------- Time Bomb */
class Bomb : public SingleTargetMode {
 public:
  void gameStart(Engine &e) override {
    full_ = e.cfg(P_FUSE) * 1000;
    fuse_ = full_;
    captures_ = 0;
  }

  /* The cursor speeds up as the fuse burns down. */
  uint32_t period(Engine &e) override {
    const uint32_t start = e.cfg(P_SPEED_START);
    const uint32_t fastest = minOf<uint32_t>(e.cfg(P_SPEED_MIN), start);
    const uint32_t left = minOf(fuse_, full_);
    return fastest + (start - fastest) * (left / 100) / maxOf<uint32_t>(full_ / 100, 1);
  }

  void tick(Engine &e, uint32_t dt) override {
    if (dt >= fuse_) explode(e);
    else fuse_ -= dt;
  }

  int32_t timeLeft(Engine &) override { return fuse_; }
  const char *timerKind(Engine &) override { return "fuse"; }
  bool addTime(Engine &e, uint32_t ms) override {
    fuse_ = minOf(fuse_ + ms, cap(e));
    return true;
  }

  void render(Engine &e, Frame &f) override {
    if (warning(e)) {
      FxDraw fx;
      fx.style = e.cfg(fxParam(FX_WARN, FXF_STYLE));
      fx.color = e.color(fxParam(FX_WARN, FXF_COLOR));
      fx.duration = maxOf<int32_t>(e.cfg(fxParam(FX_WARN, FXF_MS)), 1);
      fx.t = e.clock % fx.duration;
      fx.speed = e.cfg(P_ANIM_SPEED);
      fx.intensity = e.cfg(P_ANIM_INTENSITY) * 30 / 100;
      renderEffect(fx, f.ring, true);
    }
    SingleTargetMode::render(e, f);
  }

  void strip(Engine &e, Frame &f) override {
    if (warning(e)) {
      Engine::stripBar(f, minOf(fuse_, full_), full_,
                       e.blinkOn(120) ? Rgb{255, 0, 0} : Rgb{80, 0, 0});
    } else {
      Engine::stripBar(f, minOf(fuse_, full_), full_, e.color(P_C_PROGRESS));
    }
  }

  void status(Engine &e, JsonWriter &w) override {
    w.num("captures", captures_);
    w.num("goal", goalHits(e));
    w.boolean("warning", warning(e));
  }

 protected:
  uint8_t missFlags(Engine &) override { return MISS_PENALTY; }

  void onHit(Engine &e, uint8_t player) override {
    e.hit(player, e.cfg(P_POINTS), e.cursor);
    captures_++;
    e.level = 1 + captures_;
    e.addCharges(player, captures_ % 5 == 0 ? e.cfg(P_AB_LEVEL) : 0);
    fuse_ = minOf<uint32_t>(fuse_ + e.cfg(P_FUSE_ADD) * 1000, cap(e));
    const int goal = goalHits(e);
    const int32_t score = e.cfg(P_WIN_SCORE);
    if ((goal && captures_ >= goal) || (score && e.players[player].score >= score))
      e.endGame(RES_WIN);
    else
      settle(e, CODE_TARGET);
  }

  void fail(Engine &e, uint8_t player) override {
    if (e.miss(player, MISS_PENALTY, e.cursor)) {  // a shield keeps the fuse intact
      const uint32_t cost = e.cfg(P_FUSE_SUB) * 1000;
      if (cost >= fuse_) {
        explode(e);
        return;
      }
      fuse_ -= cost;
    }
    settle(e, CODE_TARGET);
  }

 private:
  uint32_t cap(Engine &e) const { return maxOf(e.cfg(P_FUSE_MAX), e.cfg(P_FUSE)) * 1000; }
  /* With both goals switched off the bomb could never be defused. */
  int goalHits(Engine &e) const {
    const int hits = e.cfg(P_FUSE_HITS);
    return (!hits && !e.cfg(P_WIN_SCORE)) ? 15 : hits;
  }
  bool warning(Engine &e) const {
    return fuse_ <= static_cast<uint32_t>(e.cfg(P_FUSE_WARN)) * 1000;
  }
  void explode(Engine &e) {
    fuse_ = 0;
    e.endGame(RES_LOSE, -1, FX_BOOM);
  }

  uint32_t fuse_ = 0, full_ = 1;
  int captures_ = 0;
};

/* ---------------------------------------------------------------- Target Hunt */
class Hunt : public SingleTargetMode {
 public:
  void tick(Engine &e, uint32_t dt) override {
    if (e.frozen()) {
      moveAt_ += dt;
      return;
    }
    Target &t = e.targets[0];
    if (!t.active || !reached(e.clock, moveAt_)) return;
    if (e.cfg(P_HUNT_STYLE) == 0) {
      /* Jump: somewhere clearly different and not under the cursor. */
      for (int tries = 0; tries < 40; tries++) {
        const int s = e.rng.below(RING_LEDS);
        if (ringDistance(s, t.start) < 4 || inZone(e.cursor, s - 1, t.width + 2)) continue;
        t.start = s;
        e.overlay(FX_TARGET, s);
        break;
      }
    } else {
      if (e.rng.below(8) == 0) drift_ = -drift_;
      t.start = wrapRing(t.start + drift_);
    }
    moveAt_ = e.clock + moveEvery(e);
  }

  void strip(Engine &e, Frame &f) override {
    const int lives = minOf<int>(e.players[0].lives, STRIP_LEDS);
    e.stripLives(f, 0, e.color(P_C_PROGRESS));
    /* Rotations remaining, filling in from the far end. */
    const int allowed = e.cfg(P_LAPS) * RING_LEDS;
    if (!allowed) return;
    const int left = (allowed - static_cast<int>(lapSteps_) + RING_LEDS - 1) / RING_LEDS;
    for (int i = 0; i < left && i < STRIP_LEDS - lives; i++)
      f.strip[STRIP_LEDS - 1 - i] = dim(e.color(P_C_TARGET), 90);
  }

  void status(Engine &e, JsonWriter &w) override {
    const int allowed = e.cfg(P_LAPS) * RING_LEDS;
    if (allowed)
      w.num("lapsLeft", (allowed - static_cast<int>(lapSteps_) + RING_LEDS - 1) / RING_LEDS);
  }

 protected:
  void newTarget(Engine &e) override {
    SingleTargetMode::newTarget(e);
    drift_ = e.rng.chance(50) ? 1 : -1;
    moveAt_ = e.clock + moveEvery(e);
  }
  /* Catching it early is worth up to 50% more. */
  int32_t basePoints(Engine &e) override {
    const int32_t points = e.cfg(P_POINTS);
    const int32_t allowed = e.cfg(P_LAPS) * RING_LEDS;
    if (!allowed) return points;
    return points + points * maxOf<int32_t>(0, allowed - static_cast<int32_t>(lapSteps_)) /
                        (allowed * 2);
  }
  uint8_t missFlags(Engine &e) override {
    return e.cfg(P_HUNT_MISSLIFE) ? (MISS_LIFE | MISS_PENALTY) : MISS_PENALTY;
  }
  /* An escaped target always costs a life. */
  void timeout(Engine &e) override {
    e.miss(0, MISS_LIFE, e.targets[0].start);
    if (e.active) settle(e, CODE_TARGET);
  }

 private:
  uint32_t moveEvery(Engine &e) {
    const uint32_t every = Engine::ramp(e.cfg(P_HUNT_MOVE), e.cfg(P_HUNT_MOVEMIN),
                                        e.cfg(P_HUNT_RAMP), e.level - 1);
    return e.cfg(P_HUNT_STYLE) ? maxOf<uint32_t>(every / 4, 120) : every;
  }
  uint32_t moveAt_ = 0;
  int drift_ = 1;
};

/* ---------------------------------------------------------------- Combo Challenge */
class Combo : public SingleTargetMode {
 public:
  void gameStart(Engine &e) override {
    /* With unlimited misses only a clock can end the game. */
    if (!e.cfg(P_COMBO_MISSLIFE) && !e.cfg(P_DURATION)) e.durationOverride = 60;
  }
  uint32_t period(Engine &e) override { return e.rampPeriod(e.players[0].streak); }

  void strip(Engine &e, Frame &f) override {
    const int step = e.cfg(P_COMBO_STEP);
    if (!step || e.recentLifeLoss()) {
      e.stripLives(f, 0, e.color(P_C_PROGRESS));
      return;
    }
    const int streak = e.players[0].streak;
    int n = streak % step;
    if (streak && !n) n = step;
    const int tier = streak ? minOf<int>((streak - 1) / step, e.cfg(P_COMBO_MAX) - 1) : 0;
    const Rgb c = tier ? hsvRainbow(static_cast<uint8_t>(96 - minOf(tier, 5) * 19), 255, 255)
                       : e.color(P_C_PROGRESS);
    Engine::stripBar(f, n, step, c);
  }

 protected:
  uint8_t missFlags(Engine &e) override {
    return e.cfg(P_COMBO_MISSLIFE) ? (MISS_LIFE | MISS_PENALTY) : MISS_PENALTY;
  }
};

Memory memory;
Rush rush;
Safe safe;
Reverse reverse;
Bomb bomb;
Hunt hunt;
Combo combo;

}  // namespace

GameMode &memoryMode() { return memory; }
GameMode &rushMode() { return rush; }
GameMode &safeMode() { return safe; }
GameMode &reverseMode() { return reverse; }
GameMode &bombMode() { return bomb; }
GameMode &huntMode() { return hunt; }
GameMode &comboMode() { return combo; }

}  // namespace cy
