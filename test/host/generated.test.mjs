/* The committed build outputs must match the current sources. If this fails run
   `python tools/build_sim.py` and `python tools/build_web.py`. */
import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { gunzipSync } from "node:zlib";
import { fileURLToPath } from "node:url";
import { dirname, join } from "node:path";

const root = join(dirname(fileURLToPath(import.meta.url)), "..", "..");
const read = (path) => readFileSync(join(root, path), "utf8").replace(/\r\n/g, "\n");
const assemble = (page) => read("web/" + page)
  .replace(/\/\*@include ([\w.\-]+)\*\//g, (_, name) => read("web/" + name));

test("docs/simulator.html is built from the current core and web sources", () => {
  const wasm = readFileSync(join(root, "build", "cyclone.wasm")).toString("base64");
  const expected = assemble("sim.html").replace("@@WASM_BASE64@@", () => wasm);
  assert.ok(read("docs/simulator.html") === expected, "simulator is out of date");
});

test("src/ui/web_ui.h holds the current control panel", () => {
  const header = read("src/ui/web_ui.h");
  const body = header.slice(header.indexOf("{") + 1, header.lastIndexOf("}"));
  const bytes = Uint8Array.from(body.match(/0x[0-9a-f]{2}/g), (h) => parseInt(h, 16));
  assert.equal(bytes.length, Number(header.match(/WEB_UI_GZ_LEN = (\d+)/)[1]));
  assert.ok(gunzipSync(bytes).toString("utf8") === assemble("index.html"), "panel is out of date");
});
