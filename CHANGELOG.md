# Changelog

## v1.2 (26 December 2026)

- Pro Evolution Soccer 3 (PC, 2003) and Pro Evolution Soccer 4 (PC, 2004), as second and third games: the same tools
  and runtime build either game, chosen with `JEU=pes3` or `JEU=pes4` (`JEU=pes5` is the default). Both are
  experimental: each was made and tried with a single exe, in French, and `construire.sh` still builds PES 5 only. See
  `docs/pes3.md` and `docs/pes4.md` (in French).
  - PES 3 runs in 16:9 on PC and on the Vita, at 57 fps (median) in a match, at its normal speed. When the display
    falls behind, it skips frames in every quality setting, instead of slowing the whole match down.
  - PES 4 runs in 16:9 on PC (full matches, training, league, cup and Master League, with saves) and on the Vita, at
    57 to 58 fps (median) in a match. It keeps its normal speed most of the time; it still freezes for up to half a
    second when a stoppage is skipped, while the game moves every player to their place.
- The buttons can be changed on the Vita, in all three games: the key settings screen only takes a mouse. The D-pad
  now moves its pointer from line to line and ✕ clicks; the touch screen works too. "Standard" goes back to the Vita's
  own layout. Swapping two actions was confirmed on the console in PES 4, and on PC in the three games.
- The key settings screen shows the names of keys and buttons instead of question marks, in all three games.
- In 16:9 menus, 2D elements that a game parks just outside the 4:3 picture to hide them are no longer drawn on the
  sides. This applies to all three games.
- PES 4 and PES 5 only offer the languages whose files are in `dat/`. A missing language file no longer makes PES 4
  wait forever at startup.
- Less work for the Vita's graphics chip, in all three games. PES 5 matches keep the speed they had in v1.1 (59.5 fps
  median in a full match); PES 3 went from 46 to 57 fps.
  - Pixel shaders compute in 16-bit precision, and fall back to 32-bit if the console's compiler refuses them.
  - They are also shorter: color and alpha are computed together, values are only clamped when they can leave 0–1, and
    the fog's color is added per vertex. The picture is the same, within one step out of 255 on a few pixels. PES 3's
    pitch layers no longer use the alpha test, which only rejected invisible pixels there.
- Faster texture uploads on the Vita: the small blurred copy kept for the sides of 16:9 still pictures no longer costs
  several divisions per pixel.
- PC version: fixed a rare crash inside the graphics driver when a 3D model was drawn right after 2D elements, whose
  smaller vertex arrays were still enabled. A crash now writes its call stack to the log.
- Updating rebuilds the translated C once (about 15 minutes), because the translation tools changed; on the Vita, the
  shaders are compiled again once, at the first launch, with pauses of a few seconds. The package carries the
  release's version, 01.20.
- For PES 3: DirectMusic styles, motifs and segments, with complete DLS instruments, which it uses for its menu, match
  and crowd sounds.
- For testing: an empty `mesure_gpu.txt` in the data folder adds the graphics chip's time per frame to the Vita's log,
  comparing several settings within the same match. On PC, `PES5_BILAN=frame,frame` lists what fills the screen in
  these frames, `PES5_COMPARE=n` draws one frame in 50 both with and without setting n, and logs the difference, and
  `PES5_VITE=n` speeds up the game clock to reach a match sooner (`PES5_VITE=n@frame` goes back to normal speed at
  that frame).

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
