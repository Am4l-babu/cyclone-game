/* Rules, scoring, progression and game-over conditions of every new mode. */
import { test } from "node:test";
import assert from "node:assert/strict";
import { createDevice, inZone, wrap, MODES } from "./harness.mjs";

/* A device in `mode` with power-ups off so only the mode's own rules act. */
function inMode(mode, settings = {}, options) {
  const d = createDevice(options);
  d.mode(mode);
  const values = { ...settings };
  if (mode !== "passbomb" && mode !== "classic") values["powerup.enable"] = 0;
  if (Object.keys(values).length) d.set(values);
  return d;
}
const stats = (d, mode) => d.get("/api/scores").json.modes[MODES.indexOf(mode)];
const events = (d, since = 0) => d.state({ since }).events.map((e) => e[1]);
function hitAndContinue(d, index) {
  assert.ok(d.hit(index), "found the target");
  d.resume();
}
function missAndContinue(d, source) {
  assert.ok(d.miss(source), "found a non-target LED");
  d.resume();
}

test("every mode starts, runs, stops, resets and switches cleanly", () => {
  const d = createDevice();
  for (const mode of MODES) {
    d.mode(mode);
    assert.equal(d.phase(), "attract", mode);
    d.play();
    assert.equal(d.peek("active"), 1, mode);
    assert.equal(d.state().modeKey, mode);
    d.tick(1500, 3);
    d.post("/api/stop");
    assert.equal(d.phase(), "attract", mode);
    d.play();
    d.post("/api/reset");
    assert.equal(d.state().result.kind, "none", mode);
    assert.equal(d.state().score, 0, mode);
    /* switching during a game stops it */
    d.play();
    d.mode(MODES[(MODES.indexOf(mode) + 1) % MODES.length]);
    assert.equal(d.phase(), "attract", mode);
    assert.equal(d.peek("active"), 0, mode);
  }
  for (const mode of MODES) assert.equal(stats(d, mode).games, 0, "stopped games are not recorded");
});

test("a game left alone in any mode never gets stuck", () => {
  for (const mode of MODES) {
    const d = inMode(mode);
    d.play();
    /* Idle for five minutes, pressing only to answer hand-over prompts. */
    for (let t = 0; t < 300000; t += 20) {
      if (d.phase() === "prompt") d.press();
      d.tick(20, 4);
    }
    const s = d.state();
    assert.ok(s.speed >= 5 && s.speed <= 2000, mode);
    d.post("/api/stop");
    assert.equal(d.phase(), "attract", mode);
  }
});

/* ---------------------------------------------------------------- Endless */
test("endless: continues past six levels, speeds up, narrows, ends on the first miss", () => {
  const d = inMode("endless");
  d.play();
  const speeds = [], widths = [];
  for (let level = 1; level <= 14; level++) {
    assert.equal(d.peek("level"), level);
    speeds.push(d.peek("period"));
    widths.push(d.targets()[0].width);
    if (level === 7) assert.equal(d.frame().strip.filter((c) => c.some(Boolean)).length, 1);
    if (level === 6) assert.equal(d.frame().strip.filter((c) => c.some(Boolean)).length, 6);
    hitAndContinue(d, 0);
  }
  assert.equal(speeds[0], 90);
  speeds.reduce((a, b) => { assert.ok(b <= a && b >= 15); return b; });
  assert.ok(speeds[13] < speeds[0] / 2);
  assert.deepEqual([widths[0], widths[3], widths[6], widths[13]], [3, 2, 1, 1]);
  d.miss();
  d.waitPhase("attract");
  assert.equal(d.result(), "lose");
  const r = stats(d, "endless");
  assert.deepEqual([r.bestLevel, r.bestStreak], [14, 14], "completed levels and longest run");
  assert.ok(r.bestScore >= 1400);
});

test("endless: winning score and game duration end the game", () => {
  let d = inMode("endless", { "win.score": 200, "combo.step": 0 });
  d.play();
  hitAndContinue(d);
  d.hit();
  d.waitPhase("attract");
  assert.equal(d.result(), "win");
  assert.equal(d.state().score, 200);

  d = inMode("endless", { duration: 3 });
  d.play();
  d.tick(2990);
  assert.equal(d.peek("active"), 1);
  assert.ok(d.state().timeLeft <= 20);
  d.tick(20);
  assert.equal(d.result(), "timeup");
});

