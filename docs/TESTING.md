# Test report — v3.0.0

Date: 2026-11-30. Host: Windows 11, PlatformIO Core 6.2.0, Node 24.17, Android NDK clang 19
(WebAssembly), Microsoft Edge (headless).

> **No physical ESP8266 or LEDs were used.** Everything below ran on a computer. Hardware, radio
> and real phone behaviour are listed under [Still to verify on hardware](#still-to-verify-on-hardware).

## Firmware build

`pio run -e esp12e` from clean: **success**, no compiler errors or warnings reported.

| | v1 (baseline, same toolchain) | v3.0.0 |
|---|---|---|
| Flash | 347,207 B (33.2%) | 460,451 B (44.1%) |
| Static RAM | 34,768 B (42.4%) | 43,312 B (52.9%) |

Platform `espressif8266` 4.2.1, Arduino core 3.1.2, FastLED 3.10.10.

Static stack analysis (`-fstack-usage`): the largest project frame is 448 B; the deepest path
found (configuration import ending in a flash write) is estimated at about 2.6 KB of the 4 KB stack,
including the core and LittleFS frames. This is an estimate, not a measurement.

## Core tests — 105 / 105 passed

These drive the WebAssembly build of the same source files the firmware compiles, with a virtual
millisecond clock and an in-memory file system.

| File | Tests | Covers |
|---|---|---|
| `classic.test.mjs` | 17 | v1 defaults, attract, start hold, step timing, target range and drawing, both hit windows, win / lose sequences and timing, strip, debounce, held button, stop / reset in each phase, `millis()` rollover |
| `modes.test.mjs` | 29 | Start / stop / reset / switch for all 14; idle soak; scoring, progression, win and loss rules of each new mode; precision timing in ms; hot-seat fairness; browser match; eliminations; team turns |
| `extras.test.mjs` | 20 | All 8 power-ups, compatibility and limits, all 6 abilities, charges, cooldowns, per-player use, all effect styles, transitions, warnings, records |
| `config.test.mjs` | 24 | Independent profiles, presets in every mode, validation, write batching, corrupt files, preset operations and mode guard, v1 routes, migration cases, factory reset, Wi-Fi password, JSON round trips and rejection |
| `web.test.mjs` | 13 | Captive portal decisions, API status codes and sizes, schema consistency, randomized settings and input over every mode (3 seeds, including live edits and rollover), importer fuzzing |
| `generated.test.mjs` | 2 | Committed simulator and embedded panel match the sources |

## Browser tests — 9 / 9 passed

Headless Edge, with no page errors.

- Simulator opens from disk, makes no network requests, and does not start by itself.
- Keyboard play clears all six Classic levels (speeds slowed to 120 ms for the scripted player).
- All 14 modes: every tab renders, only that mode's settings appear, start and stop work.
- Settings, difficulty, abilities, persistence across reload.
- Presets, export, factory reset and import through the interface, including bad JSON.
- Two-key browser match.
- 360 px phone width with no horizontal overflow (simulator and device panel).
- Device panel served by the dev server: live status, controls, two pages in step, names, password.
- Portal probes redirect once over real HTTP.

## What the tests do not cover

The device-only files (`main.cpp`, `src/hw/`, `src/web/web_server.cpp`) are **compiled but not
executed** by any test: LED output, button interrupt, LittleFS, EEPROM reading, Wi-Fi, DNS and the
ESP8266 web server adapter. The dev server imitates the adapter; it is not the same code.

## Still to verify on hardware

Tick these off on a real board.

**Upgrade (do this first, on a board that still has v1 settings)**
- [ ] Note the v1 speeds, brightness, colours and presets; flash v3; confirm they appear in Classic.
- [ ] Re-flash v1 and confirm the old settings are still there.

**LEDs and button**
- [ ] Rainbow at power-up; colours match v1 (`RGB` order).
- [ ] Ring and strip brightness change independently.
- [ ] Classic feels the same as v1, including levels 5 and 6 (14 ms and 7 ms).
- [ ] No double triggers; very short taps register, also while the panel is loading.
- [ ] No flicker during effects, with a phone connected and polling.

**Network**
- [ ] Network appears; password works; panel loads at `http://192.168.4.1`.
- [ ] Captive prompt on Android, iPhone / iPad, Windows and macOS (record which show it).
- [ ] Game stays smooth while the panel loads and while sliders move.
- [ ] Two or three devices connected at once.
- [ ] Change password, restart, rejoin; 5 s button recovery.

**Storage and stability**
- [ ] Settings, presets and records survive a power cycle.
- [ ] Pull power just after changing a setting: old or new value, never a broken state.
- [ ] Full export, factory reset, import on the device.
- [ ] *System* free memory stays steady over an hour of play and browsing (note the lowest value).
- [ ] Import a large preset file repeatedly without a reset (stack and heap headroom).
- [ ] No watchdog resets on the serial monitor.

**Games**
- [ ] Play every mode once on the ring; confirm the strip is readable and colours are distinct.
- [ ] Judge whether default difficulty feels right; the values are untested by human players.
- [ ] Pass the Bomb with real hand-overs: is the 0.5 s lock-out comfortable?

**Publishing**
- [ ] After pushing to `main`, check the online simulator link in the README loads.
