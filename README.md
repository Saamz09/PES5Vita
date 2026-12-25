# PES 5 for the PS Vita

**English** | [Français](README.fr.md)

A native PS Vita port of **Pro Evolution Soccer 5** (PC, 2005, version 1.0.0.1), made by static recompilation. The
PC game's x86 code is translated into C by [xboxrecomp](https://github.com/sp00nznet/xboxrecomp), with an adapter for
Windows executables, and compiled for the Vita's ARM processor. Direct3D 8 runs on top of the Vita's GPU (vitaGL),
and Windows, DirectSound, DirectMusic and DirectInput are rewritten for the handheld. It is not an emulator.

**This repository contains no game files and no ready-made package.** The Vita package holds the game's own code,
translated and compiled, so it is never distributed: everyone builds it on their own PC, from **their own copy** of
PES 5 for PC, with a single command (see [Building the package](#building-the-package)).

This is an unofficial fan project. It is not affiliated with or endorsed by Konami.

<p align="center">
  <img src="docs/captures/titre.jpg" width="49%" alt="Title screen">
  <img src="docs/captures/menu.jpg" width="49%" alt="Main menu">
  <img src="docs/captures/equipes.jpg" width="49%" alt="Team settings before a match">
  <img src="docs/captures/match.jpg" width="49%" alt="A match on a snowy pitch">
</p>
<p align="center"><sub>Taken on a PS Vita, with the game in French.</sub></p>

## What works

- The game from the language choice and the menus to complete matches, with its options file saved on the memory
  card. The modes are the PC game's own code; friendly matches are the ones tried so far.
- Music, commentary and sound effects.
- The five languages of the PC release: English, French, German, Italian and Spanish (each one needs its own data
  files, see [Game files](#game-files)).
- The Vita's buttons and sticks. The rear touch pad gives the L2 and R2 buttons, and the bottom corners of the
  touch screen give L3 and R3.
- Putting the Vita to sleep in the middle of a match, and picking it up again.
- The Vita's full 16:9 screen, at its own resolution (960×544). Matches show more of the pitch on both sides, with
  nothing stretched; the score, radar and names keep their place and shape. Full-screen pictures (Konami logo, title
  screen) stay undistorted in the middle, with their edges carried on to the sides. A `format_4_3.txt` file brings
  back the original 4:3 picture.

Matches run at about 60 fps most of the time (59.9 fps median over a full match), at the game's normal speed. In the
busiest moments the display goes lower, and the game skips frames to keep the match at its normal pace. Short pauses,
from 0.1 to 1 second, happen at scene changes during matches, while the game converts its textures.

## What does not work

- The opening film is skipped.
- Online play is disabled.
- The short pauses at scene changes, described above.

## Pro Evolution Soccer 3 (experimental)

The same tools and runtime also build **Pro Evolution Soccer 3** (PC, 2003), which shares its engine with PES 5. On
the Vita, in 16:9 and in French, complete matches run at the game's normal speed, at 57 fps (median); at some scene
changes, the picture stops for about 0.4 s. `construire.sh` does not build it yet: the commands, and what was tried,
are in [docs/pes3.md](docs/pes3.md) (in French).

It was made and tried with a single `PES3.exe`. Another edition or patch of the game will probably not work as is.

## Pro Evolution Soccer 4 (experimental)

**Pro Evolution Soccer 4** (PC, 2004) is the third game built by the same tools and runtime. On the Vita, in 16:9 and
in French, complete matches run at the game's normal speed, at 58 fps (median). When a foul or a throw-in is skipped
quickly, the picture freezes for 0.3 to 0.5 s, while the game moves every player to their place. As with PES 3,
`construire.sh` does not build it yet: see [docs/pes4.md](docs/pes4.md) (in French).

It was made and tried with a single `PES4.exe`, so the same warning applies.

## Requirements

**The game**
- Pro Evolution Soccer 5 for PC, **version 1.0.0.1**, installed from your own copy.
- Its `PES5.exe`, **without kitserver**: SHA-256 `12d992482e8938d181cc5007de950fa2c9f748124fbde105ff70a396b6fe2d62`
  (10,174,464 bytes). The translation only knows this version. An exe changed by kitserver differs by a few bytes:
  use kitserver's "Remove", or the original exe.
- The data archives from the `dat` folder of the installation.

**The console**
- A PS Vita running HENkaku / Ensō, with VitaShell.
- About 1.5 GB free on `ux0:` for English and French, plus a few hundred MB for each other language.
- Sony's `libshacccg.suprx` module, extracted from your own console with
  [ShaRKF00D](https://github.com/OsirizX/ShaRKF00D), in `ur0:data/libshacccg.suprx`. vitaGL needs it to compile
  shaders. It is not provided here.

**The PC**
- Windows, 64-bit.
- [Git for Windows](https://gitforwindows.org/), whose **Git Bash** terminal runs the build.
- [Python](https://www.python.org/) 3.11 or newer (3.13 recommended).
- About 6 GB free, and about 1 GB of downloads the first time.

## Building the package

1. Get this repository, with `git clone https://github.com/Saamz09/PES5Vita` or as a ZIP archive, into a folder
   whose path has no spaces.
2. Copy your `PES5.exe` into the `game/` folder of the repository (next to `LISEZMOI.txt`). If it is not there, the
   script looks for it next to the repository's folder and in the game's install folder. Optional: a screenshot of the title screen taken
   on the Vita (PS + Start), saved as `game/livearea_fond.png`, becomes the background of the game's LiveArea.
3. Open Git Bash in the repository's folder and run:

```bash
bash construire.sh
```

The script checks the exe, and installs everything it needs inside the repository's folder only: a Python
environment, the VitaSDK, vitaGL with its shader cache, and the translator. Then it translates the game and builds
`work/pes5/vita/pes5.vpk`. The first run takes about 45 minutes. The script can be run again safely, since finished
steps are skipped. `bash construire.sh --refaire` forces a new translation and a full build.

The step-by-step guide, to build by hand or to understand an error, is [docs/installation.md](docs/installation.md)
(in French).

## Installing on the Vita

1. Copy `pes5.vpk` to the console with VitaShell (USB or FTP), and install it from VitaShell.
2. Create `ux0:data/pes5/` and copy into it:
   - `PES5.exe`, the same exe as in `game/` (the game reads its data from it);
   - the `dat/` folder from the PC installation, with at least the files below.
3. Check that `ur0:data/libshacccg.suprx` is there.
4. Start **ProEvoSoccer5** from the LiveArea.

### Game files

| Files from `dat/` | Purpose |
|---|---|
| `0_sound.afs`, `0_text.afs` | shared by all languages |
| `e_sound.afs`, `e_text.afs` | English |
| `f_sound.afs`, `f_text.afs` | French |
| `g_*`, `i_*`, `s_*` | German, Italian, Spanish (optional) |
| `opmov` | opening film: never played on the Vita, but copy it anyway (the game has not been tried without it) |

The first start asks for the language, then the player's name, and creates the options file. The first screens
compile their shaders, so the game freezes for a few seconds; later starts read them back from
`ux0:data/shader_cache/PESV00005/`.

Saves and options go to `ux0:data/pes5/sauvegarde/`; the game touches nothing else. Each session's log is written to
`ux0:data/pes5/journal.txt`.

## Controls

| PS2 / PC pad | Vita |
|---|---|
| ✕ ○ □ △ | ✕ ○ □ △ |
| L1 / R1 | L / R |
| Start / Select | Start / Select |
| D-pad, sticks | D-pad, sticks |
| L2 / R2 | rear touch pad, left half / right half |
| L3 / R3 | bottom corners of the touch screen, left / right |

To change the buttons: Options, "Configuration des touches" in French, then ✕ on the controller. Pick the line to change
with the D-pad, press ✕, then the new button. Finish with ✕ on "OK"; "Standard" goes back to the original buttons. The
lines can also be touched on the screen. "OK" leads to the actions screen: press ✕ on one action (shoot, short
pass…), then ✕ on another to swap them.

To quit: the quit option of the main menu ("FERMER" in French), then "Yes".

## Optional settings files

A file with one of these names in `ux0:data/pes5/`, even empty, changes the following:

| File | Effect |
|---|---|
| `tactile_arriere_off.txt` | turns the rear touch pad (L2/R2) off, if it triggers while holding the console |
| `son_coupe.txt` | mutes the sound |
| `journal_immediat.txt` | writes each log line at once (to find a crash; slower) |
| `rendu_direct.txt` | draws in the game's thread instead of a second core (for comparison; slower) |
| `format_4_3.txt` | the original 4:3 picture, with black bars, instead of 16:9 |

More diagnostic files are listed in [docs/installation.md](docs/installation.md).

## Troubleshooting

- **Black screen at start**: the log says that `libshacccg.suprx` was not found. The module must be in `ur0:data/`.
- **Stop with "appel indirect vers 0x… : aucune fonction traduite"**: the game reached code the disassembly had not
  seen. The address is written to `ux0:data/pes5/seeds_observed.txt`. Add it to `tools/pe2xrecomp/seeds_observed.txt`,
  then run `bash construire.sh --refaire`.
- The **log** (`ux0:data/pes5/journal.txt`) describes the start, then gives the game's speed and memory use every
  5 seconds.

## How it works

1. **Disassembly** of `PES5.exe` by xboxrecomp, from its entry points and the ones observed while playing.
2. **Translation into C**, split into 51 batches, then three passes on the C: the frame pacing and a loop counter
   (`patch_c.py`), the x87 stack in registers (`x87_regs.py`), and the x86 registers as local variables
   (`regs_locaux.py`).
3. **The runtime**, written by hand: memory, threads, files, Direct3D 8 on vitaGL with drawing on a second core,
   DirectSound and a DirectMusic synthesizer, DirectInput, and a few game functions rewritten natively (matrices,
   texture conversions), each compared with its translation.
4. **The package**, built with the VitaSDK.

The same translated code also runs on PC, which helps to check the translation. The details are in French:
- [docs/portage-vita.md](docs/portage-vita.md): the Vita port, step by step, with its measurements;
- [docs/adaptation-xboxrecomp.md](docs/adaptation-xboxrecomp.md): adapting xboxrecomp to a Windows exe;
- [docs/runtime-pc.md](docs/runtime-pc.md): the PC runtime;
- [docs/pes3.md](docs/pes3.md): PES 3, the second game;
- [docs/pes4.md](docs/pes4.md): PES 4, the third game;
- [docs/environnement.md](docs/environnement.md): the development environment.

What changed in each version: [CHANGELOG.md](CHANGELOG.md).

## Credits and licence

- [xboxrecomp](https://github.com/sp00nznet/xboxrecomp) by sp00nz (MIT licence), the translator this port is built
  on. It is downloaded, not included.
- The [VitaSDK](https://vitasdk.org/), and Rinnegatamante's [vitaGL](https://github.com/Rinnegatamante/vitaGL),
  vitaShaRK and libmathneon.
- [capstone](https://www.capstone-engine.org/) and [pefile](https://github.com/erocarrera/pefile) for reading the exe,
  [Zig](https://ziglang.org/) for the PC build.
- `tools/bin/make.exe` is GNU make 4.4.1, built by MSYS2, under the GPL version 3 or later. Its sources are listed in
  [docs/environnement.md](docs/environnement.md#logiciels-tiers).

The code of this repository is under the [MIT licence](LICENSE). It covers neither the game nor anything made from
it: Pro Evolution Soccer 3, 4 and 5 are © Konami, and their files, their code and the Vita packages built from them are
not part of this project.
