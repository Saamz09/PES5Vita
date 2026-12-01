# Changelog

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
