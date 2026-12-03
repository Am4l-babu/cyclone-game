/* Classic Cyclone, Endless, Sudden Death and Last Millisecond (precision). */
#include "game_modes.h"

namespace cy {
namespace {

/* Colour for the n-th block of six on a rotating progress strip. */
Rgb blockColor(Engine &e, int block, int i) {
  if (block == 0) return e.levelColor(i + 1);
  return hsvRainbow(static_cast<uint8_t>(block * 43 + 96 + i * 6), 255, 255);
}

/* Streak shown as up to six pips; the colour changes every six hits. */
void stripStreak(Engine &e, Frame &f) {
  const int streak = e.players[0].streak;
  const int lit = streak ? (streak - 1) % STRIP_LEDS + 1 : 0;
  const int block = streak ? (streak - 1) / STRIP_LEDS : 0;
  const Rgb c = block == 0 ? e.color(P_C_PROGRESS)
                           : hsvRainbow(static_cast<uint8_t>(block * 43 + 96), 255, 255);
  Engine::stripPips(f, lit, c);
}

/* ---------------------------------------------------------------- Classic */
/* The v1 rules, unchanged: six levels, wide target on 1-2, exact on 3-6. */
class Classic : public GameMode {
 public:
  void roundStart(Engine &e) override {
    const int spot = static_cast<int>(e.rng.below(RING_LEDS - 6)) + 3;
    const int width = e.level <= 2 ? 3 : 1;
    e.clearTargets();
    e.setTarget(0, width == 3 ? spot - 1 : spot, width);
    e.dir = 1;
    e.resetCursor(0);
    e.overlay(FX_TARGET, e.targets[0].start);  // "None" by default
  }
  uint32_t period(Engine &e) override { return e.cfg(P_L1 + clampOf<int>(e.level, 1, 6) - 1); }

  void press(Engine &e, uint8_t, uint32_t, bool) override {
    Player &p = e.players[0];
    const Target &t = e.targets[0];
    const bool success = inZone(e.cursor, t.start, t.width);
    p.attempts++;
    if (success) {
      p.hits++;
      p.streak++;
      p.bestStreak = maxOf(p.bestStreak, p.streak);
      p.score = e.level;  // score = levels completed
      e.emit(EV_HIT);
      e.overlay(FX_HIT, e.cursor);
    } else {
      e.emit(EV_MISS);
      e.overlay(FX_MISS, e.cursor);
    }
    e.freeze(e.cfg(P_HIT_PAUSE), NX_MODE, success ? CODE_HIT : CODE_FAIL);
  }

  void resume(Engine &e, uint8_t code) override {
    if (code == CODE_HIT) {
      e.emit(EV_LEVEL);
      e.playFx(FX_LEVEL, NX_MODE, CODE_NEXT);
    } else if (code == CODE_FAIL) {
      e.endGame(RES_LOSE);
    } else if (e.level >= 6) {
      e.endGame(RES_WIN);
    } else {
      e.level++;
      e.beginRound();
    }
  }

  void render(Engine &e, Frame &f) override {
    const Target &t = e.targets[0];
    if (t.active)
      e.drawZone(f, t.start, t.width, e.styled(e.color(P_C_TARGET)), 180, 140);
    e.drawCursor(f, e.color(P_C_CURSOR));
  }

  void strip(Engine &e, Frame &f) override {
    for (int i = 0; i < STRIP_LEDS; i++) {
      if (i >= e.level) f.strip[i] = Rgb{0, 0, 0};
      else f.strip[i] = e.cfg(P_PROG_STYLE) ? e.color(P_C_PROGRESS) : e.levelColor(i + 1);
    }
  }
};

/* ---------------------------------------------------------------- Endless */
class Endless : public SingleTargetMode {
 public:
  void strip(Engine &e, Frame &f) override {
    if (e.recentLifeLoss()) {
      e.stripLives(f, 0, e.color(P_C_PROGRESS));
      return;
    }
    const int lit = (e.level - 1) % STRIP_LEDS + 1;
    const int block = (e.level - 1) / STRIP_LEDS;
    for (int i = 0; i < STRIP_LEDS; i++) {
      if (i >= lit) f.strip[i] = Rgb{0, 0, 0};
      else f.strip[i] = e.cfg(P_PROG_STYLE) ? e.color(P_C_PROGRESS) : blockColor(e, block, i);
    }
  }

 protected:
  void onLevel(Engine &e) override { settle(e, CODE_LEVEL); }
};

/* ---------------------------------------------------------------- Sudden Death */
class Sudden : public SingleTargetMode {
 public:
  uint32_t period(Engine &e) override { return e.rampPeriod(e.players[0].hits); }
  void strip(Engine &e, Frame &f) override { stripStreak(e, f); }

