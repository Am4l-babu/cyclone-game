# Gameplay specification

The rules below are implemented once, in `src/`, and compiled into both the firmware and the
browser simulator (WebAssembly). `test/host/` checks them. Settings are written as their keys;
ranges and defaults are in [SETTINGS.md](SETTINGS.md).

## 1. Common rules

**Ring and cursor.** Positions 0–23. The cursor moves one LED per *period*, clockwise (`+1`) or
anticlockwise. A press is judged against the LED the cursor is on at that moment.

**Phases.** `attract → [prompt] → countdown → play ⇄ pause / effect → … → attract`.

- Nothing starts by itself. In `attract` the button or **START** begins a game.
- The button is ignored during `countdown`, pauses and effects.
- Game timers run on the *game clock*, which advances only in `play`.
- **STOP** ends a game without recording it. **RESET** also clears the last result.
- Changing mode stops the game.

**Button.** A press registers on first contact. It re-arms after 30 ms of continuous release. A
button held at start-up does nothing until released.

**Speed.** `ramp(n) = max(floor, start × (1 − speed.ramp%)ⁿ)`, where `floor = min(speed.min, start)`.
The meaning of `n` is given per mode. Slow effects multiply the period by `1 + strength%`.

**Targets.** A new target appears at least a few LEDs ahead of the cursor and not overlapping other
targets or a power-up. Effective width is `max(min(target.min, w), w − (level−1) / target.shrink)`.
A precision effect widens targets immediately, half on each side, for as long as it lasts.

**Scoring a hit.** `points = base × combo × effects`, where
`combo = min(combo.max, 1 + (streak−1) / combo.step)` (1 when `combo.step = 0`) and `effects` is
Double Score × Score Boost.

**A miss**, in order: a Shield absorbs it completely; otherwise a Combo Saver keeps the streak, or
the streak resets; the `penalty` is subtracted (score never below 0); a life is lost where the mode
says so. Losing the last life ends the game.

**Levels.** A level is gained every `level.hits` hits unless the mode says otherwise.

**Ends.** `win.score` reached → win. `duration` elapsed → time up. `laps` rotations on one target
without a press → treated as a miss.

**Warning.** In the last 5 s of a timed game or sequence the `warn` effect plays faintly under the
game.

## 2. Modes

### Classic Cyclone (original rules)
- Six levels; the period is `speed.l1…l6`. The cursor steps when **more than** the period has passed.
- Each level: cursor from LED 0; `spot` random in 3…20. Levels 1–2: window `spot−1…spot+1`, edges
  drawn at 180/255 and 140/255. Levels 3–6: `spot` only.
- Press: 300 ms hold. Hit → 3 s of three flashes in the target colour → next level; after level 6,
  win and return to attract. Miss → 3 s of three flashes in the cursor colour → attract.
- Strip: LEDs 1…level, green to red; visible during the first flash only.
- Countdown 500 ms with the last frame held. No power-ups, abilities, lives or score multiplier.

### Endless
`n = level − 1`. A level needs `level.hits` hits (default 1) and plays the level effect. Records:
completed levels, longest streak, score. Default one life.

### Sudden Death
`n = total hits`. Targets replace each other without stopping. The first miss that no shield absorbs
ends the game.

### Last Millisecond
- `n = total hits`. One-LED target.
- `window = ramp(prec.window → prec.minwindow, prec.shrink, hits) + precisionBonus × period`.
- `δ = distance × period + (pressTime − lastStepTime) − period/2`, where `distance` is the signed
  number of LEDs from target to cursor along the direction of travel.
- Hit if `|δ| ≤ window/2`. Perfect if `|δ| ≤ window × prec.perfect% / 2`.
- `accuracy = 100 − |δ| × 100 / (window/2 + 1)`.
- `base = points × (prec.mult if perfect) + points × accuracy × prec.bonus / 10000`.
- Stored precision = mean accuracy over all attempts (a miss counts 0).

### Memory Lock
Target (and `memory.decoys` decoys) visible for `ramp(memory.show → memory.showmin, memory.ramp,
level−1)`. Presses are ignored while visible. Then hidden: press on the target = hit; anywhere else
(including a decoy) = miss. Either way the answer is shown and a new round starts. Speed `n = level−1`.

### Target Rush
- Up to `rush.targets` targets, never more than still needed.
- A target older than `ramp(rush.life → rush.lifemin, rush.ramp, level−1)` moves; the streak resets.
- `rush.sequence` hits complete a sequence: bonus `rush.bonus × level`, plus `rush.perfect` if there
  was no miss or expiry. Level +1, new timer of `rush.time` seconds.