/* ---------------------------------------------------------------- Sudden Death */
test("sudden death: each hit scores and speeds up; one miss is fatal", () => {
  const d = inMode("sudden", { "combo.step": 0 });
  d.play();
  let last = d.peek("period");
  for (let i = 1; i <= 12; i++) {
    hitAndContinue(d);
    assert.equal(d.state().score, 100 * i);
    assert.equal(d.state().streak, i);
    assert.ok(d.peek("period") <= last);
    last = d.peek("period");
  }
  assert.ok(last < 80);
  d.miss();
  assert.equal(d.peek("active"), 0);
  assert.equal(d.result(), "lose");
  assert.equal(stats(d, "sudden").bestStreak, 12);
  assert.equal(stats(d, "endless").games, 0, "records are kept per mode");
});

test("sudden death: new targets always appear ahead of the cursor", () => {
  const d = inMode("sudden", { "hit.pause": 0 });
  d.play();
  for (let i = 0; i < 60; i++) {
    hitAndContinue(d);
    const [t] = d.targets();
    assert.ok(wrap(t.start - d.cursor()) >= 5, "room to react");
  }
});

/* ---------------------------------------------------------------- Last Millisecond */
/* Press when the cursor is `offset` ms from the middle of its stay on the target. */
function timedPress(d, offset) {
  const [t] = d.targets();
  const period = d.peek("period");
  const mid = Math.floor(period / 2);
  const steps = Math.floor((mid + offset) / period);
  const into = mid + offset - steps * period;
  assert.ok(d.until(() => d.phase() === "play" && d.cursor() === wrap(t.start + steps) &&
    d.peek("clock") - d.peek("lastStep") === into), "reached the moment");
  d.press();
  return d.state().shot;
}

test("precision: accuracy is measured in milliseconds", () => {
  const d = inMode("precision", { "speed.start": 100, "speed.ramp": 0, "prec.window": 180,
    "prec.shrink": 0, "prec.perfect": 40, "prec.bonus": 100, "prec.mult": 3, "combo.step": 0 });
  d.play();
  let shot = timedPress(d, 0);
  assert.deepEqual([shot.hit, shot.perfect, shot.deltaMs, shot.accuracy], [true, true, 0, 100]);
  assert.equal(d.state().score, 400, "100 x3 perfect + 100% bonus");
  d.resume();

  shot = timedPress(d, 60);
  assert.deepEqual([shot.hit, shot.perfect, shot.deltaMs], [true, false, 60]);
  assert.ok(shot.accuracy > 20 && shot.accuracy < 50);
  assert.equal(d.state().score, 400 + 100 + shot.accuracy);
  d.resume();

  /* early: the cursor is still on the previous LED but inside the window */
  shot = timedPress(d, -80);
  assert.deepEqual([shot.hit, shot.deltaMs], [true, -80]);
  d.resume();

  shot = timedPress(d, 110);
  assert.deepEqual([shot.hit, shot.accuracy], [false, 0]);
  assert.equal(d.state().lives, 2);
});

test("precision: the window shrinks, three misses end it, precision percentage is stored", () => {
  const d = inMode("precision", { "speed.start": 100, "speed.ramp": 0, "prec.window": 200,
    "prec.shrink": 20, "prec.minwindow": 40 });
  d.play();
  assert.equal(timedPress(d, 90).hit, true);
  d.resume();
  assert.equal(timedPress(d, 90).hit, false, "window is now 160 ms");
  d.resume();
  for (let i = 0; i < 3; i++) { assert.equal(timedPress(d, 0).hit, true); d.resume(); }
  for (let i = 0; i < 2; i++) { d.miss(); d.resume(); }
  d.waitPhase("attract");
  assert.equal(d.result(), "lose");
  const r = stats(d, "precision");
  assert.equal(r.attempts, 7);
  assert.ok(r.bestAccuracy > 35 && r.bestAccuracy < 70, String(r.bestAccuracy));
});

/* ---------------------------------------------------------------- Memory Lock */
const CYAN = "0,255,255";