 protected:
  void fail(Engine &e, uint8_t player) override {
    if (e.miss(player, MISS_NONE, e.cursor)) e.endGame(RES_LOSE);
    else settle(e, CODE_TARGET);  // only a shield gets a second chance
  }
};

/* ---------------------------------------------------------------- Last Millisecond */
/*
 * The press is judged in milliseconds against the middle of the time the cursor
 * spends on the target LED, not just by which LED it was on.
 */
class Precision : public SingleTargetMode {
 public:
  uint32_t period(Engine &e) override { return e.rampPeriod(e.players[0].hits); }

  uint32_t window(Engine &e) {
    return Engine::ramp(e.cfg(P_PREC_WINDOW), e.cfg(P_PREC_MINWIN), e.cfg(P_PREC_SHRINK),
                        e.players[0].hits) +
           e.widthBonus() * e.periodNow();
  }

  void press(Engine &e, uint8_t player, uint32_t pressClock, bool collected) override {
    const Target &t = e.targets[0];
    if (!t.active) return;
    const int per = e.periodNow();
    int d = wrapRing((e.cursor - t.start) * e.dir);
    if (d > RING_LEDS / 2) d -= RING_LEDS;
    const int32_t delta =
        d * per + static_cast<int32_t>(pressClock - e.lastStep) - per / 2;
    const int32_t err = absOf(delta);
    const int32_t win = window(e);
    const int32_t half = win / 2;
    const bool success = err <= half;
    if (!success && collected) return;

    e.shot.valid = true;
    e.shot.hit = success;
    e.shot.perfect = success && err <= win * e.cfg(P_PREC_PERFECT) / 200;
    e.shot.deltaMs = clampOf<int32_t>(delta, -30000, 30000);
    e.shot.accuracy = success ? 100 - err * 100 / (half + 1) : 0;
    e.shot.at = e.now;

    if (!success) {
      fail(e, player);
      return;
    }
    e.players[player].accSum += e.shot.accuracy;
    const int32_t points = e.cfg(P_POINTS);
    int32_t total = points * (e.shot.perfect ? e.cfg(P_PREC_MULT) : 1);
    total += points * e.shot.accuracy * e.cfg(P_PREC_BONUS) / 10000;
    e.hit(player, total, e.cursor);
    if (e.shot.perfect) {
      e.emit(EV_PERFECT, player);
      e.overlayRaw(FXS_SPARKLE, e.color(P_C_PERFECT), 400, e.cursor, FX_HIT);
    }
    const bool levelled = e.levelProgress();
    if (e.checkWinScore(player)) return;
    if (levelled) onLevel(e);
    else settle(e, CODE_TARGET);
  }

  void render(Engine &e, Frame &f) override {
    const Target &t = e.targets[0];
    if (t.active) {
      /* Dim shoulders show how far the timing window reaches. */
      const int per = e.periodNow();
      const int reach = static_cast<int>(window(e)) / 2 - per / 2;
      const int side = reach > 0 ? minOf((reach + per - 1) / per, 4) : 0;
      for (int k = 1; k <= side; k++) {
        const Rgb c = dim(e.color(P_C_TARGET), 45);
        f.ring[wrapRing(t.start - k)] = c;
        f.ring[wrapRing(t.start + k)] = c;
      }
      const bool perfect = e.phase == PH_FREEZE && e.shot.valid && e.shot.perfect;
      f.ring[t.start] = perfect ? e.color(P_C_PERFECT) : e.styled(e.color(P_C_TARGET));
    }
    e.drawCursor(f, e.color(P_C_CURSOR));
  }

  void strip(Engine &e, Frame &f) override {
    if (e.shot.valid && e.now - e.shot.at < 1200) {
      if (e.shot.hit)
        Engine::stripBar(f, e.shot.accuracy, 100,
                         e.color(e.shot.perfect ? P_C_PERFECT : P_C_PROGRESS));
      else
        e.stripLives(f, 0, Rgb{255, 0, 0});
      return;
    }
    stripStreak(e, f);
    if (e.players[0].lives == 1 && e.blinkOn(250)) f.strip[STRIP_LEDS - 1] = Rgb{255, 0, 0};
  }

 protected:
  void newTarget(Engine &e) override {
    e.targets[0].active = false;
    const int start = e.placeZone(1, 6);
    e.setTarget(0, start, 1);
    lapSteps_ = 0;
    e.overlay(FX_TARGET, start);
  }
  void fail(Engine &e, uint8_t player) override {
    if (!e.shot.valid || e.now - e.shot.at > 0) {  // lap allowance ran out
      e.shot.valid = true;
      e.shot.hit = e.shot.perfect = false;
      e.shot.accuracy = 0;
      e.shot.deltaMs = 0;
      e.shot.at = e.now;
    }
    SingleTargetMode::fail(e, player);
  }
};

Classic classic;
Endless endless;
Sudden sudden;
Precision precision;

}  // namespace

GameMode &classicMode() { return classic; }
GameMode &endlessMode() { return endless; }
GameMode &suddenMode() { return sudden; }
GameMode &precisionMode() { return precision; }

}  // namespace cy
