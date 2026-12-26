# Contributing

Issues and pull requests are welcome. Recordings of a real Steiner or Crumar EVI with its settings written down are
worth the most: they settle what the manual leaves open.

## Where things are

- `firmware/src/evi/`: `evi.c` is the voice (portable C, no libm, no allocation). `evi_app.c` is the instrument on the
  FM-1: its settings, MIDI in, the voice, the effects.
- `firmware/src/wind/`: FM-1 Windsynth's wind control (`wind_ctl`) and effects (`wind_fx`), MPL-2.0.
- `firmware/src/app/`: the pages (`ui.c`), the saved project and presets (`project.c`), the factory presets
  (`factory.inc`, generated), preset codes (`share.inc`), the words for names (`words.inc`).
- `firmware/hal/`, `firmware/loader/`, `usb.c`, `ota.c`...: the platform, Felucca's. Register access stays in `hal/`.
- `host/`: the simulator (`windsynth_host.c`), which runs the whole app from a script, and the renderers.
- `web/emu/`: the browser version. `web/site/`: the project's page with the installer.
- Some file names and build outputs still say "windsynth": the project this one is forked from.

## Rules

- C99, float only. The device has no libm: the voice has its own maths, the rest uses `dsp/fastmath.h`.
- Saved settings must keep loading. Add parameters at the end, never renumber them, and raise `PROJ_FORMAT` and
  `BANK_FORMAT` when a stored value changes meaning. Add words only at the end of a list in `words.inc`.
- Factory presets: edit `tools/presets_audition.py`, run it, then `tools/presets_factory.py`. Moving one needs
  `factory_moved()` in `project.c` and a new `PROJ_FORMAT`.
- A setting whose real value nobody knows is marked UNKNOWN or INFERENCE in `evi.c`, not guessed silently.
- New files start with an `SPDX-License-Identifier`. See LICENSING.md for which.

## Before a pull request

`tests/run_tests.sh` has to pass. Parts that need Node, Chrome or the firmware package are skipped, with a note, when those
are missing. The GitHub workflow runs them all. Leave `VERSION` and `CHANGELOG.md` to the release.

By contributing you agree that your contribution is under the licence of the file it changes, and GPL-3.0-only for new
files unless they say otherwise.
