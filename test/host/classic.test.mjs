/* Regression tests for the original six-level game. Expected values come from the
   v1 source: src/main.cpp at commit f6b01c8. */
import { test } from "node:test";
import assert from "node:assert/strict";
import { createDevice, inZone, wrap } from "./harness.mjs";

const RED = [255, 0, 0], GREEN = [0, 255, 0], BLACK = [0, 0, 0];

test("fresh install keeps the v1 defaults", () => {
  const d = createDevice();
  const v = d.settings("classic");
  assert.deepEqual([1, 2, 3, 4, 5, 6].map((i) => v["speed.l" + i]), [50, 40, 30, 20, 14, 7]);
  assert.equal(v["bright.ring"], 55);
  assert.equal(v["bright.strip"], 55);
  assert.equal(v["color.cursor"], "#ff0000");
  assert.equal(v["color.target"], "#00ff00");
  assert.equal(v["countdown"], 500);
  assert.equal(v["hit.pause"], 300);
  assert.equal(v["trail"], 0);
  assert.equal(d.state().modeKey, "classic");
  assert.equal(d.get("/api/settings", { mode: "classic" }).json.presetName, "Insane");
});

test("boots into the rainbow attract mode and never starts by itself", () => {
  const d = createDevice();
  const first = d.frame();
  d.tick(60000, 10);
  assert.equal(d.phase(), "attract");
  assert.equal(d.peek("active"), 0);
  assert.notDeepEqual(first.ring[0], first.ring[6], "a rainbow varies round the ring");
  d.tick(500);
  assert.notDeepEqual(d.frame().ring, first.ring, "and it moves");
  /* FastLED's rainbow at saturation 240: every LED stays brightly lit
     (the dimmest point, in the aqua-to-blue band, still has a channel near 128) */
  for (const c of d.frame().ring) assert.ok(c.some((v) => v >= 120), String(c));
});

test("button starts after the 500 ms hold, cursor at LED 0, target away from the edges", () => {
  for (let seed = 1; seed <= 200; seed++) {
    const d = createDevice({ seed });
    d.press();
    assert.equal(d.phase(), "countdown");
    const held = d.frame();
    d.tick(499);
    assert.equal(d.phase(), "countdown");
    assert.deepEqual(d.frame(), held, "the last frame is held, as v1 did");
    d.tick(1);
    assert.equal(d.phase(), "play");
    assert.equal(d.cursor(), 0);
    const [t] = d.targets();
    assert.equal(t.width, 3);
    const spot = t.start + 1;
    assert.ok(spot >= 3 && spot <= 20, `spot ${spot}`);
  }
});

test("cursor advances every speed+1 ms and follows a live speed change", () => {
  const d = createDevice();
  d.play();
  for (let i = 0; i < 30; i++) {
    const before = d.cursor();
    d.tick(50);
    assert.equal(d.cursor(), before);
    d.tick(1);
    assert.equal(d.cursor(), wrap(before + 1));
  }
  d.set({ "speed.l1": 200 });
  const c = d.cursor();
  d.tick(200);
  assert.equal(d.cursor(), c);
  d.tick(1);
  assert.equal(d.cursor(), wrap(c + 1));
});

test("wide target is drawn dimmed at the edges with the cursor on top", () => {
  const d = createDevice();
  d.play();
  d.until(() => { const [t] = d.targets(); return !inZone(d.cursor(), t.start - 1, t.width + 2); });
  const [t] = d.targets();
  const f = d.frame();
  assert.deepEqual(f.ring[t.start], [0, 180, 0]);
  assert.deepEqual(f.ring[t.start + 1], GREEN);
  assert.deepEqual(f.ring[t.start + 2], [0, 140, 0]);
  assert.deepEqual(f.ring[d.cursor()], RED);
  assert.equal(f.ring.filter((c) => c.some(Boolean)).length, 4);
});

