# Changelog

## v1.1 (15 December 2026)

- 16:9 on the Vita's whole screen, at 960×544. Matches show more of the pitch on both sides without stretching
  anything, and the game draws what it used to leave out at the edges. The score, radar, names and player markers keep
  their place and shape; the marker of the controlled player now follows them into the added sides. Menu title bars
  reach the screen's edges, the scrolling help text stays inside its frame, and full-screen pictures (Konami logo,
  title screen) stay undistorted. A `format_4_3.txt` file in `ux0:data/pes5/` brings back the original 4:3 picture.
- Faster game code on the Vita, which pays for the wider view: 16:9 matches run at 59.9 fps median, as 4:3 did
  (52.7 fps without these changes). Integer divisions in the translated code take a 32-bit shortcut when the numbers
  allow it (the Vita's processor has no division instruction), the Direct3D layer no longer passes on settings that
  are already in place, and two functions of the 3D engine (object visibility test, sprite coordinates) are
  hand-written. 4:3 benefits as well.
- Master League works: the formation screen opens, and the next match is played against the right opponent. Until
  now, both sides of the match were the same club and neither got the player's controller. The cause was a fault in
  the translation of the game's calendar code, present since v1.0, on the Vita and on PC. Five other jumps of the
  same shape are fixed with it.
- The Vita package: the game is called ProEvoSoccer5 (it was "PES 5 - portage"), its bubble shows the icon of
  `PES5.exe`, a screenshot of the title screen saved as `game/livearea_fond.png` becomes its LiveArea background, and
  it carries the release's version, 01.10 (it said 01.00). Reinstalling the `.vpk` brings these.
- Updating rebuilds the translated C once (about 15 minutes), because `tools/pe2xrecomp/patch_c.py` changed; on the
  Vita, the shaders are compiled again once, at the first launch.
- `construire.sh` finds `PES5.exe` by itself when it is not in `game/`: next to the repository's folder, in the
  game's install folder (from the registry) or in the usual install folders. The `game/` folder now exists in a fresh
  clone, with a `LISEZMOI.txt`.
- Python is also found through `py -3` (any version from 3.11) and in python.org's install folders, even when it is
  not in the PATH.
- A clear message when the folder's path contains a space, and when something fails; everything shown is also
  written to `work/pes5/construire.log`.

## v1.0 (1 December 2026)

First public version. No package is provided: build it from your own `PES5.exe` with `bash construire.sh`, see the
[README](README.md).

- The game runs from the language choice through the menus to complete matches, with music, commentary and sound
  effects, in its five languages (English, French, German, Italian, Spanish).
- Matches at about 60 fps most of the time (59.9 fps median over a full match), at the game's normal speed.
- The Vita's buttons and sticks; L2/R2 on the rear touch pad, L3/R3 in the bottom corners of the touch screen.
- Sleep in the middle of a match, and resume.
- `construire.sh`: environment, translation and package in one command.
- Known limits: the opening film is skipped, online play is disabled, and short pauses (0.1 to 1 s) happen at scene
  changes during matches.

## Development, before v1.0

The measurements behind each step are in [docs/portage-vita.md](docs/portage-vita.md) (in French).

- **1 December 2026**: `construire.sh`, a one-command build from a fresh clone. Sleep and resume, and the German,
  Italian and Spanish data, tried on the console. Native versions of the two texture conversions that cause the
  pauses at scene changes (about twice as fast as their translation). A log line for each frame longer than 50 ms,
  and a profiler column for them.
- **30 November 2026**: L2/R2 on the rear touch pad and L3/R3 in the bottom corners of the touch screen. The
  installation guide, checked by rebuilding from a fresh clone.
- **25 November 2026**: the x86 registers as local variables in the translated C. Matches reach 59.9 fps median.
- **24 November 2026**: drawing moved to a second core; sound (DirectSound mixer and DirectMusic synthesizer on the
  Vita's audio output); the game's frame pacing fixed so that matches keep their normal speed; the x87 stack in
  registers; a sampling profiler on the Vita.
- **23 November 2026**: vitaGL's shader cache; native D3DX matrix and quaternion functions; threads woken as soon as
  they are signalled. First complete match on the Vita, at 14 to 17 fps and in slow motion.
- **18 November 2026**: first picture on the Vita, Direct3D 8 on vitaGL; the Vita's controls; the 3D of the matches.
- **17 November 2026**: first start on a real Vita, up to Direct3D.
- **Before**: the translation of `PES5.exe` with xboxrecomp, and a PC runtime that plays the whole game from the
  translated code.
