/* Head-to-Head, Pass the Bomb and Team Survival. One button, passed around. */
#include "game_modes.h"

namespace cy {
namespace {

/* ---------------------------------------------------------------- Head-to-Head */
/*
 * Hot-seat: each player takes a turn built from the same seeded sequence, so both
 * face identical targets, start position and speed.
 * Browser-assisted: both play at once on one cursor; player 2's targets sit
 * directly opposite player 1's.
 */
class Versus : public GameMode {
 public:
  bool startsWithPrompt(Engine &) override { return true; }

  void gameStart(Engine &e) override {
    e.playerCount = 2;
    browser_ = e.cfg(P_MATCH_TYPE) == 1;
    e.simultaneous = browser_;
    attempts_ = clampOf<int>(e.cfg(P_MATCH_ATTEMPTS), 1, MAX_ATTEMPTS);
    round_ = 1;
    roundSeed_ = e.rng.next();
    memZero(done_, sizeof(done_));
    memZero(roundScore_, sizeof(roundScore_));
    memZero(roundBase_, sizeof(roundBase_));
    roundWinner_ = -1;
  }

  void roundStart(Engine &e) override {
    buildSequence(e);
    e.dir = direction_;
    e.resetCursor(e.dir > 0 ? 0 : RING_LEDS - 1);
    e.clearTargets();
    if (browser_) {
      for (int p = 0; p < 2; p++) startTurn(e, p);
    } else {
      startTurn(e, e.current);
    }
  }

  uint32_t period(Engine &e) override {
    return e.rampPeriod(browser_ ? minOf(done_[0], done_[1]) : done_[e.current]);
  }

  void step(Engine &e) override {
    const uint32_t allowed = e.cfg(P_LAPS) * RING_LEDS;
    if (!allowed) return;
    for (int p = 0; p < 2; p++) {
      if (!playing(e, p) || ++steps_[p] < allowed) continue;
      attempt(e, p, false);
      if (e.phase != PH_PLAY) return;
    }
  }

  void press(Engine &e, uint8_t player, uint32_t, bool collected) override {
    if (!playing(e, player)) return;
    const bool success = e.onTarget(e.targets[slot(player)]);
    if (!success && collected) return;
    attempt(e, player, success);
  }

  void resume(Engine &e, uint8_t code) override {
    switch (code) {
      case CODE_TARGET:
        e.resumePlay();
        place(e, e.current);
        break;
      case CODE_TURN_END:
        if (e.current == 0) e.prompt(1);
        else finishRound(e);
        break;
      case CODE_ROUND_END:
        finishRound(e);
        break;
      default:
        nextRound(e);
        break;
    }
  }

  void render(Engine &e, Frame &f) override {
    for (const Target &t : e.targets) {
      if (t.active) e.drawTarget(f, t, e.styled(e.playerColor(t.owner)));
    }
    e.drawCursor(f, e.color(P_C_CURSOR));
  }

  /* While playing: attempts left. Otherwise: rounds won, one end per player. */
  void strip(Engine &e, Frame &f) override {
    for (Rgb &s : f.strip) s = Rgb{0, 0, 0};
    const int total = attempts_;
    if (e.phase == PH_PLAY || e.phase == PH_FREEZE) {
      if (browser_) {
        for (int p = 0; p < 2; p++) {
          const int lit = (maxOf(0, total - done_[p]) * 3 + total - 1) / total;
          for (int i = 0; i < lit; i++) f.strip[p ? STRIP_LEDS - 1 - i : i] = e.playerColor(p);
        }
      } else {
        Engine::stripBar(f, maxOf(0, total - done_[e.current]), total,
                         e.playerColor(e.current));
      }
      return;
    }
    for (int p = 0; p < 2; p++) {
      for (int i = 0; i < minOf<int>(e.players[p].roundsWon, 3); i++)
        f.strip[p ? STRIP_LEDS - 1 - i : i] = e.playerColor(p);
    }
  }

  void status(Engine &e, JsonWriter &w) override {
    w.num("round", round_);
    w.num("rounds", e.cfg(P_MATCH_ROUNDS));
    w.boolean("browser", browser_);
    w.num("attempts", attempts_);
    w.num("roundWinner", roundWinner_);
    w.beginArray("done");
    w.num(nullptr, done_[0]);
    w.num(nullptr, done_[1]);
    w.endArray();
    w.beginArray("roundScore");
    w.num(nullptr, e.players[0].score - roundBase_[0]);
    w.num(nullptr, e.players[1].score - roundBase_[1]);
    w.endArray();
  }

 private:
  static constexpr int MAX_ATTEMPTS = 20;

  int slot(int player) const { return browser_ ? player : 0; }
  bool playing(const Engine &e, int p) const {
    if (p > 1 || done_[p] >= attempts_) return false;
    return browser_ || p == e.current;
  }

