/* Profiles, presets, storage, migration from v1, export / import and reset. */
import { test } from "node:test";
import assert from "node:assert/strict";
import { createDevice, legacyImage, MODES } from "./harness.mjs";

const EASY = [160, 140, 120, 100, 80, 60], INSANE = [50, 40, 30, 20, 14, 7];
const speeds = (d) => { const v = d.settings("classic"); return [1, 2, 3, 4, 5, 6].map((i) => v["speed.l" + i]); };
const presets = (d) => d.get("/api/presets").json.presets;
const reboot = (d) => createDevice({ files: d.files });

test("every mode keeps an independent profile", () => {
  const d = createDevice();
  MODES.forEach((mode, i) => d.set({ "bright.ring": 20 + i, countdown: 100 + i }, mode));
  MODES.forEach((mode, i) => {
    d.mode(mode);
    const v = d.settings();
    assert.deepEqual([v["bright.ring"], v.countdown], [20 + i, 100 + i], mode);
    assert.equal(d.peek("brightRing"), 20 + i);
  });
  d.tick(2000, 100);
  const e = reboot(d);
  MODES.forEach((mode, i) => assert.equal(e.settings(mode)["bright.ring"], 20 + i, mode));
  assert.equal(e.state().modeKey, "team", "the selected mode is remembered");
});

test("restoring defaults affects one mode only", () => {
  const d = createDevice();
  d.set({ lives: 7 }, "memory");
  d.set({ lives: 8 }, "safe");
  assert.equal(d.post("/api/mode/defaults", { mode: "memory" }).status, 200);
  assert.equal(d.settings("memory").lives, 3);
  assert.equal(d.settings("safe").lives, 8);
});

test("all difficulty presets apply to every compatible mode and stay editable", () => {
  const d = createDevice();
  const schema = d.get("/api/schema").json;
  for (const mode of schema.modes) {
    d.mode(mode.key);
    for (const p of mode.presets) {
      assert.equal(d.post("/api/difficulty", { mode: mode.key, p }).status, 200);
      const s = d.get("/api/settings").json;
      assert.equal(s.preset, p, `${mode.key} ${p}`);
      for (const [key, , , min, max] of schema.params) {
        const v = s.values[key];
        if (typeof v === "number") assert.ok(v >= min && v <= max, `${mode.key} ${key}=${v}`);
      }
      d.play();
      d.tick(300, 3);
      d.post("/api/stop");
    }
  }
  assert.equal(d.post("/api/difficulty", { mode: "classic", p: 7 }).status, 400);
  assert.equal(d.post("/api/difficulty", { mode: "classic", p: 99 }).status, 400);
});

test("difficulty presets change difficulty in the expected direction", () => {
  const d = createDevice();
  const at = (mode, p) => { d.post("/api/difficulty", { mode, p }); return d.settings(mode); };
  const easy = at("combo", 0), insane = at("combo", 3), arcade = at("combo", 6);
  assert.ok(easy["speed.start"] > arcade["speed.start"] && arcade["speed.start"] > insane["speed.start"]);
  assert.ok(easy.lives > arcade.lives && arcade.lives > insane.lives);
  assert.deepEqual([arcade["speed.start"], arcade.lives, arcade.preset], [90, 3, 6]);
  at("classic", 0);
  assert.deepEqual(speeds(d), EASY);
  at("classic", 3);
  assert.deepEqual(speeds(d), INSANE);
  d.set({ "speed.l6": 9 }, "classic");
  assert.equal(d.settings("classic").preset, 10, "editing makes it Custom");
  d.set({ "color.target": "#112233" }, "combo");
  assert.equal(d.settings("combo").preset, 6, "cosmetic edits keep the preset");
});

test("speeds down to 5 ms are valid and survive a restart", () => {
  const d = createDevice();
  d.set({ "speed.l5": 8, "speed.l6": 5 });
  assert.equal(d.post("/api/settings", { "speed.l6": 4 }).status, 400);
  d.tick(2000, 100);
  assert.deepEqual(speeds(reboot(d)).slice(4), [8, 5]);
});

