<!-- Paths below are relative to the repository root. -->
# Porting guide (felucca-3ds-kit)

Run Felucca-based M-VAVE FM-1 firmwares (SLOOP and its forks) natively on the
Nintendo 3DS. The kit is the 3DS platform layer from the SLOOP 2.8.5 3DS port,
pulled out so a fork's **unmodified** `firmware/src` builds into a 3DS app.

```
kit/
  hal3ds/        3DS versions of the 20 FM-1 hal/fm1_*.h headers
  core/          fel_prelude.h  flags + section-attribute neutering
                 fel_lcd.inc    lcd.c  -> 240x240 framebuffer in the FM-1's SPI wire order
                 fel_usb.inc    usb.c  -> stub (no USB-device mode on 3DS)
                 fel_core.inc   flash image on SD (dirty sectors synced per frame), the render
                                lock, display/input/LED API, generic display-touch map, crash screen
                 fel_boot.inc   default boot file (SLOOP family): power-on, main-loop pass, render
                 fel_glue.inc   default glue (SLOOP family): panel tables, MASTER, battery,
                                save-on-quit, SLOOP's own display-touch map
  shell/         fel_shell.c + fel_api.h: the reference SLOOP 3DS frontend (Sloop3DS),
                 generalised -- the display stretched over the top screen (or 1:1), the
                 touch panel (8 knobs, 14 buttons with LEDs, HOLD, SWAP, 27 keys), the
                 3DS button map, controls.ini, NDSP at 44.1 kHz under the render lock  tools/         gen_unity.py (makes the unity file), makerom.exe
  rsf/app.rsf    CIA spec (with the DSP memory mapping NDSP needs)
  kit.mk         build rules shared by every port
launcher/            FM13DS: one HOME Menu app that lists, installs and starts ports
ports/sloop-2.8.5/   reference port: kit defaults only (Makefile + icon)
ports/hortator/      DEADACTIVE's drum machine: own boot, glue, USB stub, one patch
ports/tonitor/       nzimas's ambient instrument: keep-main mode, own boot, glue, USB stub
forks/sloop-2.8.5/   SLOOP 2.8.5 firmware/src + generated headers (GPL-3.0-only)
forks/hortator/      Hortator (git clone of DeadActive/hortator, GPL-3.0-only)
forks/tonitor/       Tonitor (git clone of nzimas/tonitor, GPL-3.0-only)
```

## Look and feel

Every port looks and works like the reference SLOOP 3DS port (`Sloop3DS`, `SLOOP.cia`): the same
top-screen display, bottom-screen panel, 3DS buttons, `controls.ini` (in the port's SD folder), SELECT
to swap the screens and SELECT + START to save and quit. Only the firmware behind it differs. In swapped
mode SLOOP maps touches onto its own screens; other forks use the generic map (title band = SELECT /
ALGORITHM, four columns = KNOB 1..4) until a port maps theirs.

Kit v1 (before 2026-11-29 evening) used an older, different SLOOP shell from `sloop-3ds-source.zip`:
its display was mapped upside-down, stored pixels in the wrong byte order (blitted text came out as
noise), sat 240 px wide between status text, and had a different keyboard. Ports built with it should
be rebuilt.

## How it works

Felucca firmwares are one compilation unit: `firmware/src/felucca.c` includes
every other `.c` in a fixed order. `kit/tools/gen_unity.py` reads the
**fork's own** `felucca.c` and writes `build/fel_unity.c` with three swaps:

| fork's include | becomes |
| --- | --- |
| `lcd.c` | `fel_lcd.inc` (RAM framebuffer the shell shows as a texture) |
| `usb.c` / `usb_app.c` / `usb_app8.c` | `fel_usb.inc` (stub that keeps the MIDI rings) |
| `main.c` | the fork's own `felucca_init()` cut out of its `main.c`, then `fel_core.inc` + the boot file + the glue |

It also mirrors `firmware/src` into `build/fw/` and rewrites relative
`"../hal/..."` includes to bare ones, so `kit/hal3ds` always wins. That's
SLOOP 3DS port patch P1, now applied to every fork without touching its tree.
It also finds the fork's boot-logo call (the call after `lcd_init()` in
`fm1_main`) and uses it as the splash.

So the fork's file list, flag defaults, flash/storage code and power-on state
all come from the fork. Only the hardware is swapped.

## Build (Windows, devkitPro)

From `C:\devkitPro\msys2\usr\bin\bash.exe -l` (or any shell with devkitARM on PATH):

