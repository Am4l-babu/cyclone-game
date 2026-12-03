/*
 * Real-browser tests of the simulator (opened from disk) and of the device
 * control panel (served by tools/devserver.mjs).
 *
 *   python tools/build_sim.py && node --test test/browser/
 */
import { test, before, after } from "node:test";
import assert from "node:assert/strict";
import { fileURLToPath, pathToFileURL } from "node:url";
import { dirname, join } from "node:path";
import { launch, findBrowser } from "./cdp.mjs";
import { startServer } from "../../tools/devserver.mjs";
import { MODES } from "../host/harness.mjs";

const root = join(dirname(fileURLToPath(import.meta.url)), "..", "..");
const SIM = pathToFileURL(join(root, "docs", "simulator.html")).href;
const skip = findBrowser() ? false : "no Chromium based browser found";
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

let browser, server;
before(async () => { if (!skip) { browser = await launch(); server = await startServer(0); } });
after(async () => { server?.close(); await browser?.close(); });

/* ---- in-page helpers (serialised into the page) ---- */
const ready = () => document.querySelectorAll("#panel select option").length === 14 &&
  !!document.querySelector("[data-stat=score]");
const click = (selector) => {
  const el = document.querySelector(selector);
  if (!el) throw new Error("missing " + selector);
  el.click();
  return true;
};
const tab = (page, name) => page.evaluate(click, `nav [data-tab=${name}]`);
const choose = async (page, mode) => {
  await page.evaluate((m) => {
    const s = document.querySelector("#panel .modebar select");
    s.value = m;
    s.dispatchEvent(new Event("change"));
  }, mode);
  await page.waitFor((m) => window.cycloneSim
    ? JSON.parse(cycloneSim.request("GET", "/api/mode").text).key === m
    : fetch("/api/mode").then((r) => r.json()).then((j) => j.key === m), [mode]);
  await sleep(120);
};
const settings = (page) => page.evaluate(() => window.cycloneSim
  ? JSON.parse(cycloneSim.request("GET", "/api/settings").text).values
  : fetch("/api/settings").then((r) => r.json()).then((j) => j.values));
const setInput = async (page, key, value) => {
  await page.waitFor((k) => !!document.querySelector(`#content [data-key="${k}"]`), [key]);
  await page.evaluate((k, v) => {
  const el = document.querySelector(`#content [data-key="${k}"]`);
  if (!el) throw new Error("no control for " + k);
  if (el.type === "checkbox") { el.checked = !!v; el.dispatchEvent(new Event("change")); return; }
  el.value = v;
  el.dispatchEvent(new Event(el.tagName === "SELECT" || el.type === "number" ? "change" : "input"));
  }, key, value);
};
const pick = (page, text) => page.evaluate((t) => {
  const b = [...document.querySelectorAll("#content button")].find((x) => x.textContent.includes(t));
  if (!b) throw new Error("no button " + t);
  b.click();
}, text);

test("simulator: loads offline with no errors or network requests", { skip }, async () => {
  const page = await browser.page();
  await page.goto(SIM);
  await page.waitFor(ready);
  assert.deepEqual(page.requests.filter((u) => /^https?:/.test(u)), []);
  assert.equal(await page.evaluate(() => document.querySelector("#stMsg").textContent), "ATTRACT MODE");
  assert.equal(await page.evaluate(() => document.querySelectorAll(".ring .dot").length), 24);
  assert.equal(await page.evaluate(() => document.querySelectorAll(".sdot").length), 6);
  await sleep(1200);
  assert.equal(await page.evaluate(() => cycloneSim.peek("active")), 0, "does not start by itself");
  assert.deepEqual(page.errors, []);
});