  /* The same round seed always yields the same positions and direction. */
  void buildSequence(Engine &e) {
    Rng r;
    r.seed(roundSeed_);
    const int d = e.cfg(P_DIR);
    direction_ = d == 1 ? -1 : (d == 2 && r.chance(50) ? -1 : 1);
    int pos = 0;
    for (int i = 0; i < MAX_ATTEMPTS; i++) {
      pos = wrapRing(pos + direction_ * (6 + static_cast<int>(r.below(13))));
      sequence_[i] = pos;
    }
  }

  void startTurn(Engine &e, int p) {
    done_[p] = 0;
    steps_[p] = 0;
    roundBase_[p] = e.players[p].score;
    roundAcc_[p] = 0;
    place(e, p);
  }

  void place(Engine &e, int p) {
    const int width = clampOf<int>(e.cfg(P_WIDTH), 1, 11);
    const int centre = sequence_[done_[p]] + (browser_ && p == 1 ? RING_LEDS / 2 : 0);
    e.setTarget(slot(p), centre - (width - 1) / 2, width, p);
    steps_[p] = 0;
    e.overlay(FX_TARGET, wrapRing(centre), p);
  }

  void attempt(Engine &e, int p, bool success) {
    const Zone t = e.zoneOf(e.targets[slot(p)]);
    int accuracy = 0;
    if (success) {
      const int centre = wrapRing(t.start + (t.width - 1) / 2);
      const int off = ringDistance(e.cursor, centre);
      const int32_t points = e.cfg(P_POINTS) * maxOf(50, 100 - 25 * off) / 100;
      accuracy = maxOf(0, 100 - off * 100 / (t.width / 2 + 1));
      e.hit(p, points, e.cursor);
    } else {
      e.miss(p, MISS_PENALTY, e.cursor);
    }
    e.players[p].accSum += accuracy;
    roundAcc_[p] += accuracy;
    e.shot.valid = true;
    e.shot.hit = success;
    e.shot.perfect = success && accuracy == 100;
    e.shot.accuracy = accuracy;
    e.shot.deltaMs = 0;
    e.shot.at = e.now;
    done_[p]++;
    steps_[p] = 0;
    const bool finished = done_[p] >= attempts_;

    if (!browser_) {
      if (finished) e.targets[0].active = false;
      e.freeze(e.cfg(P_HIT_PAUSE), NX_MODE, finished ? CODE_TURN_END : CODE_TARGET);
      return;
    }
    /* Browser play never pauses: it would also freeze the other player. */
    if (finished) {
      e.targets[p].active = false;
    } else {
      place(e, p);
    }
    if (done_[0] >= attempts_ && done_[1] >= attempts_)
      e.freeze(e.cfg(P_HIT_PAUSE), NX_MODE, CODE_ROUND_END);
  }

  /* Higher round score wins; accuracy breaks a tie. */
  void finishRound(Engine &e) {
    for (int p = 0; p < 2; p++) roundScore_[p] = e.players[p].score - roundBase_[p];
    roundWinner_ = compare(roundScore_[0], roundScore_[1]);
    if (roundWinner_ < 0) roundWinner_ = compare(roundAcc_[0], roundAcc_[1]);
    if (roundWinner_ >= 0) e.players[roundWinner_].roundsWon++;
    e.clearTargets();
    e.emit(EV_LEVEL, roundWinner_ < 0 ? 0 : roundWinner_);
    e.playFx(FX_LEVEL, NX_MODE, CODE_AFTER_ROUND, roundWinner_ < 0 ? -2 : roundWinner_);
  }

  static int compare(int32_t a, int32_t b) { return a > b ? 0 : (b > a ? 1 : -1); }

  void nextRound(Engine &e) {
    const int target = e.cfg(P_MATCH_WINS);
    const bool reached = target && (e.players[0].roundsWon >= target ||
                                    e.players[1].roundsWon >= target);
    if (reached || round_ >= e.cfg(P_MATCH_ROUNDS)) {
      int w = -1;
      if (e.cfg(P_MATCH_DECIDE) == 0)
        w = compare(e.players[0].roundsWon, e.players[1].roundsWon);
      if (w < 0) w = compare(e.players[0].score, e.players[1].score);
      if (w < 0) w = compare(e.players[0].accSum, e.players[1].accSum);
      e.endGame(w < 0 ? RES_DRAW : RES_PLAYER, w);
      return;
    }
    round_++;
    e.level = round_;
    roundSeed_ = e.rng.next();
    memZero(done_, sizeof(done_));
    for (int p = 0; p < 2; p++) roundBase_[p] = e.players[p].score;
    e.prompt(0);
  }