```sh
export DEVKITPRO=/opt/devkitpro
export PATH=$DEVKITPRO/devkitARM/bin:$DEVKITPRO/tools/bin:$PATH
cd ports/sloop-2.8.5
make PYTHON=/c/path/to/python.exe
make cia PYTHON=...   # same PYTHON
```

Output: `sloop-3ds.3dsx` (Homebrew Launcher) and `sloop-3ds.cia` (install with FBI).

## Porting a fork

1. Get the fork's source somewhere, e.g. `forks/<name>/` (a git clone of the fork).
2. Make its generated headers (`build/gen/felucca_tables.h`, `felucca_font.h`, ...).
   Use the fork's own generators, the same ones its `build.sh` / `tools/build.py` runs:
   ```sh
   cd forks/<name>
   mkdir -p build/gen
   python3 tools/gen_tables.py      build/gen/felucca_tables.h
   python3 tools/gen_fm6_patches.py build/gen/felucca_fm6.h
   python3 tools/gen_font.py        build/gen/felucca_font.h     # needs Pillow
   python3 tools/gen_icons.py       build/gen/felucca_icons.h    # needs Pillow
   python3 tools/gen_samples.py     build/gen/felucca_samples.h
   python3 tools/gen_drumkits.py    build/gen/felucca_drumkits.h
   python3 tools/gen_logo.py        build/gen/sloop_logo.h       # name per fork
   ```
   If the fork added a generator, run that one too. The compiler names any header that's missing.
3. Copy `ports/sloop-2.8.5/` to `ports/<name>/` and edit the Makefile:
   - `TARGET`, `FW_ROOT ?= ../../forks/<name>`
   - `FEL_TITLE`, `APP_TITLE`, `APP_LONG_TITLE`, `APP_AUTHOR`
   - **`FEL_SD_DIR`**: a new folder per fork (e.g. `sdmc:/<name>`). A fork may
     change the flash layout, so it must not share another port's `flash.bin`.
   - **`APP_UNIQUE_ID`**: a new value per fork in the kit's port range
     **0xF5100-0xF51EF** (the launcher lists installed titles in that range), or it
     will install over another port. Taken: SLOOP `0xF5100`, Hortator `0xF5101`, Tonitor `0xF5102`, JIANT
     `0xF5103`, OberVave `0xF5104`, Melodee `0xF5105`, X0X `0xF5106`, GHOULBOX `0xF5107`, Skiff `0xF5108`,
     CoralFlower `0xF5109`, AMB-1 `0xF510A`, LOOM-8 `0xF510B`;
     the launcher is `0xF51FF`.
   - `APP_PRODUCT_CODE`, icons (48x48 and 24x24 PNG)
4. `make`, then `make cia`.

### When a fork doesn't build

| Symptom | Cause | Fix |
| --- | --- | --- |
| `gen_unity: felucca.c no longer includes ...` | the fork restructured its unity build | write `build/fel_unity.c` by hand, using a SLOOP one as the template |
| `gen_unity: main.c has no felucca_init` / `has no felucca.c` | the fork restructured its boot or unity file | `FEL_UNITY := <its unity file>`; if its main.c holds code other files need, `FEL_KEEP_MAIN := 1` and a port boot file that follows its `fm1_main` (see Tonitor) |
| errors in `fel_boot.inc` (`cpu1_boot`, `autosave_tick`, `sections_flush` ...) | the fork's `fm1_main` boots differently | copy `kit/core/fel_boot.inc` to the port as `port_boot.inc`, follow the fork's `fm1_main`, set `FEL_BOOT := port_boot.inc` and `PORT_CFLAGS += -I.` |
| a firmware file needs a 3DS-specific change (e.g. a knob decoder that reads raw matrix scans) | the fork depends on hardware timing | add it to `port_patches.txt` and set `PORT_PATCHES := port_patches.txt`. Patches apply to the mirror in `build/fw`, never to the fork, and each must match exactly once or the build stops |
| errors in `fel_glue.inc` (`song`, `panel.btn`, `ui.layer` ...) | the fork changed the data model or screens | write a `port_glue.inc` (8 small functions: see Hortator / Tonitor), set `FEL_GLUE := port_glue.inc` and `PORT_CFLAGS += -I.`. For the swapped-display touch map, call `fel_generic_zone` unless you map the fork's own screens |
| errors about MIDI-in state (`midi_in_ms`, `midi_in_source` ...) | the fork's USB driver keeps extra MIDI state | a `port_usb.inc` that includes `fel_usb.inc` and adds it; `FEL_USB := port_usb.inc`. The 3DS has no MIDI in, so the rings stay empty |
| the shell's keys never light | the fork composes its LEDs outside `fm1_led[]` (Hortator's `led_dim` layers) | define `fel_led(id)` in the port glue and add `-DFEL_PORT_LEDS` to `PORT_CFLAGS` (see Hortator). Forks that use `fm1_led_key` or write `fm1_led[]` need nothing |
| `undefined reference to fm1_xxx` | the fork uses a HAL call the kit lacks | add a no-op or 3DS version to `kit/hal3ds/fm1_xxx.h` (benefits every port) |
| `kit: FM-1 XIP address literal survived` | a firmware file reached FM-1 memory addresses, **or** a DSP constant happens to look like one | run `objdump -d`: if the literal is loaded and dereferenced, find the include that bypasses `hal3ds`; if it only feeds `mul`/`umull`/`add`, list it in `XIP_ALLOW` with a comment saying where you checked (see Hortator) |
| boots, then no sound | NDSP needs `sdmc:/3ds/dspfirm.cdc` | dump it with DSP1 |
| works in Azahar, data abort on hardware | usually an unmapped FM-1 address | read `boot.log` in the port's SD folder; check the XIP guard |

