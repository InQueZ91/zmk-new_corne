# Corne dongle guide

How this keyboard is set up, how to change things, and how to fix it when it breaks.
Written for future me. Branch: `dongle`. The old standalone setup is the tag `pre-dongle` (branch `main`).

## 1. How it works

```
 left half  ──BLE──┐
                   ├──►  dongle (nice!nano v2)  ──USB──►  PC
 right half ──BLE──┘     BLE central + USB keyboard
                         160x128 colour screen (ST7735)
```

- **Dongle:** the only "central". It talks USB to the PC and Bluetooth to both halves. Always plugged in, never sleeps.
- **Halves:** peripheral-only. They only work with the dongle (see section 7 to go back to standalone).
- **Keymap:** lives only in the repo, in `config/eyelash_corne.keymap`. ZMK Studio is removed, so nothing stored on the device can override it.
- **Firmware:** built by GitHub Actions on every push (`build.yaml`). Nothing is built locally.

## 2. Repo map

| Path | What it is |
|---|---|
| `config/eyelash_corne.keymap` | The keymap (shared by halves and dongle) |
| `config/boards/shields/corne_dongle/` | Dongle shield: `.overlay` (pins, display), `.conf` (settings), layout |
| `src/dongle_screen/` | Screen code: `status_screen.c`, `halves.c` (battery), `output.c` (USB/BT), `layer.c` (bottom bar), `pages.c` (modes and dots), `cat.c` (typing cat), `clock_weather.c` (time and weather beside it), `pc_data.c` and `pc_data_ble.c` (receive them from the PC over USB and Bluetooth), `keys.c` (key layout), `connections.c`, `popup.c`, `hold_keys.c` (progress of long holds), `state.c` (what is remembered), `icons.c`, `reset_reason.c`, `rotate.c` |
| `src/behaviors/layer_hold_lock.c` | The `&layer_lock` key: hold for a layer, hold 1 s to lock it |
| `src/dongle_screen/cat_frames.c` | **Generated** cat pictures. Do not edit by hand |
| `cat/base.png` | The hand-drawn character (160x84, both hands down). Source of all 5 poses |
| `pc-sync/dongle_sync.ps1` | Windows script that sends the time and weather to the dongle |
| `scripts/make_cat_frames.py` | Builds the 5 poses from `cat/base.png` and writes `cat_frames.c` |
| `Kconfig`, `CMakeLists.txt`, `zephyr/module.yml` | Make the repo load as a Zephyr module so the screen code compiles for the dongle only |
| `build.yaml` | Which firmware files get built |
| `keymap-drawer/` | Auto-drawn picture of the keymap (a bot commits it after each push) |

## 3. Changing the keymap