- Ends when the sequence timer reaches 0 or lives run out. Speed `n = level−1`.

### Safe Zone
- `safe.count` safe zones of size `max(safe.size − (level−1)/2, min(safe.min, safe.size))`;
  `min(hazard.count + (level−1)/2, hazard.max)` hazards.
- Zones are redrawn every `zone.move` ms, after each capture and after a missed deadline.
- Safe press = hit. Hazard press = penalty and a life. Dark press = penalty and streak, no life.
- `zone.capture` seconds without a capture = a life.

### Reverse Cyclone
Direction rule `reverse.mode`: timed, on each hit, or both. Timed interval is random between
`reverse.min` and `reverse.max`, each reduced by `reverse.ramp`% per level (floor 200 ms). After a
timed turn there is a `reverse.rapid`% chance of one or two more turns 300–500 ms apart. The cursor
blinks during the last `reverse.warn` ms before a timed turn.

### Time Bomb
- Fuse `fuse` s. Hit: `+fuse.add` (limit `max(fuse.max, fuse)`). Miss: `−fuse.sub`.
- Period = `min + (start − min) × remaining / fuse` (remaining capped at the starting fuse).
- Win at `fuse.captures` captures or `win.score` points (if both are 0, 15 captures).
- Fuse 0 → explosion effect, game lost. No lives.

### Target Hunt
- The target moves every `ramp(hunt.move → hunt.movemin, hunt.ramp, level−1)`. Jump: at least 4 LEDs
  away. Drift: one LED, four times as often (not faster than every 120 ms), sometimes turning.
- `laps` rotations without a catch = escape: lose a life.
- Catch: `points × (1 + remainingFraction / 2)`.
- Wrong press: life and penalty, or penalty only if `hunt.misslife = 0`.

### Combo Challenge
`n = current streak`. With `combo.misslife = 0` misses only reset the combo and, if `duration = 0`,
the game lasts 60 s.

### Head-to-Head
- Each round has a seed; target *i* is 6–18 LEDs after target *i−1*, independent of play.
- Each player gets `match.attempts` attempts. Hit points: `points × max(50, 100 − 25 × offCentre)%`.
  Accuracy: `100 − offCentre × 100 / (width/2 + 1)`.
- **Hot-seat:** each turn starts at LED 0 (or 23) with identical targets and speed `n = attempt`.
- **Browser:** simultaneous; player 2's targets are 12 LEDs opposite player 1's; speed follows the
  player with fewer attempts.
- Round: higher round score, then accuracy; otherwise drawn.
- Match ends at `match.wins` round wins or after `match.rounds`. Winner by rounds (then score, then
  accuracy), or by total score if `match.decide = 1`; otherwise a draw.
- The match type and attempt count are fixed when the match starts.

### Pass the Bomb
- `players` (2–8). Each round: prompt, then a hidden fuse between `bomb.min` and `bomb.max`.
- A press passes to the next surviving player; presses within `bomb.lock` ms of the last pass (or of
  the start) are ignored. Only the holder's virtual button counts.
- Blink half-period falls linearly from 800 ms to 80 ms.
- Fuse ends: holder eliminated; the next player starts the next round. Last survivor wins.

### Team Survival
- Shared score and lives; `players` (1–8). After `team.turn` attempts the turn passes; with
  `team.handoff` the next player presses to accept.
- Stage = level. Completing one pays `team.bonus × (new stage − 1)`.
- A catch of a power-up is not an attempt.

## 3. Power-ups

- Every `powerup.every` s of play, if none is on the ring and fewer than `powerup.max` collected
  effects are running: each usable type, in random order, rolls its `chance`; the first success
  appears. It stays `powerup.life` s.
- Usable = enabled, compatible with the mode, and meaningful now (no Time Boost without a timer, no
  Extra Life at the maximum).
- A press with the cursor on it collects it. The press is judged first (never a miss because of the
  power-up), then the effect starts.
- Re-collecting a running effect refreshes it.

## 4. Abilities

A player earns 1 charge per `ability.every` hits and `ability.level` per level (cap `ability.max`).
Activation needs a running game, enough charges and an elapsed cooldown; in team and hot-seat play
only for the current player; Time Restore needs a timer.

## 5. Records

Recorded when a game ends by win, loss, time or a match result. Per mode: games, wins, best score,
level, streak, accuracy (games of 5+ attempts), time (longest; Time Bomb: fastest defusal), and
sequences / defusals. Multiplayer: head-to-head tallies, Pass the Bomb wins per seat, last 10
results. A new best score or level (Safe Zone: survival time; Rush: sequences; Bomb: defusal time)
after the first game plays the record effect.