test("simulator: the keyboard plays Classic through all six levels", { skip }, async () => {
  const page = await browser.page();
  await page.goto(SIM);
  await page.waitFor(ready);
  await page.evaluate(() => { localStorage.clear(); });
  await page.goto(SIM);
  await page.waitFor(ready);
  /* an in-page player that presses Space when the cursor is on the target */
  await page.evaluate(() => {
    const s = window.cycloneSim;
    window.bot = setInterval(() => {
      if (s.peek("phase") !== 2) return;
      const c = s.peek("cursor"), start = s.peek("targetStart"), width = s.peek("targetWidth");
      if ((c - start + 24) % 24 < width)
        dispatchEvent(new KeyboardEvent("keydown", { code: "Space", key: " ", bubbles: true }));
    }, 1);
  });
  /* slow the levels so a timer based bot can be exact */
  await page.evaluate(() => {
    for (let l = 0; l < 6; l++) cycloneSim.request("GET", "/speed", { l, v: 120 });
  });
  await page.key("Space", " ", 32);
  await page.waitFor(() => document.querySelector("#stMsg").textContent.includes("WIN"), [], 90000);
  await page.evaluate(() => clearInterval(window.bot));
  const scores = await page.evaluate(() => JSON.parse(cycloneSim.request("GET", "/api/scores").text));
  assert.equal(scores.modes[0].bestLevel, 6);
  assert.deepEqual(page.errors, []);
});