test("memory: the target shows, vanishes, and must be remembered", () => {
  const d = inMode("memory", { "memory.show": 2000, "memory.ramp": 25, "memory.showmin": 300 });
  d.play();
  const [t] = d.targets();
  const lit = () => d.frame().ring.filter((c, i) => inZone(i, t.start, t.width) &&
    i !== d.cursor() && c[0] === 0 && c[1] > 100 && c[2] > 100).length;
  assert.ok(lit() >= 2, "visible");
  assert.equal(d.state().extra.revealing, true);
  d.press();
  d.miss();
  assert.equal(d.state().lives, 3, "presses are ignored while it is visible");
  assert.equal(d.state().players[0].attempts, 0);
  d.until(() => !d.state().extra.revealing, 3000, 5);
  for (let i = 0; i < 24; i++) { d.tick(d.peek("period")); assert.equal(lit(), 0, "hidden"); }
  assert.ok(d.hit(0));
  assert.equal(d.state().score, 100);
  assert.equal(d.peek("level"), 2);
  d.tick(1);
  assert.ok(lit() >= 2, "the answer is shown after the press");
  d.resume();
  const from = d.peek("clock");
  d.until(() => !d.state().extra.revealing, 3000);
  const shown = d.peek("clock") - from;
  assert.ok(shown >= 1495 && shown <= 1505, "level 2 reveal is 25% shorter: " + shown);
});

test("memory: wrong presses and expired laps cost lives; decoys appear", () => {
  const d = inMode("memory", { "memory.decoys": 3, laps: 2 });
  d.play();
  assert.equal(d.targets().length, 4);
  assert.equal(d.targets().filter((t) => t.owner === 1).length, 3);
  const hidden = () => d.until(() => d.phase() === "play" && !d.state().extra.revealing, 9000, 5);
  hidden();
  const decoy = d.targets().find((t) => t.owner === 1);
  assert.ok(d.pressAt((c) => c === decoy.start));
  assert.equal(d.state().lives, 2, "a decoy is wrong");
  d.resume();
  hidden();
  d.tick(48 * 100 + 50, 2);
  assert.equal(d.state().lives, 1, "two laps without pressing");
  d.resume();
  hidden();
  d.miss();
  assert.equal(d.result(), "lose");
});

/* ---------------------------------------------------------------- Target Rush */
test("rush: sequences, simultaneous targets and bonuses", () => {
  const d = inMode("rush", { "rush.targets": 3, "rush.sequence": 4, "rush.bonus": 1000,
    "rush.perfect": 300, "combo.step": 0, "rush.life": 15000 });
  d.play();
  assert.equal(d.targets().length, 3);
  for (let i = 0; i < 4; i++) {
    assert.equal(d.state().extra.sequenceHits, i);
    assert.ok(d.targets().length <= 4 - i, "never more targets than still needed");
    assert.ok(d.hit());
  }
  assert.equal(d.state().score, 400 + 1000 + 300);
  assert.equal(d.peek("level"), 2);
  d.resume();
  assert.equal(d.state().extra.sequenceHits, 0);
  assert.equal(d.targets().length, 3);
  d.miss();
  assert.equal(d.state().lives, 2);
  for (let i = 0; i < 4; i++) d.hit();
  assert.equal(d.state().score, 1700 + 400 + 2000, "no perfect bonus after a miss");
  d.resume();
  d.tick(31000, 5);
  d.waitPhase("attract");
  assert.equal(d.result(), "lose", "the sequence timer ran out");
  assert.equal(stats(d, "rush").extra, 2);
});

test("rush: targets expire and move, lifetime shrinks with the level", () => {
  const d = inMode("rush", { "rush.targets": 1, "rush.life": 2000, "rush.lifemin": 500,
    "rush.sequence": 2, "combo.step": 0, "rush.time": 60 });
  d.play();
  const first = d.targets()[0].start;
  d.tick(1990, 2);
  assert.equal(d.targets()[0].start, first);
  d.tick(20, 2);
  assert.notEqual(d.targets()[0].start, first);
  assert.ok(events(d).includes("miss"));
  assert.equal(d.state().lives, 3, "an expiry costs no life");
  d.hit(); d.hit(); d.resume();
  const second = d.targets()[0].start;
  d.tick(1850, 2);
  assert.notEqual(d.targets()[0].start, second, "level 2 targets live 1800 ms");
});

/* ---------------------------------------------------------------- Safe Zone */
const zonesOf = (d) => d.state().extra.zones;
const pressZone = (d, kind) => d.pressAt((c) => zonesOf(d)[c] === kind);