test("settings are validated and applied all or nothing", () => {
  const d = createDevice();
  const bad = [
    { nonsense: 1 }, { lives: 3 }, { "speed.l1": 4 }, { "speed.l1": 251 }, { "speed.l1": "fast" },
    { "speed.l1": "" }, { "speed.l1": "1e3" }, { "color.cursor": "#12345" },
    { "color.cursor": "red" }, { "bright.ring": -1 }, { preset: 2 }, { "speed.l1": "99999999999" },
  ];
  for (const values of bad) {
    const r = d.post("/api/settings", { "speed.l2": 99, ...values });
    assert.equal(r.status, 400, JSON.stringify(values) + r.text);
    assert.equal(r.json.ok, false);
  }
  assert.deepEqual(speeds(d), INSANE);
  assert.equal(d.post("/api/settings", { mode: "nope", "speed.l1": 60 }).status, 400);
  assert.equal(d.post("/api/settings", {}).status, 400);
});

test("slider changes are batched before they reach flash", () => {
  const d = createDevice();
  d.tick(2000, 100);
  const before = d.writes;
  for (let v = 10; v < 200; v++) { d.set({ "bright.ring": v }); d.tick(20, 20); }
  assert.equal(d.writes, before, "nothing while the slider moves");
  d.tick(1600, 100);
  assert.equal(d.writes, before + 1);
  assert.equal(reboot(d).settings()["bright.ring"], 199);
});

test("writes are held back during play, but not forever", () => {
  const d = createDevice();
  d.set({ duration: 0, "combo.misslife": 1 }, "combo");
  d.mode("combo");
  d.play();
  d.set({ trail: 3 });
  const before = d.writes;
  d.tick(10000, 20);
  assert.equal(d.writes, before);
  d.tick(25000, 20);
  assert.ok(d.writes > before);
});

test("corrupt or truncated files fall back to defaults", () => {
  const d = createDevice();
  d.set({ "bright.ring": 99 });
  d.post("/api/preset", { action: "save", name: "Keep" });
  d.tick(2000, 100);
  for (const [path, data] of d.files) {
    const copy = data.slice();
    copy[Math.floor(copy.length / 2)] ^= 0x5a;
    d.files.set(path, path.endsWith("p00.bin") ? copy.slice(0, 10) : copy);
  }
  const e = reboot(d);
  assert.equal(e.settings("classic")["bright.ring"], 55);
  assert.deepEqual(presets(e), []);
  assert.equal(e.phase(), "attract");
});

/* ---------------------------------------------------------------- custom presets */
test("presets save, load, rename, edit, duplicate and delete", () => {
  const d = createDevice();
  d.set({ "speed.start": 44, "color.target": "#abcdef" }, "combo");
  const saved = d.post("/api/preset", { action: "save", mode: "combo", name: "  My Combo ☆ " });
  assert.equal(saved.status, 200, saved.text);
  const id = saved.json.id;
  assert.equal(presets(d)[0].name, "My Combo ☆");
  d.post("/api/mode/defaults", { mode: "combo" });
  assert.equal(d.post("/api/preset", { action: "load", id, mode: "combo" }).status, 200);
  let v = d.settings("combo");
  assert.deepEqual([v["speed.start"], v["color.target"]], [44, "#abcdef"]);

  assert.equal(d.post("/api/preset", { action: "rename", id, name: "Fast one" }).status, 200);
  assert.equal(d.post("/api/preset", { action: "set", id, "speed.start": 66 }).status, 200);
  assert.equal(d.get("/api/preset", { id }).json.values["speed.start"], 66);
  assert.equal(d.settings("combo")["speed.start"], 44, "editing a preset leaves settings alone");
  assert.equal(d.post("/api/preset", { action: "set", id, "speed.l1": 66 }).status, 400);

  const copy = d.post("/api/preset", { action: "duplicate", id }).json.id;
  assert.deepEqual(presets(d).map((p) => p.name), ["Fast one", "Fast one copy"]);
  d.set({ "speed.start": 33 }, "combo");
  d.post("/api/preset", { action: "update", id: copy });
  assert.equal(d.get("/api/preset", { id: copy }).json.values["speed.start"], 33);
  d.post("/api/preset", { action: "delete", id });
  assert.equal(presets(d).length, 1);
  assert.equal(d.post("/api/preset", { action: "load", id }).status, 404);
  for (const params of [{ action: "save" }, { action: "save", name: "  " },
    { action: "save", name: "x", scope: "speeds", mode: "combo" }, { action: "nope", id: copy }, {}])
    assert.equal(d.post("/api/preset", params).status, 400, JSON.stringify(params));
});