  uint32_t roundSeed_ = 0, steps_[2] = {};
  int32_t roundBase_[2] = {}, roundScore_[2] = {}, roundAcc_[2] = {};
  int done_[2] = {};
  int round_ = 1, direction_ = 1, roundWinner_ = -1, attempts_ = 1;
  uint8_t sequence_[MAX_ATTEMPTS] = {};
  bool browser_ = false;
};

/* ---------------------------------------------------------------- Pass the Bomb */
/*
 * A hidden random fuse. Pressing passes the bomb on; whoever holds it when the
 * fuse ends is out. The holder's arc blinks faster and faster.
 */
class Pass : public GameMode {
 public:
  bool startsWithPrompt(Engine &) override { return true; }

  void gameStart(Engine &e) override {
    e.playerCount = clampOf<int>(e.cfg(P_PLAYERS), 2, MAX_PLAYERS);
    for (int i = 0; i < MAX_PLAYERS; i++) e.players[i].alive = i < e.playerCount;
    e.current = 0;
    fuse_ = 1;
    elapsed_ = 0;
    phase_ = 0;
  }

  void roundStart(Engine &e) override {
    const int lo = e.cfg(P_BOMB_MIN), hi = maxOf<int>(e.cfg(P_BOMB_MAX), lo);
    fuse_ = e.rng.range(lo * 1000, hi * 1000);
    elapsed_ = 0;
    phase_ = 0;
    passedAt_ = e.clock;
    e.dir = 1;
    e.resetCursor(arcStart(e, e.current));
  }

  /* The spark races faster as time runs out. */
  uint32_t period(Engine &) override {
    return 120 - 100 * (minOf(elapsed_, fuse_) / 16) / (fuse_ / 16 + 1);
  }

  void tick(Engine &e, uint32_t dt) override {
    elapsed_ += dt;
    phase_ += dt * 1000 / halfBlink();
    if (elapsed_ < fuse_) return;
    const int out = e.current;
    e.players[out].alive = false;
    e.emit(EV_BOOM, out);
    e.playFx(FX_BOOM, NX_MODE, CODE_AFTER_ROUND, out);
  }

  void press(Engine &e, uint8_t, uint32_t, bool) override {
    if (e.clock - passedAt_ < static_cast<uint32_t>(e.cfg(P_BOMB_LOCK))) return;
    const int from = e.current;
    e.players[from].hits++;
    e.players[from].attempts++;
    e.players[from].score++;  // successful passes
    e.current = nextAlive(e, from);
    passedAt_ = e.clock;
    e.overlay(FX_HIT, arcStart(e, e.current), e.current);
    e.emit(EV_PASS, e.current);
  }

  void resume(Engine &e, uint8_t) override {
    int alive = 0, last = 0;
    for (int i = 0; i < e.playerCount; i++) {
      if (e.players[i].alive) {
        alive++;
        last = i;
      }
    }
    if (alive <= 1) {
      e.players[last].roundsWon++;
      e.endGame(RES_PLAYER, last);
      return;
    }
    e.level++;
    e.prompt(nextAlive(e, e.current));
  }

  void render(Engine &e, Frame &f) override {
    const bool on = (phase_ / 1000) % 2 == 0;
    FxDraw warn;
    warn.style = e.cfg(fxParam(FX_WARN, FXF_STYLE));
    warn.color = e.color(fxParam(FX_WARN, FXF_COLOR));
    warn.duration = maxOf<int32_t>(e.cfg(fxParam(FX_WARN, FXF_MS)), 1);
    warn.t = e.clock % warn.duration;
    warn.speed = e.cfg(P_ANIM_SPEED);
    warn.intensity = e.cfg(P_ANIM_INTENSITY) * 35 / 100;

    const int count = aliveCount(e);
    int k = 0;
    for (int p = 0; p < e.playerCount; p++) {
      if (!e.players[p].alive) continue;
      const int from = k * RING_LEDS / count, to = (k + 1) * RING_LEDS / count;
      for (int i = from; i < to; i++) {
        if (p != e.current) f.ring[i] = dim(e.playerColor(p), 30);
        else if (on) f.ring[i] = e.playerColor(p);
        else f.ring[i] = brighten(dim(e.playerColor(p), 20), effectPixel(warn, i));
      }
      k++;
    }
    if (e.phase == PH_PLAY) e.drawCursor(f, e.color(P_C_CURSOR));
  }