test("safe zone: green scores, red costs a life, dark costs points only", () => {
  const d = inMode("safe", { "zone.move": 20000, "zone.capture": 0, "combo.step": 0,
    penalty: 25, "hit.pause": 0, "hazard.count": 2, "hazard.size": 3 });
  d.play();
  const z = zonesOf(d);
  assert.equal([...z].filter((c) => c === "1").length, 10);
  assert.equal([...z].filter((c) => c === "2").length, 6);
  assert.ok(pressZone(d, "1"));
  assert.equal(d.state().score, 100);
  assert.notEqual(zonesOf(d), z, "zones move after a capture");
  assert.ok(pressZone(d, "0"));
  assert.deepEqual([d.state().score, d.state().lives, d.state().streak], [75, 3, 0]);
  for (let lives = 2; lives >= 0; lives--) {
    assert.ok(pressZone(d, "2"));
    assert.equal(d.peek("lives"), lives);
  }
  assert.equal(d.result(), "lose");
});

test("safe zone: zones move, shrink, and idling costs lives", () => {
  const d = inMode("safe", { "zone.move": 3000, "zone.capture": 5, "level.hits": 1,
    "hit.pause": 0 });
  d.play();
  const start = zonesOf(d);
  d.tick(2990, 2);
  assert.equal(zonesOf(d), start);
  d.tick(20, 2);
  assert.notEqual(zonesOf(d), start);
  d.tick(2100, 2);
  assert.equal(d.state().lives, 2, "no capture within 5 s");
  const safeCount = () => [...zonesOf(d)].filter((c) => c === "1").length;
  const before = safeCount();
  for (let i = 0; i < 8; i++) pressZone(d, "1");
  assert.ok(safeCount() < before, `${safeCount()} < ${before}`);
  d.tick(40000, 5);
  d.waitPhase("attract");
  assert.equal(d.result(), "lose");
  assert.ok(stats(d, "safe").bestTimeMs > 10000, "survival time recorded");
});

/* ---------------------------------------------------------------- Reverse */
test("reverse: turns on hits and on a random timer", () => {
  const d = inMode("reverse", { "reverse.mode": 1, "reverse.rapid": 0, "hit.pause": 0 });
  d.play();
  d.tick(9000, 3);
  assert.equal(d.peek("dir"), 1, "on-hit mode never turns by itself");
  d.hit();
  assert.equal(d.peek("dir"), -1);
  const c = d.cursor();
  d.tick(d.peek("period"));
  assert.equal(d.cursor(), wrap(c - 1));
  d.hit();
  assert.equal(d.peek("dir"), 1);

  const t = inMode("reverse", { "reverse.mode": 0, "reverse.min": 1000, "reverse.max": 1500,
    "reverse.rapid": 0 });
  t.play();
  const turns = [];
  let dir = t.peek("dir");
  for (let ms = 0; ms < 12000; ms++) {
    t.tick(1);
    if (t.peek("dir") !== dir) { turns.push(t.peek("clock")); dir = t.peek("dir"); }
  }
  assert.ok(turns.length >= 7);
  for (let i = 1; i < turns.length; i++) {
    const gap = turns[i] - turns[i - 1];
    assert.ok(gap >= 999 && gap <= 1501, "gap " + gap);
  }
  assert.ok(events(t).includes("reverse"));
});

test("reverse: rapid changes and lives", () => {
  const d = inMode("reverse", { "reverse.mode": 0, "reverse.min": 2000, "reverse.max": 2000,
    "reverse.rapid": 100 });
  d.play();
  let dir = d.peek("dir"), quick = 0, last = 0;
  for (let ms = 0; ms < 10000; ms++) {
    d.tick(1);
    if (d.peek("dir") !== dir) {
      if (last && d.peek("clock") - last <= 501) quick++;
      last = d.peek("clock");
      dir = d.peek("dir");
    }
  }
  assert.ok(quick >= 2);
  for (let i = 0; i < 3; i++) missAndContinue(d);
  d.waitPhase("attract");
  assert.equal(d.result(), "lose");
});

