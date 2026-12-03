/* The control panel, shared by the device and the simulator.
 *
 * backend.api(method, path, params, body) -> Promise<{status, text}>
 * backend.preview    draw the LED mirror (the simulator has its own big ring)
 * backend.interval   status poll period in ms: {busy, idle}
 */
"use strict";

function createPanel(root, backend) {
  const TABS = [["play", "▶ Play"], ["difficulty", "Difficulty"], ["gameplay", "Gameplay"],
    ["leds", "Colours"], ["effects", "Effects"], ["powerups", "Power-ups"],
    ["abilities", "Abilities"], ["presets", "Presets"], ["scores", "Scores"], ["system", "System"]];
  const MULTI = ["versus", "passbomb", "team"];

  let schema, params, tab = "play";
  let mode = "classic", values = {}, names = [], state = null;
  let knownRev = -1, lastSeq = 0, loading = false, builds = 0;
  let live = {};       // elements of the Play tab updated in place
  let pending = {}, flushTimer = null, sending = false;

  /* ------------------------------------------------------------ DOM helpers */
  function h(tag, props, ...kids) {
    const el = document.createElement(tag);
    for (const [k, v] of Object.entries(props || {})) {
      if (v === undefined || v === null || v === false) continue;
      if (k.startsWith("on")) el.addEventListener(k.slice(2), v);
      else if (k === "class") el.className = v;
      else if (k === "value" || k === "checked") el[k] = v;
      else el.setAttribute(k, v === true ? "" : v);
    }
    for (const kid of kids.flat(Infinity)) {
      if (kid === null || kid === undefined || kid === false) continue;
      el.append(kid instanceof Node ? kid : String(kid));
    }
    return el;
  }
  const section = (title, ...kids) => h("div", { class: "section" }, title && h("h3", {}, title), kids);
  const button = (text, onclick, cls, extra) => h("button", { class: cls, onclick, type: "button", ...extra }, text);
  /* Two taps instead of confirm(): captive portal browsers often block dialogs. */
  function confirmButton(text, action, cls = "danger") {
    let armed = null;
    const b = button(text, () => {
      if (armed) { clearTimeout(armed); armed = null; b.textContent = text; action(); return; }
      b.textContent = "Tap again to confirm";
      armed = setTimeout(() => { armed = null; b.textContent = text; }, 3000);
    }, cls);
    return b;
  }

  const toastEl = h("div", { id: "toast", role: "status" });
  let toastTimer;
  function toast(message, bad) {
    toastEl.textContent = message;
    toastEl.className = "show" + (bad ? " bad" : "");
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => { toastEl.className = ""; }, 2600);
  }

  /* ------------------------------------------------------------ API */
  async function call(method, path, query, body, quiet) {
    const r = await backend.api(method, path, query || {}, body);
    let data = null;
    try { data = JSON.parse(r.text); } catch (e) { /* plain text reply */ }
    if (r.status >= 400) {
      const message = data && data.error ? data.error + (data.detail ? ": " + data.detail : "") : "Request failed (" + r.status + ")";
      if (!quiet) toast(message, true);
      const error = new Error(message);
      error.status = r.status;
      throw error;
    }
    return data;
  }
  const get = (path, query) => call("GET", path, query);
  const post = (path, query, body) => call("POST", path, query, body);
  const act = async (path, query) => { try { await post(path, query); poke(); } catch (e) { /* shown */ } };

  /* ------------------------------------------------------------ naming */
  const modeIndex = () => schema.modes.findIndex((m) => m.key === mode);
  const inMode = (p) => (p.modes & (1 << modeIndex())) !== 0;
  const hasMode = (key) => params[key] && inMode(params[key]);

  function describe(key) {
    if (PARAM_INFO[key]) return PARAM_INFO[key];
    if (key.startsWith("speed.l")) return ["Level " + key.slice(7) + " speed", "ms", ""];
    const [kind, id, field] = key.split(".");
    if (kind === "fx") return [FX_NAMES[id] + ": " + { style: "style", source: "colour source", color: "colour", ms: "duration" }[field], field === "ms" ? "ms" : ""];
    if (kind === "pu" || kind === "ab") {
      const info = (kind === "pu" ? PU_INFO : AB_INFO)[id];
      const fields = { on: "Enabled", chance: "Appearance chance", duration: info[2], strength: info[3],
        color: "Colour", anim: "Appearance animation", effect: "Collection animation",
        bonus: "Collection bonus", cost: "Charge cost", cooldown: "Cooldown" };
      const units = { chance: "%", cooldown: "s", bonus: "points" };
      return [info[0] + ": " + (fields[field] || field), units[field] || ""];
    }
    return [key, ""];
  }
  function options(key) {
    if (ENUMS[key]) return ENUMS[key];
    if (key === "preset") return schema.presetNames;
    if (key.endsWith(".anim")) return PU_ANIMS;
    if (key.endsWith(".source")) return FX_SOURCES;
    return FX_STYLES;  // fx.*.style and pu.*.effect
  }

  /* One input for one parameter. */
  function control(key, value, onChange, labelText) {
    const p = params[key];
    const [auto, unit, help] = describe(key);
    const label = labelText || auto;
    const id = "c-" + key.replace(/\./g, "-") + "-" + (++builds);
    const helpEl = help && h("small", {}, help);
    if (p.type === 3) {
      return h("div", { class: "field inline" }, h("label", { for: id }, label),
        h("input", { type: "color", id, value, "data-key": key, oninput: (e) => onChange(key, e.target.value) }));
    }
    if (p.type === 1) {
      return h("div", { class: "field" }, h("div", { class: "field inline" }, h("label", { for: id }, label),
        h("input", { type: "checkbox", id, "data-key": key, checked: !!value, onchange: (e) => onChange(key, e.target.checked ? 1 : 0) })), helpEl);
    }
    if (p.type === 2) {
      return h("div", { class: "field inline" }, h("label", { for: id }, label),
        h("select", { id, "data-key": key, onchange: (e) => onChange(key, +e.target.value) },
          options(key).slice(0, p.max + 1).map((text, i) => h("option", { value: i, selected: i === value }, text))));
    }
    const show = (v) => v + (unit ? " " + unit : "");
    if (p.max - p.min > 2000) {
      return h("div", { class: "field" }, h("label", { for: id }, label, h("output", {}, unit)),
        h("input", { type: "number", id, "data-key": key, min: p.min, max: p.max, value, style: "width:100%",
          onchange: (e) => {
            const v = Math.round(Math.min(p.max, Math.max(p.min, +e.target.value || 0)));
            e.target.value = v;
            onChange(key, v);
          } }), helpEl);
    }
    const out = h("output", {}, show(value));
    return h("div", { class: "field" }, h("label", { for: id }, label, out),
      h("input", { type: "range", id, "data-key": key, min: p.min, max: p.max, value,
        oninput: (e) => { out.textContent = show(+e.target.value); onChange(key, +e.target.value); } }), helpEl);
  }
  const bound = (key, label) => control(key, values[key], queue, label);

  /* ------------------------------------------------------------ live settings */
  /* Slider movements are batched into one request at most every 150 ms. */
  function queue(key, value) {
    values[key] = value;
    pending[key] = value;
    paintPreview();
    if (!flushTimer && !sending) flushTimer = setTimeout(flush, 150);
  }
  async function flush() {
    clearTimeout(flushTimer);
    flushTimer = null;
    const batch = pending, target = mode;
    if (!Object.keys(batch).length || sending) return;
    pending = {};
    sending = true;
    try {
      const r = await post("/api/settings", { mode: target, ...batch });
      if (target === mode) { values.preset = r.preset; markPreset(); }
      knownRev = (await get("/api/state")).rev;
    } catch (e) {
      await loadSettings();
    }
    sending = false;
    if (Object.keys(pending).length) flushTimer = setTimeout(flush, 150);
  }

  async function loadSettings() {
    const wanted = mode;
    const [s, p] = await Promise.all([get("/api/settings", { mode: wanted }), get("/api/players")]);
    if (wanted !== mode) return;
    values = s.values;
    names = p.players;
    draw();
  }

  async function switchMode(key) {
    if (flushTimer) await flush();
    await post("/api/mode", { id: key });
    mode = key;
    await loadSettings();
    knownRev = -1;
    poke();
  }

  /* ------------------------------------------------------------ frame */
  const modeSelect = h("select", { "aria-label": "Game mode", onchange: (e) => switchMode(e.target.value).catch(() => {}) });
  const modeSummary = h("p", { class: "muted" });
  const nav = h("nav", { role: "tablist" });
  const content = h("div", { id: "content" });

  function build() {
    root.append(
      h("h1", { class: "title" }, "🎮 Cyclone Game ", h("small", {}, "v" + schema.version)),
      section("🕹️ Game", h("div", { class: "modebar" }, modeSelect, modeSummary)),
      nav, content, toastEl);
    modeSelect.append(...schema.modes.map((m) => h("option", { value: m.key }, MODE_INFO[m.key][1] + "  " + MODE_INFO[m.key][0])));
    for (const [id, text] of TABS) {
      nav.append(h("button", { type: "button", role: "tab", "data-tab": id,
        onclick: () => { if (flushTimer) flush(); tab = id; draw(); poke(); } }, text));
    }
  }

  function draw() {
    modeSelect.value = mode;
    modeSummary.textContent = MODE_INFO[mode][2];
    for (const b of nav.children) b.setAttribute("aria-selected", b.dataset.tab === tab);
    live = {};
    preview = null;
    content.replaceChildren();
    if (["difficulty", "gameplay", "leds"].includes(tab)) addPreview();
    ({ play: drawPlay, difficulty: drawDifficulty, gameplay: drawGameplay, leds: drawLeds,
      effects: drawEffects, powerups: () => drawBoosts("pu"), abilities: () => drawBoosts("ab"),
      presets: drawPresets, scores: drawScores, system: drawSystem })[tab]();
    if (tab === "play" && state) update(state);
  }

  /* ------------------------------------------------------------ LEDs on screen */
  function ledRing() {
    const dots = Array.from({ length: 24 }, (_, i) => {
      const a = (i / 24) * Math.PI * 2 - Math.PI / 2;
      return h("i", { style: `left:${50 + 44 * Math.cos(a)}%;top:${50 + 44 * Math.sin(a)}%` });
    });
    const strip = Array.from({ length: 6 }, () => h("i"));
    return { dots, strip, nodes: [h("div", { class: "preview", "aria-hidden": "true" }, dots),
      h("div", { class: "pstrip", "aria-hidden": "true" }, strip)] };
  }
  function glow(el, rgb, bright) {
    if (!rgb || !(rgb[0] | rgb[1] | rgb[2])) { el.style.background = el.style.boxShadow = ""; return; }
    const gain = Math.min(1, 0.55 + (bright / 255) * 0.6);
    const css = `rgb(${rgb.map((v) => Math.round(v * gain)).join()})`;
    el.style.background = css;
    el.style.boxShadow = "0 0 8px 1px " + css;
  }

  /* An illustration of the current settings: cursor, trail, targets, colours. */
  let preview = null;
  function paintPreview() {
    if (!preview) return;
    const v = values, ring = new Array(24).fill(null), strip = new Array(6).fill(null);
    const rgb = (key, scale = 1) => v[key] && [1, 3, 5].map((i) => Math.round(parseInt(v[key].substr(i, 2), 16) * scale));
    const zone = (start, width, colour) => { for (let k = 0; k < width; k++) ring[(start + k) % 24] = colour; };
    ring.fill(rgb("color.background"));
    if (mode === "safe") {
      zone(2, v["safe.size"], rgb("color.safe", 0.7));
      zone(13, v["hazard.size"], rgb("color.danger", 0.7));
    } else if (mode === "passbomb") {
      for (let i = 0; i < 24; i++) {
        const p = Math.floor(i * v.players / 24);
        ring[i] = rgb("color.player" + (p + 1), p ? 0.25 : 1);
      }
    } else if (mode === "versus") {
      zone(5, v["target.width"], rgb("color.player1"));
      zone(17, v["target.width"], rgb("color.player2"));
    } else {
      const width = mode === "classic" ? 3 : mode === "precision" ? 1 : v["target.width"];
      zone(7, width, rgb(mode === "memory" ? "color.memory" : "color.target"));
      if (mode === "memory" && v["memory.decoys"]) zone(16, width, rgb("color.decoy"));
      if (mode === "rush" && v["rush.targets"] > 1) zone(17, width, rgb("color.target"));
    }
    const cursor = 22;
    for (let k = v.trail; k > 0; k--) ring[cursor - k] = rgb("color.cursor", (v.trail - k + 1) * 0.7 / (v.trail + 1));
    ring[cursor] = rgb("color.cursor");
    for (let i = 0; i < 4; i++) {
      if (mode === "passbomb") strip[i] = i < v.players ? rgb("color.player" + (i + 1)) : null;
      else if (mode === "versus") strip[[0, 1, 5, 4][i]] = rgb(i < 2 ? "color.player1" : "color.player2");
      else if ((mode === "classic" || mode === "endless") && v["progress.style"] === 0)
        strip[i] = [[0, 255, 0], [150, 200, 0], [200, 160, 0], [230, 100, 0]][i];
      else strip[i] = rgb(mode === "team" ? "color.player1" : "color.progress");
    }
    preview.dots.forEach((el, i) => glow(el, ring[i], v["bright.ring"]));
    preview.strip.forEach((el, i) => glow(el, strip[i], v["bright.strip"]));
  }
  function addPreview() {
    preview = ledRing();
    content.append(h("div", { class: "section mini" }, h("h3", {}, "👀 Settings preview"), preview.nodes));
    paintPreview();
  }

  /* ------------------------------------------------------------ Play */
  function drawPlay() {
    const info = MODE_INFO[mode];
    live.banner = h("div", { class: "banner", role: "status" }, "…");
    let mirror = null;
    if (backend.preview) {
      const leds = ledRing();
      live.dots = leds.dots;
      live.strip = leds.strip;
      mirror = leds.nodes;
    }
    live.stats = {};
    const stats = h("div", { class: "stats" }, [["score", "Score"], ["level", "Level"], ["speed", "Speed ms"],
      ["lives", "Lives"], ["time", "Time"], ["streak", "Streak"], ["multiplier", "Multiplier"], ["phase", "State"]]
      .map(([key, text]) => {
        live.stats[key] = h("b", { "data-stat": key }, "-");
        return h("div", { class: "stat" }, live.stats[key], h("span", {}, text));
      }));
    live.press = h("div");
    live.effects = h("div", { class: "chips" });
    live.abilities = h("div", { class: "row" });
    live.players = h("div");
    live.pressKey = live.abilityKey = null;
    content.append(
      section("📟 Status", live.banner, mirror, stats, live.effects),
      section("🎛️ Controls", h("div", { class: "controls" },
        button("▶ START", () => act("/api/start"), "teal", { "data-act": "start" }),
        button("■ STOP", () => act("/api/stop"), "danger", { "data-act": "stop" }),
        button("↺ RESET", () => act("/api/reset"), "alt", { "data-act": "reset" })), live.press),
      live.abilitySection = section("✨ Abilities", live.abilities),
      live.playerSection = section("👥 Players", live.players),
      section("ℹ️ How to play " + info[0], h("p", {}, h("b", {}, "Objective: "), info[3]),
        h("p", {}, h("b", {}, "Controls: "), info[4]), h("p", {}, h("b", {}, "Game over: "), info[5])));
  }

  const nameOf = (i) => (state && state.players[i] ? state.players[i].name : names[i]) || "Player " + (i + 1);
  const colorOf = (i) => values["color.player" + (i + 1)] || "#888888";
  const browserMatch = () => mode === "versus" && (state && state.active ? state.extra.browser : values["match.type"] === 1);

  function pressButtons(s) {
    const who = browserMatch() ? [0, 1] : MULTI.includes(mode) ? [s.current] : [null];
    const key = JSON.stringify([who, MULTI.includes(mode) ? who.map((p) => [nameOf(p), colorOf(p)]) : null]);
    if (live.pressKey === key) return;
    live.pressKey = key;
    live.press.replaceChildren(...who.map((p) => {
      const text = p === null ? "🔴 PRESS" : "PRESS as " + nameOf(p) + (browserMatch() ? " (P" + (p + 1) + ")" : "");
      const b = button(text, null, "pressbtn", { "data-player": p === null ? "" : p + 1,
        style: p === null ? "" : "background:" + colorOf(p) + ";text-shadow:0 1px 3px #000" });
      /* pointerdown, not click: fire on contact */
      b.addEventListener("pointerdown", (e) => { e.preventDefault(); act("/api/press", p === null ? {} : { player: p + 1 }); });
      b.addEventListener("keydown", (e) => { if ((e.key === "Enter" || e.key === " ") && !e.repeat) { e.preventDefault(); e.stopPropagation(); act("/api/press", p === null ? {} : { player: p + 1 }); } });
      return b;
    }));
  }

  function abilityButtons(s) {
    live.abilitySection.hidden = !s.abilities.length;
    const who = browserMatch() ? [0, 1] : [s.current];
    const ready = (a, p) => {
      const player = s.players[p];
      return s.active && player && player.charges >= a.cost && !player.cooldown[a.id];
    };
    const key = JSON.stringify([who, s.abilities, who.map((p) => s.players[p] && [s.players[p].charges,
      s.abilities.map((a) => Math.ceil(s.players[p].cooldown[a.id] / 1000))]), s.active]);
    if (live.abilityKey === key) return;
    live.abilityKey = key;
    live.abilities.replaceChildren(...who.flatMap((p) => [
      h("div", { class: "grow", style: "flex-basis:100%" }, (who.length > 1 || MULTI.includes(mode) ? nameOf(p) + " · " : "") +
        "Charges: " + (s.players[p] ? s.players[p].charges : 0)),
      ...s.abilities.map((a) => {
        const wait = s.players[p] ? Math.ceil(s.players[p].cooldown[a.id] / 1000) : 0;
        return button(`${AB_INFO[a.key][1]} ${AB_INFO[a.key][0]} (${wait ? wait + " s" : a.cost})`,
          () => act("/api/ability", { id: a.key, player: p + 1 }), "alt",
          { "data-ability": a.key, disabled: !ready(a, p) });
      }),
    ]));
  }

  function message(s) {
    const r = s.result;
    const outcome = {
      win: "🏆 YOU WIN!", lose: "✖ GAME OVER · " + (mode === "classic" ? "level " + s.level : "score " + s.score),
      timeup: "⏱ TIME UP · score " + s.score, player: "🏆 " + (r.winnerName || "Player").toUpperCase() + " WINS!",
      draw: "🤝 DRAW", stopped: "■ STOPPED",
    }[r.kind];
    if (s.phase === "attract") return (outcome ? outcome + (r.record ? " ★ NEW RECORD" : "") : "ATTRACT MODE") + " — press to start";
    if (s.phase === "countdown") return "GET READY…";
    if (s.phase === "prompt") return mode === "passbomb" ? "Hand it to " + nameOf(s.current) + " and press" : nameOf(s.current) + ": press to start";
    if (!s.active && outcome) return outcome + (r.record ? " ★ NEW RECORD" : "");
    if (mode === "precision" && s.shot && s.phase === "freeze")
      return s.shot.hit ? (s.shot.perfect ? "★ PERFECT " : "✓ HIT ") + (s.shot.deltaMs > 0 ? "+" : "") + s.shot.deltaMs + " ms · " + s.shot.accuracy + "%" : "✖ MISSED";
    if (mode === "memory" && s.extra.revealing) return "👁 MEMORISE!";
    if (mode === "passbomb") return "💣 " + nameOf(s.current) + " is holding the bomb";
    if (mode === "versus") return "Round " + s.extra.round + " of " + s.extra.rounds + (s.extra.browser ? "" : " · " + nameOf(s.current));
    if (s.phase === "effect") return "…";
    return MULTI.includes(mode) ? nameOf(s.current) + " is playing" : "PLAYING";
  }

  function update(s) {
    if (tab !== "play" || !live.banner) return;
    live.banner.textContent = message(s);
    const t = s.timeLeft;
    const stats = {
      score: s.score, level: s.level, speed: s.speed, lives: s.lives === null ? "–" : s.lives,
      time: t === null ? "–" : (t / 1000).toFixed(1) + (s.timeKind === "fuse" ? " 💣" : ""),
      streak: s.streak, multiplier: "×" + s.multiplier, phase: s.phase,
    };
    if (mode === "passbomb") stats.score = stats.speed = "–";
    for (const [key, value] of Object.entries(stats)) live.stats[key].textContent = value;

    if (live.dots && s.frame) {
      const paint = (el, i, bright) =>
        glow(el, [0, 2, 4].map((k) => parseInt(s.frame.substr(i * 6 + k, 2), 16)), bright);
      live.dots.forEach((el, i) => paint(el, i, s.brightRing));
      live.strip.forEach((el, i) => paint(el, 24 + i, s.brightStrip));
    }

    const chips = [];
    if (s.pickup) chips.push(`${PU_INFO[s.pickup.type][1]} ${PU_INFO[s.pickup.type][0]} on the ring!`);
    s.players.forEach((p, i) => p.effects.forEach((e) => chips.push(
      (MULTI.includes(mode) && mode !== "team" ? p.name + ": " : "") + EFFECT_NAMES[e.kind] +
      (e.ms !== undefined ? " " + Math.ceil(e.ms / 1000) + "s" : "") + (e.uses ? " ×" + e.uses : ""))));
    if (mode === "rush" && s.active) chips.push(`Sequence ${s.extra.sequenceHits}/${s.extra.sequenceLength} · cleared ${s.extra.sequences}`);
    if (mode === "bomb" && s.active && s.extra.goal) chips.push(`Defuse ${s.extra.captures}/${s.extra.goal}`);
    live.effects.replaceChildren(...chips.map((text) => h("span", { class: "chip" }, text)));

    pressButtons(s);
    abilityButtons(s);
    live.playerSection.hidden = !MULTI.includes(mode) || !s.active && s.result.kind === "none";
    if (!live.playerSection.hidden) {
      live.players.replaceChildren(...s.players.map((p, i) => h("div", {
        class: "card player" + (i === s.current && s.active ? " turn" : "") + (p.alive ? "" : " out") },
        h("span", { class: "dot", style: "background:" + colorOf(i) }), h("b", { class: "grow" }, p.name),
        mode === "passbomb" ? h("span", {}, p.alive ? p.score + " passes" : "OUT") :
          h("span", {}, mode === "team" ? p.hits + "/" + p.attempts + " hits" :
            `${p.score} pts · ${p.roundsWon} rounds · ${p.attempts ? Math.round(p.hits * 100 / p.attempts) : 0}% hit`))));
    }
  }

  /* ------------------------------------------------------------ settings tabs */
  function markPreset() {
    for (const b of content.querySelectorAll("[data-preset]"))
      b.classList.toggle("on", +b.dataset.preset === values.preset);
  }

  function drawDifficulty() {
    const allowed = schema.modes[modeIndex()].presets.filter((p) => p !== schema.presetNames.length - 1);
    const custom = schema.presetNames.length - 1;
    content.append(section("⚡ Difficulty presets",
      h("p", { class: "muted" }, "A preset sets the speed, size, lives and timing of this mode. Colours and effects are not changed. Edit anything afterwards and it becomes Custom."),
      h("div", { class: "row" }, allowed.map((p) => button(PRESET_ICONS[p] + " " + schema.presetNames[p],
        () => post("/api/difficulty", { mode, p }).then(loadSettings), "alt", { "data-preset": p })),
        h("span", { class: "chip", "data-preset": custom }, "✏️ Custom")),
      h("div", { class: "row end" }, confirmButton("Restore " + MODE_INFO[mode][0] + " defaults",
        () => post("/api/mode/defaults", { mode }).then(loadSettings).then(() => toast("Defaults restored"))))));
    if (mode === "classic") {
      content.append(section("🎚️ Level speeds (ms, lower = faster)",
        [1, 2, 3, 4, 5, 6].map((i) => bound("speed.l" + i, "Level " + i))));
    }
    markPreset();
  }

  function groupSections(first, last) {
    for (let g = first; g <= last; g++) {
      const keys = Object.keys(params).filter((k) => params[k].group === g && inMode(params[k]));
      if (!keys.length) continue;
      const color = g === 6;
      content.append(section(GROUPS[g], h("div", { class: color ? "swatches" : "" }, keys.map((k) => {
        if (!color) return bound(k);
        return h("label", {}, h("input", { type: "color", "data-key": k, value: values[k], oninput: (e) => queue(k, e.target.value) }), describe(k)[0]);
      }))));
    }
  }

  function drawGameplay() {
    groupSections(0, 4);
    if (!MULTI.includes(mode)) return;
    const count = mode === "versus" ? 2 : 8;
    const inputs = Array.from({ length: count }, (_, i) => h("input", { type: "text", maxlength: 16, value: names[i], "data-name": i + 1, "aria-label": "Name of player " + (i + 1) }));
    content.append(section("🏷️ Player names", inputs.map((el, i) => h("div", { class: "field inline" },
      h("span", { class: "dot", style: "background:" + colorOf(i) }), "Player " + (i + 1), el)),
      button("Save names", async () => {
        const q = {};
        inputs.forEach((el, i) => { q["p" + (i + 1)] = el.value; });
        await post("/api/players", q);
        await loadSettings();
        toast("Names saved");
      }, "teal")));
  }

  function drawLeds() { groupSections(5, 6); }

  function drawEffects() {
    content.append(section("🎆 Event effects", h("p", { class: "muted" },
      "Choose what each event looks like. Effects never pause the controls."),
      schema.events.filter((ev) => hasMode(`fx.${ev}.style`)).map((ev) => h("details", { class: "card" },
        h("summary", {}, FX_NAMES[ev] + " · " + FX_STYLES[values[`fx.${ev}.style`]]),
        bound(`fx.${ev}.style`, "Style"), bound(`fx.${ev}.source`, "Colour source"),
        bound(`fx.${ev}.color`, "Custom colour"), bound(`fx.${ev}.ms`, "Duration")))));
  }

  function drawBoosts(kind) {
    const pu = kind === "pu";
    const master = pu ? "powerup.enable" : "ability.enable";
    const title = pu ? "🎁 Power-ups" : "✨ Special abilities";
    if (!hasMode(master)) {
      content.append(section(title, h("p", { class: "muted" }, MODE_INFO[mode][0] + " does not use " +
        (pu ? "power-ups" : "abilities") + (mode === "classic" ? ": the original rules are kept unchanged." : "."))));
      return;
    }
    const group = pu ? 8 : 9;
    const globals = Object.keys(params).filter((k) => params[k].group === group && !k.startsWith(kind + ".") && inMode(params[k]));
    content.append(section(title, h("p", { class: "muted" }, pu ?
      "Power-ups appear on the ring. Catch one by pressing while the moving LED is on it; a catch is never counted as a miss." :
      "Charges are earned by hits and levels. Activate abilities here on the Play tab; the reaction button is never needed."),
      globals.map((k) => bound(k)), !pu && bound("color.ability", "Ability effect colour")));
    const ids = (pu ? schema.powerups : schema.abilities).filter((id) => hasMode(`${kind}.${id}.on`));
    content.append(section(pu ? "Types" : "Abilities", ids.map((id) => {
      const info = (pu ? PU_INFO : AB_INFO)[id];
      const keys = Object.keys(params).filter((k) => k.startsWith(`${kind}.${id}.`) &&
        !(k.endsWith(".duration") && !info[2]) && !(k.endsWith(".strength") && !info[3]));
      return h("details", { class: "card" }, h("summary", {}, info[1] + " " + info[0] + (values[`${kind}.${id}.on`] ? "" : " (off)")),
        pu && h("p", { class: "muted" }, info[4]),
        keys.map((k) => bound(k, describe(k)[0].split(": ")[1])),
        pu && button("Place on the ring now", () => act("/api/powerup", { type: id }), "teal"));
    })));
  }

  /* ------------------------------------------------------------ Presets */
  let showAllPresets = false, editing = null;
  async function drawPresets() {
    const name = h("input", { type: "text", maxlength: 31, placeholder: "Preset name", class: "grow", "data-field": "presetName" });
    const speedsOnly = h("input", { type: "checkbox" });
    const list = h("div");
    content.append(section("⭐ Save current " + MODE_INFO[mode][0] + " settings",
      h("div", { class: "row" }, name, button("➕ Save preset", async () => {
        await post("/api/preset", { action: "save", mode, name: name.value, scope: speedsOnly.checked ? "speeds" : "all" });
        toast("Preset saved");
        draw();
      }, "teal", { "data-act": "savePreset" })),
      mode === "classic" && h("label", { class: "row" }, speedsOnly, "Level speeds only (like v1 presets)")),
      section("📚 Custom presets", h("label", { class: "row" }, h("input", { type: "checkbox", checked: showAllPresets,
        onchange: (e) => { showAllPresets = e.target.checked; draw(); } }), "Show presets from all modes"), list));
    drawTransfer();
    const { presets, max } = await get("/api/presets");
    const shown = presets.filter((p) => showAllPresets || p.mode === mode);
    list.append(h("p", { class: "muted" }, `${presets.length} of ${max} slots used.`));
    if (!shown.length) list.append(h("p", { class: "muted" }, "No presets for this mode yet."));
    for (const p of shown) {
      const card = h("div", { class: "card", "data-preset-id": p.id });
      const action = (q, done) => async () => { await post("/api/preset", { id: p.id, ...q }); if (done) toast(done); draw(); };
      card.append(h("div", {}, h("b", {}, p.name), " ", h("span", { class: "chip" }, MODE_INFO[p.mode][0] + (p.speedsOnly ? " · speeds" : ""))),
        h("div", { class: "row" },
          button(p.mode === mode ? "Load" : "Switch mode and load", async () => {
            if (p.mode !== mode) await switchMode(p.mode);
            await post("/api/preset", { action: "load", id: p.id, mode: p.mode });
            await loadSettings();
            toast("Loaded " + p.name);
          }, "teal", { "data-act": "load" }),
          p.mode === mode && confirmButton("Overwrite", action({ action: "update" }, "Preset updated"), "alt"),
          button("Duplicate", action({ action: "duplicate" }), "alt", { "data-act": "duplicate" }),
          button("Edit", () => { editing = editing === p.id ? null : p.id; draw(); }, "ghost", { "data-act": "edit" }),
          confirmButton("Delete", action({ action: "delete" }, "Preset deleted"))));
      if (editing === p.id) {
        const detail = await get("/api/preset", { id: p.id });
        const newName = h("input", { type: "text", maxlength: 31, value: p.name, class: "grow" });
        const timers = {};
        const change = (key, value) => {
          clearTimeout(timers[key]);
          timers[key] = setTimeout(() => post("/api/preset", { action: "set", id: p.id, [key]: value }).catch(() => {}), 300);
        };
        card.append(h("div", { class: "row" }, newName, button("Rename", async () => {
          await post("/api/preset", { action: "rename", id: p.id, name: newName.value });
          draw();
        }, "alt", { "data-act": "rename" })),
          h("details", { class: "card" }, h("summary", {}, "Values stored in this preset"),
            Object.entries(detail.values).filter(([k]) => k !== "preset").map(([k, v]) => control(k, v, change))));
      }
      list.append(card);
    }
  }

  function drawTransfer() {
    const full = h("input", { type: "checkbox" });
    const text = h("textarea", { rows: 5, style: "width:100%;background:var(--bg);color:var(--fg)", placeholder: "…or paste configuration JSON here", "data-field": "json" });
    const exportText = async () => (await backend.api("GET", "/api/export", { full: full.checked ? 1 : 0 })).text;
    content.append(section("💾 Export and import (JSON)",
      h("p", { class: "muted" }, "Profiles, presets and player names. Wi-Fi settings and records are not included."),
      h("div", { class: "row" },
        button("⬇ Download file", async () => {
          const url = URL.createObjectURL(new Blob([await exportText()], { type: "application/json" }));
          h("a", { href: url, download: "cyclone-config.json" }).click();
          setTimeout(() => URL.revokeObjectURL(url), 2000);
        }, "teal"),
        button("Show as text", async () => { text.value = await exportText(); }, "alt", { "data-act": "showExport" }),
        h("label", { class: "row" }, full, "include every value")),
      h("p", {}, h("input", { type: "file", accept: ".json,application/json", onchange: async (e) => {
        const file = e.target.files[0];
        if (file) text.value = await file.text();
      } })), text,
      button("⬆ Import", () => importConfig(text.value), "", { "data-act": "import" })));
  }

  /* One section per request keeps each body small enough for the ESP8266.
     Everything is checked with a dry run before anything is changed. */
  async function importConfig(source) {
    let doc;
    try { doc = JSON.parse(source); } catch (e) { return toast("That is not valid JSON", true); }
    if (!doc || doc.format !== "cyclone-config" || doc.version !== 3)
      return toast("Not a Cyclone v3 configuration file", true);
    const sections = [];
    if (doc.players) sections.push({ type: "players", players: doc.players });
    for (const p of doc.profiles || []) sections.push({ ...p, type: "profile" });
    for (const p of doc.presets || []) sections.push({ ...p, type: "preset" });
    if (doc.mode) sections.push({ type: "mode", mode: doc.mode });
    try {
      for (const s of sections) await post("/api/import", { dry: 1 }, JSON.stringify(s));
      const have = (await get("/api/presets"));
      const known = new Set(have.presets.map((p) => p.mode + "/" + p.name));
      const added = (doc.presets || []).filter((p) => !known.has(p.mode + "/" + String(p.name).trim())).length;
      if (have.presets.length + added > have.max) return toast("Not enough free preset slots", true);
      for (const s of sections) await post("/api/import", {}, JSON.stringify(s));
    } catch (e) { return undefined; }
    mode = (await get("/api/mode")).key;
    await loadSettings();
    toast(`Imported ${(doc.profiles || []).length} profiles and ${(doc.presets || []).length} presets`);
    return undefined;
  }

  /* ------------------------------------------------------------ Scores */
  const seconds = (ms) => (ms ? (ms / 1000).toFixed(1) + " s" : "–");
  async function drawScores() {
    const body = h("div");
    content.append(section("🏆 Leaderboard", body));
    const s = await get("/api/scores");
    const names_ = (await get("/api/players")).players;
    const table = (head, rows) => h("div", { class: "scroll" }, h("table", {},
      h("tr", {}, head.map((t) => h("th", {}, t))), rows.map((r) => h("tr", {}, r.map((c) => h("td", {}, c))))));
    body.append(table(["Mode", "Games", "Wins", "Best score", "Best level", "Streak", "Accuracy", "Time", "Special"],
      s.modes.map((m) => [MODE_INFO[m.mode][0], m.games, m.wins, m.bestScore, m.bestLevel, m.bestStreak,
        m.bestAccuracy ? m.bestAccuracy + "%" : "–",
        m.bestTimeMs ? (m.mode === "bomb" ? "defused " : "") + seconds(m.bestTimeMs) : "–",
        m.mode === "rush" ? m.extra + " sequences" : m.mode === "bomb" ? m.extra + " defusals" : "–"])),
      h("h3", {}, "⚔️ Multiplayer"),
      h("p", {}, `Head-to-Head: ${names_[0]} ${s.versus.player1} · ${names_[1]} ${s.versus.player2} · draws ${s.versus.draws}`),
      h("p", {}, "Pass the Bomb wins: " + (s.passWins.map((n, i) => n ? `${names_[i]} ${n}` : null).filter(Boolean).join(" · ") || "none yet")),
      h("h3", {}, "🕘 Recent games"),
      s.recent.length ? table(["Mode", "Result", "Score", "Level", "Streak", "Accuracy", "Time"],
        s.recent.map((r) => [MODE_INFO[r.mode][0], r.result === "player" ? r.name + " won" : r.result,
          r.mode === "versus" ? r.score + " : " + r.score2 : r.score, r.level, r.streak, r.accuracy + "%", seconds(r.timeMs)])) :
        h("p", { class: "muted" }, "No games recorded yet."),
      h("div", { class: "row end" }, button("Refresh", draw, "alt"),
        confirmButton("Reset all records", () => post("/api/scores", { action: "reset" }).then(draw))));
  }

  /* ------------------------------------------------------------ System */
  async function drawSystem() {
    const body = h("div");
    content.append(section("📶 Wi-Fi and system", body));
    const s = await get("/api/system");
    const row = (k, v) => h("tr", {}, h("td", {}, k), h("td", {}, v));
    body.append(h("table", {},
      row("Firmware", s.version), row("Wi-Fi network", s.ssid), row("Control panel", "http://" + s.ip),
      row("Wi-Fi password", s.passwordDefault ? "default (12345678)" : "changed"),
      row("Captive portal", s.portal ? "active" : "not available here"),
      s.clients !== undefined && row("Connected devices", s.clients),
      s.freeHeap !== undefined && row("Free memory", s.freeHeap + " bytes"),
      s.uptime !== undefined && row("Uptime", s.uptime + " s"),
      row("Custom presets", s.presets), row("Settings imported from v1", s.migratedFromV1 ? "yes" : "no")),
      h("p", { class: "muted" }, "Most phones and computers open this panel by themselves after joining the network. " +
        "Operating systems decide that, so if nothing appears, browse to http://" + s.ip + " (turn mobile data off if the page will not load)."));
    if (s.simulator) {
      body.append(h("p", { class: "muted" }, "Simulator: settings are kept in this browser. Wi-Fi options apply to the real device only."));
    } else {
      const pass = h("input", { type: "password", maxlength: 63, placeholder: "New password (8-63 characters)", class: "grow", autocomplete: "new-password" });
      content.append(section("🔑 Change Wi-Fi password", h("div", { class: "row" }, pass, button("Save", async () => {
        await post("/api/system", { action: "password", password: pass.value });
        toast("Saved. Restart the device to use it.");
        draw();
      }, "teal")), h("p", { class: "muted" }, "Forgotten it? Hold the game button while powering up for 5 seconds to restore 12345678.")),
        section("🔁 Restart", confirmButton("Restart device", () => post("/api/system", { action: "reboot" }).then(() => toast("Restarting…")), "alt")));
    }
    content.append(section("♻️ Factory reset", h("p", { class: "muted" },
      "Restores every mode, deletes custom presets and player names. Classic returns as the selected game. Wi-Fi settings and records are kept."),
      confirmButton("Factory reset", async () => {
        await post("/api/system", { action: "factory_reset", confirm: "yes" });
        mode = "classic";
        await loadSettings();
        toast("Configuration reset");
      })));
  }

  /* ------------------------------------------------------------ polling */
  let timer = null, polling = false, again = false;
  function schedule(ms) { clearTimeout(timer); timer = setTimeout(poll, ms); }
  function poke() { if (polling) again = true; else schedule(30); }

  async function poll() {
    if (polling || loading) return schedule(200);
    if (document.hidden) return schedule(1000);
    polling = true;
    let next = backend.interval.idle;
    try {
      const wantFrame = backend.preview && tab === "play";
      state = await get("/api/state", { since: lastSeq, ...(wantFrame ? { frame: 1 } : {}) });
      lastSeq = state.seq;
      if (state.modeKey !== mode) {  // changed from another page
        mode = state.modeKey;
        knownRev = state.rev;
        await loadSettings();
      } else if (state.rev !== knownRev && !sending && !flushTimer) {
        /* do not rebuild a form somebody is typing into */
        const busy = content.contains(document.activeElement) && /INPUT|SELECT|TEXTAREA/.test(document.activeElement.tagName);
        if (knownRev === -1) knownRev = state.rev;
        else if (!busy && !["presets", "scores", "system"].includes(tab)) { knownRev = state.rev; await loadSettings(); }
      }
      update(state);
      if (tab === "scores" && state.events.some((e) => ["over", "win", "winner", "boom"].includes(e[1]))) draw();
      if (state.phase !== "attract") next = backend.interval.busy;
    } catch (e) {
      if (live.banner) live.banner.textContent = "⚠ Connection lost — retrying…";
      next = 2000;
    }
    polling = false;
    if (again) { again = false; next = 30; }
    return schedule(next);
  }

  async function init() {
    loading = true;
    for (;;) {
      try { schema = await get("/api/schema"); break; }
      catch (e) { root.textContent = "Waiting for the device…"; await new Promise((r) => setTimeout(r, 1500)); }
    }
    root.textContent = "";
    params = {};
    for (const [key, group, type, min, max, modes] of schema.params) params[key] = { group, type, min, max, modes };
    build();
    const s = await get("/api/state");
    mode = s.modeKey;
    knownRev = s.rev;
    lastSeq = s.seq;
    state = s;
    await loadSettings();
    loading = false;
    schedule(100);
  }

  return { ready: init(), poke, mode: () => mode };
}
