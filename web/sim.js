/* Simulator host: runs the WebAssembly build of the firmware core, stores its
   "flash" in localStorage and draws the LEDs. No game rules live in this file. */
"use strict";

(async function simulator() {
  const $ = (s) => document.querySelector(s);
  const reduceMotion = matchMedia("(prefers-reduced-motion: reduce)").matches;
  const STORE_KEY = "cyclone-v3-sim";

  /* ------------------------------------------------------------ storage */
  const files = new Map();
  const toBase64 = (bytes) => btoa(String.fromCharCode(...bytes));
  const fromBase64 = (text) => Uint8Array.from(atob(text), (c) => c.charCodeAt(0));
  try {
    for (const [k, v] of Object.entries(JSON.parse(localStorage.getItem(STORE_KEY)) || {}))
      files.set(k, fromBase64(v));
  } catch (e) { /* private browsing or damaged data: start fresh */ }
  let saveTimer = null;
  function persist() {
    clearTimeout(saveTimer);
    saveTimer = null;
    try {
      localStorage.setItem(STORE_KEY, JSON.stringify(Object.fromEntries([...files].map(([k, v]) => [k, toBase64(v)]))));
    } catch (e) { /* storage unavailable: settings last for this visit only */ }
  }
  const changed = () => { if (!saveTimer) saveTimer = setTimeout(persist, 200); };

  /* ------------------------------------------------------------ core */
  let x;
  const mem = () => new Uint8Array(x.memory.buffer);
  const decoder = new TextDecoder(), encoder = new TextEncoder();
  const str = (p, n) => decoder.decode(mem().slice(p, p + n));
  const env = {
    fs_read(p, pl, buf, cap) {
      const data = files.get(str(p, pl));
      if (!data || data.length > cap) return -1;
      mem().set(data, buf);
      return data.length;
    },
    fs_write(p, pl, buf, len) { files.set(str(p, pl), mem().slice(buf, buf + len)); changed(); return 1; },
    fs_remove(p, pl) { files.delete(str(p, pl)); changed(); },
  };
  try {
    x = (await WebAssembly.instantiate(fromBase64(WASM_BASE64), { env })).instance.exports;
  } catch (e) {
    $("#stMsg").textContent = "THIS BROWSER CANNOT RUN THE GAME";
    $("#panel").textContent = "WebAssembly is required: " + e.message;
    return;
  }
  const PEEK = { cursor: 0, phase: 2, level: 4, targetActive: 5, targetStart: 6, targetWidth: 7, current: 8, brightRing: 12, brightStrip: 13, active: 14, eventSeq: 18, period: 20, mode: 27 };
  const peek = (name, i = 0) => x.cy_peek(PEEK[name], i);
  const PHASES = ["attract", "countdown", "play", "freeze", "effect", "prompt"];

  const clockNow = () => Math.floor(performance.now()) >>> 0;
  let last = clockNow();
  x.cy_init();
  x.cy_boot((Math.random() * 0xffffffff) >>> 0, last, 0);

  function request(method, path, params, body) {
    const query = new URLSearchParams(params).toString();
    const parts = [encoder.encode(path), encoder.encode(query), encoder.encode(body || "")];
    if (parts.reduce((n, p) => n + p.length + 1, 0) > x.cy_in_cap())
      return { status: 413, text: '{"ok":false,"error":"request body too large"}' };
    let at = x.cy_in();
    for (const part of parts) {
      mem().set(part, at);
      mem()[at + part.length] = 0;
      at += part.length + 1;
    }
    const status = x.cy_request(method === "POST" ? 1 : 0, last, parts[0].length, parts[1].length, parts[2].length);
    return { status, text: str(x.cy_out(), x.cy_out_len()) };
  }

  /* ------------------------------------------------------------ LEDs */
  const ringEl = $("#ring"), dots = [], sdots = [];
  for (let i = 0; i < 24; i++) {
    const a = (i / 24) * Math.PI * 2 - Math.PI / 2;
    const d = document.createElement("i");
    d.className = "dot";
    d.style.left = 50 + 44 * Math.cos(a) + "%";
    d.style.top = 50 + 44 * Math.sin(a) + "%";
    ringEl.appendChild(d);
    dots.push(d);
  }
  for (let i = 0; i < 6; i++) {
    const d = document.createElement("i");
    d.className = "sdot";
    $("#score").appendChild(d);
    sdots.push(d);
  }
  const trail = new Float32Array(24);
  let trailColor = [255, 0, 0];
  const trailToggle = $("#trailToggle");

  function paint(el, rgb, brightness, alpha = 1) {
    if (!rgb || !(rgb[0] | rgb[1] | rgb[2])) {
      if (el.dataset.c) { el.style.background = el.style.boxShadow = ""; el.dataset.c = ""; }
      return;
    }
    /* screens are far dimmer than LEDs: lift low brightness settings */
    const gain = Math.min(1, 0.55 + (brightness / 255) * 0.6);
    const [r, g, b] = rgb.map((v) => Math.round(v * gain));
    const css = `rgba(${r},${g},${b},${alpha.toFixed(2)})`;
    if (el.dataset.c === css) return;
    el.dataset.c = css;
    el.style.background = css;
    el.style.boxShadow = `0 0 ${12 * alpha}px ${2 * alpha}px ${css}`;
  }
  function render() {
    const p = x.cy_frame(), raw = mem().subarray(p, p + 90);
    const led = (i) => [raw[i * 3], raw[i * 3 + 1], raw[i * 3 + 2]];
    const playing = PHASES[peek("phase")] === "play";
    const bright = peek("brightRing");
    for (let i = 0; i < 24; i++) {
      const c = led(i);
      if (c[0] | c[1] | c[2]) paint(dots[i], c, bright);
      else if (playing && trailToggle.checked && trail[i] > 0.05) paint(dots[i], trailColor, bright, trail[i] * 0.8);
      else paint(dots[i], null);
    }
    for (let i = 0; i < 6; i++) paint(sdots[i], led(24 + i), peek("brightStrip"));
  }

  /* ------------------------------------------------------------ sound */
  let muted = true, audio = null;
  function tone(freq, dur, type = "sine", gain = 0.07, delay = 0) {
    if (muted) return;
    audio = audio || new (window.AudioContext || window.webkitAudioContext)();
    const o = audio.createOscillator(), g = audio.createGain(), t = audio.currentTime + delay;
    o.type = type;
    o.frequency.value = freq;
    o.connect(g);
    g.connect(audio.destination);
    g.gain.setValueAtTime(0.0001, t);
    g.gain.exponentialRampToValueAtTime(gain, t + 0.01);
    g.gain.exponentialRampToValueAtTime(0.0001, t + dur);
    o.start(t);
    o.stop(t + dur + 0.02);
  }
  const notes = (list, type, gain, gap) => list.forEach((f, i) => tone(f, 0.18, type, gain, i * gap));
  const SOUNDS = {
    hit: () => notes([660, 990], "triangle", 0.09, 0.07),
    perfect: () => notes([880, 1320, 1760], "triangle", 0.08, 0.05),
    miss: () => { tone(160, 0.35, "sawtooth", 0.1); tone(90, 0.4, "sawtooth", 0.08, 0.05); },
    level: () => notes([523, 659, 784], "triangle", 0.08, 0.08),
    win: () => notes([523, 659, 784, 1046], "triangle", 0.09, 0.11),
    winner: () => notes([523, 784, 659, 1046, 1318], "triangle", 0.09, 0.11),
    record: () => notes([784, 988, 1175, 1568], "square", 0.04, 0.09),
    over: () => notes([392, 330, 262], "sawtooth", 0.08, 0.16),
    combo: () => notes([990, 1480], "square", 0.04, 0.06),
    puspawn: () => tone(1200, 0.08, "sine", 0.05),
    puget: () => notes([700, 1050, 1400], "sine", 0.08, 0.05),
    ability: () => notes([300, 600, 900], "sine", 0.08, 0.04),
    shield: () => tone(420, 0.2, "square", 0.05),
    boom: () => { tone(60, 0.9, "sawtooth", 0.2); tone(45, 1.1, "square", 0.12, 0.05); },
    pass: () => tone(520, 0.07, "square", 0.06),
    reverse: () => notes([500, 350], "square", 0.04, 0.05),
    prompt: () => tone(440, 0.12, "sine", 0.06),
  };
  const muteBtn = $("#muteBtn");
  muteBtn.addEventListener("click", () => {
    muted = !muted;
    if (!muted) { tone(660, 0.08); audio.resume(); }
    muteBtn.textContent = muted ? "🔇" : "🔊";
    muteBtn.setAttribute("aria-pressed", String(!muted));
  });

  /* ------------------------------------------------------------ flourishes */
  const CONFETTI = ["#e94560", "#ff6b81", "#533483", "#05a8aa", "#2ee66b", "#ffd23f"];
  function burst(n = 26) {
    if (reduceMotion) return;
    for (let i = 0; i < n; i++) {
      const p = document.createElement("i"), angle = Math.random() * Math.PI * 2, dist = 60 + Math.random() * 120;
      p.className = "confetti-piece";
      p.style.setProperty("--dx", `${Math.cos(angle) * dist}px`);
      p.style.setProperty("--dy", `${Math.sin(angle) * dist}px`);
      p.style.setProperty("--rot", `${Math.round(Math.random() * 720 - 360)}deg`);
      p.style.background = CONFETTI[i % CONFETTI.length];
      $("#confetti").appendChild(p);
      p.addEventListener("animationend", () => p.remove());
    }
  }
  function shake() {
    const device = $("#device");
    device.classList.remove("shake");
    void device.offsetWidth;  // restart the animation
    if (!reduceMotion) device.classList.add("shake");
    $("#flash").classList.add("hit");
    setTimeout(() => $("#flash").classList.remove("hit"), 60);
  }

  /* ------------------------------------------------------------ events and status */
  const serial = $("#serial");
  function log(line) {
    const lines = (serial.textContent + line + "\n").split("\n");
    serial.textContent = lines.slice(-60).join("\n");
    serial.scrollTop = serial.scrollHeight;
  }
  let seq = 0, panel = null, lastMessage = "";
  function readEvents() {
    const s = JSON.parse(request("GET", "/api/state", { since: seq }).text);
    seq = s.seq;
    for (const [, name, player] of s.events) {
      if (SOUNDS[name]) SOUNDS[name]();
      if (["level", "win", "winner", "record", "perfect"].includes(name)) burst(name === "perfect" ? 12 : 26);
      if (["miss", "life", "over", "boom"].includes(name)) shake();
      log(`${s.modeKey}: ${name} (level ${s.level}, player ${player + 1})`);
    }
    const text = { win: "🏆 YOU WIN!", lose: "GAME OVER", timeup: "TIME UP", player: (s.result.winnerName || "") + " WINS", draw: "DRAW", stopped: "STOPPED" }[s.result.kind];
    lastMessage = !s.active && text ? text : "";
    if (panel) panel.poke();
  }

  const hub = $("#hub"), p2 = $("#p2");
  let shown = "";
  function updateLabels() {
    const phase = PHASES[peek("phase")], mode = Object.keys(MODE_INFO)[peek("mode")];
    const level = peek("level"), current = peek("current");
    const key = [phase, mode, level, current, lastMessage].join();
    if (key === shown) return;
    shown = key;
    $("#stLevel").textContent = phase === "attract" ? "LVL --" : "LVL " + level;
    $("#stMsg").textContent = lastMessage ||
      { attract: "ATTRACT MODE", countdown: "GET READY", play: MODE_INFO[mode][0].toUpperCase(), freeze: "…", effect: "…", prompt: "PLAYER " + (current + 1) + " READY?" }[phase];
    const [main, sub] = {
      attract: ["PRESS", "TO PLAY"], countdown: ["READY", ""], play: ["STOP!", "LEVEL " + level],
      freeze: ["…", ""], effect: ["…", ""], prompt: ["PRESS", "PLAYER " + (current + 1)],
    }[phase];
    $("#hubText").textContent = main;
    $("#hubSub").textContent = mode === "passbomb" && phase === "play" ? "PLAYER " + (current + 1) : sub;
    if (mode === "passbomb" && phase === "play") $("#hubText").textContent = "PASS!";
    hub.classList.toggle("pulse", phase === "attract" || phase === "prompt");
    hub.classList.toggle("stopnow", phase === "play");
    const status = JSON.parse(request("GET", "/api/settings", {}).text).values;
    p2.hidden = !(mode === "versus" && status["match.type"] === 1);
  }

  /* ------------------------------------------------------------ input */
  /* The press is judged against the frame on screen, timed by the event. */
  function press(source, eventTime) {
    const at = Math.floor(eventTime || performance.now()) >>> 0;
    x.cy_press(last, at, source);
    afterChange();
  }
  hub.addEventListener("pointerdown", (e) => { e.preventDefault(); press(-1, e.timeStamp); });
  p2.addEventListener("pointerdown", (e) => { e.preventDefault(); press(1, e.timeStamp); });
  addEventListener("keydown", (e) => {
    if (e.ctrlKey || e.metaKey || e.altKey) return;
    const tag = e.target.tagName || "";
    const typing = /^(TEXTAREA|SELECT)$/.test(tag) || (tag === "INPUT" && !["checkbox", "range", "color"].includes(e.target.type));
    if (typing) return;
    if (e.code === "Space") {
      e.preventDefault();  // never scrolls or "clicks" a focused button
      if (!e.repeat) press(-1, e.timeStamp);
    } else if (e.code === "KeyL" || (e.key === "Enter" && !/^(BUTTON|SUMMARY|A)$/.test(tag))) {
      if (!e.repeat) press(1, e.timeStamp);
    } else if (/^[1-6]$/.test(e.key) && !e.repeat) {
      request("POST", "/api/ability", { id: +e.key - 1 });
      afterChange();
    }
  }, true);
  addEventListener("keyup", (e) => { if (e.code === "Space") e.preventDefault(); }, true);

  /* ------------------------------------------------------------ loop */
  let cursor = -1, tickAt = 0;
  function afterChange() {
    if (peek("eventSeq") !== seq) readEvents();
    updateLabels();
    render();
  }
  function frame() {
    requestAnimationFrame(frame);
    const now = clockNow();
    /* Step the core a millisecond at a time so fast speeds behave as on the
       device. After the tab was hidden, skip the gap. */
    if ((now - last) >>> 0 > 250) last = (now - 16) >>> 0;
    while (((now - last) | 0) > 0) {
      last = (last + 1) >>> 0;
      x.cy_update(last);
      const c = peek("cursor");
      if (c !== cursor) {
        cursor = c;
        trail[c] = 1;
        if (PHASES[peek("phase")] === "play" && now - tickAt > 35) { tickAt = now; tone(280, 0.03, "square", 0.025); }
      }
    }
    for (let i = 0; i < 24; i++) if (i !== cursor) trail[i] *= 0.8;
    const p = x.cy_frame() + cursor * 3;
    if (PHASES[peek("phase")] === "play") trailColor = [mem()[p], mem()[p + 1], mem()[p + 2]];
    afterChange();
  }

  seq = peek("eventSeq");
  panel = createPanel($("#panel"), {
    preview: false,
    interval: { busy: 150, idle: 500 },
    async api(method, path, params, body) {
      const r = request(method, path, params, body);
      if (method === "POST") { shown = ""; afterChange(); }
      return r;
    },
  });
  addEventListener("pagehide", () => { x.cy_flush(); persist(); });
  document.addEventListener("visibilitychange", () => { if (document.hidden) { x.cy_flush(); persist(); } });
  window.cycloneSim = { request, peek, press };  // used by the browser tests
  log("Cyclone Game v3 ready. Press the button or hit Space to start.");
  requestAnimationFrame(frame);
})();