/* ---------------------------------------------------------------- Time Bomb */
test("time bomb: captures add time, misses remove it, the cursor accelerates", () => {
  const d = inMode("bomb", { fuse: 20, "fuse.add": 4, "fuse.sub": 6, "fuse.captures": 50,
    "speed.start": 100, "speed.min": 20 });
  d.play();
  assert.equal(d.state().timeKind, "fuse");
  assert.equal(d.peek("period"), 100);
  d.tick(10000, 5);
  assert.ok(Math.abs(d.state().timeLeft - 10000) <= 5);
  assert.equal(d.peek("period"), 60, "half the fuse, half way to full speed");
  let before = d.peek("timeLeft");
  let at = d.peek("clock");
  d.hit();
  assert.ok(Math.abs(d.peek("timeLeft") - (before + 4000 - (d.peek("clock") - at))) <= 2);
  before = d.peek("timeLeft");
  at = d.peek("clock");
  d.miss();
  assert.ok(Math.abs(d.peek("timeLeft") - (before - 6000 - (d.peek("clock") - at))) <= 2);
});

test("time bomb: zero explodes; enough captures defuse it", () => {
  let d = inMode("bomb", { fuse: 6, "fuse.warn": 3 });
  d.play();
  assert.equal(d.state().extra.warning, false);
  d.tick(3100, 5);
  assert.equal(d.state().extra.warning, true);
  d.tick(2880, 5);
  assert.equal(d.peek("active"), 1);
  d.tick(40, 5);
  assert.equal(d.result(), "lose");
  assert.ok(events(d).includes("boom"));
  assert.equal(d.phase(), "effect");

  d = inMode("bomb", { "fuse.captures": 4 });
  d.play();
  for (let i = 0; i < 4; i++) d.hit();
  assert.equal(d.result(), "win");
  const r = stats(d, "bomb");
  assert.equal(r.extra, 1);
  assert.ok(r.bestTimeMs > 0);

  d = inMode("bomb", { "fuse.captures": 0, "win.score": 200 });
  d.play();
  d.hit(); d.hit();
  assert.equal(d.result(), "win", "score goal");
});

/* ---------------------------------------------------------------- Target Hunt */
test("hunt: the target jumps or drifts on a timer", () => {
  const d = inMode("hunt", { "hunt.move": 1000, laps: 0 });
  d.play();
  let last = d.targets()[0].start;
  let movedAt = 0;
  for (let i = 0; i < 6; i++) {
    assert.ok(d.until(() => d.targets()[0].start !== last, 1100));
    const now = d.targets()[0].start;
    const gap = d.peek("clock") - movedAt;
    assert.ok(gap >= 999 && gap <= 1002, "moves every second: " + gap);
    assert.ok(Math.min(wrap(now - last), wrap(last - now)) >= 4, "a clear jump");
    last = now;
    movedAt = d.peek("clock");
  }
  const s = inMode("hunt", { "hunt.move": 2000, "hunt.style": 1, laps: 0 });
  s.play();
  last = s.targets()[0].start;
  let moves = 0;
  for (let i = 0; i < 4000; i++) {
    s.tick(1);
    const now = s.targets()[0].start;
    if (now !== last) {
      assert.ok(wrap(now - last) === 1 || wrap(last - now) === 1, "one LED at a time");
      moves++;
      last = now;
    }
  }
  assert.ok(moves >= 7);
});

test("hunt: escapes after the allowed rotations; early catches earn more", () => {
  const d = inMode("hunt", { laps: 2, "speed.start": 50, "speed.ramp": 0, "combo.step": 0 });
  d.play();
  d.hit();
  const early = d.state().score;
  assert.ok(early > 100 && early <= 150);
  d.resume();
  d.tick(48 * 50 - 100, 2);
  assert.equal(d.state().lives, 3);
  d.tick(150, 2);
  assert.equal(d.state().lives, 2, "escaped");
  d.resume();
  d.tick(2 * 48 * 50 + 600, 2);
  d.waitPhase("attract");
  assert.equal(d.result(), "lose");

  const m = inMode("hunt", { "hunt.misslife": 0, penalty: 10 });
  m.play();
  m.miss();
  assert.equal(m.state().lives, 3);
});

