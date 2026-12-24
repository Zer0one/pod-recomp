# Unifying the original software and Glide paths

## Contract and current status

The development implementation uses one standalone, one MMX game simulation and common MMX
2D, choosing between the original CPU software renderer and the original Glide
renderer through the existing Glide-to-Metal service. No second complete game
image is executed. Preserve Windows and keep frontend/OS ownership out of the
scene adapters. Linux and Libretro remain future targets, not verified ports.

With `POD_UNIFIED_RENDERER=ON`, the main menu now has **RENDER** and an adjacent
**SOFTWARE / 3DFX** field. Both controls reuse original MMX bitmap frames and
glyphs. **DIRECT3D** is prepared as a 56-pixel label within the 72-pixel field
interior, but has no selectable backend. The host saves menu changes in
`renderer.cfg` under its state directory; Software is the initial default.
`--render-style software|3dfx` is a development override, not a separate launcher.

**Bounded standalone Software and original Glide/Metal runs now work in the same
binary.** Integration remains opt-in, with the limits below; this is not a
full-game visual certification. The optional MMX-to-Metal integer raster
experiment stays OFF and suspended. Separate original guest builds are references.

## Whole-renderer selection boundary

Select a complete 3D rendering subsystem, not individual polygon/material
implementations. Both original renderers may retain equivalent or duplicated
projection, clipping, lighting, texture loading and graphics-cache helpers.
The single-logic requirement applies to simulation, physics, AI, race state and
shared MMX 2D; it does not require deduplicating renderer-internal functions.
Renderer-specific geometry/resources may be loaded alongside common game state.

The earlier 32-to-44-byte polygon adapter and per-material comparisons below
are diagnostic evidence, not the intended production dispatch boundary. Do not
expand them into special-case material substitutions or a partial Glide mode
with silent software fallback. Bind scene/object state to each renderer's own
resources and preparation pipeline, then select the block as a whole.

Identified MMX object-drawing boundaries are entries 0042663C, 00426720 and 00427248,
corresponding to Glide 004267F0, 004268F8 and 004274D4. They take object/pose and
camera inputs before projection, lighting and primitive preparation.

The optional isolated block now contains 125 original catalogue routines,
including object transformation/projection, lighting callbacks, primitive
variants, clipping, resource-cache initialization, texture loading and model
loading. Reviewed renderer-local jump tables and nine light callbacks stay in a
private dispatcher. Native service boundaries replace process-level fatal UI,
CRT power, tracked allocation and synchronous asset reads, not the drawing
algorithms. The live integration calls this block with common game state.

In the recorded MMX race, direct-call instrumentation observed 31,067 calls to
0042663C and 6,983 to 00427248. All 283,595 observed triangle/quad submissions
occurred inside those blocks (282,180 and 1,415 respectively). The other two
candidate entries were not reached. This bounds the observed scene only;
indirect calls, other effects, other circuits and complete frame composition
still need verification. Both reference runs ended with original ExitProcess(0).

Evidence: `work/render-unification/mmx-object-coverage.jsonl` and
`glide-object-block/manifest.json`.

## Implemented boundaries

- `tools/portable/compare_renderers.py`: read-only catalogue/reference comparison.
  On entries with at least 20 instructions: 2,876 MMX and 2,896 Glide entries,
  303 identical byte pairs, 2,114 normalized candidates, 4,180 consistent data
  address pairs, two conflicting source addresses and three reverse collisions.
  Zero-VirtualSize sections, including raw-less BSS, use next-section bounds.
  Fingerprints and address candidates do not prove ABI or semantic equivalence.
- `tools/portable/glide_render_slice.py`: the default primitive diagnostic
  extracts 12 routines; `--profile objects` extracts the 125-routine original
  object/resource block. Neither generates a game entry, simulation, menu or
  complete second game dispatch. Binary-derived code/identity remain under
  ignored `work/`. Defined C representations cover unaligned integer/float/
  double access and signed IDIV assembly; original algorithms remain intact.
- `glide_original.c`: private renderer data and a private indirect registry.
  Original DGROUP constants and explicitly reviewed code-data ranges are read
  from the user's pinned executable. Generation checks SHA256; runtime checks
  whole-image identity. Calls preserve guest registers, flags, x87 including
  integer shadow, MMX and XMM state. Failed calls return an error after restoring
  caller state. Original resource parsing receives a synchronous read callback,
  file key and original face-attribute format flag; tracked scene allocations
  have explicit release. A failed texture load invalidates the scene until reset.
  No window, CLI, OS lifecycle or simulation belongs to this component.
