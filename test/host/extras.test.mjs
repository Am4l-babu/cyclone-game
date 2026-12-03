/* Power-ups, special abilities and event effects. */
import { test } from "node:test";
import assert from "node:assert/strict";
import { createDevice, inZone, wrap, MODES } from "./harness.mjs";

const PU = ["double", "slow", "shield", "life", "precision", "time", "combo", "freeze"];
const AB = ["slow", "shield", "focus", "boost", "time", "combo"];

function inMode(mode, settings = {}) {
  const d = createDevice();
  d.mode(mode);
  if (Object.keys(settings).length) d.set(settings);
  return d;
}
/* No natural spawns: tests place exactly the power-up they want. */
const quiet = (settings = {}) => ({ "powerup.every": 60, ...settings });
function give(d, type) {
  const r = d.post("/api/powerup", { type });
  assert.equal(r.status, 200, type + ": " + r.text);
  const before = d.state().players[d.peek("current")].effects.length;
  assert.ok(d.pressAt((c) => inZone(c, d.peek("pickupPos"), d.peek("pickupWidth")) &&
    !d.targets().some((t) => inZone(c, t.start - 1, t.width + 2))), "caught " + type);
  assert.equal(d.peek("pickupType"), -1);
  return before;
}
const effects = (d, p = 0) => d.state().players[p].effects.map((e) => e.kind);

test("power-ups appear on their own after the spawn interval and expire", () => {
  const d = inMode("combo", { "powerup.every": 3, "powerup.life": 4,
    ...Object.fromEntries(PU.map((k) => [`pu.${k}.chance`, 100]).filter(([k]) =>
      !k.includes("life") && !k.includes("time") && !k.includes("freeze"))),
    "pu.life.chance": 100 });
  d.play();
  d.tick(2990, 2);
  assert.equal(d.peek("pickupType"), -1);
  d.tick(20, 2);
  assert.notEqual(d.peek("pickupType"), -1);
  const lit = d.frame().ring.filter((c) => c.some(Boolean)).length;
  assert.ok(lit >= 5, "target, cursor and a two LED power-up");
  assert.ok(!d.targets().some((t) => inZone(d.peek("pickupPos"), t.start, t.width)));
  d.tick(4100, 5);
  const s = d.state();
  assert.ok(s.pickup === null || s.pickup.ms > 2000, "the old one is gone");
});

test("classic and pass the bomb never have power-ups or abilities", () => {
  for (const mode of ["classic", "passbomb"]) {
    const d = inMode(mode);
    d.play();
    d.tick(20000, 5);
    assert.equal(d.peek("pickupType"), -1, mode);
    for (const type of PU) assert.equal(d.post("/api/powerup", { type }).status, 409, mode);
    for (const id of AB) assert.equal(d.post("/api/ability", { id }).status, 409, mode);
    assert.deepEqual(d.state().abilities, []);
    assert.equal(d.post("/api/settings", { "powerup.enable": 1 }).status, 400);
  }
});

test("incompatible and disabled power-ups cannot be placed", () => {
  let d = inMode("sudden", quiet({ "powerup.enable": 1 }));
  d.play();
  for (const type of ["shield", "life", "combo", "freeze", "time"])
    assert.equal(d.post("/api/powerup", { type }).status, 409, type);
  assert.equal(d.post("/api/powerup", { type: "double" }).status, 200);
  d = inMode("combo", quiet({ "pu.double.on": 0 }));
  d.play();
  assert.equal(d.post("/api/powerup", { type: "double" }).status, 409);
  d = inMode("combo", { "powerup.every": 2, "powerup.enable": 0 });
  d.play();
  d.tick(30000, 5);
  assert.equal(d.peek("pickupType"), -1);
  assert.equal(d.post("/api/powerup", { type: "slow" }).status, 409);
});

test("catching a power-up costs nothing and pays its bonus", () => {
  const d = inMode("combo", quiet({ "pu.slow.bonus": 70 }));
  d.play();
  give(d, "slow");
  const s = d.state();
  assert.deepEqual([s.lives, s.score, s.players[0].attempts], [3, 70, 0]);
});

test("double score counts down per hit", () => {
  const d = inMode("combo", quiet({ "combo.step": 0, "pu.double.duration": 2,
    "pu.double.strength": 3, "pu.double.bonus": 0 }));
  d.play();
  give(d, "double");
  const gains = [];
  for (let i = 0; i < 3; i++) {
    const before = d.state().score;
    d.hit(); gains.push(d.state().score - before); d.resume();
  }
  assert.deepEqual(gains, [300, 300, 100]);
  assert.deepEqual(effects(d), []);
});

test("slow motion slows the cursor, then wears off", () => {
  const d = inMode("combo", quiet({ "speed.ramp": 0, "speed.start": 100,
    "pu.slow.duration": 3000, "pu.slow.strength": 60 }));
  d.play();
  give(d, "slow");
  assert.equal(d.peek("period"), 160);
  d.tick(3100, 5);
  assert.equal(d.peek("period"), 100);
});