  /* One pip per surviving player; the holder's pip blinks. */
  void strip(Engine &e, Frame &f) override {
    for (Rgb &s : f.strip) s = Rgb{0, 0, 0};
    int holder = 0, k = 0;
    for (int p = 0; p < e.playerCount; p++) {
      if (!e.players[p].alive) continue;
      if (p == e.current) holder = k;
      k++;
    }
    const int first = holder >= STRIP_LEDS ? holder - STRIP_LEDS + 1 : 0;
    const bool on = e.phase != PH_PLAY || (phase_ / 1000) % 2 == 0;
    k = 0;
    for (int p = 0; p < e.playerCount; p++) {
      if (!e.players[p].alive) continue;
      const int at = k++ - first;
      if (at < 0 || at >= STRIP_LEDS) continue;
      if (p != e.current) f.strip[at] = dim(e.playerColor(p), 60);
      else if (on) f.strip[at] = e.playerColor(p);
    }
  }

  /* The fuse is deliberately not reported. */
  void status(Engine &e, JsonWriter &w) override {
    w.num("holder", e.current);
    w.num("alive", aliveCount(e));
    w.num("round", e.level);
  }

 private:
  /* Half-period of the blink: 800 ms at the start, 80 ms at the end. */
  uint32_t halfBlink() const {
    const uint32_t done = minOf(elapsed_, fuse_);
    return 800 - 720 * (done / 16) / (fuse_ / 16 + 1);
  }
  static int aliveCount(Engine &e) {
    int n = 0;
    for (int i = 0; i < e.playerCount; i++) n += e.players[i].alive ? 1 : 0;
    return maxOf(n, 1);
  }
  static int nextAlive(Engine &e, int from) {
    for (int k = 1; k <= e.playerCount; k++) {
      const int p = (from + k) % e.playerCount;
      if (e.players[p].alive) return p;
    }
    return from;
  }
  static int arcStart(Engine &e, int player) {
    int k = 0;
    for (int p = 0; p < player; p++) k += e.players[p].alive ? 1 : 0;
    return k * RING_LEDS / aliveCount(e);
  }

  uint32_t fuse_ = 1, elapsed_ = 0, passedAt_ = 0, phase_ = 0;
};

/* ---------------------------------------------------------------- Team Survival */
class Team : public SingleTargetMode {
 public:
  bool startsWithPrompt(Engine &e) override { return e.playerCount > 1 && e.cfg(P_TEAM_HANDOFF); }

  void gameStart(Engine &e) override {
    e.playerCount = clampOf<int>(e.cfg(P_PLAYERS), 1, MAX_PLAYERS);
    turnAttempts_ = 0;
    turnPending_ = false;
  }

  void resume(Engine &e, uint8_t code) override {
    switch (code) {
      case CODE_LEVEL:
        e.playFx(FX_LEVEL, NX_MODE, CODE_NEXT);
        break;
      case CODE_NEXT:
        if (turnPending_) handOver(e);
        else e.beginRound();
        break;
      case CODE_TURN:
        handOver(e);
        break;
      default:
        SingleTargetMode::resume(e, code);
        break;
    }
  }

  void strip(Engine &e, Frame &f) override { e.stripLives(f, 0, e.playerColor(e.current)); }

  void status(Engine &e, JsonWriter &w) override {
    w.num("stage", e.level);
    w.num("turnAttempts", turnAttempts_);
    w.num("turnLength", e.cfg(P_TEAM_TURN));
  }

 protected:
  void onHit(Engine &e, uint8_t player) override {
    e.hit(player, e.cfg(P_POINTS), e.cursor);
    const bool levelled = e.levelProgress();
    if (levelled) e.players[0].score += e.cfg(P_TEAM_BONUS) * (e.level - 1);
    if (e.checkWinScore(player)) return;
    finishAttempt(e, levelled);
  }
  void fail(Engine &e, uint8_t player) override {
    e.miss(player, MISS_LIFE | MISS_PENALTY, e.cursor);
    if (e.active) finishAttempt(e, false);
  }

 private:
  void finishAttempt(Engine &e, bool levelled) {
    const int turn = e.cfg(P_TEAM_TURN);
    turnPending_ = false;
    if (turn && e.playerCount > 1 && ++turnAttempts_ >= turn) {
      turnAttempts_ = 0;
      turnPending_ = true;
    }
    settle(e, levelled ? CODE_LEVEL : (turnPending_ ? CODE_TURN : CODE_TARGET));
  }

  void handOver(Engine &e) {
    turnPending_ = false;
    const int next = (e.current + 1) % e.playerCount;
    if (e.cfg(P_TEAM_HANDOFF)) {
      e.prompt(next);  // the next player presses when ready
      return;
    }
    e.current = next;
    e.beginRound();
    e.overlayRaw(FXS_PULSE, e.playerColor(next), 600, e.cursor, 101);
  }

  int turnAttempts_ = 0;
  bool turnPending_ = false;
};

Versus versus;
Pass pass;
Team team;

}  // namespace

GameMode &versusMode() { return versus; }
GameMode &passMode() { return pass; }
GameMode &teamMode() { return team; }

}  // namespace cy