- `render_scene_state.c`: reads the MMX game pose and view into POD-specific
  value structs, independent of Glide/Metal. The Glide block applies that pose
  while retaining its original geometry, materials, bounds and caches. CPU
  checks verify that a different source object and its state stay unchanged.
- `resource_stream.c`: a reusable POD block codec and memory cursor with no HLE,
  SDL, filesystem or renderer dependency. It validates XOR/checksums, reads
  across block boundaries and rejects seeks into encoded checksum words.
  Frontends retain file/VFS ownership. The resource fixtures now use this codec.
- `glide_bootstrap.c`: a native offscreen service alongside the legacy complete
  Glide guest path. It accepts a common BGRA or padded RGB565 framebuffer, draws
  into its own back buffer and returns RGB565/BGRA without publishing or replacing
  the shared GDI surface. Guest buffer swaps do not impose standalone timing in
  offscreen mode. The current service remains a process-global singleton; it is
  not a Libretro frontend implementation or a verified Linux backend.
- `render_scene_mmx.c`: reads the original MMX object quad and triangle producer
  packets before screen clipping and queue allocation. It retains texture UV,
  lighting and per-vertex depth in the original Glide 44-byte packet layout.
  Affine MMX packets can contain zero in their depth word: the adapter reads
  retained Z from the transformed geometry table only after checking the exact
  vertex XY correspondence. Near/far-clipped packets retain their generated Z.
  Unverified producers/layouts return failure instead of guessing average Z.

`POD_BUILD_GLIDE_RENDER_SLICE=ON` builds the isolated renderer library and its
boundary tests. It does **not** link it into `pod`. `POD_RENDERER_AUDIT=ON` adds
bounded read-only original-input observation to reference standalone builds.
`POD_BUILD_GLIDE_OBJECT_BLOCK=ON` builds the original object/resource block and
its tests; `POD_UNIFIED_RENDERER=ON` links it into the common MMX `pod`. All integration/audit
options default OFF; original lifted inputs and the toolkit are untouched.
The optional observer depends on the pinned lift's translation-unit partition.

## Live standalone integration (2026-11-12)

`render_original_pipeline.c` selects the entire original object-drawing block
before projection, lighting, clipping and primitive preparation. Direct call
gates and entry gates for indirect calls cover the three pinned object entries.
No generated lift is edited. A guard rejects a newly reached MMX polygon
producer while Glide is selected; there is no silent software polygon fallback.

The original game prepares object commands before locking its presentation
buffer. The Metal backend therefore captures native vertices, complete draw
state and retained texture versions, bounded to 32 MiB. At the descending
MMX flush (00498328), it seeds the offscreen target with the common 2D background,
replays the selected original Glide commands and writes RGB565 back into the
same buffer. Common HUD/foreground drawing follows. This adds a readback, not a
new game loop, window, presentation clock or simulation.

The private renderer loads original chrome, car and circuit graphics. Circuit
loading now includes additional mesh groups and compound graphics such as PAGE,
using original 0045E93C and its graphics-only helper closure. Serialized world
links, placements and lights are consumed without constructing another game
world; live light contexts are copied from the common game. Light sections may
cover a prefix of circuit nodes; all 33 available BL4 files pass the extended
loader check. That is parser/resource evidence, not gameplay coverage of 33 tracks.

Global, primary and neighboring light lists, their callback identities and
48-byte transforms have private ownership. The third object entry instead takes
an optional precomputed vertex-light buffer; it is not interpreted as a context.
Original per-view material invalidation is performed each frame, including
constant-color state. File-scoped model ordinals wrap on common arena reloads;
two successive races in one process have been exercised.

The shared service reports errors; the standalone posts WM_CLOSE and reports
failure rather than continuing with a mixed partial renderer. It owns CLI,
asset reads, settings, test scripts and termination. Software remains the
default, and an unavailable saved 3Dfx backend falls back at startup to Software.
An explicit failing CLI 3Dfx request returns failure. A resource preparation error
disables Glide selection; if already in Glide, it fails the run. Software may
continue on its original path, but that does not verify the unavailable Glide path.

