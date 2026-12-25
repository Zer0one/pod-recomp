# Changelog

All notable changes to this project. Format: [Keep a Changelog](https://keepachangelog.com/en/1.1.0/);
versions follow [SemVer](https://semver.org/).

## [Unreleased]

### Added
- macOS, opt-in (`POD_UNIFIED_RENDERER=ON`): a RENDER control in the main menu selects the
  original Software or the original 3Dfx drawing, over one shared game and its 2D. The
  choice is saved. Limited to 640x480 (docs/RENDER_UNIFICATION.md).
- macOS: gamepads, wheels and joysticks. The first two connected are the game's Joy 1 and
  Joy 2; they work in the menus and in races, and let the second player of a split screen
  drive (docs/MACOS_NATIVE.md).

### Changed
- macOS: the intro videos play at start-up, like the original. Esc, Space or Enter skips
  one; `--no-videos` turns them off, and so does a game folder without
  `INSTALL/IR41_32.DLL`.

### Fixed
- macOS: after the last race of a championship the game asked for its CD for ever. It checks
  that the CD has no free space and cannot be written, which is now so.
- Software drawing: tyre smoke was solid white stripes. The game writes the opacity step
  into its own code as a 16-bit value, and the lift kept the placeholder. Run
  `run_lift.py` again to pick it up.
- macOS, 3Dfx drawing: the sky and the horizon are those of the original 3Dfx game; they
  were missing or taken from the Software one.
- macOS, 3Dfx drawing: in a split screen, the sky of the second player blacked out the view
  of the first.
- macOS, 3Dfx drawing: a second race in the same session kept the textures of the first
  circuit, or never finished loading.
- macOS, 3Dfx drawing: the glossy floors of Sewer and Plant 21 were not drawn, leaving
  black holes. They now also reflect the cars.
- macOS, 3Dfx drawing: the rear-view mirror had no sky or glossy floors, and distant track
  was missing from it.
  It also has the size, position and black frame of the original 3Dfx game, and shows skid
  marks and smoke.
- macOS, 3Dfx drawing: the "wrong way" sign was opaque and hidden by nearby walls. It is now
  half transparent and always in front, as in the original 3Dfx game.
- macOS, 3Dfx drawing: closing the program while a circuit loads no longer aborts it.
- Seven menu callbacks named only by a table in the data were missing from the lift, so
  Options kept its placeholder texts and the control and car settings menus did not
  respond. `tools/catalog.py` now seeds every code address held in relocated data. Run
  `tools/catalog.py` and `run_lift.py` again to pick it up.
- macOS: settings survive a restart. The runtime appended a new section to `Ubi.ini` on
  every write while the game reads the first one; keys are now updated in place.
- macOS, 3Dfx drawing: turning on the rear-view mirror (type RETRO in a race) left the 3D
  scene black and closed the game. The mirror is now drawn.
- macOS, 3Dfx drawing: tyre smoke, skid marks and car shadows were opaque black shapes.
  They now use the blending, order and height of the original 3Dfx game.
- macOS: the MUSIC and SOUND FX volumes in Options did nothing, because the host offered
  no mixer. They now work and set the game's own volume, not the system's.
- macOS: a quick click or trackpad tap could be missed by the menus, which read the mouse
  at intervals. A press now lasts at least 50 ms.
- macOS: opening NETWORK stopped the game on a missing Winsock function.

## [0.1.0] - 2026-11-02

The first release: POD Gold (Ubi Soft, 1997), `PODMMX.EXE`, recompiled to C on pcrecomp's
native32 host. Boot, the videos, the menus, a race of your own and the attract races.

### Added
- An installer: `launcher/launcher.json` and `.github/workflows/installer.yml` build
  recomp-launcher for POD (Windows). Point it at the CD, a copy of its files, or the folder
  with `POD2_0.BIN` or an ISO; it fetches this repo and pcrecomp and runs `Setup.cmd`.
- `Setup.cmd -Yes -Game <path>` runs unattended: no questions, no "Press Enter" under
  `RECOMP_LAUNCHER`, a folder holding the image is found, and the Visual Studio 2022 Build
  Tools are installed when missing (they were a stop before).
- Checked: One Player, Single Race, Beltane, a car and the race itself, headless with
  scripted keys (`docs/screenshots/your-race.png`).

### Changed
- The toolkit is pinned to the pcrecomp commit this release was tested on (`a255839`), in
  the installer and in `Setup.cmd`'s clone. pcrecomp's main since then (through `ef3f0da`)
  lifts 480 more functions and loses the scripted keys (14/16 conformance); until that is
  found, POD stays on the tested one.

### Fixed
- Skipping a video by key, and Esc on the main menu, no longer freeze the menu. POD reads
  the keyboard as buffered DirectInput events and does not check the result: headless the
  read fails, and POD applied 20 entries of stack garbage to its key table, among them a
  key held down for good, so the menu waited forever for all keys to be released. A failed
  read now returns no events, and scripted keys arrive as events (docs/movies.md).

### Added
- The videos play: the intro, the logo, the credits and the ending are Indeo 4.1, which
  Windows no longer decodes, so the codec on the disc (`INSTALL\IR41_32.DLL`, R4.11.15.91,
  the MMX build) is lifted with the game and installed with Video for Windows for this
  process. `tools/verify_indeo.py`: byte-identical to the original codec on all six videos,
  13,722 frames. The method is Twisted Metal's recomp's (docs/movies.md).
- `--decode-test`, `--codec-native` and `--no-codec`; `POD_INDEO_TRACE` and `POD_MCI_TRACE`.
- Stills and videos drawn with DrawDib reach the recording and the window.
- `tools/addr2name.py` and a linker map (`pod.map`) to name a host address in a report.
- The 3D world draws: the attract-mode race on Downtown renders the track, the cars and
  the HUD, and the game returns to its menu afterwards (docs/bringup.md, "The relift").
- `Setup.cmd` (`tools/setup.ps1`): one double-click from a downloaded folder to a
  shortcut, from the CD, `POD2_0.BIN` or an ISO.
- A headless mode that never touches a screen: `--headless`, `--record out.mp4`,
  `--frames`, `--shot`, and scripted keys with `--key NAME@MS[+HOLD]`.
- `tools/conformance.py` and `conformance.json`: sixteen milestones from three headless
  runs (20 s of the intro; 18 s of keys, skipping the intro and driving the menu to a track
  select; 120 s of attract mode) plus lift health, failing on any drop. The attract events
  (menu, race, menu, second race) are found in order in the recording, not at fixed times,
  since their timing moves by seconds between builds. 16/16.
- `--original`: the shipping machine code under the same host, for comparison.
- `tools/catalog.py`: the function catalog from pcrecomp's disasm32, seeded with the code
  addresses the program uses as immediates.
- `docs/architecture.md`; `docs/bringup.md` (was `docs/PHASE3.md`) with the relift's log.
- A netlab recipe (`pod-recomp`), so builds and QA run on the farm.

### Changed
- Relifted on the current pcrecomp: disasm32 instead of IDA, `generate.py` + `lift32`
  instead of a private lift loop, and the `native32` runtime instead of hand-written
  import bridges, synthesized COM objects and a forked `recomp_types.h`. The host's
  DirectDraw, presenter and oracle come from Streets of SimCity's recomp.
- The toolkit is a sibling checkout (`..\pcrecomp`, or a worktree in `work\pcrecomp`),
  not a submodule. Needs pcrecomp#128.
- The extracted disc lives in `game\` (was `game_files\`); `tools/extract_disc.py` also
  reads plain ISOs and refuses names that would land outside the target folder.
- `LICENSE` is plain MIT; the scope note is in the README's License section.

### Fixed
- A game controller plugged into the machine drove headless runs: POD polls WINMM's
  joystick 0, and it walked the menus into a car select by itself. Headless, there is no
  joystick now.
- The game quit at start on any CPU newer than about 2004: CPUID answers as a Pentium MMX.
- Its intro thread and window procedure ran the original machine code instead of the
  lift (pcrecomp#128).
- A CD audio device that cannot open no longer stops the game at an error dialog.
- A video Windows cannot decode (Indeo 4.1: the intro and credits) no longer crashes the
  attract loop; it is refused at `AVIFileOpenA` and skipped.

### Removed
- The IDA path: `tools/ida_*.py`, the `seed_*` closure scripts, and the committed IDA
  catalog, names and analysis JSON (`config/`, `analysis/`). Facts derived from the
  binary are generated into the gitignored `work/` now (REPO_RULES section 3).
- `run_pipeline.py`, `gen_imports.py` and the old runtime in `src/runtime/`.
- `docs/PIPELINE.md`, replaced by `docs/architecture.md`.

## Before this changelog (August–September 2026)

The first bring-up, on an IDA catalog and its own runtime: the menu drew, took input and
started a race, and the race ran (laps, gears, standings) with the world not drawn. Its
log is the second half of docs/bringup.md.