test("a preset can never load into another mode", () => {
  const d = createDevice();
  d.set({ "speed.start": 41 }, "combo");
  const id = d.post("/api/preset", { action: "save", mode: "combo", name: "C" }).json.id;
  d.post("/api/mode/defaults", { mode: "combo" });
  const safeBefore = d.settings("safe");
  const r = d.post("/api/preset", { action: "load", id, mode: "safe" });
  assert.equal(r.status, 409);
  assert.deepEqual(d.settings("safe"), safeBefore);
  assert.equal(d.settings("combo")["speed.start"], 90);
  /* loading without naming a mode applies to the preset's own mode */
  d.mode("safe");
  d.post("/api/preset", { action: "load", id });
  assert.deepEqual(d.settings("safe"), safeBefore);
  assert.equal(d.settings("combo")["speed.start"], 41);
});

test("preset storage holds 30 and says when it is full", () => {
  const d = createDevice();
  for (let i = 0; i < 30; i++)
    assert.equal(d.post("/api/preset", { action: "save", name: "n" + i }).status, 200);
  assert.equal(d.post("/api/preset", { action: "save", name: "x" }).status, 507);
  assert.equal(d.post("/api/preset", { action: "duplicate", id: 0 }).status, 507);
});

/* ---------------------------------------------------------------- v1 routes */
test("the v1 routes still work and act on Classic", () => {
  const d = createDevice();
  d.mode("combo");
  const comboBefore = d.settings("combo");
  const ok = (path, q) => { const r = d.get(path, q); assert.equal(r.status, 200); assert.equal(r.text, "OK"); };
  ok("/speed", { l: 0, v: 123 });
  ok("/speed", { l: 5, v: 7 });
  ok("/speed", { l: 6, v: 50 });
  ok("/speed", { l: 1, v: 999 });
  ok("/bright", { v: 90 });
  ok("/runcolor", { r: 1, g: 2, b: 3 });
  ok("/targcolor", { r: 255, g: 0, b: 128 });
  let v = d.settings("classic");
  assert.deepEqual(speeds(d), [123, 40, 30, 20, 14, 7]);
  assert.deepEqual([v["bright.ring"], v["bright.strip"], v["color.cursor"], v["color.target"]],
    [90, 90, "#010203", "#ff0080"]);
  assert.deepEqual(d.settings("combo"), comboBefore);
  ok("/preset", { p: 0 });
  assert.deepEqual(speeds(d), EASY);
  ok("/preset", { p: "abc" });
  assert.deepEqual(speeds(d), EASY);

  for (let i = 0; i < 6; i++) ok("/addpreset", { n: "P" + i, s: `${10 + i},20,30,40,50,60` });
  assert.deepEqual(presets(d).map((p) => p.slot), [0, 1, 2, 3, 4], "five slots, as before");
  ok("/addpreset", { n: "bad", s: "1,2" });
  ok("/custompreset", { i: 2 });
  assert.deepEqual(speeds(d), [12, 20, 30, 40, 50, 60]);
  assert.equal(d.settings("classic")["color.cursor"], "#010203", "speed presets keep colours");
  ok("/delpreset", { i: 2 });
  assert.deepEqual(presets(d).map((p) => p.slot).sort(), [0, 1, 3, 4]);
  ok("/addpreset", { n: "again", s: "9,9,9,9,9,9" });
  ok("/custompreset", { i: 2 });
  assert.deepEqual(speeds(d), [9, 9, 9, 9, 9, 9]);
});

