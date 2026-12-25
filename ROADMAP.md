# Roadmap

## Native macOS fork

The ARM64 host supports effects, lifted Indeo playback and music from the
two-file POD Gold CUE. Eight synthetic tests, bounded native checks, the
game's Quit route and a relocated bundle with external content paths have
been verified. DirectDraw owns the virtual display clock, including headless
runs. See [the native guide](docs/MACOS_NATIVE.md) for evidence and limits.
Remaining native qualification includes full-game/movie timing, physical
controls and listening, general mouse/menu navigation, extended play, Finder
setup and a clean-machine run. The upstream host tasks below retain their
own scope; Linux and Libretro ports have not been started.

The [alternate renderer assessment](docs/ACCELERATED_RENDERERS.md) starts an
isolated Glide-build probe in this fork. It now renders the car menu and a bounded race scene through a native Metal
pipeline. Visual fidelity and full gameplay remain unqualified; Direct3D remains
comparative analysis. A POD-specific lifecycle service now orders renderer,
audio and graphics teardown: race WM_CLOSE and Quit Game / Yes complete through
the original ExitProcess(0), including effects/CD runs. These bounded checks
do not qualify extended gameplay or safe shared-library unload. This fork work is separate from the upstream renderer scope below.

The opt-in unified build (`POD_UNIFIED_RENDERER=ON`) selects original Software or
Glide drawing from the main menu; see [RENDER_UNIFICATION.md](docs/RENDER_UNIFICATION.md).
Remaining for it:

- Game controllers on macOS with real hardware: they have been tried with a simulated
  gamepad only. The game reads two axes, so pedals on axes of their own do nothing.
- The end of a split-screen race and of a whole championship. A single race finishes with
  both drawings, and a championship goes on to its second race. With 3Dfx, 14 of the 16
  circuits of the first menu page have been raced to the ranking; Plant 21 and Galleria ran
  for twelve minutes without reaching it, because the test driver kept hitting walls.
- Relift the separate Glide reference: six of its menu callbacks are still missing.
- Make scripted runs fail on an unresolved indirect call.

## Next

- **Score a race of your own in conformance.** It plays (v0.1.0, by hand-written `--key`
  runs); add the run and its milestones.
- **pcrecomp main regresses POD** (keys lost, 16 -> 14 milestones, from 11,863 to 12,345
  functions) somewhere in `a255839..ef3f0da`: bisect, fix, then unpin the toolkit.
- **CD music.** The host's `cdaudio` is silent. The music is track 2 of the user's
  `POD2_0.BIN` (raw 2352-byte audio sectors after the data track): play it through
  `waveOut` when the game asks MCI to play, and loop it as the CD did.
- **Windowed play checked on a real screen**, through offstage: focus, the real keyboard,
  the presenter's scaling, and the mouse cursor POD clips.
- **A clean-machine run of the installer** on a netlab test VM with a disc image (a fresh
  checkout on the dev machine passed, unattended, 2026-11-02).

## Later

- **Upstream the catalog seeds.** disasm32 can take a Watcom switch table in the code
  segment for a function; seeding code addresses used as immediates (`tools/catalog.py`)
  is general and belongs in pcrecomp.
- **Upstream the self-modified immediate scan** (`run_lift.py find_patch_sites`): lift32
  has the mechanism, every self-modifying title needs the same scan.
- Joysticks and wheels through DirectInput (POD reads them; nothing has been tried).
- Multiplayer: POD's split screen, then its network game.
- The other renderers on the disc (Direct3D, 3dfx) are separate executables; not planned.

## Out of scope

- Distributing anything of the game: the executable, its data, the lifted C.
- Changing the game itself, beyond what it needs to run on a current PC.