### What the kit assumes about a fork

- It's Felucca-lineage: `felucca.c` unity build, header-only `hal/fm1_*.h`,
  `core.h` with `song`/`trk[]`/`panel`.
- It still builds single-core (`FELUCCA_CPU1=0`), which upstream keeps for the host twin.
- It renders at 44.1 kHz in `CTL` blocks through `audio_block()`.
- Its UI draws only through `lcd_fill`/`lcd_blit` on a 240x240 RGB565 panel.

SLOOP 3 (`isod89/sloop3-fm1`) is a from-scratch rewrite and does not meet
these.
Its 3DS port is a separate app.

## Ports

| Port | Fork | Title ID | SD folder | Needed |
| --- | --- | --- | --- | --- |
| SLOOP 2.8.5 | isod89/sloop-fm1 | 0xF5100 | `sdmc:/3ds/sloop` (shared with the reference SLOOP port) | nothing: kit defaults |
| Tonitor | nzimas/tonitor | 0xF5102 | `sdmc:/3ds/tonitor` | `FEL_UNITY := tonitor.c`, `FEL_KEEP_MAIN := 1` (its main.c holds session/flash glue), `port_boot.inc` (its fm1_main without hardware, one core), `port_glue.inc` (6 layers, PANEL_BTN/PANEL_ENC; no step grid, BPM or mute/solo: free clocks), `port_usb.inc` (USB-audio state). No patches: its knobs and LEDs already use the HAL calls |
| GHOULBOX | jasonpersinger/ghoulbox-fm1-dungeon-synth @ 3b61f24 | 0xF5107 | `sdmc:/3ds/ghoulbox` | Felucca 1.2: `port_boot.inc` (its fm1_main without hardware; autosave_boot / autosave_poll), `port_glue.inc` (generic touch map; SELECT + START also writes the session autosave), `port_usb.inc` (Hortator's MIDI-in state), `FEL_PORT_FAULT` (crash screen in its own font) |
| Skiff | illuminus5/skiff @ 392c1df | 0xF5108 | `sdmc:/3ds/skiff` | GHOULBOX's three files, the save through `proj_pack2(PROJ_SKF)`; `port_usb.inc` also keeps its MIDI OUT queue and MIDI menu settings (`mo`, `MSET`, accepted and dropped); `fm1_flash_map.h` (its flash layout, the fork's own); `XIP_ALLOW` (one reciprocal in `graph_duck`) |
| CoralFlower | FicusFicusov/CoralFlower @ 46790b9 | 0xF5109 | `sdmc:/3ds/coralflower` | `FEL_UNITY := coralflower.c`, `FEL_KEEP_MAIN := 1` (its splash, crash screen, master.c live in main.c), `port_boot.inc` (Tonitor-style), `port_glue.inc` (SELECT + START runs its backup's flushes); needs the kit's recursive mirror (`flora/`) |
| AMB-1 | charlesvestal/fm1-amb @ 9157f76 (fm1-base 97bb325) | 0xF510A | `sdmc:/3ds/amb` | not the kit: fm1-base's host simulator (`base/host/plat_host.c`, `-DPLAT_WEB` as its browser emulator) behind X0X's `x0_core.h`, with X0X's 3DS frontend; defines from `build.py app --host` |
| LOOM-8 | charlesvestal/fm1-loom @ b110434 (fm1-base 0a31f39) | 0xF510B | `sdmc:/3ds/loom` | as AMB-1, eleven units of its own (`u_*.c`), a 128 KB save image (26 objects) |
| Hortator | DeadActive/hortator @ 44c9ad4 | 0xF5101 | `sdmc:/3ds/hortator` | `port_boot.inc` (no second core / autosave, `draw_boot_title`), `port_glue.inc` (8 drum tracks, LED matrix), `port_usb.inc` (extra MIDI-in state), `port_patches.txt` (knobs: `enc_take` reads the kit's steps instead of raw matrix scans), `XIP_ALLOW` (two DSP constants) |

Tonitor's: `python tools/gen_tables.py build/gen/tonitor_tables.h`, `gen_font.py ... tonitor_font.h` (needs Pillow),
`gen_voice.py tools/voice_words.txt build/gen/voice_dict.h` (run from `forks/tonitor`). Tonitor renders on
one core here: the kit's `fm1_multicore.h` keeps its CPU1 audio worker offline, which is Tonitor's own
"1 CORE" fallback (less room for voices than a healthy FM-1, on an 804 MHz ARM11).

Hortator's generated headers come from its own scripts:
`python tools/gen_font.py build/gen/felucca_font.h`, `gen_tables.py ... felucca_tables.h`,
`gen_samples.py ... felucca_samples.h`, then `gen_seek.py build/gen/felucca_samples.h build/gen/felucca_seek.h`
(run from `forks/hortator`, as its `tools/build.py` does).

## Verified

- SLOOP 2.8.5 builds through the kit (`ports/sloop-2.8.5`). Compared with the
  original SLOOP 3DS port: the same firmware symbols, and code size within 280
  bytes (the differences are compiler-numbered switch tables and libctru
  version). It hasn't been run on hardware through the kit yet.
- Hortator builds through the kit with its four port files; its panel button and knob order match the
  shell's, and it renders at FS 44100 in CTL 32 blocks like SLOOP. It hasn't been run on hardware.
- Tonitor builds through the kit in keep-main mode (FS 44100, CTL 32, no implicit declarations; its
  forced FELUCCA_OTA / FELUCCA_UAC code compiles but is never called). It hasn't been run on hardware.
- The CIA spec maps the DSP's memory (`IORegisterMapping 1ff00000-1ff7ffff`), which NDSP needs.
- GHOULBOX, Skiff, CoralFlower, AMB-1 and LOOM-8 (2026-11-30) build and boot in Azahar: each reaches its main
  screen and keeps running (GHOULBOX's, AMB-1's and LOOM-8's screens checked by eye; LOOM-8 at full speed). None
  has been run on hardware.
- Kit additions for them (2026-11-30), all additive: Felucca 1.2+ / 2.x / ChoralRoot input fields and LED levels
  (`fm1_in.note_t0 / enc_dfr / enc_dir / btn_t0 / virt / vtap / vbtn / vkey / enc_rest`, `fm1_in_stat`, breath /
  mid / faint / dim2 LEDs shown as dim, the LED animations as no-ops), `lcd_power` / `lcd_wake_now`,
  `hal3ds/fm1_clk.h`, `fm1_flash_supported`, and `gen_unity.py` mirroring subfolders. The older forks use none of
  these names (checked); their own generated headers aren't in this repo (their forks were committed without
  `assets/`), so they weren't rebuilt here.

## The FM13DS launcher

`launcher/` builds `fm13ds.cia`: one HOME Menu icon for all your ports (it was called FELUCCA; the
title ID is the same, so it replaces that one).

- It lists installed ports (SD titles in the 0xF5100-0xF51EF range) with their icons and names.
- It also lists every `.cia` in **`sdmc:/3ds/fm13ds/`** (and the old `sdmc:/3ds/felucca/`). Pressing A on one that isn't installed
  installs it from the SD card, then starts it. Y reinstalls from the SD copy, so you can
  update a port by dropping a new CIA there.
- Starting a port uses `aptSetChainloader`: the launcher exits and the 3DS starts the port.
- It needs `am:net` to install CIAs (added to its RSF automatically). Unsigned CIAs install
  the same way FBI installs them, which needs Luma3DS signature patches (FBI already relies on them).
- `.3dsx` ports aren't listed: libctru has no supported way for a 3dsx to chainload another 3dsx.
  Use `make cia` for ports.

```sh
cd launcher && make cia
```

## Licences

GPL-3.0-only, the same as SLOOP/Felucca. `forks/sloop-2.8.5` keeps its
`LICENSE`, `LICENSING.md` and `LICENSES/` (FM6 core Apache-2.0, physical
models MIT). The shell, HAL and core are derived from the SLOOP 3DS port.
`kit/tools/makerom.exe` is Project_CTR (MIT). A release of any port must ship
its fork's source and keep these notices.
