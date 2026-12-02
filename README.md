# Game Java — M7L JAVA (v1.7)

**A Java ME (J2ME / MIDP) game player written from scratch in C for PlayStation 2 / 3 / 4.**

> Developed by **Mishal Al-Wahaibi — M7L team**
> Instagram: **m7l.misoz** · Telegram / Twitter: **m7lmisoz**

---

## 📸 Screenshots

### Game list
![Game list](docs/screenshots/01_game_list.png)

### Settings (Arabic)
Aspect ratios (16:9 and others) + sharp integer zoom + every setting in one place.
![Settings – Arabic](docs/screenshots/02_settings_ar.png)

### Settings (English)
![Settings – English](docs/screenshots/03_settings_en.png)

### Controls / button mapping
![Controls](docs/screenshots/04_controls.png)

---

## ✨ Features (v1.7)

- Full Java VM in C: class loader, bytecode interpreter, garbage collector, MIDP/CLDC runtime and Nokia UI.
- Runs `.jar` / `.jad` / `.zip` games.
- **Sharp integer zoom** (pixel-perfect) that works with **every aspect ratio**.
- **Aspect ratios**: Original · 4:3 · 16:9 · 16:10 · Fill.
- Image filters: Scale2x/3x/4x · Eagle · 2xSaI · Super 2xSaI · Super Eagle · xBR · CRT · LCD.
- **Global settings** — any change applies to all games and is auto-saved when you leave a game.
- Load games from **USB** and from an **external hard disk** (folder `gamejava` only).
- Automatic removal of duplicate games.
- Native-resolution detection for some titles (fixes Bounce).
- Save states + resume.
- Button remapping + ready-made control presets.
- Arabic / English UI · 12 themes · navigation sounds · About screen.
- The same C code builds **PS2 / PS3 / PS4**.

---

## 🎮 Controls

Default mapping (can be changed from the menu):

| Pad button | Phone key |
|---|---|
| Cross (✕) | Fire / OK |
| Circle (○) | Soft 2 / Back |
| Square (□) | 5 |
| Triangle (△) | ٭ |
| D-pad ↑ ↓ ← → | Arrows |
| L1 · R1 · L2 · R2 | 1 · 3 · 7 · 9 |
| OPTIONS (PS4) / SELECT+START (PS3) | open the menu |

Ready-made presets in the menu: **Standard**, **Jump on ✕**, **Action**, **Racing**, **Numbers**.
On PS4 the menu is opened by tapping the touchpad; on PS3 by SELECT + START.

> **⚠️ Controls can differ from one game to another.** Each J2ME game decided
> its own keys, so the default map does not fit every title. If a game does not
> respond the way you expect, open the menu → **Controls** and switch the
> **preset**, or use **button mapping** to assign the exact keys that game uses.

---

## ⚠️ Game compatibility — please read

Not every J2ME game will run perfectly. To get the best results:

- **Touch-screen games do NOT work.** Games made for touch phones (Nokia 5800,
  5230, N97, X6 …) are not supported. Choose **non-touch (keypad) games**.
- **Prefer games made for the 240×320 screen size.** These fit the player best.
  A good way to find them is to search the web for **`game java 240`** (or
  `j2me 240x320`) and pick keypad versions.
- Heavy or 3D-style games may run slowly, show a black screen, or not start.
- If a game looks small or sits in a corner, try the **Aspect ratio** and
  **Sharp zoom** options in the menu.

---

## ⚙️ Settings menu

All settings are **global** (shared by every game) and are saved automatically when you leave a game:

- **Screen:** rotate screen · aspect ratio (Original / 4:3 / 16:9 / 16:10 / Fill) · sharp integer zoom
- **Picture:** filter · super resolution (xBR) · smoothing
- **Controls:** button preset · button mapping · d-pad arrows/numbers · rotate buttons with the screen
- **Performance:** FPS counter · speed · frame skip
- **Interface:** language · theme · navigation sound · game volume

---

## 📁 Adding games

1. **Inside the package:** put games in the `games/` folder before building — they are copied to `/data/gamejava` on first start.
2. **USB:** create a `gamejava` folder on the stick and put the games in it.
3. **External HDD (PS4):** folder `gamejava` only, on `/mnt/ext0` … `/mnt/ext3`.

**Covers:** place an image with the same name as the game as `.png` or `.jpg`
next to the game file (e.g. `Shadow Blade.jar` → `Shadow Blade.png`).

> This repository ships **5 original M7L games** as samples in `games/`
> (Shadow Blade · Star Hunter · Iron Fist · Desert Commando · Tank Battalion).
> Commercial games are **not** included for copyright reasons — add your own copies.

---

## 🔨 Build

### PS4 (OpenOrbis)
```bash
cd ps4build
make GAMES=/path/to/your/games M7L_BUILD=1.7
# output: Game_Java_PS4.pkg (GoldHEN / fake PKG)
```

### PS3 (PSL1GHT)
```bash
cd ps3build
make
```

### PC host test
`ps4hosttest/` contains stand-ins for the PS4 system calls so the PS4 code can run on a PC with SDL2.

More detail in [`BUILD.md`](BUILD.md).

---

## 🗂️ Project layout

| Folder / file | What is in it |
|---|---|
| `src/vm.c` `interp.c` `natives.c` | the engine: classes, interpreter, native methods |
| `src/midp.c` `audio.c` | drawing, keys, record stores · sound (WAV + MIDI synth) |
| `src/platform.c` | console layer (PS2/PS3/PS4): video, pad, files, aspect & zoom |
| `src/browser.c` | game list, covers, USB / HDD, duplicate removal |
| `src/gamemenu.c` `gamecfg.h` | in-game menu and global settings |
| `src/ui.c` `ui.h` `ui_strings.h` | UI toolkit: drawing, Arabic shaping, themes, strings, sounds |
| `src/filters.c` | image filters |
| `src/savestate.c` | save the whole VM state |
| `rt/` | Java sources (java.lang, java.util, javax.microedition, com.nokia) |
| `ps4build/` `ps3build/` | package builds |
| `games/` | put your games here |
| `docs/` | documentation and screenshots |

---

## 🚧 Project status & handover

The original developer (**Mishal Al-Wahaibi — M7L team**) is **stepping away from
this project and will no longer continue its development.**

This source is released **open for the community.** I hope other developers will
pick it up, improve it, and take it further — adding game compatibility, new
features and fixes.

**Please keep crediting the original source and author: Mishal Al-Wahaibi (M7L team).**

---

## 📜 Credits & License

- Code and engine: **Mishal Al-Wahaibi — M7L team** © 2026.
- Includes open components: SDL2 PSL1GHT driver (zlib license) and `stb_image` (public domain).
- Game names and trademarks belong to their owners; no commercial games are included in this repository.

**Mishal Al-Wahaibi · M7L team · Instagram m7l.misoz · Telegram / Twitter m7lmisoz**