Recorded checks include:

- `compound-menu-drive/`: menu Software → 3Dfx, driving/steering in Beltane,
  78,138 original Glide object calls, 1,782 composed frames, original
  ExitProcess(0), host result 0. This fixes the PAGE-model failure exposed by
  the earlier `bitmap-render-menu-drive/` run; that earlier run returned 2.
- `unified-software-drive/`: actual software drawing and driving, zero Glide
  object calls/frames, original ExitProcess(0).
- `unified-race-reload/`: pause, quit to main menu, start another race; 1,051
  frames / 58,038 Glide calls, original exit 0 (before the compound-resource addition).
- `unified-current-tests.log`: 21 native CTests pass, including real Metal
  deferred-command/texture-lifetime tests and indirect-entry pipeline tests.
- `whole-world-extended-results.json`: all 33 existing circuit graphics files
  load through the extended original resource boundary with mocked GPU uploads.
- `menu-full-frame/`: full original metal button surround and value-field
  surround, menu activation, settings save and original exit 0.
- `direct3d-label-tests.log`: original-glyph availability, field fit and bounded
  drawing, including row padding/guards. The label does not enable Direct3D.
- `production-tests.log`: all 17 tests pass without renderer audit or scene
  verification. `production-persistence/` reads the actual menu-saved 3Dfx
  selection and runs 236 frames / 12,881 object calls, original exit 0.
- `full-glide-regression-tests.log`: all 14 current full-Glide reference tests
  pass after the shared backend changes.
- `final-render-menu/`: final no-audit bundle, native focus decoration without
  a second custom highlight, label/field navigation and style change, exit 0.
- `unified-gui-check/observation.json`: native window/main-menu observation,
  complete frames, 3Dfx activation, F11 fullscreen and back; owned test process
  closed. This is not fullscreen racing coverage.

Corrected on 2026-12-24: every 3Dfx run above drew the 3D scene mirrored left to
right. The adapter built the viewport lookup with Glide 499718, which only the
rear-view mirror pass (4A6B75) uses and which runs X from right to left. The main
view uses 499560. A race in Beltane now shows the same scene in both renderers,
and `pod_glide_object` checks the X direction.

The rear-view mirror (type RETRO during a race) works with 3Dfx. The MMX pass
499C0C draws each track sector through 427448, which repeats the body of 42663C
inline, so its quad half (457660) is sent to the same original Glide entry
004267F0 and its triangle half (458280) is consumed. The view then uses the Glide
mirror lookup 499718 and its own tables. While the mirror opens, the visible
rectangle follows the MMX border, because 499718 has none. The frame that the
original Glide game draws around its mirror (4A67F8) is not shown: the pass that
runs is the MMX one. `pod_original_pipeline` checks that the mirror swaps sides.

The original Glide scene 0049CAB4 draws in passes, each with its own packet mode
(006DAE88), blending and depth writes. `pod_render_pass_from_mmx` derives the pass from
the MMX routine that submits the object, and `pod_glide_original_pass` binds the state:

| Pass | Mode | Blend (source, destination) | Depth writes |
|---|---|---|---|
| Track sectors | 4 | one, zero | yes |
| Cars reflected in glossy faces | 7 | one, zero | yes |
| Glossy track faces | 8 | source alpha, 1 - source alpha | yes |
| Moving objects of a sector | 0xA | one, zero | yes |
| Cars | 0 | one, zero | yes |
| Time-attack ghost car | 6 | source alpha, 1 - source alpha | yes |
| Car shadows, skid marks | 2 | zero, source alpha | no |
| Smoke | 5 | source alpha, one | yes |
| "Wrong way" sign | 0xB | source alpha, 1 - source alpha | no |

The depth function is LEQUAL, as set at 0049CC57, and ALWAYS for the sign. MMX draws the skid marks (0045D6D0)
before the world because it sorts its queue, so the pipeline postpones them until the
entry of 004568EC. Two values also differ between the games and follow the selected
renderer: skid marks lie 3/8 of the wheel radius above the road with Glide, and smoke
fades more slowly (`render_scene_state.c`).

After the track (entry of 004568EC) the pipeline draws the reflected cars, the glossy
faces, the sky, then the skid marks. The Glide scene draws the reflections before the
track; with the depth buffer the picture is the same.