/* Press with the cursor `offset` LEDs from the target centre on a given level. */
function pressAtOffset(level, offset, seed) {
  const d = createDevice({ seed });
  d.play();
  for (let l = 1; l < level; l++) {
    assert.ok(d.hit(0));
    assert.ok(d.waitPhase("effect"));
    assert.ok(d.waitPhase("play"));
  }
  assert.equal(d.peek("level"), level);
  const [t] = d.targets();
  const spot = t.start + (t.width === 3 ? 1 : 0);
  assert.ok(d.pressAt((c) => c === wrap(spot + offset)));
  d.waitPhase("effect");
  return d;
}

test("levels 1-2 accept the three target LEDs and nothing next to them", () => {
  for (const level of [1, 2]) {
    for (const [offset, hit] of [[-2, false], [-1, true], [0, true], [1, true], [2, false]]) {
      const d = pressAtOffset(level, offset, 7 + offset + level * 10);
      assert.equal(d.peek("active"), hit ? 1 : 0, `level ${level} offset ${offset}`);
    }
  }
});

test("levels 3-6 need the exact LED", () => {
  for (const level of [3, 4, 5, 6]) {
    for (const [offset, hit] of [[-1, false], [0, true], [1, false]]) {
      const d = pressAtOffset(level, offset, 99 + level);
      if (level < 6) assert.equal(d.peek("active"), hit ? 1 : 0, `level ${level} offset ${offset}`);
      else {
        d.waitPhase("attract"); // the win is declared after the level flash
        assert.equal(d.result(), hit ? "win" : "lose");
      }
    }
  }
});

test("win: 300 ms freeze, three 500/500 flashes in the target colour, next level", () => {
  const d = createDevice();
  d.play();
  assert.ok(d.hit(0));
  assert.equal(d.phase(), "freeze");
  const held = d.frame();
  d.tick(299);
  assert.equal(d.phase(), "freeze");
  assert.deepEqual(d.frame(), held);
  d.tick(1);
  assert.equal(d.phase(), "effect");
  for (let flash = 0; flash < 3; flash++) {
    d.tick(flash === 0 ? 250 : 500);
    assert.ok(d.frame().ring.every((c) => String(c) === String(GREEN)), "on " + flash);
    /* the progress strip is only visible during the first flash */
    assert.equal(d.frame().strip[0].some(Boolean), flash === 0);
    d.tick(500);
    assert.ok(d.frame().ring.every((c) => String(c) === String(BLACK)), "off " + flash);
  }
  d.tick(250);
  assert.equal(d.phase(), "play");
  assert.equal(d.peek("level"), 2);
  assert.equal(d.cursor(), 0);
});

test("score strip shows levels 1..current from green to red", () => {
  const d = createDevice();
  d.play();
  const expected = [];
  for (let level = 1; level <= 6; level++) {
    d.tick(1);
    const lit = d.frame().strip.filter((c) => c.some(Boolean));
    assert.equal(lit.length, level);
    expected.push(lit.at(-1));
    assert.deepEqual(lit, expected);
    if (level < 6) { d.hit(0); d.waitPhase("effect"); d.waitPhase("play"); }
  }
  assert.ok(expected[0][1] > 200 && expected[0][0] < 40, "level 1 is green");
  assert.ok(expected[5][0] > 200 && expected[5][1] < 40, "level 6 is red");
});

test("clearing all six levels returns to attract and records it", () => {
  const d = createDevice();
  d.play();
  for (let level = 1; level <= 6; level++) {
    assert.equal(d.targets()[0].width, level <= 2 ? 3 : 1);
    assert.ok(d.hit(0));
    d.waitPhase("effect");
    d.until(() => d.phase() !== "effect");
    if (level < 6) assert.equal(d.phase(), "play");
  }
  assert.equal(d.phase(), "attract");
  assert.equal(d.result(), "win");
  const c = d.get("/api/scores").json.modes[0];
  assert.deepEqual([c.games, c.wins, c.bestLevel, c.bestScore], [1, 1, 6, 6]);
});

