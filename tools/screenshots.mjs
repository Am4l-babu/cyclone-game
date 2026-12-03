/*
 * Regenerates the README screenshots from the real simulator and control panel.
 *
 *   python tools/build_sim.py && node tools/screenshots.mjs
 */
import { fileURLToPath, pathToFileURL } from "node:url";
import { dirname, join } from "node:path";
import { launch } from "../test/browser/cdp.mjs";
import { startServer } from "./devserver.mjs";

const root = join(dirname(fileURLToPath(import.meta.url)), "..");
const out = (name) => join(root, "docs", name);
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const ready = () => !!document.querySelector("[data-stat=score]");

const browser = await launch();
const server = await startServer(0);

/* ---- simulator, mid-game ---- */
const sim = await browser.page({ width: 1100, height: 860 });
await sim.goto(pathToFileURL(out("simulator.html")).href);
await sim.waitFor(ready);
await sim.evaluate(() => {
  localStorage.clear();
  cycloneSim.request("POST", "/api/system", { action: "factory_reset", confirm: "yes" });
  cycloneSim.request("POST", "/api/mode", { id: "safe" });
  cycloneSim.request("POST", "/api/settings", { "zone.capture": 0, "zone.move": 20000 });
});
await sleep(900);
await sim.evaluate(() => cycloneSim.request("POST", "/api/start", {}));
await sleep(2600);
await sim.screenshot(out("simulator-preview.png"));

/* ---- device control panel on a phone ---- */
const phone = await browser.page({ width: 390, height: 844, mobile: true });
await phone.goto(server.url);
await phone.waitFor(ready);
const show = async (mode, tab) => {
  await phone.evaluate((m) => {
    const s = document.querySelector(".modebar select");
    s.value = m;
    s.dispatchEvent(new Event("change"));
  }, mode);
  await sleep(500);
  await phone.evaluate((t) => document.querySelector(`nav [data-tab=${t}]`).click(), tab);
  await sleep(500);
};
await show("combo", "play");
await phone.evaluate(() => document.querySelector("[data-act=start]").click());
await sleep(2400);
await phone.screenshot(out("panel-play.png"));
await phone.evaluate(() => document.querySelector("[data-act=stop]").click());

await show("rush", "gameplay");
await phone.screenshot(out("panel-gameplay.png"));

await show("bomb", "powerups");
await phone.evaluate(() => {
  const card = document.querySelector("#content details");
  card.open = true;
  card.closest(".section").scrollIntoView();
  window.scrollBy(0, -56);  // clear the sticky tab bar
});
await sleep(200);
await phone.screenshot(out("panel-powerups.png"));

await browser.close();
server.close();
console.log("screenshots written to docs/");