- **Sky and horizon** (0048D014). Prepared per race by 0048E32C from the bounds of the
  track sectors in the BL4 file. The square-root, cosine and reciprocal tables that the
  Glide program fills at start-up (004CCD78) are needed here and by the environment
  mapping. The black band between horizon and sky is also in the original 3Dfx game.
- **Glossy faces** (004A1354): track faces with a group number, left out by the ordinary
  pass. 004A14A8 prepares them after the circuit is loaded. Only Plant 21 (16 triangles)
  and Sewer (4 triangles, 38 quads) have any.
- **Reflected cars** (004A25AC): the simple body model of each car (car+78h), mirrored
  under every glossy face near it. As in 004A2A48, only cars less than 70 units from the
  camera (sum of the three axes) have one, and the time-attack ghost never does.
- **Rear-view mirror**: Glide draws it with the same 0049CAB4, so it gets the reflections,
  glossy faces, sky and skid marks too, before its cars, and the smoke after them. It has the
  rectangle of 004A6970: 300x100 pixels at (175,20) in a black frame of 5 pixels, opening
  from the centre with the timing of the MMX border (006613C4). The MMX pass also shortens the far limit
  (00499CA2); with 3Dfx the mirror keeps the limit of the main view, otherwise the distant
  track is missing in front of the sky.
- **"Wrong way" sign**: an animation attached to the camera, drawn by 00414BE8 (Glide
  00414BF0) like those of the track. Glide goes through the track again in mode 0xB only
  for it, after the smoke and only in the main view, in front of everything (00414D0E). The
  pipeline postpones its MMX call to the entry of 0049847C and drops it in the mirror.
- **Lights**: nothing to add. 0049E9FC and 00427BDC only transform the headlights and the
  track lights; the MMX routines (004999DC, 0042796C) are the same code and their results
  are already copied for the Glide renderer.
- **New race**: a circuit's Glide resources are released and loaded again. List heads that
  outlive a circuit (006A30D8) go back to their value from before it was loaded.

Remaining difference: the main view and the mirror keep the camera and field of view of the
MMX game, so the mirror sees less sky than the Glide one. Reflections have been seen only in Sewer. The ghost car
has not been checked in a race. The sign has been compared with the original by forcing the
wrong-way counter (00538D88) in both games, not by driving the wrong way.

Evidence paths are relative to ignored `work/render-unification/`.
The current live target is **640×480 RGB565**. A two-player split-screen race
starts and draws both views with 3Dfx. Other formats, all effects/circuits and every live-3D menu are not certified. The
observed GAMMA menu preview issues no live geometry, so it remains common 2D;
any actual menu geometry reaches the same selected 3D boundary. Existing HUD
appearance anomalies also seen in Software are not resolved by this work.
Current HLE/Glide singleton, worker-thread and readback dependencies remain
limitations for Linux/backend replacement and a future pull-driven Libretro host.

## Earlier diagnostic evidence and limits

The following stages record how the boundary was established. Diagnostic-only
builds and their earlier limitations are not the current production selection.

`pod_glide_original` executes original code with synthetic packets and observes
its Glide service calls. It checks triangle coordinates, reciprocal depth,
texture-info pointer remapping, caller state preservation, input immutability,
and original screen clipping. The clipping check caught an inline REP helper
using the ordinary memory policy; the adapter now routes REP through private
renderer memory too. These checks do not execute the Metal backend.

`pod_mmx_scene` maps original MMX data without executing its game entry and
checks affine depth recovery, XY correspondence rejection, triangle/quad layouts,
clipped generated vertices and unchanged output on failure.

A bounded headless MMX reference run observed 283,822 submissions: 53,283 triangle
and 230,539 quad submissions, including 110,821 flagged for depth clipping. All
283,822 decoded successfully through this boundary. MMX and Glide reference runs
both ended with original `ExitProcess(0)`. This is automated execution evidence,
not complete gameplay/visual validation or coverage of other producers/effects.
Local evidence: `work/render-unification/{mmx,glide}-textures-run.json`, logs and
JSONL, plus the initial `mmx-scene-run.json`.

Texture binding is not integrated into the live game. Original texture/model
loading now works in the isolated block; see the resource evidence below. In
observed circuit drawing, MMX
resources 19/20 and Glide resources 23/24 refer to corresponding drawing work,
but their IDs must not be interchanged. Two original Glide TMU base-level texture
checksums did not match the sampled MMX texture expanded with six candidate raw
palettes. This rules out those direct substitutions only; it does not establish
whether source artwork differs, nor justify an approximate palette conversion.