/* ---------------------------------------------------------------- Combo */
test("combo: multiplier grows, milestones fire, a miss resets", () => {
  const d = inMode("combo", { "combo.step": 3, "combo.max": 3, "speed.start": 100,
    "speed.ramp": 10 });
  d.play();
  const gains = [];
  for (let i = 0; i < 10; i++) {
    const before = d.state().score;
    hitAndContinue(d);
    gains.push(d.state().score - before);
  }
  assert.deepEqual(gains, [100, 100, 100, 200, 200, 200, 300, 300, 300, 300]);
  assert.ok(d.peek("period") < 50, "speed follows the combo");
  assert.ok(events(d).includes("combo"));
  d.miss();
  assert.deepEqual([d.state().streak, d.state().lives], [0, 2]);
  assert.equal(d.peek("period"), 100);
  d.resume();
  const before = d.state().score;
  hitAndContinue(d);
  assert.equal(d.state().score - before, 100);
  d.miss(); d.resume(); d.miss();
  assert.equal(d.result(), "lose");
  assert.equal(stats(d, "combo").bestStreak, 10);
});

test("combo without life loss is time limited", () => {
  const d = inMode("combo", { "combo.misslife": 0 });
  d.play();
  for (let i = 0; i < 6; i++) missAndContinue(d);
  assert.equal(d.state().lives, 3);
  assert.equal(d.state().timeKind, "time");
  d.tick(61000, 10);
  assert.equal(d.result(), "timeup");
});

/* ---------------------------------------------------------------- Head-to-Head */
function turn(d, results, source = -1) {
  const seen = [];
  for (const ok of results) {
    assert.ok(d.waitPhase("play"));
    seen.push({ target: d.targets()[0].start, speed: d.peek("period"), dir: d.peek("dir") });
    if (ok) d.hit(0, source);
    else d.miss(source);
  }
  return seen;
}

test("head-to-head hot-seat: identical turns, one button, winner decided", () => {
  const d = inMode("versus", { "match.rounds": 3, "match.attempts": 4, "match.wins": 2 });
  d.post("/api/players", { p1: "Asha", p2: "Ben" });
  d.press();
  assert.equal(d.phase(), "prompt");
  assert.equal(d.press(1), false, "player 2 cannot start player 1's turn");
  for (let round = 1; round <= 2; round++) {
    assert.equal(d.state().extra.round, round);
    assert.equal(d.peek("current"), 0);
    d.press();
    assert.ok(d.waitPhase("play"));
    assert.equal(d.cursor(), d.peek("dir") > 0 ? 0 : 23);
    assert.equal(d.press(1), false);
    const one = turn(d, [true, true, true, true]);
    assert.ok(d.waitPhase("prompt"));
    assert.equal(d.peek("current"), 1);
    d.press();
    assert.ok(d.waitPhase("play"));
    assert.equal(d.cursor(), d.peek("dir") > 0 ? 0 : 23);
    const two = turn(d, [true, false, false, true], 1);
    assert.deepEqual(two, one, "same targets, speeds and direction");
    d.until(() => ["prompt", "attract"].includes(d.phase()));
  }
  assert.equal(d.phase(), "attract", "first to two rounds");
  const s = d.state();
  assert.equal(s.result.kind, "player");
  assert.equal(s.result.winnerName, "Asha");
  const scores = d.get("/api/scores").json;
  assert.equal(scores.versus.player1, 1);
  assert.equal(scores.recent[0].name, "Asha");
  assert.ok(scores.recent[0].score > scores.recent[0].score2);
});

test("head-to-head: equal play is a draw", () => {
  const d = inMode("versus", { "match.rounds": 1, "match.attempts": 2 });
  d.press();
  for (let p = 0; p < 2; p++) {
    assert.ok(d.waitPhase("prompt"));
    d.press();
    turn(d, [false, false]);
  }
  d.waitPhase("attract");
  assert.equal(d.result(), "draw");
  assert.equal(d.get("/api/scores").json.versus.draws, 1);
});

test("head-to-head browser mode: both play at once on mirrored targets", () => {
  const d = inMode("versus", { "match.type": 1, "match.rounds": 1, "match.attempts": 3 });
  d.press();
  d.press(1);
  assert.ok(d.waitPhase("play"));
  let [a, b] = d.targets();
  assert.deepEqual([a.owner, b.owner], [0, 1]);
  assert.equal(wrap(b.start - a.start), 12);
  /* changing the match type mid-game must not affect the running match */
  d.set({ "match.type": 0, "match.attempts": 1 });
  const firstSeen = [[], []];
  for (let i = 0; i < 3; i++) {
    firstSeen[0].push(d.targets().find((t) => t.i === 0).start);
    assert.ok(d.hit(0, -1), "the physical button is player 1");
  }
  for (let i = 0; i < 3; i++) {
    const t = d.targets().find((x) => x.i === 1);
    firstSeen[1].push(wrap(t.start - 12));
    assert.ok(d.miss(1));
  }
  assert.deepEqual(firstSeen[1], firstSeen[0]);
  d.waitPhase("attract");
  assert.equal(d.result(), "player");
  assert.equal(d.peek("winner"), 0);
});