test("shield absorbs one miss; combo saver keeps the streak", () => {
  const d = inMode("combo", quiet());
  d.play();
  d.hit(); d.resume();
  give(d, "shield");
  d.resume();
  d.miss();
  assert.deepEqual([d.state().lives, d.state().streak], [3, 1]);
  d.resume(); d.miss(); d.resume();
  assert.deepEqual([d.state().lives, d.state().streak], [2, 0]);
  d.hit(); d.resume();
  give(d, "combo");
  d.resume(); d.miss();
  assert.deepEqual([d.state().lives, d.state().streak], [1, 1]);
});

test("extra life respects the maximum", () => {
  const d = inMode("combo", quiet({ lives: 3, "lives.max": 4 }));
  d.play();
  give(d, "life");
  assert.equal(d.state().lives, 4);
  d.resume();
  assert.equal(d.post("/api/powerup", { type: "life" }).status, 409, "already full");
});

test("precision widens the current target at once, and only while it lasts", () => {
  const d = inMode("combo", quiet({ "target.width": 1, "target.shrink": 0,
    "pu.precision.strength": 4, "pu.precision.duration": 4000 }));
  d.play();
  const [t] = d.targets();
  give(d, "precision");
  d.resume();
  assert.equal(d.targets()[0].start, t.start, "same target");
  assert.ok(d.pressAt((c) => c === wrap(t.start - 2)), "two LEDs early");
  assert.equal(d.state().streak, 1);
  d.resume();
  d.tick(4100, 5);
  const [u] = d.targets();
  assert.ok(d.pressAt((c) => c === wrap(u.start - 2)));
  assert.equal(d.state().streak, 0, "expired");
});

test("time boost extends a timer and is withheld without one", () => {
  const d = inMode("bomb", quiet({ "pu.time.strength": 12, "fuse.max": 100 }));
  d.play();
  d.tick(5000, 5);
  const before = d.peek("timeLeft");
  const at = d.peek("clock");
  give(d, "time");
  assert.ok(Math.abs(d.peek("timeLeft") - (before + 12000 - (d.peek("clock") - at))) <= 2);
  const e = inMode("combo", quiet());
  e.play();
  assert.equal(e.post("/api/powerup", { type: "time" }).status, 409);
});

test("target freeze stops hunting targets", () => {
  const d = inMode("hunt", quiet({ "hunt.move": 600, laps: 0, "pu.freeze.duration": 5000 }));
  d.play();
  give(d, "freeze");
  const start = d.targets()[0].start;
  d.tick(4500, 5);
  assert.equal(d.targets()[0].start, start);
  d.tick(1800, 5);
  assert.notEqual(d.targets()[0].start, start);
});

test("the active power-up limit is honoured", () => {
  const d = inMode("combo", { "powerup.max": 1, "powerup.every": 2, "pu.slow.duration": 60000,
    ...Object.fromEntries(PU.filter((k) => k !== "slow").map((k) => [`pu.${k}.on`, 0])
      .filter(([k]) => !k.includes("life") && !k.includes("time") && !k.includes("freeze"))),
    "pu.life.on": 0, "pu.slow.chance": 100 });
  d.play();
  d.until(() => d.peek("pickupType") === 1, 9000, 5);
  d.pressAt((c) => inZone(c, d.peek("pickupPos"), d.peek("pickupWidth")) &&
    !d.targets().some((t) => inZone(c, t.start, t.width)));
  assert.deepEqual(effects(d), ["slow"]);
  d.tick(10000, 5);
  assert.equal(d.peek("pickupType"), -1);
});

/* ---------------------------------------------------------------- abilities */
function charged(mode, settings = {}) {
  const d = inMode(mode, { "ability.enable": 1, "ability.start": 9, "ability.max": 9,
    "powerup.enable": 0, ...settings });
  d.play();
  return d;
}

test("charges are earned by hits and capped", () => {
  const d = inMode("combo", { "ability.every": 2, "ability.max": 2, "level.hits": 50,
    "powerup.enable": 0 });
  d.play();
  const seen = [];
  for (let i = 0; i < 8; i++) { d.hit(); d.resume(); seen.push(d.state().players[0].charges); }
  assert.deepEqual(seen, [0, 1, 1, 2, 2, 2, 2, 2]);
});

