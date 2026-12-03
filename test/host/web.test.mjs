/* Captive portal routing, API behaviour and a randomized stress run. */
import { test } from "node:test";
import assert from "node:assert/strict";
import { createDevice, MODES, PHASES } from "./harness.mjs";

const AP = "192.168.4.1";

test("captive portal: connectivity checks are redirected", () => {
  const d = createDevice();
  const probes = [
    ["connectivitycheck.gstatic.com", "/generate_204"],
    ["clients3.google.com", "/generate_204"],
    ["www.google.com", "/gen_204"],
    ["captive.apple.com", "/hotspot-detect.html"],
    ["www.apple.com", "/library/test/success.html"],
    ["www.msftconnecttest.com", "/connecttest.txt"],
    ["www.msftncsi.com", "/ncsi.txt"],
    ["www.msftconnecttest.com", "/redirect"],
    ["detectportal.firefox.com", "/success.txt"],
    ["detectportal.firefox.com", "/canonical.html"],
    [AP, "/generate_204"],
  ];
  for (const [host, path] of probes) assert.equal(d.portal(host, path), "redirect", host + path);
});

test("captive portal: other sites redirect, our pages and API do not loop", () => {
  const d = createDevice();
  assert.equal(d.portal("example.com", "/"), "redirect");
  assert.equal(d.portal("example.com", "/some/page"), "redirect");
  assert.equal(d.portal("192.168.4.10", "/"), "redirect");
  assert.equal(d.portal("192.168.4.1.evil.example", "/"), "redirect");
  /* the redirect target is always served: no loop */
  for (const host of [AP, AP + ":80", ""]) assert.equal(d.portal(host, "/"), "ui", host);
  assert.equal(d.portal(AP, "/index.html"), "ui");
  assert.equal(d.portal(AP, "/unknown"), "redirect");
  for (const host of [AP, "cyclone.local", "example.com"]) {
    for (const path of ["/api/state", "/api/nothing", "/speed", "/bright", "/preset",
      "/runcolor", "/targcolor", "/addpreset", "/custompreset", "/delpreset"])
      assert.equal(d.portal(host, path), "api", host + path);
  }
  assert.equal(d.portal(AP, "/favicon.ico"), "notfound");
  assert.equal(d.portal("anything", "/wpad.dat"), "notfound");
});

test("API: unknown routes, wrong methods and bad arguments", () => {
  const d = createDevice();
  assert.equal(d.get("/api/nothing").status, 404);
  assert.equal(d.post("/api/nothing").status, 404);
  for (const path of ["/api/start", "/api/stop", "/api/reset", "/api/press", "/api/import",
    "/api/difficulty", "/api/mode/defaults"])
    assert.equal(d.get(path).status, 405, path);
  assert.equal(d.phase(), "attract", "GET never changes state");
  assert.equal(d.get("/api/settings", { mode: 99 }).status, 400);
  assert.equal(d.get("/api/settings", { mode: "x".repeat(500) }).status, 400);
  assert.equal(d.post("/api/mode", { id: -1 }).status, 400);
  assert.equal(d.post("/api/mode", {}).status, 400);
  assert.equal(d.post("/api/mode", { id: 6 }).status, 200);
  assert.equal(d.get("/api/mode").json.key, "safe");
  assert.equal(d.post("/api/press", { player: 9 }).status, 400);
  assert.equal(d.get("/api/preset", { id: 3 }).status, 404);
  assert.equal(d.post("/api/scores", {}).status, 400);
  assert.equal(d.post("/api/system", { action: "x" }).status, 400);
  assert.equal(d.post("/api/players", {}).status, 400);
});

test("API: start, press, stop", () => {
  const d = createDevice();
  assert.equal(d.post("/api/start").status, 200);
  assert.equal(d.post("/api/start").status, 409);
  d.waitPhase("play");
  assert.equal(d.post("/api/press").json.accepted, true);
  assert.equal(d.post("/api/press").json.accepted, false, "frozen");
  d.post("/api/stop");
  assert.equal(d.state().result.kind, "stopped");
});

test("API: every read route returns valid JSON in every mode", () => {
  const d = createDevice();
  for (const mode of MODES) {
    d.mode(mode);
    d.play();
    d.tick(500, 5);
    for (const path of ["/api/state", "/api/settings", "/api/mode/profile", "/api/mode",
      "/api/presets", "/api/ability", "/api/powerup", "/api/scores", "/api/players",
      "/api/system", "/api/export"]) {
      const r = d.get(path, path === "/api/state" ? { frame: 1 } : {});
      assert.equal(r.status, 200, mode + path);
      JSON.parse(r.text);
    }
    assert.equal(d.state({ frame: 1 }).frame.length, 180);
    d.post("/api/stop");
  }
});

test("API: responses stay small enough for the ESP8266", () => {
  const d = createDevice();
  d.mode("team");
  d.set({ players: 8 });
  d.play();
  assert.ok(d.get("/api/state", { frame: 1 }).text.length < 4096);
  assert.ok(d.get("/api/schema").text.length < 16000);
  assert.ok(d.get("/api/settings").text.length < 8000);
});

test("schema matches the settings of every mode", () => {
  const d = createDevice();
  const schema = d.get("/api/schema").json;
  const keys = schema.params.map((p) => p[0]);
  assert.equal(new Set(keys).size, keys.length, "unique keys");
  assert.deepEqual(schema.modes.map((m) => m.key), MODES);
  for (const m of schema.modes) {
    const values = d.settings(m.key);
    const expected = schema.params.filter((p) => p[5] & (1 << m.id)).map((p) => p[0]);
    assert.deepEqual(Object.keys(values), expected, m.key);
  }
});