Viewport observations retain the original bound values (e.g. 639/479); these
are not proof of the physical surface width/height. Full viewport/origin, camera,
material, palette and UV preparation must be bound explicitly, particularly the
different original clipped/unclipped Glide UV preparation branches.

## Original integration plan (historical)

The live implementation above now covers these steps for the tested target;
coverage of other views, effects, circuits and menus remains to be expanded.

1. Bound the complete original 3D blocks: object/scene entry points, projection,
   lighting, all primitive paths, renderer-specific resource loading/caches,
   frame completion and shutdown. Renderer helpers may remain duplicated.
2. Bind shared scene/pose/camera state at that higher boundary. Preserve each
   renderer's original geometry/material preparation; do not translate individual
   material cases through the earlier polygon adapter.
3. Select the block for 3D while keeping simulation and MMX 2D/overlays once.
   Preserve the software default and existing Windows host. No partially
   accelerated, per-polygon software fallback is the intended renderer mode.
4. Verify both complete paths on the same scenes, frame composition, lifecycle
   and return-to-menu in the standalone.
5. Implement and verify the main-menu Render Style control, safe switching and
   persistence. Keep DirectX absent until its renderer exists.

Additional boundary evidence: 48 acquired MMX samples emitted 96 original Glide
triangles through the service-call observer. The same replay passes ASan/UBSan
with halt-on-error after the C representation corrections above. Separately,
`pod_glide_original_gpu` checks original drawing through the existing Glide
service and real Metal, including constant color, original screen clipping and
a synthetic RGB565 texture. None of these tests is a unified game visual test.

Read-only resource inspection verified checksums of 32 car and 66 circuit files,
without saving decoded assets. Full-page RGB565 checksums identify the two
observed Glide TMU textures exactly in the existing `BELTANE.BL4`, at decoded
positions 265584 and 396656. Their patch names/rectangles agree with MMX 19/20
and Glide 23/24. This identifies original resources; production per-material
conversion is not the implementation route. Evidence:
`all-circuit-glide-texture-matches.json`, `{mmx,glide}-materials.jsonl`,
`original-gpu-clip-result.log`, `scene-replay-sanitize-defined.log`, all under
`work/render-unification/`. The inspected stream header offsets are raw original
values; block/checksum accounting must be respected before using them to seek.

For observed menu differences and the MMX preference, see
[RENDER_UI_COMPARISON.md](RENDER_UI_COMPARISON.md).

## Whole-object/resource verification

`pod_glide_object` compares the original projection tables byte-for-byte with
MMX, observes all three original object entries and checks 54 original lighting
cases against MMX. Far-plane culling and rejection of a foreign MMX callback VA
are checked. The strict sanitizer version of this particular oracle test stops
on an existing unaligned double load in the original MMX lift initializer; it
must not be reported sanitizer-clean. Original lifted inputs are not patched.

`pod_glide_resources` links the private Glide block without either game engine.
It checks original model parsing, state preservation, allocation rollback after
truncated reads, repeated scene release/reload, original texture loading/upload
and invalidation of a partially loaded scene. Its fixture owns test file I/O and uses the shared memory asset codec.
Live scene/asset loading is not yet bound to that codec; no decoded assets are
saved.

The reference resource audit records file/name, original call inputs, the scene
face-attribute format flag and a short fingerprint. `replay_resources.py` locates
those inputs in existing files and replays only uniquely identified offsets.
The current sample has 389 observed entries, 333 uniquely located entries and
314 distinct model/resource cases eligible for replay. All 314 pass normally
and with ASan/UBSan set to halt on errors (HLE leak checking disabled). These use mocked Glide uploads and cover parts from
eight cars and Beltane; they do not validate full scene assembly or appearance.
The scene face-attribute flag is essential: cars used 0 and Beltane used 1. It
must be passed from scene loading, not inferred from a renderer material case.

