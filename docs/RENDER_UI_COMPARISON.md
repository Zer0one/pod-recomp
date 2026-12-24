# Original variant UI comparison register

The common 2D baseline is MMX, as requested. A variant difference must be
recorded before intentionally selecting another behavior. The final renderer
control belongs to the main menu: **RENDER**, with an adjacent selector
styled like **Difficulty Level** in Options. Offer Software / 3Dfx when both
work; add Direct3D only once implemented. Its bitmap label is already prepared,
but is not selectable.

The observations below compare the current translated MMX and translated
Glide/Metal reference builds. They are not independent original-Windows visual
verification. Captures and logs are ignored diagnostic evidence, not assets to
embed in the repository or application.

| Area | Observation | Decision / uncertainty |
|---|---|---|
| Main menu | Same bronze background composition, button arrangement and labels: One Player, MultiPlayers, Options, Ubi Online, Easy, Quit, View Records, F1 Help | Keep MMX. Cursor positions differ in captures; filtering/color/presentation differences are not yet attributed to original UI design. |
| Options layout | Same general controls and background: difficulty, damage, music, effects, controls, intro, credits and opponents | Keep MMX layout. |
| Options values | The 2026-11 MMX capture showed BETAMNU.BIN placeholders (NORMAL/GLOBAL, music 100, opponents “AA”) because the menu's init callback 00438390 had not been lifted | Resolved 2026-12-24: the catalog now seeds callbacks held in data tables. MMX shows EASY/OFF, blank volume and opponents 7, as Glide does. |
| Player fields | MMX showed the placeholder PLAYERONE and a second-row logo; Glide shows Player 1 / Player 2 | Resolved 2026-12-24, same cause. MMX now shows Player 1 / Player 2. |
| Graphics Options | Controlled corresponding captures not obtained | Pending comparison. |
| Menu resources | Both originals reference MenuBloc2, MenuBloc4, MenuBloc5 and Fnt_Menu.Bft | Logical names alone do not establish identical on-disk assets or loaders. |
| Car selection, GAMMA | A bounded MMX run reached and captured the car selection screen. Although 224 car models had been loaded, the trace recorded zero calls to the observed object blocks and zero triangle/quad submissions while staying on this screen. The live Glide diagnostic configuration also returned normally with the same zero-draw observation. | Keep this observed preview with the common 2D presentation. Its three-dimensional appearance is not evidence that it draws a live mesh. This does not classify every other menu or preview. |
| Loader code | MMX catalogue entry 004744BE and Glide 0046F8CE share general resource-reading structure but differ in stack layout/branches, including a Glide branch for selector 0xc9 | Catalogue entries can be internal blocks, not standalone function boundaries. Do not transplant based on similarity alone. |

Both original executables report version 2,2,8,0, with different PE timestamps.
That does not prove a common source revision. Isolated state directories contain
identical generated Ubi.ini files, but this does not rule out asset/default or
navigation differences. Timed key holds can repeat differently across builds;
interactive coordinate selection also proved unreliable in one exploratory run.

Main-menu capture runs returned 0 for both variants, as did the Options runs.
Evidence: `work/render-unification/{mmx,glide}-{menu,options}.json`, logs and
numbered captures. The tests establish bounded execution and observed layouts;
they do not certify that every value is faithful to the original Windows UI.

Menu/preview rendering is not excluded from the shared 3D dispatch boundary:
any observed menu that draws actual geometry must use the selected original
renderer, preserving common MMX UI/input and background/foreground ordering.
Further menus with live 3D remain to be identified and verified; none is claimed
verified from the GAMMA screen alone. Current evidence:
`work/render-unification/{menu-3d-reference,live-menu-check}/` (run metadata,
read-only audit and captures).

## Custom control implementation (2026-11-12)

`render_style_menu.c` extends the loaded MMX menu with two original widget
records; it does not modify BETAMNU.BIN. The label reuses the complete One Player
button, including the outer metal frame baked into the background (six pixels
outside its widget rect). The field reuses the complete Easy/difficulty surround
already composed in the same common frame. Only the text interior is cleared.
The label's widget top is 106 in the original 640×480 canvas, mirroring the
last interactive control's bottom margin. Including its outer frame, the new
button starts at 100; View Records ends at 380, leaving the same 100-pixel margin.
The field is centered vertically alongside the button.

Custom strings use glyph masks extracted at runtime from existing English IMG
assets: ONE PLAYER, VIEW RECORDS, OPTIONS, SOUND FX and the 3 LAPS digit. The IMG
palette is RGB555; output blending is RGB565. No system font, rewritten original
picture, generated asset file or embedded game image is used. RENDER, SOFTWARE,
3DFX and the prepared DIRECT3D label fit their interiors. DIRECT3D is 56 pixels
wide within a 72-pixel interior. Original English assets are currently required
for the custom labels; other-language localization is not implemented.

Up from One Player reaches RENDER; left/right move between label and field;
activation cycles the two implemented styles. Native original menu input and
common 2D composition remain in control. The standalone saves the selection in
its state directory. Screenshot/activation evidence:
`work/render-unification/menu-full-frame/`; bitmap checks:
`work/render-unification/direct3d-label-tests.log`.