test("simulator: every mode shows its settings and can be played", { skip }, async () => {
  const page = await browser.page();
  await page.goto(SIM);
  await page.waitFor(ready);
  await page.evaluate(() => cycloneSim.request("POST", "/api/system", { action: "factory_reset", confirm: "yes" }));
  for (const mode of MODES) {
    await choose(page, mode);
    for (const name of ["difficulty", "gameplay", "leds", "effects", "powerups", "abilities",
      "presets", "scores", "system", "play"]) {
      await tab(page, name);
      await sleep(40);
      const text = await page.evaluate(() => document.querySelector("#panel").textContent);
      assert.ok(text.length > 40, `${mode} ${name}`);
      assert.doesNotMatch(text, /\[object|undefined|NaN/, `${mode} ${name}`);
    }
    await tab(page, "leds");
    const shown = await page.evaluate(() => [...document.querySelectorAll("#content [data-key]")].map((e) => e.dataset.key));
    assert.ok(shown.includes("color.cursor") && shown.includes("bright.ring"), mode);
    await tab(page, "gameplay");
    const keys = await page.evaluate(() => [...document.querySelectorAll("#content [data-key]")].map((e) => e.dataset.key));
    const values = await settings(page);
    for (const key of keys) assert.ok(key in values, `${mode} shows a setting it does not have: ${key}`);
    await tab(page, "play");
    await page.waitFor(() => document.querySelectorAll(".pressbtn").length >= 1);
    await page.evaluate(() => document.activeElement.blur());
    await page.key("Space", " ", 32);
    await page.waitFor(() => [1, 2, 5].includes(cycloneSim.peek("phase")));
    if (await page.evaluate(() => cycloneSim.peek("phase") === 5)) await page.key("Space", " ", 32);
    await page.waitFor(() => cycloneSim.peek("phase") === 2);
    await sleep(250);
    await page.key("Space", " ", 32);
    await sleep(100);
    await page.evaluate(click, "[data-act=stop]");
    await page.waitFor(() => cycloneSim.peek("phase") === 0);
  }
  assert.deepEqual(page.errors, []);
});

test("simulator: controls update the core and survive a reload", { skip }, async () => {
  const page = await browser.page();
  await page.goto(SIM);
  await page.waitFor(ready);
  await choose(page, "combo");
  await tab(page, "gameplay");
  await setInput(page, "speed.start", 123);
  await setInput(page, "lives", 7);
  await tab(page, "leds");
  await setInput(page, "color.target", "#ff00ff");
  await setInput(page, "bright.ring", 200);
  await tab(page, "effects");
  await setInput(page, "fx.hit.style", 4);
  await tab(page, "powerups");
  await setInput(page, "pu.slow.chance", 77);
  await tab(page, "abilities");
  await setInput(page, "ability.start", 3);
  await sleep(500);
  let v = await settings(page);
  assert.deepEqual([v["speed.start"], v.lives, v["color.target"], v["bright.ring"], v["fx.hit.style"],
    v["pu.slow.chance"], v["ability.start"], v.preset], [123, 7, "#ff00ff", 200, 4, 77, 3, 10]);

  /* difficulty button */
  await tab(page, "difficulty");
  await pick(page, "Insane");
  await sleep(300);
  v = await settings(page);
  assert.deepEqual([v.preset, v.lives], [3, 1]);
  assert.equal(v["color.target"], "#ff00ff");

  /* abilities from the play tab */
  await tab(page, "play");
  await page.evaluate(click, "[data-act=start]");
  await page.waitFor(() => cycloneSim.peek("phase") === 2);
  await page.waitFor(() => { const b = document.querySelector("[data-ability=slow]"); return b && !b.disabled; });
  await page.evaluate(click, "[data-ability=slow]");
  await page.waitFor(() => document.querySelector(".chips").textContent.includes("Slow"));
  await page.evaluate(click, "[data-act=reset]");

  await sleep(2500);
  await page.goto(SIM);
  await page.waitFor(ready);
  assert.equal(await page.evaluate(() => document.querySelector(".modebar select").value), "combo");
  assert.equal((await settings(page))["color.target"], "#ff00ff");
  assert.deepEqual(page.errors, []);
});

test("simulator: presets, export / import and factory reset through the UI", { skip }, async () => {
  const page = await browser.page();
  await page.goto(SIM);
  await page.waitFor(ready);
  await page.evaluate(() => cycloneSim.request("POST", "/api/system", { action: "factory_reset", confirm: "yes" }));
  await choose(page, "safe");
  await tab(page, "presets");
  await page.evaluate(() => { document.querySelector("[data-field=presetName]").value = "<b>My & zones</b>"; });
  await page.evaluate(click, "[data-act=savePreset]");
  await page.waitFor(() => document.querySelectorAll("[data-preset-id]").length === 1);
  assert.equal(await page.evaluate(() => document.querySelector("[data-preset-id] b").textContent),
    "<b>My & zones</b>", "names are shown as text, never as markup");
  await page.evaluate(click, "[data-preset-id] [data-act=duplicate]");
  await page.waitFor(() => document.querySelectorAll("[data-preset-id]").length === 2);
  await page.evaluate(click, "[data-preset-id] [data-act=edit]");
  await page.waitFor(() => !!document.querySelector("[data-preset-id] [data-act=rename]"));
  await page.evaluate(() => {
    document.querySelector("[data-preset-id] input[type=text]").value = "Renamed";
    document.querySelector("[data-preset-id] [data-act=rename]").click();
  });
  await page.waitFor(() => document.querySelector("[data-preset-id] b").textContent === "Renamed");

  await page.waitFor(() => !!document.querySelector("[data-act=showExport]"));
  await page.evaluate(click, "[data-act=showExport]");
  await page.waitFor(() => document.querySelector("[data-field=json]").value.includes("cyclone-config"));
  const file = await page.evaluate(() => document.querySelector("[data-field=json]").value);

  await tab(page, "system");
  await page.waitFor(() => document.querySelector("#content").textContent.includes("CycloneGame"));
  await pick(page, "Factory reset");
  await sleep(100);
  await pick(page, "Tap again to confirm");
  await page.waitFor(() => document.querySelector(".modebar select").value === "classic");

  await tab(page, "presets");
  await page.waitFor(() => !!document.querySelector("[data-act=import]"));
  await page.evaluate((text) => { document.querySelector("[data-field=json]").value = text; }, file);
  await page.evaluate(click, "[data-act=import]");
  await page.waitFor(() => JSON.parse(cycloneSim.request("GET", "/api/presets").text).presets.length === 2);
  await page.evaluate((text) => { document.querySelector("[data-field=json]").value = text; }, "{broken");
  await page.evaluate(click, "[data-act=import]");
  await page.waitFor(() => document.querySelector("#toast").textContent.includes("not valid JSON"));
  assert.deepEqual(page.errors, []);
});

test("simulator: browser-assisted match uses two keys", { skip }, async () => {
  const page = await browser.page();
  await page.goto(SIM);
  await page.waitFor(ready);
  await choose(page, "versus");
  await tab(page, "gameplay");
  await setInput(page, "match.type", 1);
  await sleep(400);
  await tab(page, "play");
  await page.waitFor(() => !document.querySelector("#p2").hidden);
  assert.equal(await page.evaluate(() => document.querySelectorAll(".pressbtn").length), 2);
  await page.evaluate(() => document.activeElement.blur());
  await page.key("Space", " ", 32);
  await page.key("Enter", "Enter", 13);
  await page.waitFor(() => cycloneSim.peek("phase") === 2);
  await page.key("Space", " ", 32);
  await page.key("KeyL", "l", 76);
  const s = await page.waitFor(() => {
    const j = JSON.parse(cycloneSim.request("GET", "/api/state").text);
    return j.players[0].attempts === 1 && j.players[1].attempts === 1 && j;
  });
  assert.deepEqual(s.extra.done, [1, 1]);
  assert.deepEqual(page.errors, []);
});

test("both pages fit a phone screen", { skip }, async () => {
  for (const url of [SIM, server.url]) {
    const page = await browser.page({ width: 360, height: 740, mobile: true });
    await page.goto(url);
    await page.waitFor(ready);
    for (const mode of ["classic", "passbomb", "safe"]) {
      await choose(page, mode);
      for (const name of ["play", "difficulty", "gameplay", "leds", "effects", "powerups",
        "abilities", "presets", "scores", "system"]) {
        await tab(page, name);
        await sleep(80);
        const width = await page.evaluate(() => document.documentElement.scrollWidth);
        assert.ok(width <= 361, `${url.slice(0, 20)} ${mode} ${name}: ${width}px wide`);
      }
    }
    assert.deepEqual(page.errors, []);
  }
});

test("device panel: live status, start / press / stop and sync between two pages", { skip }, async () => {
  const page = await browser.page({ width: 420, height: 900 });
  const other = await browser.page({ width: 420, height: 900 });
  await page.goto(server.url);
  await other.goto(server.url);
  await page.waitFor(ready);
  await other.waitFor(ready);
  await choose(page, "endless");
  await other.waitFor(() => document.querySelector(".modebar select").value === "endless");

  await page.evaluate(click, "[data-act=start]");
  await page.waitFor(() => document.querySelector("[data-stat=phase]").textContent === "play");
  await page.waitFor(() => document.querySelector(".preview i").style.background !== "" ||
    document.querySelectorAll(".preview i[style*=background]").length > 0);
  await page.evaluate(() => document.querySelector(".pressbtn").dispatchEvent(new PointerEvent("pointerdown", { bubbles: true })));
  await page.waitFor(() => fetch("/api/state").then((r) => r.json()).then((s) => s.players[0].attempts >= 1));
  await page.evaluate(click, "[data-act=stop]");
  await page.waitFor(() => document.querySelector("[data-stat=phase]").textContent === "attract");

  /* a change on one page reaches the other */
  await tab(other, "gameplay");
  await tab(page, "gameplay");
  await setInput(page, "speed.start", 222);
  await other.waitFor(() => document.querySelector('#content [data-key="speed.start"]').value === "222");

  /* player names */
  await choose(page, "passbomb");
  await tab(page, "gameplay");
  await page.evaluate(() => { document.querySelector("[data-name='1']").value = "Meera"; });
  await pick(page, "Save names");
  await sleep(300);
  await tab(page, "play");
  await page.evaluate(click, "[data-act=start]");
  await page.waitFor(() => document.querySelector(".banner").textContent.includes("Meera"));
  assert.ok(await page.evaluate(() => document.querySelector(".pressbtn").textContent.includes("Meera")));
  await page.evaluate(click, "[data-act=stop]");

  await tab(page, "system");
  await page.waitFor(() => !!document.querySelector("input[type=password]"));
  await page.evaluate(() => { document.querySelector("input[type=password]").value = "new-password-1"; });
  await pick(page, "Save");
  await page.waitFor(() => document.querySelector("#content").textContent.includes("changed"));
  assert.deepEqual(page.errors, []);
  assert.deepEqual(other.errors, []);
});

test("captive portal over HTTP: probes redirect once and the panel is served", { skip }, async () => {
  for (const path of ["generate_204", "hotspot-detect.html", "connecttest.txt", "ncsi.txt", "anything"]) {
    const r = await fetch(server.url + path, { redirect: "manual" });
    assert.equal(r.status, 302, path);
    assert.equal(r.headers.get("location"), "/");
  }
  assert.equal((await fetch(server.url)).status, 200);
});
