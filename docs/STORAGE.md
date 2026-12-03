# Storage layout and migration

## Flash layout (`eagle.flash.4m1m.ld`, 4 MB module)

| Region | Address | Used for |
|---|---|---|
| Sketch | `0x000000` – ~`0x100000` | Firmware, including the web panel |
| LittleFS | `0x300000` – `0x3FA000` (1000 KB) | All v3 settings |
| EEPROM sector | `0x3FB000` (4 KB) | v1 settings. **v3 only reads it** |
| SDK area | top of flash | Used by the ESP8266 SDK |

v1 never used the filesystem area, so v3 can format it on first start without losing anything.
Increasing the emulated EEPROM size would not add physical space (it is one 4 KB sector), which is
why the new data lives in LittleFS.

## v3 files

| File | Contents |
|---|---|
| `/cy/meta.bin` | Schema version (3), selected mode, "imported from v1" flag |
| `/cy/m00.bin` … `m13.bin` | One profile per mode, in mode order |
| `/cy/p00.bin` … `p29.bin` | Custom presets |
| `/cy/players.bin` | Eight player names |
| `/cy/stats.bin` | Records and recent results |
| `/cy/wifi.bin` | Access point password (absent = default) |

**Profile format:** `"CYPF"`, version, mode, pair count, then `(FNV-1a hash of the key, int32 value)`
pairs, then CRC-32. Only values that differ from the defaults are stored, so:

- a setting added by later firmware simply takes its default;
- unknown or out-of-range pairs are ignored;
- a damaged file (length or CRC mismatch) means defaults, never garbage.

**Preset format:** `"CYPR"`, version, mode, v1 slot (or none), flags, 32-byte name, pairs, CRC-32.

Other files: 4-byte tag, fixed payload, CRC-32.

## Write behaviour

- Files are written to `*.tmp` and renamed over the old file.
- Profile changes are saved 1.5 s after the last edit while no game is running, and at most 30 s
  after the first unsaved edit during a game. Moving a slider causes one write.
- Presets, names and the password are saved at once. Statistics are written once per finished game.
- The selected mode is written when it changes.

## v1 EEPROM layout (unchanged on the device)

| Address | Content |
|---|---|
| 0–5 | Level speeds |
| 10 | Brightness |
| 11–13 | Moving LED colour |
| 14–16 | Target colour |
| 20–199 | Five presets × 36 bytes: active flag, 20-byte name, 6 speeds |

## Migration

Runs only on the first start of v3 (no `meta.bin` and no Classic profile).

| v1 data | Imported as |
|---|---|
| Bytes 0–16 all `0xFF` (erased) or all `0x00` | Nothing: v1 defaults are used |
| Speed 5–250 | Classic level speed. v1 refused to load 5–9, including its own 7; they are now kept |
| Speed outside 5–250 | Default for that level |
| Brightness ≥ 5 | Classic ring and strip brightness |
| Brightness `0xFF` while both colours are unusable | Default 55: v1 left untouched bytes at `0xFF` |
| Both colours identical white or black | Default red and green (never saved, or unplayable) |
| Any other colours | Kept exactly, including a single white one |
| Preset with active flag `1` | Classic "level speeds only" preset in the same slot 0–4. Blank name → `Preset n`; speeds clamped to 5–250 |
| Preset with any other flag | Skipped |

The other 13 modes start with their own defaults. Because the EEPROM is never written, re-flashing
v1 restores the previous setup. v3 changes are not copied back to it.

If the matching colour or brightness rules guess wrong for your device (for example you really did
want 255 brightness without ever choosing colours), set the value again in the panel.

## Factory reset

*System → Factory reset* (or `POST /api/system action=factory_reset&confirm=yes`):

| Removed | Kept |
|---|---|
| All mode profiles, custom presets (including imported ones), player names; Classic is selected | Wi-Fi password, statistics, the v1 EEPROM |

The v1 data is **not** imported again afterwards. Statistics have their own reset on the Scores tab.
The Wi-Fi password alone can be restored by holding the button for 5 s during power-up.

`pio run -e esp12e -t erase` wipes everything, including the v1 data and Wi-Fi password.