test("miss: freeze, three flashes in the running colour, back to attract", () => {
  const d = createDevice();
  d.play();
  assert.ok(d.miss());
  d.tick(300);
  assert.equal(d.phase(), "effect");
  d.tick(250);
  assert.ok(d.frame().ring.every((c) => String(c) === String(RED)));
  d.tick(2749);
  assert.equal(d.phase(), "effect");
  d.tick(1);
  assert.equal(d.phase(), "attract");
  assert.equal(d.result(), "lose");
  assert.equal(d.get("/api/scores").json.modes[0].bestLevel, 0);
});

test("the button is ignored during pauses and animations", () => {
  const d = createDevice();
  d.play();
  d.miss();
  assert.equal(d.press(), false);
  d.waitPhase("effect");
  assert.equal(d.press(), false);
  d.waitPhase("attract");
  assert.equal(d.press(), true);
});

test("custom colours are used for gameplay and the win / lose flashes", () => {
  const d = createDevice();
  d.get("/runcolor", { r: 10, g: 20, b: 200 });
  d.get("/targcolor", { r: 200, g: 100, b: 0 });
  d.play();
  d.hit(0);
  d.waitPhase("effect");
  d.tick(100);
  assert.deepEqual(d.frame().ring[0], [200, 100, 0]);
  d.waitPhase("play");
  d.miss();
  d.waitPhase("effect");
  d.tick(100);
  assert.deepEqual(d.frame().ring[0], [10, 20, 200]);
});

test("debounce: bounce fires once, a held button does not repeat, short taps count", () => {
  const d = createDevice();
  d.tick(1); d.button(false); d.tick(40); d.button(false); // arm
  d.tick(1);
  assert.equal(d.button(true), true);
  for (let i = 0; i < 20; i++) { d.tick(1); assert.equal(d.button(i % 2 === 0, true), false); }
  for (let i = 0; i < 3000; i++) { d.tick(1); assert.equal(d.button(true), false, "held"); }
  for (let i = 0; i < 20; i++) { d.tick(1); assert.equal(d.button(i % 3 === 0, i % 3 === 0), false); }
  for (let i = 0; i < 31; i++) { d.tick(1); d.button(false); }
  d.tick(1);
  /* released again before the loop saw it: the interrupt latch still counts */
  assert.equal(d.button(false, true, d.now - 3), true);
});

test("a button held through boot does nothing until released", () => {
  const d = createDevice();
  for (let i = 0; i < 2000; i++) { d.tick(1); assert.equal(d.button(true), false); }
  assert.equal(d.phase(), "attract");
});

test("stop and reset work in every phase", () => {
  const reach = {
    countdown: (d) => d.press(),
    play: (d) => d.play(),
    freeze: (d) => { d.play(); d.hit(0); },
    effect: (d) => { d.play(); d.hit(0); d.waitPhase("effect"); },
  };
  for (const [phase, go] of Object.entries(reach)) {
    for (const action of ["stop", "reset"]) {
      const d = createDevice();
      go(d);
      assert.equal(d.phase(), phase);
      assert.equal(d.post("/api/" + action).status, 200);
      assert.equal(d.phase(), "attract");
      d.tick(8000, 5);
      assert.equal(d.phase(), "attract", "no stale timer restarts anything");
      d.play();
      assert.equal(d.peek("level"), 1);
      assert.equal(d.cursor(), 0);
    }
  }
});

test("the millisecond counter may roll over mid-game", () => {
  const d = createDevice({ now: 0xffffffff - 700 });
  d.play();
  const before = d.cursor();
  d.tick(51 * 10);
  assert.equal(d.cursor(), wrap(before + 10));
  assert.ok(d.now < 1000, "the clock wrapped");
  d.hit(0);
  d.waitPhase("effect");
  assert.ok(d.waitPhase("play", 3100));
});