/* ---------------------------------------------------------------- migration */
test("migration: v1 settings and all five presets arrive intact", () => {
  const image = legacyImage({
    speeds: [90, 80, 70, 60, 50, 40], brightness: 120, run: [0, 0, 255], target: [255, 255, 0],
    presets: [1, 2, 3, 4, 5].map((n) => ({ name: `Preset ${n}`,
      speeds: [100 + n, 90, 80, 70, 60, 10 + n] })),
  });
  const original = image.slice();
  const d = createDevice({ legacy: image });
  const v = d.settings("classic");
  assert.deepEqual(speeds(d), [90, 80, 70, 60, 50, 40]);
  assert.deepEqual([v["bright.ring"], v["bright.strip"], v["color.cursor"], v["color.target"]],
    [120, 120, "#0000ff", "#ffff00"]);
  assert.equal(v.preset, 10);
  assert.deepEqual(presets(d).map((p) => [p.slot, p.name, p.mode]),
    [0, 1, 2, 3, 4].map((i) => [i, `Preset ${i + 1}`, "classic"]));
  d.get("/custompreset", { i: 4 });
  assert.deepEqual(speeds(d), [105, 90, 80, 70, 60, 15]);
  assert.equal(d.get("/api/system").json.migratedFromV1, true);
  assert.equal(d.settings("endless")["bright.ring"], 55, "new modes get their own defaults");
  assert.deepEqual(image, original);
});

test("migration: erased or zeroed EEPROM gives the original defaults", () => {
  for (const image of [new Uint8Array(512).fill(0xff), new Uint8Array(512)]) {
    const d = createDevice({ legacy: image });
    const v = d.settings("classic");
    assert.deepEqual(speeds(d), INSANE);
    assert.deepEqual([v["bright.ring"], v["color.cursor"], v["color.target"], v.preset],
      [55, "#ff0000", "#00ff00", 3]);
    assert.deepEqual(presets(d), []);
    assert.equal(d.get("/api/system").json.migratedFromV1, false);
  }
});

test("migration: partly written v1 data", () => {
  /* only the brightness slider was ever touched: v1 committed 0xFF elsewhere */
  let d = createDevice({ legacy: legacyImage({ brightness: 30 }) });
  let v = d.settings("classic");
  assert.deepEqual([v["bright.ring"], v["color.cursor"], v["color.target"]],
    [30, "#ff0000", "#00ff00"]);
  assert.deepEqual(speeds(d), INSANE);
  /* a preset button was the only thing ever used: everything else is 0xFF */
  d = createDevice({ legacy: legacyImage({ speeds: EASY }) });
  v = d.settings("classic");
  assert.deepEqual([v["bright.ring"], v.preset], [55, 0]);
  assert.deepEqual(speeds(d), EASY);
  /* a real 255 brightness next to saved colours is respected */
  d = createDevice({ legacy: legacyImage({ brightness: 255, run: [255, 0, 0], target: [0, 255, 0] }) });
  assert.equal(d.settings("classic")["bright.ring"], 255);
  /* the Insane preset saved 7 ms, which v1 refused to load; it is kept now */
  d = createDevice({ legacy: legacyImage({ speeds: [8, 7, 9, 5, 4, 3], run: [9, 9, 9], target: [1, 1, 1] }) });
  assert.deepEqual(speeds(d), [8, 7, 9, 5, 14, 7]);
  /* a v1 preset with out-of-range speeds is clamped, a blank name is replaced */
  d = createDevice({ legacy: legacyImage({ presets: [null, { name: "", speeds: [0, 255, 5, 6, 250, 3] }] }) });
  assert.deepEqual(presets(d).map((p) => [p.slot, p.name]), [[1, "Preset 2"]]);
  assert.deepEqual(Object.values(d.get("/api/preset", { id: 0 }).json.values), [5, 250, 5, 6, 250, 5]);
});