1. Open the [Keymap Editor](https://nickcoutsos.github.io/keymap-editor/). Its GitHub integration is being shut down (maybe end of 2026), so use the **FileSystem** source in Chrome or Edge and pick the local repo folder. Edit `config/eyelash_corne.keymap`.
2. `git pull` first, because the keymap-drawer bot pushes commits too.
3. Commit and push.
4. Wait for the build (about 2 minutes), download the firmware, flash **only the dongle**. Keymap changes never need a flash of the halves.

Combos, macros and hold-tap timing are edited in the keymap file itself.

### Layers and special keys

| Layer | How to reach it |
|---|---|
| Typing (0) | Default. Used for English and Thai |
| Gaming (1) | Hold the joystick 0.5 s; the same again to leave. A short click is Enter |
| NumRow (2) | Hold Tab or Enter. Do not move its keys: they are letters in Thai |
| NavPad (3) | Hold Space or Backspace |
| MouseFn (4) | Hold the bottom-right key to use it; hold it alone for 1 s to lock; tap it to leave |
| Setting (5) | Hold a NumRow key and a NavPad key together (e.g. Space + Tab) |
| GameRow (6) | In Gaming, hold the left thumb key (Tab position): plain numbers |

- **Caps Lock:** hold Space (or Backspace), tap the Shift key. In Gaming only Backspace works, because Space is a plain key there.
- **Gaming:** Tab is on the Esc key, Esc on the knob click. Combos are off in Gaming, GameRow and Setting.
- **Setting is mirrored** so either half can do everything alone. Home row, index finger outwards: USB, BT 1, BT 2, BT 3; BT 4 on G/H. One press selects the slot and switches to Bluetooth.
- **Long holds:** reset and bootloader 1.5 s, clear this / all Bluetooth pairings 3 s. Reset and bootloader act on the half you press.
- **`&layer_lock`** (MouseFn key) is this repo's own code: `src/behaviors/layer_hold_lock.c`, built for the dongle only.

## 4. Getting the firmware

Go to the repo's **Actions** tab, open the latest "Build ZMK firmware" run, and download the artifact. Or:

```bash
gh run list --branch dongle --limit 3
gh run download <run-id> -n firmware -D firmware
```

| File | Flash to |
|---|---|
| `corne_dongle.uf2` | dongle (daily use) |
| `corne_dongle_logging.uf2` | dongle, only for debugging (needs a serial terminal) |
| `eyelash_corne_left.uf2` | left half |
| `eyelash_corne_right.uf2` | right half |
| `settings_reset_nice_nano_v2.uf2` | dongle, to wipe Bluetooth pairings |
| `settings_reset_eyelash_corne.uf2` | either half, to wipe pairings (built for the left board; assumed to work on the right, unverified) |

## 5. Flashing

**Bootloader mode:** double-tap the reset button on the board. A USB drive (e.g. `NICENANO`) appears. Drag the `.uf2` onto it; the board reboots by itself. No pins to short.

**Normal update (keymap or screen change):** flash the dongle only.

**Re-pair everything (halves and dongle stop talking, both halves show `--`):**
1. Flash `settings_reset` on the **dongle**, the **left half** and the **right half**.
2. Flash `corne_dongle.uf2` on the dongle.
3. Flash the left and right half firmware.
4. Power everything on; both halves should connect within a few seconds.

Skipping the reset on any one of the three can leave a stale pairing and the halves won't reconnect.

## 6. The screen

### Time and weather sync (Windows)

Run once, in PowerShell, from the repo folder:

```powershell
powershell -ExecutionPolicy Bypass -File pc-sync\dongle_sync.ps1 -Install
```

It starts right away and at every sign-in, hidden. It sends the time every 15 s: over USB when the dongle is plugged into this PC, otherwise over Bluetooth when the dongle is paired with this PC and connected. It gets the weather every 30 minutes from open-meteo.com for where the PC is now. Windows gives the location (Settings > Privacy & security > Location must be on, also for desktop apps); open-meteo.com receives it rounded to about 10 km. Add `-Fahrenheit` for Fahrenheit.

- Fixed place instead: `-Install -City "London"`. Run `-Install` again without it to go back.
- After moving the repo folder, run `-Install` again.
- Test: `-Once` sends one message and says whether it went over USB or Bluetooth.
- Bluetooth not found after updating from a firmware without this service: Windows may remember the old list of services. Remove the dongle in Windows Bluetooth settings, clear that slot on the dongle (Setting layer), and pair again.
- Remove: `-Uninstall`.

### What it shows

```
┌──────────────────────────────────────┐
│ [78]          USB  PC           [92] │  left battery, connection, right battery
├──────────────────────────────────────┤
│                                      │
│    typing cat, keys or connections   │  160x84, pop-ups appear here
│                                      │
├══════════════════════════════════════┤
│ (icon) Typing                 [A][1] │  layer, Caps Lock, Num Lock
└──────────────────────────────────────┘
```

- **Batteries:** the left half is on the left, the right half on the right, with the level inside. Green above 30%, amber above 20%, red at 20% or less. A red outline with `--` means that half is offline. While a half is charging it reads 100% (voltage-based estimate, hardware limit).
- **Which half is which:** ZMK numbers the halves by connection order. The screen learns the sides from the first key press after boot, so right after power-on they may be swapped for a moment.
- **Connection:** where your typing goes. USB icon white when the PC has the keyboard, grey if only powered. Bluetooth icon blue when connected, amber when not. The names are set in `corne_dongle.conf` (`CONFIG_CORNE_DONGLE_NAME_*`), because ZMK does not know the device's own name. About 8 letters fit.
- **Layer:** white = Typing, blue = on while you hold a key, whole bar purple = locked until you leave it (Gaming, MouseFn). The bar turns purple at the moment MouseFn locks.
- **A and 1:** Caps Lock and Num Lock. Outline = off, filled = on. The computer reports these. A Bluetooth device paired before this version may need to be paired again before it does.
- **Modes:** on the Setting layer, turn the knob or press R or U to change what the middle shows. The choice is remembered after a restart. The four dots show which one is on; over the character they disappear after 2 s.
  1. *Auto* (default): the character. Hold a layer key for about half a second and the key layout appears; let go and it goes away. A locked layer (Gaming, MouseFn) shows the character.
  2. *Character*: always the character.
  3. *Keys*: always the key layout of the active layer.
  4. *Connections*: see below.
- **Key layout:** read from the keymap, so it follows your changes. It shows what a tap does, not holds. A small dot means the key does the same as on the layer below, or nothing. `M` = mouse, `Sc` = scroll, `Fn` = changes layer, `?` = a behavior `keys.c` has no label for. The joystick and the knob are not shown.
- **Connections page:** *Active* = typing goes there, *Connected* = connected but not in use, *Waiting* = selected but not connected, *Pairing* = selected and ready to pair, *Saved* = paired before, *Empty* = free slot. *Running* is the time since the dongle started.
- **Pop-ups:** blue = information, amber = warning, red = problem or a dangerous key being held.
  - Switching device. *Not connected* means typing still goes to USB, if it is plugged in.
  - A half goes offline. Halves also sleep when unused, so this is normal after a long break.
  - A half reaches 20% battery (shown once until it is charged).
  - The reset, bootloader and clear keys show a bar that fills while you hold them. Let go early to cancel.
  - The dongle restarted (see below).
- **Typing character:** a key on the left half keeps the left hand down (right lifted), the right half the opposite, both halves both hands down, nothing pressed lifts both. Eyes close and a `z` appears after 30 s idle.
- **Time and weather** (beside the character, in Auto and Character modes): time, weekday and day on the left; weather, temperature and today's low-high on the right. They come from the PC, see below.
  - `--:--`: no time received since the dongle got power. It has no battery, so it forgets the time when unplugged.
  - Weather turns dark after 3 hours without an update and disappears after 6. The clock keeps running.
- **Restarted pop-up** (15 s after boot):
  - No pop-up: plugged in, a power dip, or the reset button.
  - `Crash or update` (amber): a crash, or just after flashing.
  - `CPU lockup` / `Watchdog` (red): hard crash.
  - Unverified: the bootloader might clear the reset record before the firmware reads it. If the dongle restarts by itself and no pop-up appears, use the logging build instead.

### Display wiring (ST7735, 128x160, SPI)

Pins as written in `corne_dongle.overlay` (nRF GPIO numbers, not the silkscreen labels on the nice!nano; match them to the board's pinout before rewiring):

| Display pin | nRF pin |
|---|---|
| SCK | P1.13 |
| SDA / MOSI | P1.11 |
| CS | P0.20 |
| DC (A0) | P0.17 |
| RESET | P0.22 |
| BLK (backlight) | P0.24 (driven directly, always on) |
| VCC / GND | 3.3 V / GND |

Panel settings that matter (all in the overlay, hard-won): height 128, x/y offset 0, `madctl` 0x70 with the BGR bit (0x08) clear and no `rgb-is-inverted` (with 0x78 red and blue were swapped), no `inversion-on` (the theme is set in software: `COLOR_*` in `dongle_screen.h`, dark by default; if you change `COLOR_BG`, also change `BG` in `scripts/make_cat_frames.py` and rerun it), power/gamma values from the Longan Nano. The Adafruit values gave a blank white screen.

To rotate the screen 180 degrees: press the `&rotate_screen` key (Setting layer, W or O position). It toggles, and is remembered after a restart. Implemented as LVGL software rotation in `src/dongle_screen/rotate.c`. Fallback if that misbehaves: change `madctl` in the overlay from `0x70` to `0xB0` and reflash.

### RGB on the halves

The halves' LEDs are controlled by `&rgb_ug` keys, which the dongle handles and forwards over Bluetooth. For that the dongle needs RGB underglow compiled in, so it carries a one-LED dummy strip on P1.15 (nothing connected; see the overlay) and `CONFIG_ZMK_RGB_UNDERGLOW_EXT_POWER=n` so it never switches the ext-power rail that feeds the display. Untested on hardware: if RGB keys still do nothing, check the build log for the underglow symbols first.

## 7. Going back to standalone (no dongle)

The halves can't switch at runtime; it takes a reflash:
1. Flash `settings_reset` on both halves.
2. Flash the firmware from the `pre-dongle` tag (left half is the central there).
3. Re-pair with the PC.

To return to the dongle, do the "re-pair everything" steps in section 5.

## 8. Changing the character

The picture is `cat/base.png`: 160x84, transparent background, the "both hands down" pose. `scripts/make_cat_frames.py` derives the other four poses from it:

| Frame | How it is made |
|---|---|
| both | `base.png` as is |
| left / right | one hand (left or right half of the picture) lifted 5 px |
| idle | both hands lifted |
| sleep | eyes closed (eye rows/columns set in the script) + a small `z` |

To change it: edit or replace `cat/base.png` (keep 160x84), then

```bash
python -m pip install pillow
python scripts/make_cat_frames.py --preview preview.png
```

Look at `preview.png`, then commit `cat/` and `src/dongle_screen/cat_frames.c` and push. Only the dongle needs flashing.

Limits: the firmware format allows 16 colours; the script folds the art down to 15 plus the screen background automatically (the rarest colour merges into its nearest neighbour). If you redraw the character, the hand rows (`HAND_TOP`, `SPLIT`) and eye position (`EYES`, `EYE_ROWS`) at the top of the script must match your art. To draw all five poses by hand instead, the script's `frames()` function is the only place to change.

## 9. Troubleshooting

| Symptom | Likely cause / fix |
|---|---|
| Both halves show `--` but the dongle is fine | Stale pairing. Do the full re-pair (section 5) |
| Screen goes white, halves drop at the same time | Was a work-queue stall; the display now has its own thread and bigger stacks. If it returns, flash the logging build and read the serial output |
| Dongle restarts by itself | Read the pop-up within 15 s. *Running* on the connections page shows when it last restarted. Try a USB 2.0 port or an extension cable (USB 3.0 interference was a suspect). Not yet root-caused |
| Screen blank white | Wrong panel settings (see section 6), or the display isn't powered/wired |
| Colours look wrong (red and blue swapped) | Byte-order/colour setting in `corne_dongle.conf` (`LV_COLOR_16_SWAP`); not seen so far |
| Repo keymap change doesn't show after flashing | Only possible if something is saved on the device. Flash `settings_reset` on the dongle, then the firmware |
| No Studio | Removed on purpose; edit the keymap in the repo |

**Debugging a disconnect:** flash `corne_dongle_logging.uf2`, open its USB serial port in a terminal at the moment of the problem. It is built at debug level because ZMK only prints the Bluetooth disconnect reason at that level. Go back to `corne_dongle.uf2` afterwards.

## 10. Open items

- Dongle self-restarts: cause unknown.
- Backlight dimming / idle-off: not done. BLK is driven straight from a GPIO; a transistor is advisable for dimming.
- SD card on the display board (to change pictures without flashing): idea only, nothing built. Needs 2 extra wires and is the riskiest part.
- Versions: ZMK v0.3.0, Zephyr 3.5. Board names use the old style (`nice_nano_v2`).
