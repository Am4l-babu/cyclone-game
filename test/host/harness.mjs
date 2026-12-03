/*
 * Host test harness: runs the WebAssembly build of the firmware core with a
 * virtual millisecond clock and an in-memory flash file system.
 *
 *   python tools/build_sim.py --wasm && node --test test/host/
 */
import { readFileSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { dirname, join } from "node:path";

const here = dirname(fileURLToPath(import.meta.url));
const module_ = new WebAssembly.Module(readFileSync(join(here, "..", "..", "build", "cyclone.wasm")));

export const MODES = ["classic", "endless", "sudden", "precision", "memory", "rush", "safe",
  "reverse", "bomb", "hunt", "combo", "versus", "passbomb", "team"];
export const PHASES = ["attract", "countdown", "play", "freeze", "effect", "prompt"];
const PEEK = { cursor: 0, dir: 1, phase: 2, clock: 3, level: 4, targetActive: 5, targetStart: 6,
  targetWidth: 7, current: 8, pickupType: 9, pickupPos: 10, pickupWidth: 11, brightRing: 12,
  brightStrip: 13, active: 14, score: 15, lives: 16, alive: 17, eventSeq: 18, result: 19,
  period: 20, targetOwner: 21, timeLeft: 22, lastStep: 23, winner: 24, charges: 25,
  streak: 26, mode: 27, pending: 28 };
export const RESULTS = ["none", "win", "lose", "timeup", "player", "draw", "stopped"];

export const wrap = (p) => ((p % 24) + 24) % 24;
export const inZone = (pos, start, width) => wrap(pos - start) < width;

export function createDevice({ files = new Map(), legacy = null, seed = 12345, now = 1000 } = {}) {
  let x;
  const dev = { files, writes: 0, now: now >>> 0 };
  const bytes = () => new Uint8Array(x.memory.buffer);
  const text = (p, n) => new TextDecoder().decode(bytes().slice(p, p + n));
  const env = {
    fs_read(p, pl, buf, cap) {
      const data = files.get(text(p, pl));
      if (!data || data.length > cap) return -1;
      bytes().set(data, buf);
      return data.length;
    },
    fs_write(p, pl, buf, len) {
      files.set(text(p, pl), bytes().slice(buf, buf + len));
      dev.writes++;
      return 1;
    },
    fs_remove(p, pl) { files.delete(text(p, pl)); },
  };
  x = new WebAssembly.Instance(module_, { env }).exports;
  x.cy_init();
  dev.x = x;

  dev.boot = (image = legacy, bootSeed = seed) => {
    if (image) bytes().set(image, x.cy_legacy());
    x.cy_boot(bootSeed, dev.now, image ? 1 : 0);
  };
  dev.boot();

  /* ---- time and input ---- */
  dev.tick = (ms = 1, step = 1) => {
    for (let t = 0; t < ms; t += step) {
      dev.now = (dev.now + Math.min(step, ms - t)) >>> 0;
      x.cy_update(dev.now);
    }
  };
  dev.press = (source = -1) => Boolean(x.cy_press(dev.now, dev.now, source));
  dev.button = (down, latched = false, latchedAt = dev.now) =>
    Boolean(x.cy_button(dev.now, down ? 1 : 0, latched ? 1 : 0, latchedAt));

  /* ---- inspection ---- */
  dev.peek = (name, i = 0) => x.cy_peek(PEEK[name], i);
  dev.phase = () => PHASES[dev.peek("phase")];
  dev.result = () => RESULTS[dev.peek("result")];
  dev.cursor = () => dev.peek("cursor");
  dev.targets = () => {
    const list = [];
    for (let i = 0; i < 8; i++) {
      if (dev.peek("targetActive", i))
        list.push({ i, start: dev.peek("targetStart", i), width: dev.peek("targetWidth", i),
                    owner: dev.peek("targetOwner", i) });
    }
    return list;
  };
  dev.frame = () => {
    const p = x.cy_frame();
    const raw = bytes().slice(p, p + 90);
    const led = (i) => [raw[i * 3], raw[i * 3 + 1], raw[i * 3 + 2]];
    return { ring: Array.from({ length: 24 }, (_, i) => led(i)),
             strip: Array.from({ length: 6 }, (_, i) => led(24 + i)) };
  };

  /* ---- API ---- */
  dev.request = (method, path, params = {}, body = "") => {
    const query = new URLSearchParams(params).toString();
    const enc = new TextEncoder();
    const parts = [enc.encode(path), enc.encode(query), typeof body === "string" ? enc.encode(body) : body];
    const base = x.cy_in();
    let at = base;
    for (const part of parts) {
      bytes().set(part, at);
      bytes()[at + part.length] = 0;
      at += part.length + 1;
    }
    const status = x.cy_request(method === "POST" ? 1 : 0, dev.now,
      parts[0].length, parts[1].length, parts[2].length);
    const out = text(x.cy_out(), x.cy_out_len());
    return { status, text: out, get json() { return JSON.parse(out); } };
  };
  dev.get = (path, params) => dev.request("GET", path, params);
  dev.post = (path, params, body) => dev.request("POST", path, params, body);
  dev.settings = (mode) => dev.get("/api/settings", mode ? { mode } : {}).json.values;
  dev.set = (values, mode) => {
    const r = dev.post("/api/settings", mode ? { mode, ...values } : values);
    if (r.status !== 200) throw new Error("settings rejected: " + r.text);
    return r;
  };
  dev.state = (params) => dev.get("/api/state", params).json;
  dev.mode = (key) => {
    const r = dev.post("/api/mode", { id: key });
    if (r.status !== 200) throw new Error(r.text);
  };
  dev.portal = (host, path) => {
    const enc = new TextEncoder();
    const h = enc.encode(host), p = enc.encode(path), base = x.cy_in();
    bytes().set(h, base); bytes()[base + h.length] = 0;
    bytes().set(p, base + h.length + 1); bytes()[base + h.length + 1 + p.length] = 0;
    return ["ui", "api", "redirect", "notfound"][x.cy_portal(h.length)];
  };

  /* ---- playing helpers ---- */
  /* Advance until the predicate holds; false when it never does. */
  dev.until = (predicate, limit = 120000, step = 1) => {
    for (let t = 0; t <= limit; t += step) {
      if (predicate()) return true;
      dev.tick(step, step);
    }
    return false;
  };
  dev.waitPhase = (name, limit) => dev.until(() => dev.phase() === name, limit);
  /* Start a game and get to the playing phase, answering any prompt. */
  dev.play = () => {
    if (dev.phase() === "attract") dev.press();
    dev.until(() => ["play", "prompt"].includes(dev.phase()));
    if (dev.phase() === "prompt") dev.press();
    if (!dev.waitPhase("play")) throw new Error("did not reach play: " + dev.phase());
  };
  /* Get back to PLAY after a pause, effect or hand-over prompt. */
  dev.resume = () => {
    dev.until(() => ["play", "prompt", "attract"].includes(dev.phase()));
    if (dev.phase() === "prompt") {
      dev.press();
      dev.waitPhase("play");
    }
    return dev.phase() === "play";
  };
  const free = (c) => {
    const type = dev.peek("pickupType");
    return type < 0 || !inZone(c, dev.peek("pickupPos"), dev.peek("pickupWidth"));
  };
  dev.pressAt = (predicate, source = -1, limit = 60000) => {
    const ok = dev.until(() => dev.phase() === "play" && predicate(dev.cursor()), limit);
    if (ok) dev.press(source);
    return ok;
  };
  dev.hit = (targetIndex = null, source = -1) => dev.pressAt((c) => dev.targets().some(
    (t) => (targetIndex === null || t.i === targetIndex) && inZone(c, t.start, t.width)), source);
  dev.miss = (source = -1) => dev.pressAt((c) =>
    free(c) && !dev.targets().some((t) => inZone(c, t.start - 1, t.width + 2)), source);
  return dev;
}

/* A v1 EEPROM image. */
export function legacyImage({ speeds, brightness, run, target, presets = [] } = {}) {
  const e = new Uint8Array(512).fill(0xff);
  if (speeds) e.set(speeds, 0);
  if (brightness !== undefined) e[10] = brightness;
  if (run) e.set(run, 11);
  if (target) e.set(target, 14);
  presets.forEach((p, i) => {
    if (!p) return;
    const at = 20 + i * 36;
    e[at] = 1;
    const name = new Uint8Array(20);
    name.set(new TextEncoder().encode(p.name).slice(0, 19));
    e.set(name, at + 1);
    e.set(p.speeds, at + 21);
  });
  return e;
}