test("migration runs once", () => {
  const image = legacyImage({ speeds: [99, 99, 99, 99, 99, 99] });
  const d = createDevice({ legacy: image });
  d.set({ "speed.l1": 50 });
  d.tick(2000, 100);
  const e = createDevice({ files: d.files, legacy: image });
  assert.deepEqual(speeds(e).slice(0, 2), [50, 99]);
});

/* ---------------------------------------------------------------- reset and Wi-Fi */
test("factory reset restores the game but keeps Wi-Fi and records", () => {
  const image = legacyImage({ speeds: [99, 99, 99, 99, 99, 99],
    presets: [{ name: "Old", speeds: [20, 20, 20, 20, 20, 20] }] });
  const d = createDevice({ legacy: image });
  assert.equal(d.post("/api/system", { action: "password", password: "hunter2hunter2" }).status, 200);
  d.set({ lives: 9 }, "safe");
  d.post("/api/players", { p1: "Zed" });
  d.mode("safe");
  d.mode("classic");
  d.play(); d.miss(); d.waitPhase("attract");
  d.mode("safe");
  assert.equal(d.post("/api/system", { action: "factory_reset" }).status, 400, "needs confirmation");
  assert.equal(d.post("/api/system", { action: "factory_reset", confirm: "yes" }).status, 200);
  const check = (x) => {
    assert.equal(x.state().modeKey, "classic");
    assert.deepEqual(speeds(x), INSANE);
    assert.equal(x.settings("safe").lives, 3);
    assert.deepEqual(presets(x), []);
    assert.equal(x.get("/api/players").json.players[0], "Player 1");
    assert.equal(x.get("/api/system").json.passwordDefault, false);
    assert.equal(x.get("/api/scores").json.modes[0].games, 1);
  };
  check(d);
  check(createDevice({ files: d.files, legacy: image }));
});

test("Wi-Fi password rules; it is never reported or exported", () => {
  const d = createDevice();
  assert.equal(d.get("/api/system").json.passwordDefault, true);
  for (const password of ["short", "x".repeat(64), "bad\npassword!", "ünïcode-pass"])
    assert.equal(d.post("/api/system", { action: "password", password }).status, 400);
  d.post("/api/system", { action: "password", password: "s3cret-pass word" });
  assert.ok(!d.get("/api/system").text.includes("s3cret"));
  assert.ok(!d.get("/api/export", { full: 1 }).text.includes("s3cret"));
  assert.equal(reboot(d).get("/api/system").json.passwordDefault, false);
});

test("scores reset on request", () => {
  const d = createDevice();
  d.play(); d.miss(); d.waitPhase("attract");
  assert.equal(reboot(d).get("/api/scores").json.recent.length, 1);
  assert.equal(d.post("/api/scores", { action: "reset" }).status, 200);
  assert.equal(d.get("/api/scores").json.recent.length, 0);
});

/* ---------------------------------------------------------------- export / import */
function customised() {
  const d = createDevice();
  d.set({ "speed.l1": 77, "color.cursor": "#0a0b0c" }, "classic");
  d.set({ "rush.targets": 4, "pu.slow.duration": 9000, "fx.hit.style": 4 }, "rush");
  d.set({ "bomb.min": 12, "color.player8": "#fedcba" }, "passbomb");
  d.post("/api/players", { p1: 'Q"uo\\te', p2: "Zoë" });
  d.post("/api/preset", { action: "save", mode: "rush", name: "Rush A" });
  d.get("/addpreset", { n: "Legacy", s: "50,50,50,50,50,50" });
  d.mode("rush");
  return d;
}
const snapshot = (d) => ({
  settings: MODES.map((m) => d.settings(m)),
  presets: presets(d).map((p) => ({ ...d.get("/api/preset", { id: p.id }).json, id: 0, slot: p.slot }))
    .sort((a, b) => a.name.localeCompare(b.name)),
  players: d.get("/api/players").json.players,
  mode: d.state().modeKey,
});

