/* A very small Chrome DevTools Protocol client (no dependencies). Finds Edge,
   Chrome or Chromium, or uses the CY_BROWSER environment variable. */
import { spawn } from "node:child_process";
import { existsSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";

export function findBrowser() {
  return [
    process.env.CY_BROWSER,
    "C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe",
    "C:/Program Files/Google/Chrome/Application/chrome.exe",
    "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",
    "/usr/bin/google-chrome",
    "/usr/bin/chromium",
    "/usr/bin/chromium-browser",
  ].find((p) => p && existsSync(p));
}

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

export async function launch() {
  const profile = mkdtempSync(join(tmpdir(), "cy-browser-"));
  const proc = spawn(findBrowser(), [
    "--headless=new", "--remote-debugging-port=0", `--user-data-dir=${profile}`,
    "--no-first-run", "--no-default-browser-check", "--disable-background-networking",
    "--disable-sync", "--disable-extensions", "--hide-scrollbars",
    "--disable-background-timer-throttling", "--disable-renderer-backgrounding", "about:blank",
  ], { stdio: "ignore" });

  const portFile = join(profile, "DevToolsActivePort");
  for (let i = 0; i < 200 && !existsSync(portFile); i++) await sleep(50);
  await sleep(100);
  const [port, path] = readFileSync(portFile, "utf8").trim().split("\n");
  const ws = new WebSocket(`ws://127.0.0.1:${port}${path}`);
  await new Promise((resolve, reject) => { ws.onopen = resolve; ws.onerror = reject; });

  let nextId = 0;
  const waiting = new Map(), listeners = new Map();
  ws.onmessage = (event) => {
    const message = JSON.parse(event.data);
    if (message.id) {
      const { resolve, reject } = waiting.get(message.id);
      waiting.delete(message.id);
      if (message.error) reject(new Error(message.error.message));
      else resolve(message.result);
    } else if (listeners.has(message.sessionId)) {
      listeners.get(message.sessionId)(message);
    }
  };
  const send = (method, params = {}, sessionId) => new Promise((resolve, reject) => {
    const id = ++nextId;
    waiting.set(id, { resolve, reject });
    ws.send(JSON.stringify({ id, method, params, sessionId }));
  });

  return {
    async page({ width = 1200, height = 900, mobile = false } = {}) {
      /* its own window: background tabs are hidden and would stop updating */
      const { targetId } = await send("Target.createTarget", { url: "about:blank", newWindow: true });
      const { sessionId } = await send("Target.attachToTarget", { targetId, flatten: true });
      const call = (method, params) => send(method, params, sessionId);
      const errors = [], requests = [];
      listeners.set(sessionId, ({ method, params }) => {
        if (method === "Runtime.exceptionThrown")
          errors.push(params.exceptionDetails.exception?.description || params.exceptionDetails.text);
        if (method === "Runtime.consoleAPICalled" && params.type === "error")
          errors.push(params.args.map((a) => a.value || a.description).join(" "));
        if (method === "Network.requestWillBeSent") requests.push(params.request.url);
      });
      await call("Runtime.enable");
      await call("Page.enable");
      await call("Network.enable");
      const size = (w, h, m) => call("Emulation.setDeviceMetricsOverride",
        { width: w, height: h, deviceScaleFactor: 1, mobile: m });
      await size(width, height, mobile);

      const page = {
        errors, requests, size,
        async evaluate(fn, ...args) {
          const expression = `(${fn})(...${JSON.stringify(args)})`;
          const r = await call("Runtime.evaluate", { expression, awaitPromise: true, returnByValue: true });
          if (r.exceptionDetails)
            throw new Error(r.exceptionDetails.exception?.description || r.exceptionDetails.text);
          return r.result.value;
        },
        async waitFor(fn, args = [], timeout = 15000) {
          const until = Date.now() + timeout;
          for (;;) {
            const value = await page.evaluate(fn, ...args);
            if (value) return value;
            if (Date.now() > until) throw new Error(`timed out waiting for ${fn} ${JSON.stringify(args)}`);
            await sleep(40);
          }
        },
        async goto(url) {
          await call("Page.navigate", { url });
          await sleep(150);
          await page.waitFor(() => document.readyState === "complete");
        },
        async key(code, key, keyCode) {
          const base = { code, key, windowsVirtualKeyCode: keyCode };
          await call("Input.dispatchKeyEvent", { type: "keyDown", ...base, text: key.length === 1 ? key : key === "Enter" ? "\r" : "" });
          await call("Input.dispatchKeyEvent", { type: "keyUp", ...base });
        },
        async screenshot(file, { full = false } = {}) {
          const r = await call("Page.captureScreenshot", { format: "png", captureBeyondViewport: full });
          writeFileSync(file, Buffer.from(r.data, "base64"));
        },
      };
      return page;
    },
    async close() {
      try { await send("Browser.close"); } catch { /* already gone */ }
      ws.close();
      await sleep(400);
      proc.kill();
      try { rmSync(profile, { recursive: true, force: true }); } catch { /* still locked */ }
    },
  };
}