/* Every setting the panel offers for a mode must exist for a reason. */
test("effects and colours are only offered where a mode uses them", () => {
  const d = createDevice();
  for (const mode of ["versus", "passbomb"]) {
    const keys = Object.keys(d.settings(mode));
    for (const unused of ["fx.over.style", "fx.record.style", "color.progress"])
      assert.ok(!keys.includes(unused), mode + " " + unused);
    assert.ok(keys.includes("fx.winner.style"));
  }
  assert.ok(!("color.progress" in d.settings("team")));
});

test("state reports only new events", () => {
  const d = createDevice();
  d.play();
  const { seq } = d.state();
  assert.equal(d.state({ since: seq }).events.length, 0);
  d.miss();
  const fresh = d.state({ since: seq }).events;
  assert.ok(fresh.length > 0 && fresh.every((e) => e[0] > seq));
});

/* ---------------------------------------------------------------- stress */
function rng(seed) {
  let s = seed >>> 0 || 1;
  return (n) => { s ^= s << 13; s >>>= 0; s ^= s >>> 17; s ^= s << 5; s >>>= 0; return s % n; };
}

for (const seed of [1, 2, 3]) {
  test(`random settings and input never break the engine (seed ${seed})`, () => {
    const rand = rng(seed * 7919);
    const d = createDevice({ seed, now: seed === 3 ? 0xffffff00 : 1000 });
    const schema = d.get("/api/schema").json;
    const abilities = schema.abilities.length;
    for (let round = 0; round < 140; round++) {
      const m = schema.modes[round % MODES.length];
      d.mode(m.key);
      const values = {};
      for (const [key, , type, min, max, mask] of schema.params) {
        if (!(mask & (1 << m.id)) || key === "preset" || rand(3)) continue;
        /* favour the extremes, where bugs live */
        const pick = rand(4);
        const v = pick === 0 ? min : pick === 1 ? max : min + rand(max - min + 1);
        values[key] = type === 3 ? "#" + v.toString(16).padStart(6, "0") : v;
      }
      if ("countdown" in values) values.countdown = rand(200);
      const r = d.post("/api/settings", values);
      if (Object.keys(values).length) assert.equal(r.status, 200, r.text);
      d.post("/api/start");
      for (let i = 0; i < 250; i++) {
        d.tick(rand(400) + 1, rand(40) + 1);
        const action = rand(40);
        if (action < 18) d.press(rand(10) - 1);
        else if (action === 18) d.post("/api/ability", { id: rand(abilities), player: 1 + rand(8) });
        else if (action === 19) d.post("/api/powerup", { type: rand(8) });
        else if (action === 20 && rand(4) === 0) d.post("/api/stop");
        else if (action === 21) d.post("/api/start");
        else if (action === 22) {
          /* live edits while the game is running */
          const live = Object.fromEntries(Object.entries(values).filter(() => rand(2)));
          for (const [key, , type, min, max, mask] of schema.params) {
            if (!(mask & (1 << m.id)) || key === "preset" || rand(12)) continue;
            const v = rand(2) ? min : max;
            live[key] = type === 3 ? "#ffffff" : v;
          }
          if (Object.keys(live).length) d.post("/api/settings", live);
        } else if (action < 30) {
          d.until(() => d.phase() !== "play" || d.targets().some((t) => d.cursor() === t.start), 900, 1);
          d.press(-1);
        }
        if (i % 25 === 0) {
          const s = d.state({ frame: 1 });
          assert.ok(PHASES.includes(s.phase));
          assert.ok(d.cursor() >= 0 && d.cursor() < 24);
          assert.ok(s.score >= 0, m.key + " score " + s.score);
          assert.ok(s.lives === null || (s.lives >= 0 && s.lives <= 9));
          assert.ok(s.current < 8 && s.players.length <= 8);
          for (const t of d.targets()) assert.ok(t.start < 24 && t.width >= 1 && t.width <= 12);
        }
      }
      d.post("/api/stop");
      assert.equal(d.phase(), "attract");
      d.post("/api/mode/defaults", { mode: m.key });
    }
  });
}

test("random bytes sent to the importer are rejected safely", () => {
  const rand = rng(99);
  const d = createDevice();
  const alphabet = '{}[]":,0123456789.eE+-truefalsnmodevaluesprofile\\ u';
  for (let i = 0; i < 4000; i++) {
    let body = "";
    const n = rand(120);
    for (let k = 0; k < n; k++) body += alphabet[rand(alphabet.length)];
    assert.equal(d.post("/api/import", {}, body).status, 400, body);
    const bytes = Uint8Array.from({ length: rand(80) }, () => rand(256));
    assert.ok([400, 200].includes(d.post("/api/import", {}, bytes).status));
  }
  const file = d.get("/api/export").text;
  for (let i = 0; i < 1500; i++) {
    const at = rand(file.length);
    const mutated = rand(2) ? file.slice(0, at) : file.slice(0, at) + alphabet[rand(alphabet.length)] + file.slice(at + 1);
    assert.ok([200, 400].includes(d.post("/api/import", {}, mutated).status));
  }
  assert.equal(d.phase(), "attract");
});
