# One guest, selectable drawing: investigation

**Scope clarification:** this document records the optional MMX-to-Metal raster
experiment. It does not implement selection between the original software and
original Glide renderer. Feature expansion of this experiment is suspended;
the active unification route is [RENDER_UNIFICATION.md](RENDER_UNIFICATION.md).

The intended integration point is POD's internal rendering work before pixel
rasterization. Loading two complete translated game images or choosing between
executables is not the intended renderer selector. The existing separate Glide
build remains a reference for the original 3dfx path; the unified route below
uses the MMX game and its original edge setup.

## Scope: MMX acceleration versus original Glide

The implemented optional route starts from **PODMMX.EXE**, retaining its game
logic and original geometry/edge preparation, with software or native Metal
rasterization. It does not graft MMX drawing into PODX3DFX.EXE. The existing
PODX3DFX/Glide-to-Metal target remains separate and unchanged. Selecting between
the two original renderer variants inside one game is still pending.

The MMX Metal route is an additional accuracy/portability experiment, not a
necessary rewrite of the existing Glide implementation. Its accuracy claim is
bounded to matching POD's software raster rules, not the 3dfx visual result.

## Verified MMX image boundaries

Native sampling of a software race reached these paths in PODMMX.EXE:

- `00498328` walks descending depth buckets into `004980E0`.
- `0049847C` walks ascending depth buckets into `00498388`.
- `00498388` consumes a polygon record: pointer at +0, linked-list next at +4,
  a mode-dependent color/texture word at +8, drawing flags at +12 and vertex
  count byte at +14. Its vertex records have a 32-byte stride.
- For supported flag families it passes vertices/count/flags/mode to `00481FAC`
  or `00483414`. `00481FAC` constructs software edges/spans from the vertices.
- `004980E0` also dispatches prepared span data into `00481F58`/`00481E5C`.
  Those inputs must not be interpreted as the polygon vertices above. A common
  GPU boundary needs their earlier producer as well.

An observational build captured real polygon records at `00498388`: triangles
and quadrilaterals with integer screen coordinates and flags including 0x14,
0x24 and 0x64. The eight raw words per vertex are deliberately not assigned a
complete interpretation for every draw mode yet. For covered commands,
record +8 is a packed color (0x14), palette color index (0x24), or texture ID
(0x64), rather than a texture pointer. Texture ID resolves through the table
at `[0x660008] + 12 + id*4`. Shaded indexed textures read the original 16-bit
paired-pixel palette at 0x674DEC. This establishes the tested drawing inputs,
not full renderer coverage or 3dfx visual fidelity.

## Optional observation

Configure the existing MMX native build with `-DPOD_RENDER_PROBE=ON`, then pass
`--render-probe /absolute/path/polygons.jsonl`. The option defaults OFF and is
rejected for other guest images. A forced include on the current generated
translation unit observes function entry without modifying generated files or
suppressing original drawing. Guest flags, register entry and optional tracing
remain in place. This translation-unit mapping is tied to the current lift and
must be updated if it is regenerated with different partitioning.

The host owns the output file; the observer knows no window, CLI or OS API.
Output is bounded to 16 records per sampled second over 60 seconds, retaining
raw game words under ignored local evidence paths. It is diagnostic work,
not a public frontend or graphics API.

## Remaining work toward full renderer selection

1. Complete queue coverage and account for 2D overlays, clears, palette
   changes and presentation order. The prepared-span producer is now linked
   to the ascending polygon pass described below.
2. Extend the decoded opaque texture/shading path to other drawing flags,
   transparency and specialized effects, with reference observations.
3. Preserve the original software path and audit guest-visible side effects
   as each mode is added. The existing small rendering service converts native
   commands at the boundary; Metal stays outside guest ABI and game policy.
4. Validate accelerated drawing against software/reference scenes before
   exposing the renderer choice in the original game menu. Keep selection and
   lifecycle independent of Metal so another standalone backend or frontend
   can reuse the same game service.

The observational probe alone does not replace drawing. The first partial
MMX raster route below is a separate optional build feature; Linux and
Libretro remain preparation only.

## First MMX-to-Metal raster route

`-DPOD_MMX_METAL=ON` adds an experimental backend to the **same MMX game
executable** on macOS. Software remains the runtime default:

- `--renderer software`: original drawing.
- `--renderer metal-verify`: Metal draws into a private framebuffer copy,
  the original dispatcher draws normally, and all framebuffer bytes are
  compared after each eligible command. A mismatch, GPU failure or no verified
  commands makes the standalone return nonzero at normal shutdown.
- `--renderer metal`: eligible commands execute on Metal instead of the
  original software dispatcher. Unsupported commands and rejected bounds use
  original software drawing. This is a partial accelerated renderer.

POD's fixed-point geometry/edge setup remains shared and original. The selected
backend rasterizes the prepared spans. This avoids inventing floating-point
coverage rules or replacing the game image. It is not the original 3dfx
renderer: the existing separate Glide target is still useful as a reference.

The current covered commands are exact flags 0x14 (constant 16-bit color or
zero-color checker), 0x24 with an ordinary 8-bit palette color, and 0x64/0x65 opaque/keyed
indexed textures. Keyed texels with palette index zero preserve the destination. Texture sampling preserves both affine and table-weighted
perspective interpolation, signed fixed-point stepping, source axis order,
initial alignment, paired pixel writes and scalar tails. Nonpositive-width
texture rows are skipped just as in the original. Other flags, specialized effects and rejected bounds still use software.
This remains a partial accelerated renderer, not an all-Metal claim.
The clipping bound is used conservatively as an exclusive buffer extent;
commands reaching the last clipping row stay on the original path.

`render_mmx.c` owns the verified guest ABI and POD policy. The hook targets
only the known `00498328` caller of `004980E0`. At that call site EAX is dead
and flags are replaced by the caller's explicit next test; the dispatcher
preserves its other live integer registers. The caller has no live MMX values
across this call. The native replacement does not reproduce the callee's
private scratch RAM or final MMX register contents. Successful native drawing
consumes the single synthetic guest return address. No generated file or
toolkit source is edited. Selection currently occurs at startup via CLI;
live switching in the game menu is not implemented.

`raster_backend.h` accepts only native packed pixels and copied spans, palette,
texture and projection-weight values. It owns no guest address, SDL object, application window, clock or
presentation. `raster_metal.m` is the OS-specific implementation. Completion is
synchronous and transactional: GPU failure leaves caller pixels untouched, so
the original command can run. Current per-command allocation/upload/readback
prioritizes comparison and fallback correctness; no speed improvement is
claimed. The guest adapter remains process-global and is not a Libretro core.

The reference for the raster algorithm is the translated PODMMX software code,
especially 004D6A40 for opaque and 004D71B0 for keyed indexed textures. Moto Racer is an architectural
comparison for game-renderer/backend separation, not the source of POD's draw
formulas. The existing Glide/Metal integration supplies Metal lifecycle/resource
experience, not a substitute visual oracle for the original 3dfx game.

Bounded software-oracle race checks exercised 19,774 eligible commands in the
final texture verification: 15,126 textured commands, including 1,747 with
perspective rows, with zero framebuffer byte differences and normal original
ExitProcess(0). An actual replacement run then drew 17,245 commands on Metal,
including 13,240 textured commands and 1,580 with perspective rows, and closed
normally. The captured framebuffer shows the race with no obvious corruption
in that frame. Verification copies preserve the original buffer's alignment.
The ten-test suite passes on real Metal. The direct guest-oracle test executes
7,680 synthetic commands without loading a game image or assets: 3,840 in
comparison mode and 3,840 in actual replacement mode, including 1,920 keyed
commands in each mode and 896 perspective commands in each mode. It checks
pointer/span alignments, widths around scalar/vector and perspective cutoffs,
positive/negative lighting gradients, exact framebuffer bytes including guards,
and live integer register/guest stack preservation. Every replacement must
increment the native-draw count; software fallback is rejected as a test pass.
These inputs exercise varying perspective lighting beyond the race samples.
Backend-only tests additionally cover wrapping arithmetic, nonlinear weights,
paired palettes, scalar tails and failed-draw nonmutation. The bounded race
above did not encounter keyed commands, so scene-level keyed visual coverage
is still pending. Local evidence is under
`work/render-interface-investigation/` (ignored). These checks do not certify
all scenes, extended gameplay, speed improvements or original 3dfx fidelity.

The original game menu selector is still pending. It should expose the final
backend choice once texture/effect coverage is sufficient; no startup launcher
or second game executable has been added for selection.
