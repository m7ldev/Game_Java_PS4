# Game Java (M7L JAVA) - source

Java ME (J2ME) game player written from scratch in C: class loader, bytecode
interpreter, garbage collector, MIDP/CLDC runtime and a game list.
Developed by Mishal Al-Wahaibi - M7L team (Instagram m7l.misoz, Telegram / Twitter m7lmisoz).

This tree is the source of **Game Java 1.7** (PS3 + PS4): in-game menu (gamemenu.c), picture filters (filters.c), save states (savestate.c), menu toolkit with Arabic text, themes and sounds (ui.c)
(Game Java for PS4, games copied to `/data/gamejava` on first start).
The same C code also builds the PS3 and PS2 versions.

## Folders

| Folder | What is in it |
|---|---|
| `src/vm.c` `vm.h` | class files, objects, threads, garbage collector |
| `src/interp.c` | bytecode interpreter |
| `src/natives.c` | native methods of the runtime classes |
| `src/midp.c` | screen drawing (Graphics, Image, fonts), keys, record stores |
| `src/audio.c` | sound: WAV (PCM / IMA ADPCM) and a MIDI synthesizer |
| `src/platform.c` | console layer: PS2, PS3 and PS4 (video, pad, files, exit) |
| `src/browser.c` | the game list (PS3 / PS4), covers, About, Settings, bundled games |
| `src/ui.c` `ui.h` `ui_strings.h` | menu toolkit: canvas drawing, Arabic shaping, 12 themes, EN/AR strings, 12 navigation sounds |
| `src/gamemenu.c` `gamecfg.h` | the in-game menu (PS4 touch pad, PS3 SELECT+START) and per-game settings |
| `src/filters.c` | Scale2x/3x/4x, Eagle, 2xSaI, Super 2xSaI, Super Eagle, xBR, CRT, LCD, rotation |
| `src/savestate.c` | save states: the whole VM to one file, continued on the next start |
| `src/rt_jar.h` | the runtime classes (made from `rt/` by `make rt`) |
| `src/jfont.h` | built-in phone font (`tools/gen_font.py`) |
| `rt/` | Java sources of java.lang, java.util, javax.microedition, com.nokia |
| `ps3/` | menu fonts, credits, logos and icons used by the game list |
| `ps4/` | PS4 icon0.png / pic1.png and the games folder readme |
| `ps4build/` | PS4 package build (OpenOrbis) |
| `ps3build/` | PS3 package build (PSL1GHT) |
| `ps3/sdl2/` | SDL2 PSL1GHT video driver (1 MB RSX command buffer) and render driver (bilinear scaling) (zlib license, see COPYING.txt) |
| `games/` | put games here: they go into the PS3 / PS4 package when you build |
| `ps4hosttest/` | stand-ins for the PS4 system calls, to run the PS4 code on a PC |
| `tools/` | scripts that remake the generated files (fonts, icons, credits) |
| `docs/` | the Arabic readmes shipped with the PS3 and PS4 packages |

## Build the PS4 package

Needs the OpenOrbis PS4 toolchain (v0.5.x), clang/ld.lld 18 and, for PkgTool,
OpenSSL 1.1 libraries.

```sh
export OO_PS4_TOOLCHAIN=/path/to/PS4Toolchain
export DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1
export LD_LIBRARY_PATH=/path/to/openssl-1.1/lib
cd ps4build
make                         # -> Game_Java_PS4.pkg, with the games in ../games (if any)
make GAMES=/path/to/games    # -> games from another folder (.jar .jad .zip + .png/.jpg covers)
make PIC1=1                  # also show ps4/pic1.png while the app starts
make M7L_BUILD=1104-1200     # build name shown in the menu and the log
```

`libz_ps4.a` (zlib for the PS4) is included; `make libz ZLIB=/path/to/zlib-1.3.1` rebuilds it.

Notes for the PS4 code (all in `src/platform.c`, `#ifdef M7L_PS4`):
* `sceSystemServiceHideSplashScreen()` is called after the video starts, otherwise
  the system start-up picture stays over the app.
* The app leaves with `sceSystemServiceLoadExec("exit")`; returning from `main()`
  gives error CE-34878-0.
* Games: `/data/gamejava` (made on first start) and `/mnt/usbN/{java,gamejava,...}`.
  Games inside the package (`/app0/games`) are copied there once.
* Log: `/data/gamejava/m7l_debug.txt`; more lines when `m7l_debug.on` exists there.

## Runtime classes

`src/rt_jar.h` is already made. After changing anything in `rt/`:

```sh
make rt        # javac (source/target 8) -> build/rt.jar -> src/rt_jar.h
```

## Run the PS4 code on a PC (test)

```sh
gcc -O1 -g -DM7L_PS4 -DGJ_DIR=\"$PWD/test/gamejava\" -DM7L_BUILD=\"host\" \
    -Ips4hosttest -Isrc -Ips3 -I/path/to/SDL2/include src/*.c ps4hosttest/stubs.c \
    -o gamejava_host -lSDL2 -lz -lm -lpthread
PS4_SCRIPT="......x....S" ./gamejava_host     # pad script, see ps4hosttest/stubs.c
```

## PS3 and PS2

* PS3: needs the ps3dev toolchain (PSL1GHT + portlibs with SDL2).
  ```sh
  export PS3DEV=/usr/local/ps3dev PSL1GHT=$PS3DEV
  cd ps3build && make pkg       # -> M7L_JAVA_PS3.pkg, with the games in ../games (if any)
  ```
  `ps3/sdl2/src/video/psl1ght/SDL_PSL1GHTvideo_m7l.c` is linked before libSDL2.a and
  replaces its video driver (1 MB RSX command buffer; the stock 64 KB one froze the PS3).
* PS2: the top `Makefile` (`make` with ps2sdk/gsKit/SDL2 ports) makes
  `build/M7LJAVA.ELF`; it uses the SDL renderer file from the M7L GAME PS2 source.

## Generated files

| File | Remade by |
|---|---|
| `ps3/uifont.h` | `python3 tools/make_ui_fonts.py` |
| `ps3/credits.png`, `ps3/credits_png.h` | `python3 tools/make_credits.py` |
| `ps3/ICON0.PNG`, `ps3/PIC1.PNG`, `ps3/app_icon.h` | `python3 tools/make_ps3_icons.py` |
| `ps3/team_logo.h` | `python3 tools/make_team_logo.py` |
| `ps4/icon0.png`, `ps4/pic1.png` | `python3 tools/make_ps4_icons.py` |
| `src/jfont.h` | `python3 tools/gen_font.py` |

The tools need Python 3 with Pillow (+ numpy, and raqm for the Arabic credits)
and the DejaVu fonts.