for (const full of [0, 1]) {
  test(`export then import reproduces the configuration (full=${full})`, () => {
    const a = customised();
    const file = a.get("/api/export", { full }).text;
    const b = createDevice();
    const doc = JSON.parse(file);
    if (!full) assert.ok(file.length < 6000, "compact export: " + file.length);
    assert.equal(doc.format, "cyclone-config");
    /* the web panel imports one section per request to suit the ESP8266 */
    const sections = [
      { type: "players", players: doc.players },
      ...doc.profiles.map((p) => ({ type: "profile", ...p })),
      ...doc.presets.map((p) => ({ type: "preset", ...p })),
      { type: "mode", mode: doc.mode },
    ];
    for (const section of sections) {
      const body = JSON.stringify(section);
      assert.ok(new TextEncoder().encode(body).length < 12000, "section size");
      const r = b.post("/api/import", {}, body);
      assert.equal(r.status, 200, r.text + body.slice(0, 80));
    }
    assert.deepEqual(snapshot(b), snapshot(a));
    if (!full) {
      const c = createDevice();
      assert.equal(c.post("/api/import", {}, file).status, 200);
      assert.deepEqual(snapshot(c), snapshot(a));
      assert.equal(c.post("/api/import", {}, file).status, 200);
      assert.equal(presets(c).length, 2, "re-import replaces presets of the same name");
    }
  });
}

test("a bad import changes nothing", () => {
  const d = customised();
  const before = snapshot(d);
  const doc = JSON.parse(d.get("/api/export").text);
  doc.players = ["Changed"];
  doc.profiles.at(-1).values["lives"] = 999;
  const r = d.post("/api/import", {}, JSON.stringify(doc));
  assert.equal(r.status, 400);
  assert.match(r.json.error, /lives/);
  assert.deepEqual(snapshot(d), before);
});

test("import validation and dry run", () => {
  const d = createDevice();
  const send = (body, params = {}) =>
    d.post("/api/import", params, typeof body === "string" ? body : JSON.stringify(body));
  const bad = [
    "", "{", "[1,2", "nul", "{\"a\":}", "{\"a\":1}x", "[".repeat(50) + "]".repeat(50),
    "{\"a\":\"\\q\"}", [], 5, {}, { format: "cyclone-config", version: 2 },
    { type: "profile", mode: "nope", values: {} }, { type: "profile", mode: "classic" },
    { type: "profile", mode: "classic", values: { lives: 3 } },
    { type: "profile", mode: "classic", values: { "speed.l1": "50" } },
    { type: "profile", mode: "classic", values: { "speed.l1": 50.5 } },
    { type: "profile", mode: "classic", values: { preset: 9 } },
    { type: "profile", mode: "classic", values: { ["k".repeat(200)]: 1 } },
    { type: "preset", mode: "classic", values: {} },
    { type: "preset", mode: "combo", name: "x", speedsOnly: true, values: {} },
    { type: "preset", mode: "classic", name: "x", slot: 7, values: {} },
    { type: "players", players: "me" }, { type: "players", players: Array(9).fill("a") },
    { type: "other" },
  ];
  for (const body of bad) assert.equal(send(body).status, 400, JSON.stringify(body).slice(0, 70));
  const good = { type: "profile", mode: "classic", values: { "speed.l1": 88 } };
  assert.equal(send(good, { dry: 1 }).status, 200);
  assert.equal(d.settings("classic")["speed.l1"], 50);
  assert.equal(send(good).status, 200);
  assert.equal(d.settings("classic")["speed.l1"], 88);
});