`pod_glide_object_gpu` checks the original object block through the real Glide
service/Metal with synthetic geometry, texture selection, transforms, clipping,
far culling and padded RGB565 composition. Guards, source pixels, row padding and
shared GDI ownership are preserved. Optional observed resource cases additionally
load and draw original GAMMA and Beltane meshes/textures through the same block.
Each resource case is loaded, posed, drawn and released twice to exercise scene
reload and cached-state invalidation. Their test poses frame the meshes around
their original bounds; no face flags,
materials, geometry or culling rules are overridden. The runs emitted 28 and 62
triangles respectively and changed pixels in the offscreen output. This proves
execution through the real GPU boundary, not visual fidelity or live gameplay.

At this earlier resource-only stage, 18 MMX/component CTests and 12 complete-Glide
reference CTests passed with Metal available. Live selection and the menu were
implemented later; use the current status above rather than this stage's counts.
Evidence under `work/render-unification/` includes
`whole-resource-{format,sanitize}-summary.json`,
`{gamma,beltane}-real-model-metal.log`,
`resource-fixture-sanitize-tests.log` and `block-resources-full-tests.log`.

To reproduce the resource boundary checks after an audited reference run:

```sh
work/venv/bin/python tools/portable/glide_render_slice.py --profile objects
cmake --build build/native --target pod_glide_resource_selftest
work/venv/bin/python tools/portable/replay_resources.py \
  work/render-unification/glide-resource-format.jsonl --run
```

The fixture offsets and rendering libraries are not a live scene/resource
selector. Next, bind matching original model resources and common poses during
MMX scene loading, then select the complete block at the verified object/frame
boundary and test return-to-menu/scene release. Keep presentation and 2D common.
That boundary must not expose Metal types, so a future original D3D block can
use the same host-facing scene/frame ownership without sharing Glide internals.

### Paired asset observations

The corresponding MMX run reads BV3/BL3/CH3 files while Glide reads BV4/BL4/CH4.
There were 373 model-loader calls in each recording with the same per-name
counts and sequence. This is observed correspondence, not a universal model-ID
mapping. Resource numbers and stream offsets differ; for example Beltane's
first texture block starts at decoded offset 1424 in BL3 and 1488 in BL4. Do not
reuse offsets or assume that the stream read by MMX is the Glide resource stream.
The texture-loader register conventions also differ: MMX's CL input corresponds
to Glide's BL kind in these observations; MMX's BL has a different role.

Of 320 model pairs whose input positions were uniquely located in both files,
316 had identical serialized vertex arrays. Two SHIVAN parts and two dopple parts
had different vertex arrays with the same counts. This further supports retaining
each original renderer's model resources while sharing game poses and simulation.
It is not an assessment of whether one version's geometry is preferable.
Evidence: `mmx-resources.jsonl`, `mmx-resource-offsets.offsets.json` and
`paired-model-geometry.json` under `work/render-unification/`.

### Whole graphics-file loading and dynamic scene inputs

The isolated block now loads all 16 existing BV4 car files from decoded offset
zero, yielding 28 original models each. It also loads the base world geometry
group of all 33 existing BL4 circuit files. These entry points do not consume
the model offsets captured by the diagnostic replay. All 49 file loads passed
ASan/UBSan with halt-on-error and leak detection disabled. This covers those
graphics sections, not every circuit section or a running unified game.
Evidence: `all-car-files.json`, `all-world-files.json` and
`all-assets-sanitize.json` under `work/render-unification/`.

The BL4 reader skips the serialized script-variable/reference snapshot using
the shared codec, validating its lengths without restoring or executing it.
The MMX game retains script state, traversal, collision and nodes. Glide loads
its original textures, models and per-vertex static lighting. Its extra 64-byte
world record is read through original 00463F60. Car graphics use a private
graphics context; the static file parameters are not a second car simulation.
Completed original model loads are indexed by actual namespace and ordinal;
file names alone are insufficient (ARAKN contains ARAC, TRUCK contains MICHEL).

The recorded MMX race also uses ten objects not returned directly by its model
parser: eight generated trail meshes, one geometry alias and one untextured
quad. `pod_glide_original_runtime_model` adapts whole untextured runtime meshes
before projection, retaining their common game-generated vertices and face
prefixes. The original constructors establish the 60-byte MMX / 68-byte Glide
quad stride difference. This adapter supports draw types 0/6 with no triangles;
it rejects textured or unreviewed layouts. It does not rasterize MMX on Metal.
CPU tests check private buffers, growth and source immutability; a synthetic
runtime mesh also passes through original Glide drawing and real Metal.
Evidence: `mmx-dynamic-models.jsonl`, `runtime-model-unit-tests.log` and
`runtime-model-metal-test.log` under `work/render-unification/`.