/* ---------------------------------------------------------------- Pass the Bomb */
test("pass the bomb: passing, elimination and a last player standing", () => {
  const d = inMode("passbomb", { players: 4, "bomb.min": 5, "bomb.max": 5, "bomb.lock": 400 });
  d.post("/api/players", { p3: "Cara" });
  d.press();
  const order = [];
  const eliminated = [];
  for (let round = 1; round <= 3; round++) {
    assert.ok(d.waitPhase("prompt"));
    order.push(d.peek("current"));
    d.press();
    assert.ok(d.waitPhase("play"));
    assert.equal(d.state().timeLeft, null, "the fuse is secret");
    const holder = d.peek("current");
    d.press();
    assert.equal(d.peek("current"), holder, "locked out right after the hand-over");
    d.tick(401);
    d.press();
    const next = d.peek("current");
    assert.notEqual(next, holder);
    assert.equal(d.peek("alive", next), 1);
    assert.equal(d.press((next + 1) % 4), false, "only the holder's button passes");
    d.tick(4700, 5);
    eliminated.push(d.peek("current"));
    assert.equal(d.phase(), "effect", "boom");
    assert.equal(d.peek("alive", eliminated.at(-1)), 0);
  }
  d.waitPhase("attract");
  assert.equal(new Set(eliminated).size, 3);
  const winner = [0, 1, 2, 3].find((p) => !eliminated.includes(p));
  assert.equal(d.peek("winner"), winner);
  assert.equal(d.get("/api/scores").json.passWins[winner], 1);
});

test("pass the bomb: the holder's lights flash faster as the fuse burns", () => {
  const d = inMode("passbomb", { players: 2, "bomb.min": 20, "bomb.max": 20 });
  d.play();
  const toggles = (ms) => {
    let n = 0, last = String(d.frame().strip[0]);
    for (let t = 0; t < ms; t += 5) {
      d.tick(5, 5);
      const now = String(d.frame().strip[0]);
      if (now !== last) n++;
      last = now;
    }
    return n;
  };
  const early = toggles(4000);
  d.tick(11000, 5);
  const late = toggles(4000);
  assert.ok(late > early * 2, `${late} vs ${early}`);
});

/* ---------------------------------------------------------------- Team Survival */
test("team: shared score and lives, turns rotate with a hand-over", () => {
  const d = inMode("team", { players: 3, "team.turn": 2, lives: 4, "level.hits": 50,
    "combo.step": 0 });
  d.press();
  const seen = [];
  for (let i = 0; i < 8; i++) {
    d.resume();
    seen.push(d.peek("current"));
    assert.equal(d.press((d.peek("current") + 1) % 3), false);
    if (i % 4 === 3) d.miss();
    else d.hit();
  }
  assert.deepEqual(seen, [0, 0, 1, 1, 2, 2, 0, 0]);
  assert.equal(d.state().score, 600);
  assert.equal(d.state().lives, 2);
  d.resume(); d.miss(); d.resume(); d.miss();
  assert.equal(d.result(), "lose");
  const r = stats(d, "team");
  assert.deepEqual([r.bestScore, r.hits, r.attempts], [600, 6, 10]);
});

test("team: stages raise difficulty and pay a bonus; solo practice works", () => {
  const d = inMode("team", { players: 1, "level.hits": 2, "team.bonus": 500, "combo.step": 0,
    "target.shrink": 1 });
  d.press();
  assert.equal(d.phase(), "countdown", "no hand-over prompt for one player");
  d.resume();
  const speed = d.peek("period");
  hitAndContinue(d);
  hitAndContinue(d);
  assert.equal(d.peek("level"), 2);
  assert.equal(d.state().score, 700);
  assert.ok(d.peek("period") < speed);
  assert.equal(d.targets()[0].width, 2);
});