test("ability cost, cooldown and errors", () => {
  const d = charged("combo", { "ab.slow.cost": 2, "ab.slow.cooldown": 10, "speed.start": 100,
    "speed.ramp": 0 });
  const attempts = d.state().players[0].attempts;
  assert.equal(d.post("/api/ability", { id: "slow" }).status, 200);
  assert.equal(d.peek("charges"), 7);
  assert.equal(d.peek("period"), 160);
  assert.equal(d.state().players[0].attempts, attempts, "not a button press");
  assert.match(d.post("/api/ability", { id: "slow" }).json.error, /cooling/);
  d.tick(10100, 5);
  assert.equal(d.post("/api/ability", { id: "slow" }).status, 200);
  assert.match(d.post("/api/ability", { id: "time" }).json.error, /timer/);
  assert.match(d.post("/api/ability", { id: "focus", player: 2 }).json.error, /player/);
  assert.equal(d.post("/api/ability", { id: "nope" }).status, 400);
  d.post("/api/stop");
  assert.match(d.post("/api/ability", { id: "slow" }).json.error, /no game/);

  const e = inMode("combo", { "ability.start": 0, "powerup.enable": 0 });
  e.play();
  assert.match(e.post("/api/ability", { id: "slow" }).json.error, /charges/);
});

test("each ability has its effect", () => {
  const d = charged("combo", { "combo.step": 0, "target.width": 1, "target.shrink": 0 });
  const use = (id) => assert.equal(d.post("/api/ability", { id }).status, 200, id);
  use("boost");
  d.hit();
  assert.equal(d.state().score, 200);
  d.resume();
  use("focus");
  assert.ok(d.pressAt((c) => c === wrap(d.targets()[0].start + 1)), "one LED late");
  assert.equal(d.state().lives, 3);
  assert.equal(d.state().streak, 2);
  d.resume();
  use("shield");
  d.miss();
  assert.equal(d.state().lives, 3);
  d.resume();
  use("combo");
  const streak = d.state().streak;
  d.miss();
  assert.deepEqual([d.state().lives, d.state().streak], [2, streak]);

  const b = charged("bomb", { "fuse.max": 100 });
  const left = b.peek("timeLeft");
  assert.equal(b.post("/api/ability", { id: "time" }).status, 200);
  assert.ok(b.peek("timeLeft") >= left + 9990);
});

test("charges are per player and only usable on that player's turn", () => {
  const d = inMode("team", { players: 2, "team.turn": 1, "ability.every": 1,
    "ability.level": 0, "powerup.enable": 0 });
  d.play();
  d.hit();
  assert.deepEqual(d.state().players.map((p) => p.charges), [1, 0]);
  d.resume();
  assert.equal(d.peek("current"), 1);
  assert.match(d.post("/api/ability", { id: "slow", player: 1 }).json.error, /turn/);
  assert.match(d.post("/api/ability", { id: "slow", player: 2 }).json.error, /charges/);
});

/* ---------------------------------------------------------------- effects */
test("every effect style renders without blocking the game", () => {
  const d = inMode("sudden", { "fx.hit.ms": 5000, "hit.pause": 0 });
  d.play();
  for (let style = 0; style <= 14; style++) {
    d.set({ "fx.hit.style": style });
    const from = d.cursor();
    assert.ok(d.hit());
    const frames = new Set();
    for (let i = 0; i < 20; i++) {
      d.tick(30);
      assert.equal(d.frame().ring[d.cursor()].join(), "255,0,0", "cursor stays on top");
      frames.add(JSON.stringify(d.frame().ring));
    }
    assert.notEqual(d.cursor(), from, "the game keeps running, style " + style);
    assert.ok(frames.size > 1);
  }
});

test("transition effects use the configured style, colour and duration", () => {
  const d = createDevice();
  d.set({ "fx.level.style": 1, "fx.level.source": 0, "fx.level.color": "#123456",
    "fx.level.ms": 800 });
  d.play();
  d.hit();
  d.waitPhase("effect");
  d.tick(10);
  assert.deepEqual(d.frame().ring[3], [0x12, 0x34, 0x56]);
  d.tick(780);
  assert.equal(d.phase(), "effect");
  d.tick(20);
  assert.equal(d.phase(), "play");
});

test("timed games warn near the end, in the configured colour", () => {
  const d = inMode("sudden", { duration: 20, "fx.warn.color": "#0000ff", "powerup.enable": 0 });
  d.play();
  const blue = () => d.frame().ring.some((c) => c[2] > 20 && c[0] === 0 && c[1] === 0);
  d.tick(14000, 7);
  assert.equal(blue(), false);
  d.tick(1500, 7);
  let seen = false;
  for (let i = 0; i < 60 && !seen; i++) { d.tick(25); seen = blue(); }
  assert.ok(seen);
});

test("a new record plays its effect", () => {
  const d = inMode("sudden", { "powerup.enable": 0 });
  const run = (hits) => {
    d.play();
    for (let i = 0; i < hits; i++) { d.hit(); d.resume(); }
    d.miss();
    d.waitPhase("attract");
    return events(d);
  };
  const events = (dev) => dev.state().events.map((e) => e[1]);
  run(1);
  assert.equal(d.state().result.record, false, "the first game sets the baseline");
  run(3);
  assert.equal(d.state().result.record, true);
  assert.ok(events(d).includes("record"));
  run(0);
  assert.equal(d.state().result.record, false);
});