The common-light binding snapshots the MMX list and its pointed-to transforms,
then binds the nine corresponding original Glide callbacks in private drawing
state. Copying transforms is necessary when MMX stores them in its fixed image:
the same numeric address would otherwise refer to unrelated private Glide data.
The original MMX callback table is never modified or dispatched by Glide.
All 54 original lighting comparisons also pass through this snapshot binding;
invalid callback/count inputs leave the prior snapshot intact, and an empty
list removes the lights. Evidence: `common-light-tests.log`.

The loaders and bindings below were next exercised by a live diagnostic scene
adapter, before the production frame composition and menu control described
in the current status above.

### Live MMX scene binding: diagnostic configuration

`render_original_scene.c` now associates completed MMX model loads with the
matching whole BV4/BL4 graphics file, original namespace and ordinal. File I/O
belongs to a standalone callback; the scene service consumes decoded memory
streams. Chrome is loaded from its original CH4 directory before car graphics.
Geometry aliases resolve through the original MMX geometry pointers; transient
untextured meshes use the whole-model ABI adapter described above. The common
pose, camera, four frustum normals and light list are bound before drawing.
The normal rectangular viewport has a zero border value; that value is valid,
not a missing aspect ratio. Later file-scoped model matching supports the
common game's arena reload while retaining private graphics caches.

`POD_SCENE_VERIFY=ON` (default OFF) requires the original block, renderer audit
and GPU test configuration. In that configuration, standalone
`--verify-glide-scene` observes the same model/object call sites in all phases,
including menus, and draws sampled whole objects through original Glide/Metal
without publishing its diagnostic framebuffer. The software path continues to
own the displayed frame. This is a live integration check, **not an implemented
3Dfx selection mode or a visually unified game**. Generated inputs are unchanged.

The bounded race check registered 373 models, observed 25,136 object calls and
sampled 57 geometry/type/entry combinations. Twenty-one produced nonblack
pixels; the run handled WM_CLOSE and original ExitProcess(0), with zero recorded
diagnostic failures. Other sampled objects were culled or black; their appearance
and the complete frame still require verification. Each combination is drawn
only at its first observed pose, not on every one of the 25,136 calls.
Evidence: `work/render-unification/live-scene-rgb565/run.{json,log}`.

This live check exposed two adapter defects not caught by the earlier isolated
appearance checks. GrTexInfo contains a nested data pointer: remapping its
descriptor alone left uploads reading unrelated common MMX bytes at 6AFA00.
The import bridge now passes a temporary descriptor with the relocated pixel
pointer, preserving the original renderer's descriptor. The CPU resource test
checks the actual green texels delivered by the original synthetic texture
loader, rather than only a non-null pointer and upload count.

An observed opaque constant-color pass also carries an unused nonfinite alpha.
POD's RGB565 buffer has no stored alpha. The RGB565 vertex decoder ignores that
attribute only when RGB combining, RGB blending and fog do not consume it; the
general decoder retains alpha-buffer validation. Tests still reject missing
alpha for source-alpha blending and iterated-alpha color combining. No original
raster algorithm or material substitution was introduced.

All 18 native CTests, including real Metal tests, pass after these changes:
`live-integration-full-tests.log`. The separate full-Glide configuration was
rebuilt too: all 12 CTests pass (`live-glide-regression-tests.log`). These are
regression checks, not a full visual/gameplay certification. The current
additional sanitizer attempt did
not reach the resource test: macOS reported an abort in sdl2-compat's dylib
initializer before main. Consequently `nested-pointer-sanitize-tests.log` is
not a sanitizer pass for the new texel regression. Earlier 49-file sanitizer
results above are historical evidence for those file loads only.

An early per-object lighting adapter incorrectly reduced the context to the
position read by 4574A8: copying only those 12 bytes failed during a type-2
object draw and was reverted. The current adapter owns the complete relevant
primary/neighbor lists and distinguishes the vertex-light-buffer entry, as
described above; it no longer relies on that partial context copy.
Evidence: `live-scene-light-position/run.{json,log}`. This failure is not hidden
by a per-object software fallback or reported as a passing full renderer mode.
