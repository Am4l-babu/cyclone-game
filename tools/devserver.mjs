/*
 * Serves the device control panel on your computer, backed by the WebAssembly
 * build of the firmware core. Handy for working on web/ without hardware.
 *
 *   python tools/build_sim.py --wasm
 *   node tools/devserver.mjs            -> http://127.0.0.1:8080
 *
 * Settings live in memory and are lost when the server stops.
 */
import { createServer } from "node:http";
import { readFileSync } from "node:fs";
import { fileURLToPath, pathToFileURL } from "node:url";
import { dirname, join } from "node:path";
import { createDevice } from "../test/host/harness.mjs";

const web = join(dirname(fileURLToPath(import.meta.url)), "..", "web");
const read = (name) => readFileSync(join(web, name), "utf8");
/* Same inlining rule as tools/build_web.py. */
const panelPage = () =>
  read("index.html").replace(/\/\*@include ([\w.\-]+)\*\//g, (_, name) => read(name));

export function startServer(port = 8080) {
  const device = createDevice({ seed: Date.now() >>> 0 });
  device.x.cy_pretend_device(1);
  let last = Date.now();
  const clock = setInterval(() => {
    const now = Date.now();
    device.tick(Math.min(now - last, 250));
    last = now;
  }, 4);

  const server = createServer((req, res) => {
    const url = new URL(req.url, "http://device");
    const chunks = [];
    req.on("data", (c) => chunks.push(c));
    req.on("end", () => {
      /* Pretend to be the access point so the portal rules apply. */
      const host = (req.headers.host || "").replace(/^(127\.0\.0\.1|localhost)(:\d+)?$/, "192.168.4.1");
      const action = device.portal(host, url.pathname);
      if (action === "ui") {
        res.writeHead(200, { "Content-Type": "text/html; charset=utf-8", "Cache-Control": "no-store" });
        res.end(panelPage());
      } else if (action === "api") {
        const params = Object.fromEntries(url.searchParams);
        let body = Buffer.concat(chunks).toString("utf8");
        if ((req.headers["content-type"] || "").startsWith("application/x-www-form-urlencoded")) {
          Object.assign(params, Object.fromEntries(new URLSearchParams(body)));
          body = "";
        }
        const reply = device.request(req.method, url.pathname, params, body);
        res.writeHead(reply.status, { "Content-Type": url.pathname.startsWith("/api/") ? "application/json" : "text/plain" });
        res.end(reply.text);
      } else if (action === "redirect") {
        res.writeHead(302, { Location: "/", "Cache-Control": "no-store" });
        res.end();
      } else {
        res.writeHead(404);
        res.end("Not found");
      }
    });
  });

  return new Promise((resolve) => {
    server.listen(port, "127.0.0.1", () => resolve({
      device,
      url: `http://127.0.0.1:${server.address().port}/`,
      close() { clearInterval(clock); server.closeAllConnections(); server.close(); },
    }));
  });
}

if (import.meta.url === pathToFileURL(process.argv[1] || "").href) {
  const server = await startServer(Number(process.argv[2]) || 8080);
  console.log("Control panel: " + server.url);
}
