# FM13DS

**M-VAVE FM-1 custom firmwares, running natively on the Nintendo 3DS / New 2DS XL.**

The firmwares' own sources are compiled for the 3DS. Only the FM-1's hardware is swapped out: its
240 × 240 screen becomes the top screen, its keys, buttons and knobs become a touch panel plus the 3DS
buttons, its flash becomes a file on the SD card, and its audio interrupt becomes a thread feeding the
3DS's DSP. Every screen you see is drawn by the firmware's own UI code.

[Support on Ko-fi](https://ko-fi.com/aveycole) · [Buy Me a Coffee](https://buymeacoffee.com/aveycole)

## What's here

| App | What it is | Firmware |
| --- | --- | --- |
| **FM13DS** (`launcher/`) | One HOME Menu icon for all the ports: lists them, installs port CIAs from `sd:/3ds/fm13ds/`, starts them | — |
| **SLOOP** (`ports/sloop-2.8.5`) | Groovebox: 3 synth tracks + drums, 12 engines incl. 6-op FM, 64-step sequencer, song mode, 27 punch-in FX | [SLOOP 2.8.5](https://github.com/isod89/sloop-fm1) by isod89 |
| **Hortator** (`ports/hortator`) | Drum machine: 8 tracks, Grids, ACID bass voice, resonators, live effects | [Hortator](https://github.com/DeadActive/hortator) by DEADACTIVE |
| **Tonitor** (`ports/tonitor`) | Electroacoustic / ambient instrument: 6 layers, 8 engines, loopers, generative paths | [Tonitor](https://github.com/nzimas/tonitor) by nzimas |
| **OberVave** (`ports/obervave`) | 8-voice analog-style polysynth: two oscillators with sync and cross-mod, 12 / 24 dB and SEM-style filters, four tracks with their own sounds and arps, a mixer with chorus, delay, plate reverb and drive, a step sequencer, 99 programs | [OberVave 3.5.5](https://github.com/zvenson/obervave) by zvenson |
| **Melodee** (`ports/melodee`) | Multi-engine synth and sequencer: four synth parts (Prophet, CZ, FM6 and more) and a drum part, 64-section songs, chords, arps, effects | [Melodee 1.6.1](https://github.com/keremimo/melodee) by Kerem Kilic (Ellic Studio) |
| **X0X** (`ports/x0x`) | Groovebox: 909 and 808 drum machines, two 303-style basses with the TB-3PO generator, a breakbeat part, song mode | [X0X 1.3.1](https://github.com/charlesvestal/fm1-x0x) by Charles Vestal |
| **JIANT** (`ports/jiant`) | Groovebox: 6 tracks, 12 synthesized engines (6-op FM with DX7 banks, a VOICE that sings words, physical-model animals and strings, DRUM-X), 64-step sequencer with piano roll, song generator | [JIANT FM](https://github.com/juanjiant-bit/JIANT) v0.9.18 by Juan Jiant |

SLOOP, Hortator and Tonitor are built on [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita
(Hügelton Instruments) and share one 3DS layer, `kit/`. JIANT comes from Felucca too, but brings its own
portable core (its `ports/core`, the one behind its browser emulator and plugins), so its port runs that
core with a small 3DS frontend of its own (`ports/jiant/source`). OberVave is built on Dinghy, another FM-1
platform: its port runs the firmware on its own host build's fake FM-1 (`tests/host.c`, the one behind its
browser simulator), with the same 3DS frontend (`ports/obervave/source`). All of them look and play the same way;
only the firmware behind the screen differs.

## Install

1. Install **`fm13ds.cia`** with FBI.
2. Copy the port CIAs (`sloop-3ds.cia`, `hortator-3ds.cia`, `tonitor-3ds.cia`, `jiant-3ds.cia`,
   `obervave-3ds.cia`, `melodee-3ds.cia`, `x0x-3ds.cia`) to **`sd:/3ds/fm13ds/`**.
3. Open **FM13DS**, pick a port and press **A**: it installs from the SD card the first time, then
   starts. **Y** reinstalls from the SD copy, which is how you update a port.

Or install any CIA with FBI directly.

### Install with a QR code

In FBI, choose **Remote Install → Scan QR Code** and point the camera at a code: FBI downloads the CIA
from the latest release and installs it (the 3DS needs Wi-Fi).

| | | | |
| :---: | :---: | :---: | :---: |
| ![FM13DS launcher](docs/qr/fm13ds.png) | ![SLOOP](docs/qr/sloop.png) | ![Hortator](docs/qr/hortator.png) | ![Tonitor](docs/qr/tonitor.png) |
| ![JIANT](docs/qr/jiant.png) | ![OberVave](docs/qr/obervave.png) | ![Melodee](docs/qr/melodee.png) | ![X0X](docs/qr/x0x.png) |

**Coming from FELUCCA:** the launcher was called FELUCCA before. `fm13ds.cia` has the same title ID, so
installing it replaces the FELUCCA icon. It still reads CIAs left in the old `sd:/3ds/felucca/` folder.

Sound needs the DSP firmware dump at `sd:/3ds/dspfirm.cdc`: run **DSP1** once if you don't have it.
Installing unsigned CIAs needs Luma3DS (as FBI does).

Each port keeps its projects, settings and presets in its own folder, exactly as the FM-1 keeps them in
flash: `sd:/3ds/sloop/flash.bin`, `sd:/3ds/hortator/flash.bin`, `sd:/3ds/tonitor/flash.bin`,
`sd:/3ds/jiant/flash.bin`, `sd:/3ds/obervave/store.bin`, `sd:/3ds/x0x/flash.bin`. Deleting the file is a factory reset. Melodee
doesn't save yet: its port runs on Melodee's browser-emulator build, which has no flash. Quit with **SELECT + START** held for a
second (it saves first).

## Playing

**Top screen:** the FM-1's display, stretched to fill it (`DISPLAY = FIT` in `controls.ini` shows it 1:1).

**Bottom screen, the panel:**
- **Knobs:** SELECT, ALGORITHM, PRESETS, KNOB 1–4, MASTER. Drag up or right to turn clockwise. The last
  knob you touched is the *focused* knob (the Circle Pad turns it).
- **Buttons:** FX, SEL, ENV, LFO, EDIT, GLO, HOME, SAVE, ARP, SEQ, PLAY, REC, OCT−, OCT+, with the
  firmware's LEDs (JIANT labels SEL as SCL, as its firmware does).
- **HOLD:** a function button you tap stays held until you tap it again (the firmwares' layers are
  "hold a button + play keys").
- **SWAP:** swaps the screens (as SELECT).
- **Keys:** the 27 keys, F3–G5. Slide along them to play legato.

| 3DS | FM-1 |
| --- | --- |
| A / B / X / Y | PLAY / REC / HOME / SAVE |
| L / R / ZL / ZR | SEQ / FX / EDIT / GLO (held while you hold them) |
| START | ARP |
| D-Pad ← / → | OCT− / OCT+ |
| D-Pad ↑ / ↓ | SELECT knob |
| Circle Pad ← → | the focused knob |
| C-Stick ← → / ↑ ↓ | ALGORITHM / PRESETS |
| SELECT | swap screens |

All of it can be changed in `controls.ini` in the port's SD folder (written on the first run, with comments).

With the screens swapped, the display is a touch screen: in SLOOP, touch what it shows (parameter
columns, tiles, track rows, drum steps) to work the control it belongs to. In JIANT, a held layer's key
map is a keyboard you can touch (hold a layer with L / R / ZL / ZR / START, or latch one with HOLD);
elsewhere the header turns SELECT / ALGORITHM, the footer SELECT and the four columns KNOB 1–4. In
Hortator and Tonitor the title band turns SELECT / ALGORITHM and the four columns are KNOB 1–4.

## Building

Needs [devkitPro](https://devkitpro.org/) with `3ds-dev` (libctru, citro2d), and Python 3 for the kit's
generator.

```sh
# Windows: C:\devkitPro\msys2\usr\bin\bash.exe -l
PYTHON=/c/path/to/python.exe ./build-all.sh      # everything -> out/
make -C ports/hortator && make -C ports/hortator cia   # one port
```

`forks/` holds each firmware's sources (unchanged). `kit/tools/makerom.exe` packs the CIAs.

JIANT (`make -C ports/jiant && make -C ports/jiant cia`) builds without Python: its generated headers
(fonts, icons, tables, lyrics) are committed in `forks/jiant/gen`. They came from JIANT's own
`tools/build.py generate()`; the one change in its tools is a fallback in `tools/aa_raster.py` for
Pillow without Raqm (no OpenType features, so no kerning pairs in the UI fonts).

**Porting another Felucca-based firmware:** see [docs/PORTING.md](docs/PORTING.md). In short: put its
source in `forks/<name>`, copy a port folder, give it its own SD folder and a title ID in
`0xF5100`–`0xF51EF` (the range FM13DS lists), and `make cia`. Forks that boot or store things
differently get a small boot / glue file, as Hortator and Tonitor have.

FM-1 firmware packages (`.fwsc`) can't run on a 3DS directly: they're machine code for the FM-1's own
chip. Ports are rebuilt from source.

## Credits and licences

GPL-3.0-only (see `LICENSE`), as the firmwares are; each fork in `forks/` keeps its own `LICENSE`,
`LICENSING.md` and third-party notices (Mutable Instruments, msfa/Dexed, DaisySP, Versilian CC0
samples). SLOOP is by isod89, Hortator by DEADACTIVE, Tonitor by nzimas, all based on Felucca by Leo
Kuroshita (Hügelton Instruments). JIANT FM is by Juan Ignacio Antonucci (Juan Jiant), also based on
Felucca; its portable core follows charlesvestal's X0X browser build, and its UI fonts are under the SIL
OFL (`forks/jiant/LICENSES`). OberVave is by zvenson, built on Dinghy (its credits in
`forks/obervave/LICENSING.md`). Melodee is by Kerem Kilic (Ellic Studio), with portions of Felucca by Leo
Kuroshita (`forks/melodee/LICENSING.md`, `LICENSES`). X0X is by Charles Vestal, a fork of Felucca
(`forks/x0x/LICENSING.md`). The 3DS layer is derived from the SLOOP 3DS port. `makerom` is from Project_CTR (MIT). Not affiliated with M-VAVE or Nintendo.

## Support

<p align="center">
  <img src="docs/cheddar-yawn.jpg" width="280" alt="Gray and white cat yawning among dry oak leaves"><br>
  <em>Cheddar Butt</em>
</p>

If these are fun for you, you can keep Cheddar Butt in treats:

[**Support on Ko-fi**](https://ko-fi.com/aveycole) · [**Buy Me a Coffee**](https://buymeacoffee.com/aveycole)
