<div align="center">

<img src="docs/banner.svg" alt="Cyclone Game banner" width="100%"/>

### 🔴 🟢 🟡 🟠 &nbsp; One ring. One button. Fourteen games. &nbsp; 🟠 🟡 🟢 🔴

**Cyclone Game v3** turns an ESP8266, a 24-LED WS2812B ring and a 6-LED strip into a configurable
arcade platform, controlled from a Wi-Fi web panel.

![Version](https://img.shields.io/badge/version-3.0.0-533483?style=for-the-badge)
![ESP8266](https://img.shields.io/badge/MCU-ESP8266-red?style=for-the-badge&logo=espressif&logoColor=white)
![PlatformIO](https://img.shields.io/badge/PlatformIO-VS%20Code-F5822A?style=for-the-badge&logo=platformio&logoColor=white)
![C++](https://img.shields.io/badge/C%2B%2B-Arduino-00599C?style=for-the-badge&logo=cplusplus&logoColor=white)
![WS2812B](https://img.shields.io/badge/LEDs-WS2812B-e94560?style=for-the-badge)
![WebAssembly](https://img.shields.io/badge/Simulator-WebAssembly-654FF0?style=for-the-badge&logo=webassembly&logoColor=white)

[🕹 Try it](#-try-it-in-your-browser) ·
[🎮 Modes](#-game-modes) ·
[🔌 Wiring](#-hardware-and-wiring) ·
[⚙️ Install](#️-installation) ·
[📶 Wi-Fi](#-wi-fi-and-captive-portal) ·
[🌐 Web panel](#-web-control-panel) ·
[📡 API](#-api) ·
[🛠 Troubleshooting](#-troubleshooting)

</div>

---

## 🕹 Try it in your browser

No board yet? The simulator runs **the same C++ game code as the firmware**, compiled to
WebAssembly, behind the same control panel as the device.

<div align="center">

<a href="https://htmlpreview.github.io/?https://github.com/Am4l-babu/cyclone-game/blob/main/docs/simulator.html">
  <img src="docs/simulator-preview.png" alt="Cyclone Game v3 browser simulator playing Safe Zone" width="720"/>
</a>

### [▶️ &nbsp;PLAY THE SIMULATOR](https://htmlpreview.github.io/?https://github.com/Am4l-babu/cyclone-game/blob/main/docs/simulator.html)

<sub>Or download <a href="docs/simulator.html"><code>docs/simulator.html</code></a> and open it. One file, no install, works offline.</sub>

</div>

| Input | Keyboard | Touch / mouse |
|---|---|---|
| The game button (player 1) | <kbd>Space</kbd> | Centre button, or **PRESS** in the panel |
| Player 2 (browser-assisted match) | <kbd>Enter</kbd> or <kbd>L</kbd> | **PRESS — PLAYER 2** |
| Special abilities | <kbd>1</kbd> – <kbd>6</kbd> | Ability buttons on the **Play** tab |
| Sound (off by default) | – | 🔇 in the status bar |

The comet trail, confetti, screen shake and Web Audio sounds exist only in the simulator. The
device has **no buzzer**.

---

## ✨ Features

- 🌀 **The original six-level Classic game, unchanged**, and still the default
- 🎮 **14 modes** with their own rules, scoring and game-over conditions
- 🎁 **8 power-ups** caught with the normal button, and **6 special abilities** triggered from the web panel
- ⚙️ **Independent profile for every mode**: speed, size, lives, timing, scoring, colours, brightness
- 🎆 **14 non-blocking effects** assignable to 16 game events
- 🎚️ **Difficulty presets** (Easy → Insane, plus Beginner, Casual, Arcade, Precision, Speed Demon, Survival)
- ⭐ **30 named custom presets**, JSON export and import
- 🏆 Per-mode records, multiplayer tallies and recent results
- 📶 Wi-Fi access point with a **captive portal** and a configurable password
- 💾 Safe upgrade from v1: settings and all five custom presets are imported; the old data is never overwritten
- 🧪 One shared game core for firmware and simulator, with host and real-browser tests

---

## 🎮 Game modes

Pick a mode in the web panel. Start with the button or **START**. Nothing starts by itself: after
power-up the device shows the rainbow attract animation.

| Mode | Main objective | Game over when | Difficulty | Multiplayer |
|---|---|---|:---:|:---:|
| 🌀 **Classic Cyclone** | Stop the LED on the target for six levels | One miss, or all six cleared (win) | ★★★★ | – |
| ♾️ **Endless Cyclone** | Get as far as possible | First mistake | ★★★ | – |
| 💀 **Sudden Death** | Longest streak as speed rises | A single miss | ★★★★ | – |
| 🎯 **Last Millisecond** | Press at the exact instant | 3 misses | ★★★★★ | – |
| 🧠 **Memory Lock** | Remember a vanished target | 3 wrong presses | ★★★ | – |
| ⚡ **Target Rush** | Complete target sequences against the clock | Sequence timer ends, or 3 lives lost | ★★★ | – |
| 🛡️ **Safe Zone** | Press on green, never on red | 3 lives lost | ★★ | – |
| 🔄 **Reverse Cyclone** | Hit targets while the cursor changes direction | 3 lives lost | ★★★★ | – |
| 💣 **Time Bomb** | Defuse before the fuse burns out | Fuse reaches zero (or defused: win) | ★★★ | – |
| 🏹 **Target Hunt** | Catch a moving target in a few rotations | 3 lives lost | ★★★ | – |
| 🔥 **Combo Challenge** | Build the longest chain | 3 lives lost, or timer ends | ★★★ | – |
| ⚔️ **Head-to-Head** | Beat the other player | Set rounds played | ★★★ | 2 players |
| 🧨 **Pass the Bomb** | Do not be holding it | Last player standing | ★ | 2–8 players |
| 🤝 **Team Survival** | Survive stages together | Team lives gone | ★★ | 1–8 players |

Difficulty ratings describe the default settings; every number below can be changed.

<details>
<summary><b>How to play each mode (defaults and strip display)</b></summary>

**Classic Cyclone.** A red LED circles the ring. Press while it is on the green target. Levels 1–2
accept a three-LED window, levels 3–6 need the exact LED. Speeds 50, 40, 30, 20, 14, 7 ms per LED.
*Strip:* one LED per level, green to red.

**Endless Cyclone.** Each hit clears a level. Speed starts at 90 ms and gets 8% faster per level
(floor 15 ms); the target shrinks from 3 LEDs to 1 every three levels. *Strip:* fills in blocks of
six and changes colour with each block.

**Sudden Death.** The cursor never stops. Every hit scores and adds 4% speed. Power-ups and
abilities are off by default. *Strip:* current streak.

**Last Millisecond.** Your press is measured against the middle of the cursor's stay on the target.
Inside the window (180 ms, shrinking 6% per hit to 50 ms) scores; inside the central 35% is
**perfect** and doubles the points, with an accuracy bonus on top. Dim LEDs show how far the window
reaches. *Strip:* accuracy of the last press, then the streak.

**Memory Lock.** The target shows for 1.5 s (less each level), then disappears while the cursor
keeps going. Presses are ignored while it is visible. Raise *Decoy flashes* for harder memory play.
After 5 rotations without a press you lose a life. *Strip:* lives.

**Target Rush.** Two targets are lit; catch five to finish a sequence within 30 s. A target left
for 6 s moves. A sequence with no miss or expiry earns an extra bonus. *Strip:* sequence progress,
flashing red when time is short.

**Safe Zone.** Green is safe, red is dangerous (costs a life), dark costs points and your streak.
Zones move every 6 s and after each capture; capture something within 8 s. *Strip:* lives.

**Reverse Cyclone.** Direction flips every 1.5–4 s *and* after each hit, sometimes twice in quick
succession. The cursor blinks orange just before a timed turn. *Strip:* lives, flashing on a turn.

**Time Bomb.** A 30 s fuse. Hits add 3 s, misses remove 5 s, the cursor speeds up as the fuse
shortens. Make 15 captures to defuse. *Strip:* the fuse; blinks red under 10 s.

**Target Hunt.** The target jumps (or drifts) every 2.5 s, faster at higher levels. Catch it within
4 rotations; quicker catches score more. *Strip:* lives on the left, rotations left on the right.

**Combo Challenge.** Every 3 hits raise the multiplier (up to ×5) and the cursor speeds up with the
chain. A miss resets it and costs a life. *Strip:* progress to the next milestone.

**Head-to-Head.** *Hot-seat:* press when your colour is prompted, take 5 attempts, hand the button
over. Both turns use the same target sequence, start position and speed. *Browser-assisted:* both
play at once on one cursor, the real button for player 1 and the web button for player 2, with
targets directly opposite each other. On the real device the web button travels over Wi-Fi and
reacts a little later than the physical one, so use hot-seat when it needs to be strictly fair.
Higher round score wins; accuracy breaks ties.
*Strip:* attempts left while playing; rounds won (one end each) between turns.

**Pass the Bomb.** Press to light the fuse, then press to pass it and **hand the device to the next
player**. The fuse is random (8–25 s) and never shown; the holder's arc blinks faster as it burns.
A 0.5 s lock-out stops accidental double passes. *Strip:* surviving players.

**Team Survival.** Shared score and 5 shared lives. Each player takes 3 attempts, then presses to
accept the next turn. Every 5 hits is a new, faster stage with a bonus. One player works as solo
practice. *Strip:* team lives in the current player's colour.

</details>

### Power-ups

A power-up appears on the ring with its own colour and animation. Press while the moving LED is on
it. A catch is **never counted as a miss**, and its effect starts after that press.

| Power-up | Effect (default) | Look |
|---|---|---|
| ✖️ Double Score | Next 3 hits score ×2 | gold, twin |
| 🐢 Slow Motion | Cursor 60% slower for 5 s | blue, pulse |
| 🛡️ Shield | Absorbs the next miss or penalty (20 s) | cyan, slow blink |
| ❤️ Extra Life | +1 life, up to the maximum | pink, heartbeat |
| 🔍 Precision | Target 2 LEDs wider for 6 s | purple, fast blink |
| ⏱️ Time Boost | +5 s where a timer is running | white, sparkle |
| 🔗 Combo Saver | Keeps the streak through one miss | orange, rainbow |
| ❄️ Target Freeze | Targets stop moving or expiring for 4 s | ice, solid |

For each one you can set: on/off, chance, duration, strength, colour, appearance and collection
animations and bonus points; plus spawn interval, effect limit, size and time on the ring. Classic
and Pass the Bomb never use power-ups; Sudden Death and Head-to-Head have them off by default.

### Special abilities

Slow Time, Emergency Shield, Precision Focus, Score Boost, Time Restore and Combo Protection. Earn
a charge every 5 hits and on each level (maximum 3), then activate from the web panel or simulator.
Each has its own cost and cooldown. Charges are per player; in turn-based games only the current
player can use them. They never touch the reaction button.

Which modes support which power-up and ability, and every default, is listed in
**[docs/SETTINGS.md](docs/SETTINGS.md)**.

---

## 🔌 Hardware and wiring

| Component | Part | ESP8266 pin | GPIO |
|---|---|---|---|
| Microcontroller | ESP8266 ESP-12E / NodeMCU | – | – |
| Main game ring | 24 × WS2812B | **D4** | GPIO2 |
| Progress / status strip | 6 × WS2812B | **D5** | GPIO14 |
| Player button | momentary, to GND | **D6** | GPIO12 (internal pull-up) |
| Wi-Fi | built-in access point | – | – |

That is the whole build. There is no display, buzzer, second button or sensor.

<div align="center">
<img src="docs/wiring.svg" alt="Wiring diagram: 5 V supply feeding both LED strips and the NodeMCU, data from D4 and D5 through resistors, button between D6 and ground" width="760"/>
</div>

| From | To | Notes |
|---|---|---|
| 5 V supply + | Ring 5V, strip 5V, NodeMCU `VIN` | Do not power the LEDs from the NodeMCU 3V3 pin |
| 5 V supply − | Ring GND, strip GND, NodeMCU GND | **A common ground is required** |
| NodeMCU D4 | 330 Ω → ring `DIN` | Keep the resistor close to the ring |
| NodeMCU D5 | 330 Ω → strip `DIN` | |
| NodeMCU D6 | Button → GND | No external resistor needed |

**Power and protection**

- 30 LEDs can draw about **1.8 A** at full white and full brightness. Use a regulated **5 V, 2 A**
  supply. At the default brightness (55 of 255) the draw is far lower.
- Fit a **1000 µF, 6.3 V or higher** capacitor across 5 V and GND where power enters the LEDs.
- The ESP8266 drives 3.3 V data. Most short builds work; if colours glitch, add a 74AHCT125 level
  shifter.
- GPIO2 (D4) must be high at boot. A WS2812B input is fine; do not add a pull-down to that line.
- Avoid powering `VIN` from an external supply while USB is also connected, unless your board has
  protection against back-feeding.

---

## ⚙️ Installation

### PlatformIO (supported)

1. Install [VS Code](https://code.visualstudio.com/) and the **PlatformIO IDE** extension
   (or the PlatformIO Core CLI: `pip install platformio`).
2. Clone and build:

```bash
git clone https://github.com/Am4l-babu/cyclone-game.git
cd cyclone-game
pio run -e esp12e              # build
pio run -e esp12e -t upload    # flash over USB
pio device monitor -b 115200   # optional serial log
```

Libraries: **FastLED** (downloaded automatically) and the ESP8266 Arduino core's `ESP8266WiFi`,
`ESP8266WebServer`, `DNSServer`, `LittleFS` and `EEPROM`. The web panel is embedded in the firmware,
so there is **no filesystem image to upload**.

### Arduino IDE

Not supported or tested. The project relies on PlatformIO for the flash layout
(`eagle.flash.4m1m.ld`) and the pre-build step that embeds the web panel.

### Updating the firmware

Upload the new build the same way. Settings, presets, records and the Wi-Fi password are kept.
**Do not run `pio run -t erase`** unless you want to wipe everything.

**Upgrading from v1:** on first start, v3 imports your level speeds, brightness, both colours and
all five custom presets into Classic. The v1 EEPROM is only read, so flashing v1 again brings your
old setup back. Details: [docs/STORAGE.md](docs/STORAGE.md).

---

## 📶 Wi-Fi and captive portal

| | |
|---|---|
| **Network (SSID)** | `CycloneGame` |
| **Default password** | `12345678` |
| **Control panel** | <http://192.168.4.1> |

After you join the network, most phones and computers show a *sign in to network* prompt that opens
the panel. The device answers DNS for every name and redirects the connectivity checks used by
Android (`/generate_204`), Apple (`/hotspot-detect.html`), Windows (`/connecttest.txt`,
`/ncsi.txt`) and Firefox.

**The operating system decides whether that window opens.** It cannot be forced. If nothing appears:

1. Open a browser and go to **<http://192.168.4.1>** (type `http://`, not `https://`).
2. If the phone says the network has no internet, choose to **stay connected**.
3. Turn **mobile data** and any **VPN** or private DNS off if the page still will not load.

The small captive-portal window on some phones cannot download files; use a normal browser for
configuration export.

**Change the password** under *System* (8–63 characters), then restart the device. **Forgot it?**
Hold the game button while powering up until the strip fills and turns green (5 seconds); the
password returns to `12345678`.

---

## 🌐 Web control panel

<div align="center">
<img src="docs/panel-play.png" alt="Play tab: status, live LED mirror and score" width="250"/>
&nbsp;
<img src="docs/panel-gameplay.png" alt="Gameplay tab: speed and target settings" width="250"/>
&nbsp;
<img src="docs/panel-powerups.png" alt="Power-ups tab: per type settings" width="250"/>
<br><sub>Screenshots taken from the panel running against the firmware core on a computer.</sub>
</div>

Choose a mode at the top. Only the settings that mode uses are shown, and each mode keeps its own.

| Tab | What it does |
|---|---|
| **Play** | Status, live LED mirror, START / STOP / RESET, virtual buttons, abilities, players, instructions |
| **Difficulty** | One-tap presets, Classic level speeds, restore this mode's defaults |
| **Gameplay** | Speed, size, lives, timing, scoring, mode rules, player count and names |
| **Colours** | Ring and strip brightness, animation speed and intensity, trail, target style, every colour |
| **Effects** | Style, colour source, colour and duration for each game event |
| **Power-ups** | Global and per type settings; *Place on the ring now* for practice |
| **Abilities** | Charge rules, cost, cooldown, duration and strength |
| **Presets** | Save, load, overwrite, rename, edit, duplicate, delete; export and import JSON |
| **Scores** | Per-mode records, multiplayer results, recent games, reset |
| **System** | Network details, password, restart, factory reset |

Changes reach the device within a fraction of a second and are written to flash after you stop
adjusting. Several open browsers stay in step.

---

## 💻 Browser simulator

Use the [online link](#-try-it-in-your-browser) or open `docs/simulator.html` from disk. It stores
settings, presets and records in the browser (`localStorage`); private windows forget them when
closed. *System → Factory reset* clears them.

What matches the device: game rules, defaults, timing in milliseconds, settings, presets, effects,
statistics and the HTTP API, because they are the same compiled code. What differs: a screen
refreshes about 60 times a second, so at very fast speeds you see only some cursor positions, and
screen colours are brightened for readability.

---

## 🎛 Configuration and presets

**Profiles.** Each mode has one live profile. Switching modes never changes another mode.

**Difficulty presets** rewrite speed, size, lives, progression, timing and hazards from the mode's
defaults; colours and effects stay. Editing any of those afterwards shows **Custom**. Classic uses
fixed speed tables (the first four are the v1 originals):

| Preset | Level 1 → 6 (ms per LED) |
|---|---|
| 🟢 Easy | 160, 140, 120, 100, 80, 60 |
| 🟡 Medium | 120, 100, 80, 60, 40, 30 |
| 🟠 Hard | 80, 65, 50, 35, 25, 18 |
| 🔴 Insane (default) | 50, 40, 30, 20, 14, 7 |
| 🐣 Beginner | 200, 175, 150, 130, 110, 90 |
| ☕ Casual | 140, 120, 100, 85, 65, 50 |
| 🕹️ Arcade | 70, 55, 45, 32, 22, 12 |
| 🚀 Speed Demon | 35, 28, 20, 14, 9, 5 |

Lower is faster. The valid range is **5–250 ms** (v1 rejected values under 10 even though its own
default level 6 was 7).

**Custom presets** (30 slots) remember their mode and can only be loaded into it. A preset saved as
*level speeds only* changes nothing but the six Classic speeds, like v1 presets.

**JSON export and import** covers profiles, presets and player names. Wi-Fi settings and records
are never included. The export normally lists only values that differ from defaults:

```json
{
  "format": "cyclone-config",
  "version": 3,
  "mode": "combo",
  "players": ["Asha", "Ben"],
  "profiles": [
    { "mode": "combo", "values": { "speed.start": 120, "color.target": "#ff00ff" } }
  ],
  "presets": [
    { "name": "Practice", "mode": "classic", "speedsOnly": true,
      "values": { "speed.l1": 90, "speed.l2": 80 } }
  ]
}
```

A profile section replaces that mode's whole profile (anything not listed returns to its default).
A preset with the same name and mode is replaced. The whole file is validated before anything
changes.

All keys, ranges and defaults: **[docs/SETTINGS.md](docs/SETTINGS.md)**.

---

## 📡 API

Base URL `http://192.168.4.1`. Replies are JSON. Parameters go in the query string, or for `POST`
in an `application/x-www-form-urlencoded` body. `mode` accepts a key (`combo`) or number and
defaults to the selected mode. Errors look like `{"ok":false,"error":"…","detail":"…"}` with status
`400` (bad input), `404`, `405` (use POST), `409` (not allowed now), `413` or `507` (preset storage
full). There is no login beyond the Wi-Fi password.

| Method | Route | Parameters | Purpose |
|---|---|---|---|
| GET | `/api/state` | `since`, `frame=1` | Live status, events after `since`, LED colours |
| GET | `/api/schema` | – | Every setting: key, group, type, range, modes |
| GET | `/api/settings`, `/api/mode/profile` | `mode` | A mode's profile |
| POST | `/api/settings`, `/api/mode/profile` | `mode`, `key=value`… | Change settings (all or nothing) |
| GET | `/api/mode` | – | Selected mode |
| POST | `/api/mode` | `id` | Select a mode (stops a running game) |
| POST | `/api/mode/defaults` | `mode` | Restore one mode |
| POST | `/api/difficulty` | `mode`, `p` | Apply difficulty preset 0–10 |
| POST | `/api/start`, `/api/stop`, `/api/reset` | – | Game control |
| POST | `/api/press` | `player` (1–8, optional) | Virtual button; without `player` it acts as the real one |
| GET / POST | `/api/ability` | `id`, `player` | List / activate abilities |
| GET / POST | `/api/powerup` | `type` | Ring status / place a power-up |
| GET | `/api/presets` | – | List custom presets |
| GET | `/api/preset` | `id` | One preset's values |
| POST | `/api/preset` | `action`=`save` (`name`, `mode`, `scope`=`speeds`), `load` (`id`, `mode`), `rename` (`id`, `name`), `update` (`id`), `set` (`id`, `key=value`), `duplicate` (`id`, `name`), `delete` (`id`), `builtin` (`mode`, `p`) | Manage presets |
| GET | `/api/scores` | – | Records and recent games |
| POST | `/api/scores` | `action=reset` | Clear records |
| GET / POST | `/api/players` | `p1`…`p8` | Player names |
| GET | `/api/export` | `full=1` | Configuration file |
| POST | `/api/import` | `dry=1`; JSON body | Import a file or one section |
| GET | `/api/system` | – | Network and device information |
| POST | `/api/system` | `action`=`password` (`password`), `reboot`, `factory_reset` (`confirm=yes`) | System actions |

<details>
<summary><b>Example requests and responses</b></summary>

```bash
curl http://192.168.4.1/api/state
```
```json
{"version":"3.0.0","mode":10,"modeKey":"combo","phase":"play","active":true,"preset":6,"rev":2,
 "level":1,"score":100,"speed":87,"lives":3,"streak":1,"bestStreak":1,"multiplier":1,
 "timeLeft":null,"current":0,"playerCount":1,
 "players":[{"name":"Player 1","score":100,"lives":3,"alive":true,"charges":0,"streak":1,"hits":1,
   "attempts":1,"roundsWon":0,"effects":[],"cooldown":[0,0,0,0,0,0]}],
 "pickup":null,"abilities":[{"id":0,"key":"slow","cost":1}],
 "result":{"kind":"none","winner":-1,"record":false},"shot":null,"extra":{},
 "seq":2,"events":[[1,"start",0],[2,"hit",0]]}
```
`phase` is `attract`, `countdown`, `play`, `freeze`, `effect` or `prompt`. With `frame=1` the reply
adds `frame` (180 hex digits: 24 ring then 6 strip colours) and the two brightness values.

```bash
curl "http://192.168.4.1/api/settings?mode=combo"
# {"mode":"combo","id":10,"preset":6,"presetName":"Arcade","values":{"speed.start":90,"lives":3,"color.target":"#00ff00", …}}

curl -d "mode=combo&speed.start=120&color.target=%23ff00ff" http://192.168.4.1/api/settings
# {"ok":true,"applied":2,"preset":10}

curl -d "speed.start=1" http://192.168.4.1/api/settings
# 400 {"ok":false,"error":"invalid value","detail":"speed.start"}

curl http://192.168.4.1/api/mode                     # {"mode":10,"key":"combo"}
curl -d "id=safe" http://192.168.4.1/api/mode        # {"ok":true}
curl -d "mode=safe" http://192.168.4.1/api/mode/defaults   # {"ok":true}
curl -d "mode=classic&p=0" http://192.168.4.1/api/difficulty   # {"ok":true}

curl -X POST http://192.168.4.1/api/start            # {"ok":true}  or 409 "a game is already running"
curl -X POST http://192.168.4.1/api/press            # {"ok":true,"accepted":true}
curl -X POST http://192.168.4.1/api/stop             # {"ok":true}
curl -X POST http://192.168.4.1/api/reset            # {"ok":true}

curl -d "id=slow&player=1" http://192.168.4.1/api/ability
# {"ok":true}  or 409 {"ok":false,"error":"not enough charges"}
curl http://192.168.4.1/api/ability
# {"abilities":[{"id":0,"key":"slow","available":true,"cost":1,"cooldown":20}, …],"charges":[0]}

curl http://192.168.4.1/api/powerup
# {"onRing":null,"types":[{"key":"double","compatible":true,"usable":true}, …]}
curl -d "type=shield" http://192.168.4.1/api/powerup   # {"ok":true}

curl -d "action=save&name=Practice&mode=combo" http://192.168.4.1/api/preset   # {"ok":true,"id":0}
curl http://192.168.4.1/api/presets
# {"max":30,"presets":[{"id":0,"name":"Practice","mode":"combo","slot":-1,"speedsOnly":false}]}
curl "http://192.168.4.1/api/preset?id=0"
# {"id":0,"name":"Practice","mode":"combo","speedsOnly":false,"values":{ … }}
curl -d "action=load&id=0&mode=safe" http://192.168.4.1/api/preset
# 409 {"ok":false,"error":"preset belongs to another mode","detail":"combo"}

curl -d "p1=Asha&p2=Ben" http://192.168.4.1/api/players   # {"ok":true}
curl http://192.168.4.1/api/players                       # {"players":["Asha","Ben","Player 3", …]}

curl http://192.168.4.1/api/scores
# {"modes":[{"mode":"classic","games":1,"wins":0,"bestScore":1,"bestLevel":1,"bestStreak":1,
#   "bestAccuracy":0,"bestTimeMs":459,"extra":0,"hits":1,"attempts":2}, …],
#  "versus":{"player1":0,"player2":0,"draws":0},"passWins":[0,0,0,0,0,0,0,0],"recent":[ … ]}

curl -o cyclone-config.json http://192.168.4.1/api/export
curl -H "Content-Type: application/json" \
     -d '{"type":"profile","mode":"classic","values":{"speed.l1":60}}' \
     "http://192.168.4.1/api/import?dry=1"
# {"ok":true,"dryRun":true,"profiles":1,"presets":0,"players":false}

curl http://192.168.4.1/api/system
# {"version":"3.0.0","passwordDefault":true,"migratedFromV1":false,"presets":1,"ssid":"CycloneGame",
#  "ip":"192.168.4.1","portal":true,"simulator":false,"clients":1,"freeHeap":…,"uptime":…}

curl http://192.168.4.1/api/schema
# {"version":"3.0.0","modes":[{"id":0,"key":"classic","presets":[0,1,2,3,4,5,6,8,10]}, …],
#  "presetNames":[…],"events":[…],"powerups":[…],"abilities":[…],
#  "params":[["preset",10,2,0,10,16383],["speed.l1",0,0,5,250,1], …]}
```

**Importing a large file with `curl`:** the device accepts request bodies up to 12 KB. The web
panel splits a file into one section per request (`{"type":"profile",…}`, `{"type":"preset",…}`,
`{"type":"players",…}`, `{"type":"mode",…}`); do the same for bigger files.

</details>

### v1 routes (still supported)

They act on **Classic**, answer `OK` and ignore invalid input, as before.

| Route | Parameters |
|---|---|
| `/speed` | `l` 0–5, `v` 5–250 |
| `/bright` | `v` 5–255 |
| `/preset` | `p` 0–3 (Easy, Medium, Hard, Insane) |
| `/runcolor`, `/targcolor` | `r`, `g`, `b` 0–255 |
| `/addpreset` | `n` name, `s` six comma-separated speeds (five slots) |
| `/custompreset`, `/delpreset` | `i` slot 0–4 |

---

## 🛠 Troubleshooting

| Problem | What to try |
|---|---|
| **Upload fails** (`espcomm`, `Timed out waiting for packet header`) | Use a data USB cable; install the CP210x or CH340 driver; pick the port with `--upload-port`; hold **FLASH** while uploading; disconnect LED data wires if the board will not boot or flash |
| **`CycloneGame` network missing** | Check power; open the serial monitor at 115200 baud; a weak supply makes the ESP8266 reset when LEDs light |
| **Cannot join the network** | Password is case sensitive; if it was changed and forgotten, do the 5 s button recovery |
| **Captive portal does not appear** | Normal on some devices: browse to `http://192.168.4.1`; stay connected without internet; disable mobile data, VPN and private DNS |
| **LED flickering or random colours** | Common ground; adequate 5 V supply; capacitor and data resistor; short data wires; level shifter |
| **Red and green swapped** | The firmware keeps v1's `RGB` order. Uncomment `build_flags = -DCY_COLOR_ORDER=GRB` in `platformio.ini` and upload again |
| **Button triggers twice or by itself** | Wire it between D6 and GND; keep wires short; a 100 nF capacitor across the switch helps long runs. The firmware needs 30 ms of release between presses |
| **Game starts a level and immediately fails** | A stuck or shorted button: it must read open when not pressed |
| **Speed feels wrong** | Values are milliseconds per LED: **lower is faster**. Check the selected mode and preset |
| **Settings lost or odd** | Damaged files fall back to defaults. Use *Restore defaults* or *Factory reset*. If the serial log says `storage unavailable`, check the board really has 4 MB flash |
| **Settings did not survive a power cut** | Changes are saved 1.5 s after the last adjustment (during a game, up to 30 s later) |
| **Simulator is blank** | Use a current browser with WebAssembly; allow scripts for local files |
| **Simulator forgets settings** | Private browsing or blocked site storage |
| **No sound in the simulator** | Sound is off until you press 🔇. The hardware itself has no buzzer |

---

## 🧩 Architecture

```mermaid
flowchart LR
  subgraph core["Portable C++ core (src/)"]
    engine["game/ engine + 14 modes"] --> fx["effects/"]
    engine --> boost["powerups/ + abilities/"]
    api["web/api + captive"] --> engine
    api --> settings["settings/ profiles, presets, migration, JSON"]
    engine --> settings
  end
  hw["ESP8266 only: main.cpp, hw/, web/web_server"] --> core
  wasm["Browser only: tools/wasm + web/sim.js"] --> core
  panel["web/panel.js (shared UI)"] -->|"HTTP"| hw
  panel -->|"direct calls"| wasm
```

- **Engine.** A state machine (attract, prompt, countdown, play, pause, effect). Nothing blocks:
  every wait is a phase compared with rollover-safe `millis()` arithmetic, and game timers run on a
  clock that only advances during play. The v1 `delay()` calls in gameplay are gone.
- **Input.** An interrupt latches the contact closing, so a tap during a web request is not lost;
  edge detection with release debounce stops repeats.
- **Settings.** One schema defines each key, its range, default and modes. Firmware, API, panel,
  simulator and the generated settings reference all use it.
- **Storage.** Versioned, CRC-checked LittleFS files with atomic replace. See
  [docs/STORAGE.md](docs/STORAGE.md).
- **Web.** The panel is gzip-compressed into flash (`src/ui/web_ui.h`). Replies are streamed in
  small chunks; DNS and HTTP are polled from the main loop.
- **Rules.** The behaviour both builds follow is written down in
  [docs/GAMEPLAY_SPEC.md](docs/GAMEPLAY_SPEC.md).

Build size (`esp12e`, v3.0.0): flash 460 KB of 1019 KB (44%), static RAM 43 KB of 80 KB (53%).
v1 used 347 KB and 34 KB.

---

## 👩‍💻 Development and testing

```
cyclone-game/
├── src/
│   ├── main.cpp            hardware wiring: setup() and loop()
│   ├── core/               types, JSON, platform shim
│   ├── game/               engine, modes_solo / modes_challenge / modes_multi, stats, button
│   ├── effects/            LED effects
│   ├── powerups/           power-ups and timed modifiers
│   ├── abilities/          special abilities
│   ├── settings/           schema, profiles, store, migration, export/import
│   ├── web/                API, captive portal rules, ESP8266 server
│   ├── hw/                 FastLED output, LittleFS, legacy EEPROM
│   └── ui/                 status JSON, generated web_ui.h
├── web/                    panel + simulator sources
├── tools/                  build scripts, dev server, WebAssembly bridge
├── test/host/              rules, storage and API tests (Node)
├── test/browser/           UI tests in headless Edge / Chrome
├── docs/                   simulator, reference documents, images
└── platformio.ini
```

| Task | Command | Needs |
|---|---|---|
| Build firmware | `pio run -e esp12e` | PlatformIO |
| Rebuild simulator | `python tools/build_sim.py` | Python, clang with `wasm32` (LLVM, emsdk or Android NDK; or set `CY_CLANG`) |
| Core tests | `python tools/build_sim.py --wasm` then `node --test "test/host/*.test.mjs"` | Node 22+ |
| Browser tests | `node --test --test-concurrency=1 "test/browser/*.test.mjs"` | Edge or Chrome (or `CY_BROWSER`) |
| Panel without hardware | `node tools/devserver.mjs` → <http://127.0.0.1:8080> | Node |
| Settings reference | `node tools/gen_settings_doc.mjs` | Node |
| Screenshots | `node tools/screenshots.mjs` | Node, Edge or Chrome |

Test results and the **hardware checks still outstanding** are in
[docs/TESTING.md](docs/TESTING.md).

### Contributing

Contributions are welcome. Please:

1. Put game rules in `src/` only; the UI must not reimplement them.
2. Keep Classic's behaviour and defaults unchanged.
3. Add or update a test in `test/host/` for any rule change.
4. After changing `src/` or `web/`, rebuild and commit `docs/simulator.html` and
   `src/ui/web_ui.h` (a test checks they are current).

---

## License

This project is open source and available under the MIT License.

## Author

Am4l-babu

## Acknowledgments

- [FastLED](https://github.com/FastLED/FastLED) for LED control. The rainbow colour conversion in
  `src/core/cy_types.h` is a port of FastLED's `hsv2rgb_rainbow`.
- [ESP8266 Arduino core](https://github.com/esp8266/Arduino)
