# PuzzleMaker reconstruction

Base 339cdd56. Work in progress. Static evidence is distinct from runtime parity.
All inputs and generated reports live under `/home/ubuntu/puzzlemaker_bins/` on ext4.
Run `python3 src/devtools/puzzlemaker_inventory.py ~/puzzlemaker_bins` with GNU binutils.

| Input | SHA-256 | Scope |
|---|---|---|
| puzzlemaker_dll.so | 36f4625fd4f0a0afd03868404e4f1a9817816b42a22d0a8f8bc3971e31bdc5b1 | Depot 661, ELF i386 |
| puzzlemaker_dll.dylib | b56041e674737070893c23cd035e9d125149f170186359e6e571f463786871cd | Depot 623, Mach-O i386 |
| puzzlemaker_lib.lib | e393123b8c08279c44f291f68ac9a9f90532aa5c7ad26c700cdc4dc11d0ca0b2 | COFF archive, 73 members |

## Evidence

- REA Linux overview `ev_261a73a92fe5ee1db16186428e763f52a4688eb7ab25c66f22de7139ce368bb8`. Add 0x10000 to ELF addresses below in Ghidra. REA debug link `ev_e8590b0a360e200c6257a9b5427276719989423bb2170738d8aa40e17a9c54c7`. The ELF has .symtab but lacks internal method names. Its separate puzzlemaker_dll.so.dbg is absent from both adjacent locations on the Mac.
- linux.nm includes local and external symbols. linux-ranges.tsv has 5895 FDE ranges including dependencies. linux-rtti.tsv has 123 type candidates. linux-vtables.tsv maps 2605 contiguous code slots to candidate Mach-O names by class and ordinal. Unnamed functions, secondary tables and compiler differences require further review. windows.nm preserves decorated definitions by object. mac-symbols.tsv includes STABS source provenance and globals. No claim of full recovery of stripped names.
- CPuzzleMaker address point 0x2873f4 matches Mach-O 0x1e2df8 by slot. 54 interface entries followed by two destructor entries. REA `ev_ecf9b7e6dfad6e67d1e985b497bf30fdcaf0e8d32ac6917575871102b833c1d0` covers default chamber 0x664f0, load 0x720b0, save 0x72e40, dev methods and version dispatch. AppID 644, version 14, Z layers, descending Y rows and ascending X bits including the positive boundary.
- REA `ev_c9e28dc18e67f47ab4248f7329f978daa345df3023da060985f054fe6b15b09b` covers items 0x92140, version dispatch 0x114330 and compile paths 0xf99d0 and 0xfb270. Linux names use bin/linux32 and _linux. Mach-O contains _osx at 0x1947d7. GetKeyboardModifiers at 0xfd790 polls key codes 79–86. The default key tables are compared below. Physical input needs runtime comparison.
- REA obligation ledger `ev_00dc262cfc93838bdc114f160af0757660cdb94ef27da7386eba64d460838337` saved as rea-ledger.json. Initial status open, ten obligations. Local verification is recorded below. Full binary parity remains open.

## Progress

- [x] Inputs, object map and symbol inventories with the limitations above. Baseline Linux x86-64 build passed.
- [x] Static integration and public ABI on Linux x86-64
- [ ] Chamber, history, item factory, placement, collisions and limits
- [ ] Assets, 3DS and PNG
- [ ] P2C, migration 9 through 14, autosave and cloud metadata
- [ ] Rendering, shadows, glow, input, actions, UI and sounds
- [ ] VMF geometry, wiring, instances and compiler processes
- [ ] Screenshots and publishing
- [x] Linux x86-64 build, SDL offscreen editor, stock instance assembly and in-game preview
- [ ] Physical input and hardware rendering, macOS and Windows checks
- [ ] Part 3 regressions in parity_checklist.md including controller switching, invalid copies, expansion portalability, fizzler connections and missing Steam avatars

## Archive map

The corresponding source stem is the object stem. Count is the number of named Mach-O N_FUN records attributed to the same .cpp. Zero means no matching records.

| Object | N_FUN |
|---|---:|
| actionfactory.obj | 22 |
| actions.obj | 151 |
| antline_texture_manager.obj | 16 |
| baserenderable.obj | 16 |
| brushcreation.obj | 14 |
| carat.obj | 13 |
| datamodel.obj | 144 |
| debug_lib_check.obj | 0 |
| editoritembase.obj | 172 |
| editoritemconnection.obj | 19 |
| editoritemconnectionantline.obj | 36 |
| editoritemfactory.obj | 184 |
| editoruibordercontrols.obj | 10 |
| editoruibudgetbar.obj | 10 |
| editoruicallbacks.obj | 46 |
| editoruicheckbox.obj | 9 |
| editoruiconnectionview.obj | 9 |
| editoruidraggablebutton.obj | 13 |
| editoruilabel.obj | 16 |
| editoruimainmenu.obj | 18 |
| editoruimanager.obj | 84 |
| editoruimenu.obj | 20 |
| editoruipalette.obj | 31 |
| editoruipanel.obj | 37 |
| editoruipushbutton.obj | 18 |
| editoruisubmenu.obj | 39 |
| editoruisubmenuitem.obj | 41 |
| editoruitimeritem.obj | 18 |
| editoruitoolbar.obj | 10 |
| exportplane.obj | 12 |
| exportsolid.obj | 7 |
| intvector.obj | 22 |
| itemVMFExport.obj | 28 |
| itemangledpanel.obj | 23 |
| itembarrieranchor.obj | 41 |
| itembarrierextent.obj | 16 |
| itembarrierhazard.obj | 39 |
| itembarrierhazardextent.obj | 18 |
| itembasedropper.obj | 7 |
| itembuttonfloor.obj | 5 |
| itemcatapult.obj | 31 |
| itemcatapulttarget.obj | 17 |
| itemcube.obj | 32 |
| itemcubedropper.obj | 24 |
| itemexitdoor.obj | 47 |
| itemgoo.obj | 13 |
| itemlaseremitter.obj | 7 |
| itemlightbridge.obj | 17 |
| itemlightstrip.obj | 5 |
| itempaintdropper.obj | 33 |
| itempaintsplat.obj | 28 |
| itempanelflip.obj | 7 |
| itempedestalbutton.obj | 7 |
| itempistonplatform.obj | 27 |
| itempistonplatformextent.obj | 20 |
| itemrailplatform.obj | 30 |
| itemrailplatformextent.obj | 17 |
| itemstairs.obj | 8 |
| itemtbeam.obj | 9 |
| itemturret.obj | 6 |
| keybindings.obj | 10 |
| keyvalues_qt.obj | 0 |
| mainwindow.obj | 60 |
| puzzlemaker_internal.obj | 267 |
| puzzlemaker_jpeg.obj | 7 |
| reader3ds.obj | 15 |
| render_batch.obj | 12 |
| render_utils.obj | 22 |
| save_versioning.obj | 9 |
| stdafx.obj | 0 |
| utils.obj | 44 |
| vbsp_test.obj | 13 |
| viewport.obj | 164 |

## Data and assets milestone

- Static Linux library compiled through VPC. Grid indexing and portal planes follow ELF 0x65920. History uses a local limit of 64 snapshots. No original limit established.
- The global row prefix at ELF 0x28d40c is initialized to "f" at 0x36bd1. REA `ev_31d13ac477bfb92833c7b13a9e57e0834f1a558d3ca47aa48e9c11f393cf785b` and direct disassembly identify the version table 0x113490, 0x1133c0, 0x113720, 0x113930 and 0x114590. The 64-bit KeyValues test passed a text round trip with high-bit IDs, all four 26-bit voxel planes, a synthetic v9 upgrade, bad row rejection and undo/redo. Retail saves still need comparison.
- Standalone 3DS and PNG tests passed on 188 meshes (476197 triangles) and 192 images (25022393 pixels), including negative cases. Reader handles geometry and UVs, no animation tracks, smoothing or material groups. PNG dimensions limited to 4096. Original uses selection meshes separately from MDL props (ELF 0x109f50).
- REA Linux session closed and investigation saved to rea-linux.json. Ghidra created a temporary private ELF copy automatically on open. It was moved to the persistent input directory and the temporary project was cleaned up on close.

## Items and VMF milestone

- The catalog uses the script, P2C and instance property names at ELF 0x8dce0 and the item factory at 0x97090. Subcell collision masks follow Mach-O 0x34bb0. Child relationships and movement use ELF 0xbe3d0, 0xc7db0, 0xd4490, 0xd5070, 0xe0c90, 0xe43f0 and 0xe7470. Budget fractions follow 0xa4c70.
- The item test loaded 42 definitions and placed and removed all 32 palette variants. It checks rollback on a bad move, connection remapping, noncopyable items, budget, inactive coop doors and a laser catcher, light strip and fizzler combination. This covers general placement and links. Per-class editing and resizing of extents, dropper options and animation still need work.
- VMF evidence includes ELF 0x704d0, 0x6a660, 0x6e080, 0x6b230, 0x6bc88, 0xeebd0, 0xeee00, 0xef3a0, 0xd86d0, 0xd8bf0, 0x117fa0 and 0x117f00. The shipped newchamber.bsp has 188 shell blocks and both exit signs on face 939. A 4-unit backing brush supplies that side in the export. It approximates the original bevels. Confirm clearance against the actual frame instance.
- The Linux tests passed VMF plane orientation, ID uniqueness, overlay references, entity budgets, preview and dev spawn options, cooperative doors, I/O, hazard relays, droppers and catapults. Exact antline routing, variable geometry for platforms and glass, and lighting parity remain open. No compiled chamber comparison yet.

## Static client and runtime milestone

- VPC builds a native static library and binds the public interface through Connect. The existing engine panel controls visibility and Steam Controller action sets. NO_STEAM omits Workshop dialogs and keeps local editor, save and compile commands. Win64 uses Windows Imaging Component for PNG, Linux and macOS use libpng. Windows and macOS builds remain untested. The four modified PuzzleMaker menu, save, chambers and frame translation units passed Linux syntax checks with Workshop enabled.
- Linux x86-64 build and offscreen 640x480 runtime passed with the stock newchamber map. Runtime logs and screenshots are in the external run8 directory. The menu covers the editor without a map. Texture regeneration converts RGBA to the hardware format including BGRA. Both shadow settings displayed the textured chamber, palette and text. Save, load, VMF export, replacement autosave and JPEG capture ran. This used SDL offscreen and -nosound. It does not verify physical input, audio, shadows on hardware, live Steam or publishing.
- The toolbar, keyboard shortcuts, palette placement, camera, triangle picking, glow submission and simple link rendering share the client frame. Quarter turns on all six attachment normals pass tests. The UI is a new implementation. Original menus, effects, full controller behavior, exact antline routing and animated props are incomplete.
- Linux now builds fgdlib, shaderapiempty and the three map tools. The tools accept the shipped lowercase gameinfo.txt. The shell test passed all three stages on an instance-free room generated by the exporter. The full chamber reaches VBSP through IProcessUtils and returns status 1. This VM lacks portal2.fgd and the instances/p2editor VMFs, beginning with door_entrance_1.vmf. No playable compiled PeTI map verified. All 32 palette variants passed independent export checks. The deliberately truncated PNG emits a libpng error as expected.

## Editing and verification milestone

Run `python3 src/devtools/build_portal2_linux.py`, `python3 src/devtools/build_portal2_linux.py --check-content`, `src/puzzlemaker/tests/run_linux.sh` and `python3 src/puzzlemaker/tests/run_offscreen.py` from the repository root. The default configuration uses NO_STEAM. The client and all three map compiler executables are x86-64 ELF files. The client defines both g_pPuzzleMaker and the implementation vtable. The content check read the VBSP and VTF signatures.

The first routing test in `~/puzzlemaker_bins/offscreen_yu30j8yy/` used SDL offscreen on puzzlemaker/newchamber with -novid -nosound -windowed -w 640 -h 480 +mat_autoload_glshaders 0. Test_PuzzleMakerDrag is limited to NO_STEAM test scripts and feeds the same screen coordinates into the editor callbacks as the VGUI frame. The test placed a pedestal button, increased its delay, saved after undo (3 seconds), redid the change, linked it to the exit, saved and reloaded the P2C, then exported the 4-second delay, counter input, indicator instance and nine light overlays. The three JPEGs show selection with the timer controls, the reloaded chamber and the shadow setting. Existing map asset, relay, JPEG rename and shutdown warnings are in console.log. The run returned 0. The independent manual run in `~/puzzlemaker_bins/run9/` also saved an autosave and JPEG and attempted a full compile. The repeatable test avoids replacing user autosaves.

The following table tracks local progress against the REA obligation IDs. The original evidence ledger remains open. Passing a local test does not close a binary equivalence claim.

| Obligation | Verified locally | Remaining comparison |
|---|---|---|
| peti-abi | Public header, static library and client lifecycle on Linux, macOS arm64 Release build, static client linkage and solo editor preview | macOS x86-64, Win64 and broader Steam runtime coverage |
| peti-core | Default grid, undo/redo, face expansion and contraction along all six directions with both portal states | Complex volume selections, irregular chambers, original undo limits |
| peti-items | 42 definitions, 32 palette slots, collision, linked dropper properties, timer, polarity, disconnect, rotation, flooding and submerged items | Per-class handles, automatic item adjustments, coop editing and complete property ranges |
| peti-assets | 188 3DS and 192 PNG files, malformed chunks and truncated textures | MDL animation, material groups, Win64 WIC |
| peti-p2c | Escaped text, 64-bit IDs, two original Linux v14 autosaves, synthetic v9–13 resumption, backup files, autosave JPEG | Original v9–13 and co-op saves, platform interchange and cloud sync |
| peti-input | 64 default bindings compared, scripted VGUI pointer, wheel and keyboard actions | OS input, controller, audio, continuous camera movement and remaining shortcuts |
| peti-renderer | 3D meshes, procedural textures, picking, both shadow settings and Czech VGUI text | Hardware shadows, glow parity, transitions, remaining localization, original menus and effects |
| peti-vmf | Stock instances, all 32 palette slots, beveled embedding hulls, tracks, glass and grating frames, fields, I/O, gel bombs, antlines, panels, signs, liquid columns and triggers | Dense routing, complex intersections and lighting parity |
| peti-compile | VBSP, VVIS, VRAD on a stock chamber, wall bomb and instance-free shell, timed exit I/O in game and actual VBSP status 2 | Cancellation during VVIS or VRAD, progress on other platforms and full playthrough |
| peti-publish | Tag generation and existing Workshop dialog integration in source, syntax checks on selected files | Live Steam publishing, avatar handling, updates and Steam Cloud metadata |

Linux GetKeyboardModifiers at 0x104210 and Mach-O at 0xfd790 both map key codes 83/84 and 85/86 to 0x04000000. Both Shift keys are accepted. OSX uses bin/ and _osx at 0x1947cd and 0x1947d7. The newer ELF uses bin/linux32 and _linux. Native Linux tools in bin/ take priority. Both references opt out of the launcher requirement for the map compiler. The local map tools set that flag in their own process.

Linux 0xde990 maps positive palette gel IDs to the next paint power, skipping REFLECT_POWER. All four gel palette values are tested. ELF 0x87ef0 supplies the indicator target naming rule. The current router searches adjacent exposed faces at voxel resolution and emits half-cell segments. It skips overlays on instance cutouts. It does not implement the original subcell connection point preferences, collision penalties or corner textures.

## Paired dispenser editing

ELF 0xd3ef0 and 0xe0b10 test the partner pointer for both cube and gel. ELF 0xd5a70, 0xd6ec0 and 0xe0c10 distinguish the free object from its active dispenser during export. The Franken cube uses type 4 in P2C and 6 in the dispenser's VMF replacement. ELF 0xd5070, 0xd6260 and 0xd6500 cover movement and world changes. For vertical pairs a ceiling edit now updates the dispenser, and dragging the dispenser moves its floor partner. Inactive dispensers retain their partner index and dormant links. The editor hides them from drawing, picking, collision, tags and VMF. The behavior of dormant links still needs retail comparison. Wall gel trajectories, bomb speeds and animated transitions remain open.

The Linux x86-64 build and all five tests passed again. Tests include all five cube IDs, gel and cube switch states, P2C persistence, moving a pair from either end, ceiling changes, copying disabled pairs and refusing reactivation through a blocking laser. The offscreen client run in `~/puzzlemaker_bins/offscreen_f8lfs5nv/` placed a cube using the palette, toggled its dropper, saved and reloaded the linked pair at (5,1,0) and (5,1,3). The VMF contains cube_standard.vmf without item_dropper.vmf. The fourth JPEG shows the free cube.

## Surface selection and extrusion

Mach-O CVoxelTestChamber includes SetSelectionTo at 0x24070, PreservePortalability at 0x248b0, ExtrudeVoid at 0x258f0, SetSelectionSurfacePortalableInvert at 0x273b0 and FloodFillSurfaceSelection at 0x27690. Linux CItemAngledPanel::CanSurfaceChangePortalability at 0xbc8a0 returns false where the base at 0x77f30 returns true. The current controls use rectangular drags and a double click for four-way flood fill in one plane. The right panel mirrors the keyboard commands. This is a local UI choice. Matching the original resize handles, multi-axis volume selection and behavior of complex item groups is still open.

Linux x86-64 build and standalone tests passed, including a partitioned floor, invalid selections, protected angled panel tiles, mixed portal states and an outward edit of a floor carrying a button and a cube. The latter shifts the ceiling dispenser and room contents once and supports a single undo and redo.

The first offscreen script left the editor dirty after undo. Quitting triggered autosave and the unsaved-changes prompt. The generated autosave and capture were moved to the external test directory. The script now reloads the restored chamber before quitting. The repeat run in `~/puzzlemaker_bins/offscreen_5iaqacns/` exited normally. It verified a three-by-two rectangular wall edit, preserved portal bits in two rows of the expanded P2C, an exported VMF and a single undo from 8x7x4 to 8x6x4 without reverting the earlier portal change.

## Moving platforms and angled panels

- Rail platform evidence includes ELF 0xe7a00, 0xe7cc0, 0xe7da0, 0xe81d0, 0xe83d0 and 0xe8b50. Four handles store endpoints. Export derives the starting fraction from the nearer endpoint, reverses direction at halfway, scales travel by 128 and selects bottom, middle, top or single rail instances. Both local axes, copy, rotation, collisions, wiring, budget and stale data checks run in rail_test. Occupancy uses a conservative whole-cell track. The grating variant and collision details still need comparison.
- ELF 0xe7010 and 0xe7050 persist EndHandle. Addresses 0xe4760, 0xe38f0, 0xe6ad0, 0xe4860, 0xe4a20 and 0xe5240 cover piston heights, clearance, export, collision masks and telescoping meshes. Tests cover 20 level and direction combinations and a wall mount. The renderer uses the selection mesh when the visible piston tube is unavailable.
- Angled and clear panel evidence includes ELF 0xbcb70, 0xbd140, 0xbcb20, 0xbcb40, 0xbe140, 0xbe1e0, 0xbdfe0 and 0xbd330. Tests cover six mounting directions, four angles, white and black surfaces, first and last connections, brush attachment, P2C and VMF. The opaque top is 128 by 128 by 2 with a 2-unit rear bevel. Final in-game clearance needs testing. The DLC lacks four retracted glass meshes, so the preview uses the available glass mesh at the same angle.
- The right panel controls rail extents, piston levels and panel angle. Direct 3D handle drags and animated motion are outstanding. Linux build, eight standalone tests and the SDL offscreen client passed. In `~/puzzlemaker_bins/offscreen_2j7ifdp2/` the platforms screenshot, save and export cover a four-tile track with 384 units of travel, a raised two-level piston and a 30-degree panel after reload. The original instances are still needed to compile this map.

## Glass and grating

ELF 0xbe2f0 and 0xbe3d0 link three extents to the anchor. The editor supports independent left, right and upward distances, copy, rotation and material changes. ELF 0xc09b0 supplies the collision masks. Export follows 0xc04d0, 0xc00f0 and 0xbf900 for per-tile clip instances and half-unit sheets with quarter-unit planes. Glass uses func_detail and the grating uses func_brush. Perimeter frame variants, neighboring panel intersections, the exact grating origin and direct manipulation of 3D grips still need comparison.

The x86-64 build and nine standalone tests passed. The first VBSP geometry test leaked at the angled panel because omitting its instance left the floor recess open. The isolated test now leaves that floor tile intact, omits external instances, and checks for a leak file as well as a nonempty BSP. VBSP produced three models and a portal file. The default exporter still cuts the recess. The instance-free shell also passed VVIS and VRAD. A first offscreen image exposed a hard-coded alpha value in the mesh submission. After correcting that, the 640x480 run in `~/puzzlemaker_bins/offscreen_d9vz07cj/` shows the wall through selected glass. Both exports contain four clip instances and eight textured faces. The grating was reloaded from disk before export.

## Paired doors and co-op mode

ELF 0xd9710 and Mach-O 0xb6f90 switch the enabled door, copy the transform and mirror the exit state. TransferConnections at ELF 0xd9400 and Mach-O 0xb7250 redirects the connections. The first and last input transitions use ELF 0xd81f0, 0xd8290, 0xd8330 and 0xd83d0. A newly connected exit now starts closed. StartOpen and the cooperative StartLocked are inverse properties. Selecting either door exposes a chamber-wide mode control. Both doors change in one undo step and the active entry door determines the Coop flag on edits.

The Linux x86-64 build and all nine tests passed. Model tests include preserving manual overrides when adding a second input, deleting the last sender, switching in both directions and rejecting incomplete pairs. The run in `~/puzzlemaker_bins/offscreen_953w9nn7/` clicked the exit and changed modes, checked solo and cooperative saves across undo and redo, then loaded and exported both. The button moved from receiver 1 to 4, with start_open 0 in solo and start_locked 1 in co-op. This checks editor state only. Door variants, in-game behavior and joining a multiplayer session need further verification.

## Shortcuts and camera

The inventory now extracts keybindings.tsv from the constructors at ELF 0x44370 and Mach-O 0xe81d0. All 64 rows match by action, label, Qt key and modifier. The control modifier accepts Command as described above. The editor now handles K for connections, C and Ctrl+D to duplicate, Ctrl-drag copy, Backspace, Shift+F9, WASD, QE, RF, Shift-drag panning and Home/H. Shift+R for the local quarter-turn control and Ctrl+Y are extra shortcuts. The P action uses Mach-O 0x12e2e0 and 0x10490 to set the selection white only if it was entirely black. O inverts the individual tiles and the square brackets select either state. The right panel explicitly uses O. Cursor depth, volume selection, numbered slots, Tab, F11, continuous key motion and the remaining developer shortcuts are open.

Linux build, standalone tests including mixed portal states, and SDL offscreen tests passed. The NO_STEAM test-only key command uses the input system to resolve key names and sends the same pressed and released callbacks as the VGUI frame. The run in `~/puzzlemaker_bins/offscreen_5e8gck_w/` used K to wire the exit, W/E to pan and orbit (verified in the camera image), H to restore the view before selecting the exit and O on the wall selection. It did not synthesize physical modifier keys.

## Localized controls

Toolbar, surface commands, supported property names, enum values, selection names and hints now resolve the PuzzleEditor tokens from the shipped basemodui language files via IVGUILocalize. Variant selection for the mesh, name and creation sound is shared. Long strings are measured and shortened at the available width. English fallbacks remain for diagnostics and controls without DLC strings, including timer sound, manual grips and piston levels. Matching the original menu layout and interactive localization on other platforms remains open.

The Linux build and nine standalone tests passed, including the reflector cube subtype. The Czech run in `~/puzzlemaker_bins/offscreen_xs07kssm/` showed diacritics on the toolbar and item controls, and separate labels for the two door properties. Mach-O 0x12e1a0 and 0x12e240 confirm that adding solid tiles with + reduces the interior and - expands it. The follow-up Czech run in `~/puzzlemaker_bins/offscreen_h7fwo4pc/` expanded the wall with the minus key and checked its saved dimensions after undo.

## Fizzlers and laser fields

ELF 0xc7400, 0xc7db0 and 0xc7930 control two lateral handles. GetAllExtents at 0xcb1d0 and GetExtentsInLine at 0xc9450 walk through connected air. Each row has its own pair of mounting surfaces, even across a stepped floor or ceiling. Collision uses 0xcc990, the model uses 0xc9220 and export uses 0xcb780 and 0xc8f70. Cross-checks include Mach-O 0x9bbe0, 0x9bcb0, 0x9e820, 0x9ea10, 0x9efa0, 0x9f850 and 0x10fe70. The thin dimension of the field is local X. Each row spans 128 units along local Y and shares one controller with the other rows. Exact tie-breaking between openings, collision offsets, animation and behavior during play remain open. The laser preview uses selection_laserfield.3ds because laserfield.3ds is absent.

The Linux x86-64 build and standalone suite passed. Tests include blocked and stepped rows, rotation, P2C round trips and clearance for a pedestal button until the field turns through 90 degrees. VBSP compiled isolated geometry containing both fields, glass, grating and an angled panel into six models and eight entities without a leak. The separate shell passed all three compilers. The Czech run in `~/puzzlemaker_bins/offscreen_bf7by7gw/` expanded a fizzler to three rows, changed it to a laser field and reloaded the save. Each export had six endpoints, three triggers of the matching type and one shared relay. Screenshots showed the blue sheet and the red beams.

## Wheel zoom and map limits

CQP2EditorViewport::wheelEvent at ELF 0x127230 and Mach-O 0x12cbf0 uses one step per wheel event. Mach-O constants 0x18d268, 0x18d798 and 0x18d79c give 120 Qt units, a 0.85 distance multiplier and a 20 pixel threshold. In smart mode a smaller displacement keeps the previous target. A larger displacement or one exactly at the threshold chooses cursor on zoom-in and center on zoom-out. Control inverts the decision without changing the remembered target. The reconstruction uses the viewport's projected center and keeps the existing local camera limits. Matching the original camera constraints and transitions remains open.

CEditorUIBudgetBar::FrameUpdate at ELF 0xa4c70 and Mach-O 0x609a0 supplies four normalized fractions, their mean and weighted progress. The two existing client variables independently control the bar and diagnostic text. The display caches one VMF count until a chamber change. The bar uses a warning color above 70 percent of any limit and an error color above 100 percent. The original warning icons and text layout remain open.

All ten standalone tests passed on Linux x86-64, including zoom direction, the exact threshold, Control, each resource fraction, weighted progress and overflow. The first Czech run in `~/puzzlemaker_bins/offscreen_yu48w2w_/` exercised OnMouseWheeled. Its selection screenshot shows six fractions and its center, pointer and return screenshots show distinct targets and a return to the initial view.

The follow-up run in `~/puzzlemaker_bins/offscreen_j_rez0yi/` passed via the VGUI frame's documented OnMousePressed wheel path. The three camera screenshots again showed the two different targets and the return to the initial view. No physical wheel was connected. The complete Linux build and --check-content passed. The input hashes and regenerated inventory matched the baseline. The original FGD and p2editor instance files remain absent and the linked MacBook was unreachable at this check.

## Compiler data and nested instance paths

The MacBook reconnected. Four FGDs and 114 p2editor VMFs from depot 621, manifest 8786616599162249757, build 27196539 were copied with verified hashes to `~/puzzlemaker_bins/sdk-import/`. The Linux game has local symlinks for the four FGDs under bin and for instances under sdk_content/maps and update/maps. The latter is the current MOD write path for previews. No compiler data is tracked.

Before the path fix, VBSP could not find a known probe in maps/instances/p2editor when invoked on maps/puzzlemaker/0/nested.vmf. The lookup used Windows separators after normalizing the path to POSIX. The Linux build and ten tests passed after the fix. The shell test now compiles a nested preview with a local instance and verifies its target name in the BSP. The first full export with stock instances loaded all referenced files and produced 426 entities. VBSP returned 0 but left a leak file through the entrance recess. See stock-check/vbsp.log and stock-check/maps/puzzlemaker/0/stock.lin.

## Stock instance assembly and in-game button

Mach-O GenerateEmbeddingHull at 0xbf40 and GenerateEmbeddingHullSolid at 0xc670 skip adjacent cells of the same item. The exporter now builds four-unit beveled solids around the embedded volume, with cutouts for occupied cells. The first 368 brush bounds match the supplied newchamber.bsp after rounding and sorting. There are 188 full tiles, 65 faces per door and 50 faces for the observation room. The first sealed version still reported an areaportal leak. The hallway uses a floor origin but its frame needs the center of the aperture, 64 units higher. After that change VBSP emitted a PRT without a LIN. The earlier single backing brush is gone.

The temporary update/maps/instances link was removed. VBSP now searches the stock sdk_content tree via CONTENT, including when compiling outside the game directory. This VM uses only local symlinks for game/bin/*.fgd and game/sdk_content/maps/instances. Checksums are recorded in ~/puzzlemaker_bins/sdk-import.sha256.

The Linux x86-64 build and ten tests passed with the additional stock VMF check enabled. VBSP also accepted the re-exported coop, cube, platforms, glass, grate, laser and wall saves without leaks in ~/puzzlemaker_bins/stock-check/variants/. The coop, platforms and laser maps passed VVIS and VRAD. This does not verify multiplayer.

The Czech --preview run in ~/puzzlemaker_bins/offscreen_bbiefoe_/ built and loaded the full map via IProcessUtils. It produced 426 entities and 11 overlays. The test used setpos to view the chamber and sent Press to the pedestal on the local server. The game logged Add, SetTextureIndex(1) and Open at 4.33 seconds, then Subtract, SetTextureIndex(0) and Close at 8.53 seconds. Earlier test output missed Add because developer logging was enabled on the same frame as Press. The game still started in the elevator, which needs investigation. Other warnings include a missing template target, relay refire, commented instance outputs and a screenshot rename warning. The three JPEGs were saved successfully. Scripted inputs do not cover walking through the level with physical controls.

## Preview spawn and entrance walk

ELF 0xd8827, 0xd8c71 and 0xd8fc7 all read the same byte at 0x28b845 (g_bIsDevPreview on Mach-O). The developer VMF command clears it at 0xf4be3. At 0xf9bfb compilation sets it only for the preview. The entrance, elevator and exit now all receive $no_player_start 0 for preview and 1 for developer exports and published maps. The old elevator override disabled player_start_rl in previews.

The full Linux x86-64 build and ten standalone tests passed. The Czech run in ~/puzzlemaker_bins/offscreen_wn5xrsyq/ generated a leak-free map. Before any setpos command, getpos recorded the camera at (192,-96,64.03125) facing the open entrance. A scripted +forward moved it to (192,112.895073,64.03125). The entrance closed and the observation room light switched on. After moving the camera and sending Press, the game logged counter, indicator and door events at 8.80 and 12.90 seconds. All four JPEGs and the ordered event and position checks passed. The test stops short of walking to the button, pressing Use and leaving through the exit. Live publication is unverified.

## Gel trajectories and stock palette maps

A separate VBSP run for every palette slot in ~/puzzlemaker_bins/palette-check/ produced 32 PRTs and no LIN files. Inspection of the BSP entity lumps found $max_blob_speed in both speed fields of both sprayers on each of the four gel maps. The five cube maps also contain an unused cubedropper4-$indicator_lights texture target in the stock dropper. No corresponding parameter was found in the editor binaries or catalog. Its stock behavior still needs comparison.

ELF 0xdf4b0, 0xdf600, 0xdfa40 and Mach-O 0xc5d30, 0xc5b50, 0xc3400 use the paired splat's mounting face and a nozzle 48 units from the source face. Stream speed uses horizontal distance and acceleration 600. Bomb speed at ELF 0xdec10 and Mach-O 0xc3280 uses full distance and acceleration 300. Only wall bombs generate a trigger and target (ELF 0xe0359, 0xded80, 0x633a0). Mach-O 0xc6779 initializes CATAPULT_DIMENSION to 32 on all axes. Nonpositive fall distances are rejected instead of emitting a nonfinite speed.

The Linux x86-64 build, --check-content and all ten tests passed. The Czech run in ~/puzzlemaker_bins/offscreen_xxi2nd2i/ passed the editor scenarios including developer export with all three spawn overrides. The optional PETI_TEST_PALETTE=1 test checks all 32 BSPs and sprayer speed replacement. Its first run passed the palette checks but reported an EOF at the end of the script because it was edited while running. The unmodified base suite was rerun successfully in gel-final.log.

The wall bomb test generated an info_target at (448,448,0), a trigger and bomb at (48,448,192) and speed 392.173 for both launch keys. The BSP built with all three compilers in ~/puzzlemaker_bins/palette-check/. In a separate Czech offscreen client run the relay fired at 3.27 and 4.90 seconds, followed by ForceSpawn at 3.77 and 5.40. The two peti_bomb_121771 screenshots show blue gel on the floor. The engine reported a missing model name on prop_paint_bomb. No exact impact coordinates or live controller input were measured.

## Wall dispenser editing and trajectory guide

The wall tests at ELF 0xe0870 and 0xe1250 and Mach-O 0xc5990 and 0xc7740 require a lower target, more than one voxel of forward distance between mounting faces and no lateral offset. Mach-O 0xc78a0 keeps the wall dispenser when the moved splat stays in range. Otherwise a floor target selects the opposite ceiling. A blocked move now restores the dispenser's orientation and position together. Tests include rejection of an off-axis source, a wall-to-wall shot, a ceiling obstruction and a target at the nozzle height. This does not cover every extra collision volume behind the wall, ceiling splats or the live preview during an unfinished drag.

ELF 0xde680 uses the gel type to select the dispenser mesh. ELF 0xdf810 and Mach-O 0xc1dd0 draw a dotted arc when the wall dispenser or splat is selected. Mach-O 0x10a1e0 draws alternating segments of a 21-step parabola. The reconstruction uses normalized flight time and camera-facing quads. Line thickness and color still need retail comparison.

In the Czech offscreen client run in ~/puzzlemaker_bins/offscreen_agovv53u/, a palette drag placed orange gel. Two more drags moved the dispenser to (3,5,2) and the target to (3,2,0). The gel JPEG shows the orange nozzle, arc and floor splat. All 16 screenshot and saved-state checks passed, including the new assertions replayed against this run. The exported VMF compiled without a leak. Both info_paint_sprayer entities in the resulting BSP have PaintType 2 and min_speed and max_speed 387.298. The three reference hashes and all 118 imported SDK file checksums matched.

The Linux x86-64 build and final PETI_TEST_PALETTE=1 run in ~/puzzlemaker_bins/gel-placement-tests.log exited 0. This supersedes an interrupted retry. The run covered ten tests, 32 individual palette maps with stock instances, the wall bomb and button maps, asset readers, VBSP, VVIS, VRAD and the expected VBSP entity-limit status 2. A successful build alone does not establish playability of all 32 variants.

## Keyboard audit before follow-up edits

At 35cca80e the static comparison in ~/puzzlemaker_bins/keyboard-audit.tsv classified 35 of 64 bindings as matching, 2 as partial, 4 as different and 23 as missing. All 64 action IDs, names, Qt codes and modifiers were cross-checked against keybindings.tsv for both platforms. This measures source coverage, not runtime equivalence. Arrow keys currently orbit the camera. Ctrl+O and Ctrl+N have limited behavior under NO_STEAM. The missing entries comprise 14 editor, 2 game and 7 developer actions. Confirm the original dispatch for Tab, F11 and digits before mapping them. The constructor table alone does not establish how a command behaves.

## Keyboard dispatch and view switching

The constructor audit overstates missing digit actions. In the actual dispatch tables (ELF 0x1fe284 and Mach-O 0x12def8), all ten actions 37–46 go directly to the return path at 0x1376fc and 0x12dec6 respectively. Leave the unmodified number keys inert. Shift+8 still requests a connection. F11 (ELF 0x1257f0, Mach-O 0x12d6d5) cancels the pending action and issues a warning. The local warning points to the VMF console command. F11 does not invoke F9 or export. Tab (ELF 0x125820, Mach-O 0x12d7b1) cancels the action and executes puzzlemaker_show 0. Both precede the Ctrl guard because zero-modifier bindings act as fallbacks at Mach-O 0xe8135. The original border alpha transition remains open.

The Linux x86-64 build and Czech --keys scenario in ~/puzzlemaker_bins/offscreen__l2jf95n/ passed. Four P2C snapshots each retained the same single pedestal. The standard connection counts after F11, digits, Tab and undo were 0, 1, 1 and 0. The test clicks the exit after each keyboard sequence to detect a pending connection. It returns with puzzlemaker_show 1, checks the existing undo history and reloads the wired save. It exercises the VGUI callbacks, without testing physical keyboard delivery or game-side Tab bindings.

## Directional indicator strips and turns

The Linux export at 0x878a0 and 0xefc10 and Mach-O at 0x3c0b0 and 0xe0460 map V along the route, U across it. Each straight strip is 16 units wide, uses a quarter of the texture width and repeats once per 16 units. Mach-O 0x7740, 0x9640, 0x3a7f3, 0x3b890 and 0x10f730 distinguish the hollow corner and its plane basis. The exporter now preserves separate routes per sender, trims strips at coplanar right angles and shares a single ring and toggle at branches. A fold across wall planes does not create a ring. VMF tests cover all six faces, cutouts, polarity, shared paths, face IDs, dimensions, UV bases and overlay counts.

The Linux x86-64 build and ten standalone tests passed in ~/puzzlemaker_bins/antline-tests.log. The first Czech preview in offscreen_i2nfiymc recorded both door transitions but terminated with SIGSEGV after a concurrent rebuild of the loaded client. The cause was not isolated. Rerun the preview without rebuilding the client during play.

The separate Czech --preview run in ~/puzzlemaker_bins/offscreen_2dxjh9zb/ exited 0 with four screenshots. VBSP reported 12 overlays including nine straight strips and one corner at (832,448,0) targeting @button5_indicator. The test reads the BSP entity lump to check both materials on the named accessors. The player walked in from the entrance. The indicator texture and exit door switched together at 8.90 and 13.10 seconds. The blue and orange paths are visible in the closed and opened screenshots. The corner is too distant in those shots to establish the exact texture phase. The console still reported an unhandled Close input on the exit areaportal.

Original subvoxel routing, connector offsets, obstacle costs and merging of straight runs remain open. The half-cell router places turns at face centers. Trimming a full 16 units at a ring leaves an 8-unit gap between the edge of each strip and the edge of the ring.

## Selection cursor and keyboard depth

Actions 22–27 move the cursor relative to the camera. See ELF 0x127900, 0x127b40–0x1287f5 and 0x11b5a0, Mach-O 0x12e4e0–0x12f25c, 0x12fb40 and 0x12fd60. The azimuth is 90 degrees minus the local yaw (Mach-O 0x125450). The arrows use open ten-degree diagonal bands, whereas depth uses the exact diagonal angles. The vertical and depth axes switch when the absolute pitch exceeds 45 degrees. The negative-pitch branch at ELF 0x127fa0 and Mach-O 0x12e822 maps both first diagonal bands to (-1,-1,0).

The cursor starts on a picked surface. Arrows move it, Shift extends it, Alt moves its anchor and Shift+Alt translates both endpoints within the grid. Page Up and Page Down move in depth. A free cursor draws a wire box. Surface editing requires exposed coplanar endpoints. Full volume editing, arbitrary nonrectangular selections and the original cursor animation remain open. The gamepad D-pad still rotates the camera.

The Linux x86-64 build and eleven standalone tests including angle boundaries, modifiers, stepped walls and clamping passed. The Czech --cursor run in ~/puzzlemaker_bins/offscreen_fc4q8zzm/ used the VGUI callbacks to move right and down, invert portalability and extend the back wall at (2,5,1). The moved P2C opens exactly (2,6,1) on the new row. Page Down moved into air and the wall tool refused the edit. The screenshot shows the blue box in front of the opening. Page Up returned to the wall and the reverse edit restored the solid row while retaining the portal change. Reload succeeded. Modifier combinations were checked in C++ only.

## Textured indicator paths in the editor

ELF 0x873b0 calls DrawAntLine at 0x86bc0. The two texture lookups at 0x86e3b and 0x86f17 match Mach-O 0x3aeee and 0x3b01a. Mach-O 0x86e0 loads full, aperture and hollow in that order. ComputeAntLinePath uses type 0 on runs and type 1 at turns (0x3a8dd and 0x3a902). Type 2 adds an outline. DrawAntLine uses eight repeats per voxel, half-width 0.0625 and normal offset 0.01. The editor now renders the three PNGs in translucent passes outside shadow depth. It shares the VMF strip geometry and deduplication per sender, with the exporter still omitting brush cutouts. A shared segment takes the selection color of its first route. Retail selection colors, per-branch highlighting and subvoxel routing still need comparison.

The offscreen_d4r7o1av screenshots caught a transparent path despite a successful export. The three-channel Source Color constructor sets alpha to zero. With explicit alpha 255 the Czech offscreen_oyo97m_2 run exited 0 and showed the blue path from pedestal to exit in both frame and shadows JPEGs. All 16 screenshot and saved-state checks passed. This was visual inspection at 640x480, without pixel-level comparison to retail.

The x86-64 build and all eleven standalone tests in ~/puzzlemaker_bins/indicator-alpha.log exited 0 after the alpha fix, including all six face orientations, branches and brush cutouts.

## Staged save migration and recovery

The dispatchers at ELF 0x114330 and Mach-O 0x10da50 build a backup name from the current version on each iteration. ELF 0x114475 and Mach-O 0x10dbb5 save it before the indirect call at 0x1144d2 and 0x10dc76. The final save follows the loop. The five individual conversions correspond to Mach-O 0x10b840, 0x10bc40, 0x10bce0, 0x10bf40 and 0x10cec0. Matching Item, Voxel and Connection node names avoids treating unrelated sections as records. Type renames preserve existing properties. No additional subtype inference was observed.

UpdateSaveFileVersion now writes .p2c_9 through .p2c_13 as applicable before replacing the original with v14. Existing backups are kept to avoid overwriting recovery data. Unsupported inputs are rejected. Work stays on a copy until conversion and writing succeed. Direct ReadPuzzle upgrades in memory without writing to disk. The tests simulate failures at each write, reject an out-of-range voxel, and independently reload each intermediate text representation, including an escaped path, sparse item IDs and high-bit metadata.

The full Linux x86-64 build and all eleven standalone tests in ~/puzzlemaker_bins/upgrade-tests.log passed. The Czech --upgrade run in ~/puzzlemaker_bins/offscreen_4kebyzji/ exercised the My Chambers API through a NO_STEAM test command limited to its own fixture. All five backups and the converted puzzle were present. The original door IDs 7 and 2 were paired with 10 and 11. Reload and developer save preserved FileID 0xFEDCBA9876543210 and creation time 0x0000000100000001. The exported map compiled with VBSP, VVIS and VRAD without a leak. The BSP contained button3-button, doorexit1-counter and ten named indicator accessors. The v9 fixture is synthetic. Retail saves, Steam Cloud and the Workshop UI remain unverified.

## Compiler progress and cancellation

GetCurrentCompileProgress at ELF 0xf79f0 and Mach-O 0xf4b00 divides accumulated output length by 1300 for VBSP, 650 for VVIS and 7100 for VRAD. It returns ratio / (0.2 + ratio) for an active compiler. ELF 0xf7bac and Mach-O 0xf593d reference two newline bytes separating the captured streams. The local process uses combined stdout and stderr with the same 0x11 flags as Mach-O 0xf5332. Count the bytes as the pipe drains and include the two separators once per stage. This avoids holding a second copy of the complete compiler log. The estimate now increases across successive log lines, including when a tool restarts its own 0...10 counter.

The original cancellation entry points at ELF 0xfee10 and Mach-O 0xfad30 dispatch to the window. Mach-O 0xf0680 destroys the active tool processes. The reconstruction aborts and releases its single active IProcess, clears the progress and failure state and marks the preview stale. The editor can immediately start the same map again.

All eleven Linux suites in ~/puzzlemaker_bins/progress-tests.log passed. The compiler tests check the midpoint of each curve, increasing byte counts through 4 GiB, the three stock compilers and VBSP entity-limit status 2. In the Czech --preview run in ~/puzzlemaker_bins/offscreen__sf6m_w4/ the first VBSP was canceled via the Escape callback. The same chamber exported again, passed VBSP, VVIS and VRAD and loaded in the client. The four screenshots, entrance walk, ten indicator accessors and the 8.90–13.10 s door cycle passed. The test only cancels at the first stage. It does not exercise cancellation during VVIS or VRAD or the Steam compile dialog.

The final Linux x86-64 --check-content run exited 0 in ~/puzzlemaker_bins/progress-content.log. The three input hashes and all 118 SDK file hashes matched. REA binary_session reported open=false and cleanup_pending=false.

## Windows UI reference and native editor controls

The five supplied Czech D3D9 captures are under ~/puzzlemaker_bins/windows-ui/ outside Git. Their client area is 1890 × 1063. Idle, toolbar and palette show the same camera. The open drawer has a four-column, eight-row grid and a caption under the last row. File has nine commands in three groups. The VGUI implementation shares its scaled rectangles between painting and input. It uses the shipped palette PNGs, the eye icon from the packed VTF, and Portal 2 localization. The toolbar dispatches build, undo, redo and switch view. The co-op command uses the existing door conversion and history.

The full Linux x86-64 build and Czech --ui run in ~/puzzlemaker_bins/offscreen_0zayxxca/ passed. The SDL offscreen desktop capped a 1280 × 720 request at 1024 × 720, so the test requests and checks 960 × 540. Inspected idle and File captures. Clicking the File command, undo and redo saved Coop 1, 0 and 1. The 640 × 480 run in ~/puzzlemaker_bins/offscreen_ce0hntgj/ passed drag and drop, wall edits, undo, redo, item properties, save, load and export with all sixteen screenshots.

The menu and drawer reveal timing, pinning and typography remain estimates. Edit and Help only expose a subset of actions. The right-side property controls, dialogs and Steam paths still need parity testing. NO_STEAM Open points to the local load command. Screenshot capture alone does not assert pixel parity.

## Camera and default chamber corrections

Mach-O ResetTestChamber at 0x114ad6 sets azimuth 22.5 degrees, pitch 24 degrees and distance 39. ApplyMainCameraMatrix at 0x117dd9 takes a vertical field of view of 20 degrees. The same three reset floats are contiguous in ELF .rodata at 0x1fe4e4. The Source convention gives yaw 67.5 degrees. Center the perspective on the chamber pivot and keep drawing, picking, zoom and cursor directions in the same frame at all aspect ratios. Reprojected the input test gestures. Use the shipped subdivided floor textures.

The original InitializeDefaultChamber writes zero to all three portal bits at Mach-O 0xf2ec through 0xf42e. The 48-byte voxel records have X and Y strides 32448 and 1248. Decoding the offsets gives X 5..8, Y 5..6, Z 0..1 including the shared outer layer. The Windows reference independently shows a single dark floor row at the exit and a two-tile-high dark wall. The VMF test now verifies both the default black exit frame and the white one after a portal edit.

All eleven suites passed in ~/puzzlemaker_bins/ui-unit2.log. The full Linux build and Czech --ui run in ~/puzzlemaker_bins/offscreen_d2ku2yv3/ passed. The 640 × 480 run in ~/puzzlemaker_bins/offscreen_nji4yc12/ produced all files and passed rechecking after updating the undo expectation for the dark exit tiles. The smaller second reference view appears consistent with a 0.85 zoom step.

## Cutaway rendering and screenshot regression

The main pass now draws the cut surface at each boundary between visible and hidden faces. Two hidden faces contribute a dashed guide. The shadow beneath the room merges occupied columns into horizontal strips with interpolated opacity. It is separate from the existing shadow depth pass. Neither decoration participates in picking. Solo exit decals use the existing PNGs and the VMF overlay positions. The wall thickness, shadow profile and guide spacing are visual estimates. The observation-room glass, front door, ambient shading and antialiasing still differ from the D3D9 captures.

The Linux --ui test links a standalone JPEG reader with the host libjpeg development files in the private run directory. It checks all five captures, measures the chamber bounds, verifies the toolbar, palette, hover caption and menu transitions, and compares chamber pixels with a luma tolerance of 12. It centers one zoom-out step before the last two captures. This is a regression test for the reference views, not a byte match against the original images. The old framing in ~/puzzlemaker_bins/offscreen_0zayxxca/ failed this test as expected.

Czech 640 × 480 regressions passed in ~/puzzlemaker_bins/offscreen__vh3p1yr/ (sixteen captures and export checks), offscreen_dtgnsi9a/ (cursor), and offscreen_u2ywdw4q/ (keyboard). The keyboard test reported success and produced all four saves. Its enclosing multi-command shell returned 143, so a separate run is recorded below.

The Czech preview in ~/puzzlemaker_bins/offscreen_svj03ank/ passed cancellation, retry, VBSP, VVIS, VRAD, loading the BSP, the entrance walk and all ten compiled indicator accessors. The button opened the exit at 8.93 s and it closed at 13.03 s. The test uses a scripted press after positioning the player. REA reported open=false and cleanup_pending=false.

The separate Czech --keys run in ~/puzzlemaker_bins/offscreen_5j9zvaud/ exited 0. The final Linux x86-64 build and --ui run in ~/puzzlemaker_bins/offscreen_nb3juebt/ exited 0. The adjustable shortcut column kept the Czech game-view command visible at 960 × 540. The two measured bounds were (290,138)..(687,429) and (318,156)..(654,404), within six pixels of the scaled Windows bounds. Changed pixels above the threshold numbered 6388 for the toolbar, 23771 for the drawer, 144 for the caption, 3934 for the menu region and 0 in the chamber during the UI-only transitions. The three co-op saves retained the expected 1, 0, 1 sequence.

## Edit and Help menus, volume selection and deletion

The Linux menu routines at 0xa92c0 and 0xa9680 and Mach-O at 0x70550 and 0x70ba0 agree on the row order. Edit uses actions 8, 9 and 10 (Ctrl+Z, Ctrl+Shift+Z and Ctrl+A) with a separator before Select All. Ctrl+Y remains an additional redo shortcut. Connect, copy and delete are still available from the keyboard. Help sends home, hints, keys and wiki to the client's existing puzzlemaker_show_overlay_web_page command. NO_STEAM reports the missing overlay.

ELF ExecuteKeyAction at 0x137680 branches through 0x137b28 to SetSelectionAllVolume at 0x6a0f0. The opposite faces 0 and 3 include both end cells, even for a one-cell-wide chamber. The corresponding Mach-O path is 0x62a80, 0x12d78e and 0x23a70. RecomputeCaratBounds at 0xe0a0 and the normal initializer at 0xe7c1 use inward normals, opposite to Grid::Normal. The cursor now distinguishes a volume from a planar selection, trims the correct end of a depth span and draws the same bounds used for deletion.

LoadItemData reads OccupiedVoxels/Anchor with a default of 1 at ELF 0x97ebc and Mach-O 0x4df27. The store at 0x4e19c writes the byte read by IsBoundIntersectingWithAnchorPoint at 0x2e270. Item highlights and deletion test the rotated anchor positions inclusively. For procedural volumes without script voxels we use the parent position. Per-class procedural anchors, the extra per-voxel contacts in SetVoxelTo (Mach-O 0x24690), and exact behavior when deleting a surface still need comparison. A deletion that would leave a surviving item unsupported is rejected atomically.

Delete and Backspace remove eligible items, their linked droppers and extents and enclosed solids in one history entry. Both door pairs and the observation room remain protected. The remap drops dangling connections and refreshes connection counts. The model tests cover reversed and invalid bounds, partial selection, rotated anchor masks, protected items, shared portal bits, failed validation and grouped undo and redo.

REA saved 14 evidence records in ~/puzzlemaker_bins/rea-selection-ui.json, including Linux menu strings ev_6fb639da0d19735d0a9d5d299f216c815d2c8cc4f3b0b3433826356db44d8676, Mac menu strings ev_a4760d911f9de47ebe0f849bf86d5bec97c0be45a0ff1fdd1d510d1a29f478ad and Linux anchor keys ev_5b4d4faedd7629154648522d2cf54efb0ac375d5f5f833b1ca5cd9888b7b51d6. Final binary_session reported open=false and cleanup_pending=false.

The first extended keyboard run in ~/puzzlemaker_bins/offscreen_8qg_h9nb/ reached the unsaved-changes prompt. Developer saves intentionally leave the dirty flag set. The test now reloads the restored chamber before exercising Esc and exiting. The Linux x86-64 NO_STEAM build and Czech --keys run in offscreen_rd5a_0ux/ passed. The captured P2C contents matched before deletion, after Undo and after Esc, excluding only Timestamp_Modified. Redo restored the complete deleted state. The same comparisons passed on the earlier captures in offscreen_oowcxccz/ and offscreen_y6nlw2j6/. The Czech --cursor scenario passed in offscreen_oxa29eod/. The test selects through the Edit menu. Physical modifier input, glow quality on a GPU and live Steam overlay navigation remain unverified. The Steam-enabled menu and input translation units passed a Linux Clang syntax check.

All eleven standalone suites in ~/puzzlemaker_bins/selection-regression.log passed, including asset decoding, save upgrades, VMF export, the map compilers and expected VBSP entity-limit status 2. The Czech --ui run in offscreen_xc9dji2b/ passed all five reference views. The measured chamber bounds matched the previous run and no chamber pixels exceeded the tolerance during UI-only changes.

## Right-click dispatch, context sections and volume tools

ELF viewport slot 19 at 0x125520 dispatches through 0x1254a0 to 0xac6e0. Mach-O contextMenuEvent 0x12cb70 calls ShowContextMenu at 0x71110. The block at 0x71249..0x71376 creates a background menu or stacks the item and surface sections. CreateBackgroundSubMenu at 0x71390 uses actions 8, 9 and 10. The item section at 0x71960 puts connections before properties and deletion last. The surface section at 0x72270 uses the portalability checkbox, a separator and actions 14 and 15. REA string evidence ev_cff377af3927061a98fff1e87da53fa5e0b38017bcfa3a0820d1246faff83fe0 and ev_137c5feabf4e34b80da226e5fe524b30cc3b87526d823ff90c11553f32087edd matches the localized labels.

Right click now picks a target, preserves an existing range under the pointer and opens the corresponding menu. Right drag orbits, Shift pans and the middle button still controls the camera. The four-pixel drag threshold and menu geometry are estimates. Connections can start at either endpoint. The disconnect list shows individual logical links and excludes partner handles. Inline property cycling, the separate right-side panel and replacing a menu with its connection list are interim UI choices. Original property flyouts, connection visibility, animation and controller navigation need follow-up.

SelectionSolid (Mach-O 0x12e1a0) rejects filling the whole volume. SelectionVoid at 0x12e240 uses DeleteSelection(false). The volume path uses inclusive bounds, validates the resulting chamber and records a single history entry. Automatic shrinking via FixUpWorldSize and all distinctions between voiding and DeleteSelection(true) remain open. Volume portalability uses six sides per voxel including hidden faces (0x104e0, 0x27250 and 0x27520). Invert updates each shared physical plane once.

The Linux x86-64 NO_STEAM build and Czech --keys and --context runs passed in ~/puzzlemaker_bins/offscreen_edrnzo63/ and offscreen__s_i3ckp/. The latter captured seven views and checked a wall toggle, carving to 8 × 7 × 4, a pedestal timer change from 3 to 4, connecting the exit, removing the link, restoring it through Undo and applying a volume toggle. All eleven standalone suites in context-test.log passed, including volume fill, void, invalid bounds, mixed colors, inversion and positive boundary planes. The hidden scripted mouse helper accepts right and middle only in test mode. Physical input remains unverified.

## Connection visibility, P2C metadata and paired signage

Linux 0x787ea and 0x7d5cd reference the exact key ConnectionVisiblity at 0x1f71f0. Mach-O SaveExtraData 0x332ad and LoadExtraData 0x33348 use the same spelling and default 0. The value is stored once per item as a fixed-width three-state enum. Mach-O 0x3b680 takes the larger of the endpoint values. At 0x39545 value 2 suppresses the path and at 0x3963f value 1 branches to signage. The property menu at 0x73250 exposes antline, signage and none with the original localized tokens. The popup replaces the previous section while choosing a mode. Nested flyout placement remains open.

The preview and VMF writer share a layout based on ConnectionPoints in editoritems.txt. RecomputeConnectionPoints at 0x32727 scales by 0.125 and subtracts 0.4375 in local tile coordinates. The material and texture lists at 0x7894 and 0x88d3 pair ten shapes and 0x96d0 cycles their indices. ExportIndicatorSignageOverlay at 0x3c6df uses 32 × 32 Hammer units. The current placement picks an exposed point by priority and skips duplicate centers. Full connection group allocation, local offsets on movable components, collisions, automatic fallback for unroutable antlines and exact sign placement in crowded chambers still need comparison.

The first Czech --context run in ~/puzzlemaker_bins/offscreen_kybyu7ba/ caught a missing exit-side overlay. The embedding hull replaces the removed brush around a recessed door. Export now tracks the hull's restored face IDs. In offscreen_yrfbp75g/ VBSP compiled both exports without leaks. The signage BSP had four overlays, two exit pictograms plus two matching signs with one supporting face each. The hidden BSP had only the two exit pictograms. Both retained the exit counter. The integrated --context run in offscreen_tn6bqabl/ repeated those checks and verified the P2C reload. The ordinary editor scenario in offscreen__gsyfre_/ passed all 16 view and export checks. Its shell handle expired, so the assertions were replayed on the saved outputs.

Linux x86-64 NO_STEAM passed all eleven standalone suites in context-visibility-final.log, including VMF, P2C, 188 meshes and 192 textures. Czech --keys, --cursor and --ui passed in offscreen_yp5j7_my/, offscreen_349653kq/ and offscreen_tqs5jj7z/. The seven touched library translation units also passed Clang syntax checking without NO_STEAM. The Steam SDK runtime library was absent from both local default locations. No Steam-linked runtime test was performed.

REA string evidence for the metadata key, localized modes and material names is ev_09d873a62feac570983fe9d00a2186c3b9b39476dd79b4ad9eaca8119e89d548, ev_4ca071975b9910ed1a37b6e694c47badf2de8d3a7695cd07a091f1af5ac9d022 and ev_675e5a770ee2ef291491a85aa96c42eb2fbc8fac491b18e3c99a7f862e132067. REA saved 19 evidence records in ~/puzzlemaker_bins/rea-context-visibility.json and reported open=false and cleanup_pending=false.

## Context flyouts and LCD timer

The parent context menu now stays open while a child is active. ELF 0xb6c30, 0xb6eb0 and 0xb70aa and Mach-O 0x81270, 0x80cd0 and 0x80e10 give a 0.3 s hover delay and immediate activation on click. Crossing a sibling starts a 0.3 s close delay. Entering the child cancels that delay. Mach-O 0x81160 positions the child at the row top, preferring the right edge and flipping left or upwards when needed. The native version additionally clamps to the screen. The 0.15 s width reveal uses VGUI clipping and finishes on entry. The stock width calculation and exact animation curve still need comparison.

Mach-O 0x74490 and 0x63220 use explicit indices for property choices. The menu now offers localized cube, floor button, gel, flow, barrier, field and angle choices. Hovering over visibility entries previews the checkmark without modifying the chamber (0x63cf0, 0x63ce0, 0x63d20). Removing a connection uses its original index. Hover feedback on the 3D connection is tracked separately.

CEditorUITimerItem::ButtonClicked at ELF 0xb7450 and Mach-O 0x83020 skips from zero to three and back, saturating at 30. Mach-O 0x82970, 0x829c0, 0x82bf0 and 0x82d60 give the two digits, disabled dashes, two 24 px buttons and 54 px row. The menu uses the stock palette LCD textures. Mach-O 0x56370 and 0x55f70 map editor sound indices. Audio playback remains unverified under -nosound.

REA recorded ELF ranges ev_127c0901984994c181f787814bffe683700fa7d68bc9b9c6820297124c45f0e3 and ev_aca2981bebcf016bc79c3b288419bb039310cea324ab1e0671ce86fd2c9ab383, menu textures ev_bd5b4e69f18d9827390d21690a2ded781e897075597f9cbc9b79ed04010be782 and ev_3391feb973cf7fe06f5a9e18ea47d3d2e06f283a0faece4677defb99a3726c74, and sound names ev_88dfff629b2057e87a2bdac6e515705435b54b3ad2a891c37a109b3e3fa815a7. The bundle ~/puzzlemaker_bins/rea-flyout.json contains 27 records. The final session check returned open=false and cleanup_pending=false.

The Linux x86-64 NO_STEAM build and Czech --context test in ~/puzzlemaker_bins/offscreen_noun7db5/ passed. The script checked 3 to 0, repeated decrement, 0 to 3 to 4, saturation at 30 and back to 29, and exported $timer_delay 0. A direct sphere selection updated both cube and dropper to type 3 and survived reload and VMF export. The visibility hover left the P2C unchanged, then selection, disconnection and undo passed. Czech --ui in offscreen_3ux9n9if/ and the full default scenario in offscreen__yr0z2q5/ passed. All eleven standalone suites passed in flyout-regression.log. Both UI translation units passed Linux Clang syntax checking with Steam enabled. No interactive platform or Steam runtime comparison was performed.

## Per-connection highlight in the removal menu

Mach-O 0x637b5 and 0x63a65 set and clear the highlighted flag at +0x6c via 0x3b500 on entry and exit. ELF CEditorItemConnectionAntLine::Render at 0x873b0 reads the same flag at 0x873d3. Initialization at 0x379cb and 0x379d5 and Mach-O 0x3daa9..0x3dada agree on normal RGBA (77,238,255,225) and highlighted (255,148,0,225). Mach-O 0x3ac62..0x3ac83 confirms byte order. Signage uses white modulation at ELF 0x87029 and Mach-O 0x3b172. REA confirmed the ELF render range 0x873b0..0x874d5 in ev_dd44b70285b5038a1b3e4347f865b46d70af909f9cf50a4fee7e56a624273efd in rea-flyout.json.

The viewport now samples the hovered removal row's original connection index for each render. The highlight is transient and requires no history entry, route invalidation or P2C changes. The test in ~/puzzlemaker_bins/offscreen_smd_zz8p/ sampled too little visible path to detect the change. Moving the button away from the exit leaves a longer stretch outside both panels. In offscreen_fdw5z_85/ and the integrated Czech --context run offscreen_p5je60p2/ the RGB comparison found 70 pixels shifting toward orange and all 70 returning to baseline after leave. Substituting the leave frame for hover correctly failed the check with zero changed pixels. The --context scenario now uses the same host libjpeg development dependency as --ui.

This covers a single routed link. Shared runs still have a single owner in LayoutIndicators. The separate heart animation on opposite endpoints in 0x635f0 and 0x63700 remains open. Multiple overlapping links, physical input and timing on a GPU still need comparison.

The Linux x86-64 NO_STEAM build, Czech --context and --ui (offscreen_cbwrw8pn/) and all eleven standalone suites in link-hover-regression.log passed. Clang also checked editorchrome.cpp, viewport.cpp and puzzlemaker_internal.cpp with Steam definitions enabled. The x86-64 Steam runtime library was absent from the workspace.

## Connection heart models and sequence playback

The new baserenderable.cpp uses the IMDLCache and IStudioRender interfaces supplied to Connect. It reads Renderables/ConnectionHeartSolid from editoritems.txt and resolves the model stem to models/props_map_editor/heart.mdl in the installed DLC2 VPK. The stock v49 model has 27 bones and six sequences. No model data is embedded in the library. CStudioHdr, Studio_CPS, IBoneSetup and Studio_BuildMatrices handle sequence metadata, poses and transforms. The viewport owns the model reference and releases it on shutdown. No animation state goes into history, P2C or VMF data.

Linux CEditorItemBase::RenderIcons 0x78650 calls CBaseRenderable::Render 0x60ed0 twice. The second object is the connection heart at offset 0x160 in the i386 layout. Mach-O 0x2bd5e initializes facing mode 1. ELF 0x61063 and Mach-O 0xa432 both give a wall offset of -0.45 along the item up vector. ELF 0x60fc9 and Mach-O 0xa48a select the always-visible depth mode. CPuzzleModel::SetupBones uses a scale of 1/128 at ELF 0x109199 and Mach-O 0x10499c. Mach-O GetAnimationInfo 0xfc900 reads Studio_CPS and the loop bit. The animation controller at 0xa740 leaves a queued loop through the nearer cycle boundary at triple speed.

Mach-O 0x636bd and 0x636d5 show and then idle on the opposite endpoint. Entry at 0x637ec queues happy idle, leave at 0x63a9c queues idle, hide at 0x63bab queues close with a completion callback. Click at 0x63920 queues break before removal. EndConnectingItems 0x5517c plays success on the picked target. The six stock sequence indices are 2, 0, 5, 3, 1 and 4 respectively. Break has no explicit hide callback in the reference. The reconstruction retires the transient instance after the final break frame. The connection menu and icon renderer share the input-first rule verified at 0x7352d..0x7354c and 0x7369d..0x736b6. The menu preserves individual row indices for standard and polarity links to one item while showing a single heart. Multiple simultaneous hearts and interactive timing remain to be compared. ErrorState and general MDL support for chamber items remain open.

REA recorded the ELF RenderIcons, Render and SetupBones function ranges in ev_b87a70b68b950c5106f8f71d927d8956c769dfe291d45b907e1a8ff9f0683eea, ev_e93be9f0001ba7660db1a70d14388b60cd64d9998e0ff15b204bd4f97c0259d8 and ev_8c8180863eb4d379c6474f82bb1b48800fd852091c982fdc6e4c5d8fbf201f9a. Animation tokens and the renderable key are in ev_ac825e3763fb1e947a302c50552e66a680896f80491cb5f4ddfbbecb4af14ba1, ev_5d73d6623d153f03f5d45e9e27df640e82c61fb8100dd9a57999f85414d229a0 and ev_19c4db11b4c605b5320d91bd456c553e4e139ab7e2c017b2f3dae555e75fcf75. The six records are saved in ~/puzzlemaker_bins/rea-connection-hearts.json. Final binary_session returned open=false and cleanup_pending=false.

The initial Czech --context run offscreen_od8sfav3/ showed the heart over the opposite endpoint. The extended capture in offscreen_5_zogbjj/ covered success, completion, open, hover, leave, hide and break. The new image checks in offscreen_5369421l/ measured 84, 100 and 103 pink pixels on success, menu open and break, each returning to zero. The separate antline sample excludes the moving heart and restored all 70 changed pixels. The --ui run in offscreen_nonzn3nx/ passed. All eleven standalone suites in hearts-standalone.log passed, including expected VBSP status 2. Clang syntax checking with Steam definitions enabled passed for all touched library translation units and editorchrome.cpp.

The Czech default scenario in offscreen_7r9cam79/ passed. After consolidating endpoint selection, the final Linux x86-64 NO_STEAM build and Czech --context run in offscreen_4ajgkdev/ passed (87, 100 and 111 pink pixels returning to zero, 70 of 70 antline pixels restored). Replacing the success image with the completion image correctly failed the checker. All eleven standalone tests passed again in hearts-final.log, including the new mixed-direction and polarity ordering fixture. No Steam-linked runtime, physical GPU, macOS or Windows build was tested here.

## Invalid item feedback and starting states

The peti-items and peti-renderer obligations remain open. Linux OnUpdate 0x78500 and Validate 0x7da30 correspond to Mach-O 0x313e0 and 0x2e480. The five entries of g_InvalidStateData at ELF 0x28b7a0 and Mach-O 0x1e36a0 enable icons and export blocking for bits 0 through 3. Bit 4 only warns. The item menu displays localized position, goo, alignment and missing connection diagnostics. The existing placement pass can now collect multiple owners, including both endpoints of a displaced dispenser or faith plate. The stock catalog bans ceiling plates, so the ceiling-specific validation test overrides that one restriction. Wall pairs on the same normal fail position validation.

CheckValidStartingState at ELF 0x7d1f0 / Mach-O 0x31520 checks a standard activation input, total point and input counts, and StartEnabled, StartDeployed or StartOpen. With no standard wire the cube dispenser override (0xd6720 / 0xb56a0) requires both AutoRespawn and AutoDrop. Rail validation (0xea000 / 0xd2e60) checks Oscillate and StartActive. The alert model uses the three ErrorState sequence IDs from editoritems.txt with the same studio pose and camera code as connection hearts. The runtime queues show and idle on a new blocking condition, interrupts with hide on repair and coalesces sound requests by edit.

REA saved 11 static records in ~/puzzlemaker_bins/rea-errorstate.json including OnUpdate ev_470842a4245018e88bb35a4922ad680303b169f07aadec27e436fa0f6793377a, Validate ev_20c8c8cc3352c6717665707c130acfa8de6f2cd11d479b0575c6ee25b07446fc and context tokens ev_7727a8108f961a23e0d6ff618d8537c5e204992c6c5ecb1ad6ea05f1c5fc8d94. No binary session or cleanup was pending. Bit 1 has no independently identified producer here. Structural failures such as missing chamber doors remain global errors. Per-class checks, transient placement modes 9/10, sound timing and animated offsets still need comparison to a live reference.

Linux x86-64 NO_STEAM passed the Czech --errors run offscreen_8t8xla5c. A floating button failed export, dragging it to the floor enabled VMF export and undo restored the warning. White alert pixels measured 76, 0 and 98. The Czech --context run offscreen_17ijebu0 passed before the rail warning addition, including the three heart sequences and all 70 hover pixels. All eleven standalone suites in errorstate-final.log passed, including the rail warning, paired alignment and expected VBSP limit exit 2. Run the tests after the static archive is rebuilt. An earlier concurrent link failed during archive replacement. The headless run uses -nosound. Physical audio, proprietary Steam linkage and cross-platform runtimes remain unverified.

## Faith plate placement, flight time and trigger speeds

The peti-items, peti-p2c and peti-vmf obligations have additional local coverage. CItemCatapult::SaveExtraData / LoadExtraData at ELF 0xd3530 / 0xd3570 and Mach-O 0xb0880 / 0xb08d0 store CatapultHeight as a float, default 3. The ctor and copy path at 0xa92eb and 0xa9341 use the same member. A new floor or wall plate enters target placement (Mach-O 0xa95e7). Moving the target onto the plate or directly across it sets vertical alignment on both ends. See ELF 0xd32b0, 0xd3af0, 0xd34a0, Mach-O 0xa97a0, 0xa9be0 and 0xb18d0. A vertical target follows changes to the first opposite surface. The UI now uses Hint_Edit_41 instead of showing the internal target type.

The dotted arc uses 21 intervals (ELF 0xd0340, Mach-O 0xa9d70 and 0x10a1e0). GetCatapultSpeed (ELF 0xcfa30, Mach-O 0xaa4d0) accounts for the two mounting planes and the launch apex. Both export paths call it with two different modes. See ELF 0xd0fb8 / 0xd100d and 0xd1a90 / 0xd1ade, Mach-O 0xad1be / 0xad286 and 0xaec23 / 0xaecdf. Player calculations offset the target down by 0.25 voxel, with a separate divisor for vertical launches. REA records for speed ev_c9b39df208b94056a48a2860049d8b5fa1711af275d8167467f22a29560b4f74, adjustment ev_e6f8ca559369ec3f31d8b944d30ac20d6e126fb9ec5d91b0e6f41aad987474d5 and the CatapultHeight key ev_0364728718b92daf51e7fe50e1a4d79071ff08977a9392b34fcd8c24d63dfbd9 are in ~/puzzlemaker_bins/rea-catapult-launch.json.

Linux x86-64 NO_STEAM, Czech --catapult in offscreen_9mgf7311 passed. The plate stayed at (4,3,0) while the target moved to (1,5,0) and snapped to (4,3,3). P2C reload and VMF assertions checked both relays and the four speeds. All eleven standalone suites passed in catapult-speeds.log, including non-default height, missing height, volume edits, VMF and the VBSP limit test. Steam-enabled Clang syntax passed for the changed library sources. Launch behavior inside a compiled test chamber, target ghosting, specific trigger bounds and full parity with the original manipulator remain open.

## Interactive faith plate height grip

The selected trajectory uses the stock sphere from initializeGL (Mach-O 0x115cc1 / 0x115d13), the yellow tint at 0x11a4b1 and the 0.97 vertical view cutoff at 0x11a440. The handle sits at half flight time (ELF 0xd0060), or the vertical launch height. DragCatapultHandle (0x125c30 / 0x129dd0) intersects the mouse ray with the vertical plane facing the camera through the original grip. ComputeCatapultApexHeightFromHandle (0xd0690 / 0xaab40) recovers the apex of the parabola through the midpoint and both endpoints. Preview state remains outside the saved chamber until release. One history entry restores both the height and the speed.

REA saved five FDE records in ~/puzzlemaker_bins/rea-catapult-handle.json, including ev_6deee616559c6d36a39340faa258baff1f41d53b0e72f72a295a45591cd19a78 and ev_010c394a5f6adbebbb70404a1c7f6be120343fc1810fa85579619219569ad9d6. Czech Linux x86-64 --catapult in offscreen_6mknb_5z passed the placement, mouse drag, P2C, undo, VMF and VBSP checks. The four captures had 0, 92, 83 and 93 grip pixels. The --context regression in offscreen_spo837yf passed all previous tests. PETI_TEST_PALETTE=1 passed all 32 map builds without leaks and all eleven standalone suites in catapult-height-palette.log. Steam-enabled syntax checking passed. The default build still requires an unavailable Steamworks 1.53a libsteam_api.so, recorded in catapult-steam-build.log. Local runtime tests used --no-steam.

Picking uses a 0.18-cell radius around the sphere. Exact original hit tolerance, shading and drag cancellation on a physical controller remain unverified. Reference footage of these gestures and a comparison of flight in a playable map are still needed for a parity claim.

## Faith plate trigger export and compiled geometry

CItemCatapult::Export (ELF 0xd24d0, Mach-O 0xab260) compares the vertical height in map units with 56. Lower launches have a fractional point target. At and above the threshold, the primary trigger targets a disabled helper. The primary enables it and the helper disables itself after firing. Angled shots use the target mounting plane. The ceiling path has a helper with an explicit target, although the stock catalog forbids ceiling placement. The export path shares its geometry with the budget counter.

The trigger writers at ELF 0xd0cc0 and 0xd1910 correspond to Mach-O 0xaca40 and 0xaea50. The 16 × 48 × 8 dimensions at 0xb1129 feed GenerateInvisibleTriggerSolid (0xd450). GenerateRectangularSolid (0x8cbe0) starts at the top face and subtracts the full thickness. ComputePlanePoints (0x8d060) applies the second dimension along GetForward. The brush centers sit 4 and 56 units along the mounting normal. Four REA records in ~/puzzlemaker_bins/rea-catapult-triggers.json include ev_47427149a0ee90e4431ee2f6be30afa84afc499b14268d0d59441ef6e1ce1960 and ev_0573df78afce8bb6d8d68665166e3dc5311e8205f2c74743a6096f10734d5739. Session closed and no cleanup pending.

Czech Linux x86-64 NO_STEAM --catapult in offscreen_ws652fdb passed both VBSP builds. LUMP_ENTITIES preserved the targets, both speeds, initial states and outputs. LUMP_MODELS confirmed local bounds of ±24, ±8 and ±4 for the unrotated plate. All eleven standalone suites in catapult-bounds.log passed, including 55.5 and 56 unit shots, rotation, wall origin, brush budgets, VBSP, VVIS, VRAD and the entity limit exit code. The Steam-enabled syntax check passed.

The new --catapult-preview script places and aims a plate, reloads the chamber, compiles it with VBSP, VVIS and VRAD and moves the player above the plate. On the first run the old button test's cancellation requirement rejected the new scenario. After separating the checks, the saved plate and button logs both passed. The full retry in offscreen_db0uxbqe passed with 15 getpos samples and a peak view height of 503.18 units. At 6.27 s the server logged helper Enable, Disable and the straightup arm animation. LaunchByDirection multiplies the player speed by 1.5 for a vertical shot. The earlier button preview and the plate preview both log the environment_testchamber relay awaiting refire. This remains open. Actual angled and physics-object flights and a side-by-side retail comparison are still unverified.

## Steamworks 1.53a Linux build verified

The missing SDK dependency is resolved on this VM. The Linux x86-64 redistributable from the Mac's Steamworks 1.53a archive matches the extracted file and the copy in ~/puzzlemaker_bins/libsteam_api.so (416413 bytes, SHA-256 f495fa43e7174afb06fb90609528224c987da32cb32c3c335e9897d016e4480b). The two local build paths point to this file via untracked symbolic links. The build script checks file identity before copying so default discovery can reuse the same file through both links.

All 67 targets passed with --steam-api and again with no arguments. Logs are in ~/puzzlemaker_bins/steamworks153a-build.log and steamworks153a-default-build.log. The client includes PORTAL2_PUZZLEMAKER and PORTAL2_WORKSHOP, with g_pPuzzleMaker and peti::ExportVMF linked in client.so. The Linux loader resolved libsteam_api.so for the engine, launcher, matchmaking, client and server. This verifies build and linkage only. Steam login, overlay and Workshop operations were not exercised.

## Weighted indicator routing

FloodMap (ELF 0x89c70, Mach-O 0x39f70) rejects reversals and adds nine units for a turn. It keeps a single best cost per node. GetAntLineNode (0x67200 / 0x20460) uses eight steps per voxel. RouteConnection now charges eight per face hop plus the turn penalty and carries the heading around floor and wall folds. Equal-cost arrivals at the destination retain the first-direction preference so the preview's exit cutout stays clear. The original subcell graph, endpoint offsets, obstacles on individual surfaces and exact tie rules remain open.

REA records ev_1ab3112b85dee6b79990ec740654d1013cc71ac3e600089e848a852a7c27b67f and ev_958889f8c49843d3262d3e08d14a0f786b2217b98d17420179923250072bd9de in ~/puzzlemaker_bins/rea-grip-routes.json confirm the two ELF ranges. Use readelf FDE order for the REA offsets, as linux-ranges.tsv is sorted by address. The Steam-enabled Linux build passed in antline-weighted.log and all eleven standalone suites passed in grip-antline-tests.log. Regressions cover a route around a solid block, its single bend and the stock floor-to-exit path.

## Extent editing for platforms and barriers

- Piston start and destination handles use distinct cells and preserve EndHandle through reversal. The mounting normal, clearance, four-cell maximum and direction-dependent offsets follow ELF 0xe65b0, 0xe6ad0 and 0xe6ba0, Mach-O 0xcf560 and 0xcf180.
- Rail grips follow the local XY axes, lock to the first extended axis, and stop at a missing support or solid cell. Disabling oscillation retracts the rail once. See ELF 0xe78e0, 0xe7a80, 0xe7c20, 0xea610 and 0xeb4a0, Mach-O 0xd19b0, 0xd5f00 and 0xd6220.
- Glass and grating expose two lateral handles and height. Fizzlers and laser fields use the two lateral handles at the midpoint of the anchor row. Child angles orient forward along the drag axis and up along the pane normal. See ELF 0xc62b0, 0xc70d0, 0xcea90 and 0xcedb0, Mach-O 0x99f00, 0x99ff0, 0xa5c80 and 0xa6180.
- REA verified the ELF ranges in ~/puzzlemaker_bins/rea-grip-routes.json, including ev_3241795a23f5f9f65534c740bbfab3637b8ff56f8aba03fa98950bfbd41fabd3, ev_41ec2bd0f2d7dd8176a2fe0286e5b5b7446a88c105f35ce00ccef3d5651a6b9c and ev_7983c9df6a6566420a3f5a1332c0447ec513b5b6b63cb53750cb8eb2de800332. Native disassembly and the Mach-O symbol map supplied the behavior. No open binary or pending cleanup.
- Linux x86-64 Steam-enabled build passed in extent-grips-steam.log. All eleven standalone suites and all 32 palette VMF builds passed in extent-palette.log. Tests include reversal, direction locking, supports, blocked and stepped rows, rotated child axes, saved data and VMF export. The collision policy still rejects invalid drops instead of reproducing every original temporary placement state.

## Selecting and dragging handles in the viewport

The viewport draws handles for the selected item and tests the pointer ray against the corresponding selection_*.3ds triangles. The piston destination_arrow.3ds mesh needs a 1/128 scale to match its selection geometry. DLC2 provides black_white_unlit as a VTF in models/props_map_editor even though the catalog references a PNG. The material loader checks that location when the loose image is unavailable.

The eye-facing plane through the initial handle position generalizes the faith plate drag at ELF 0x125c30. The projected axis determines the cursor. Extents snap to whole cells from the starting geometry. Mouse release commits one history entry for the entire edit, including linked children. Escape discards the preview. The faith plate still uses a continuous height.

The Steam-enabled Linux x86-64 build passed in extent-material-steam.log. Runtime results under ~/puzzlemaker_bins/ use a separate --no-steam build in headless/ with SDL offscreen and Czech localization.

- --grips in offscreen_l11ceixh passed. The two piston drags set levels 1 and 3. Undo restored the lower level and redo restored the edit. The rail traveled 256 units, the glass spanned six panels and the field used four emitters. Escape preserved the previous field. The test checked P2C links, reloaded each save, exported VMF and built all four BSPs without leaks. No missing editor meshes or textures were reported. The four chamber regions changed by 1040, 545, 2189 and 1710 pixels.
- --catapult in offscreen_nt3vvyqw passed height, speed, undo, VMF and compiled trigger checks with the new picking path. The four captures contained 0, 92, 83 and 93 yellow grip pixels.
- --preview in offscreen_6y7jz4ub passed VBSP cancellation and retry, VVIS, VRAD, walking into the chamber, button indicators and the four-second exit door cycle. The log still reports environment_testchamber awaiting refire, missing axis_helper_thick.mdl and unresolved inputs including exit_door_areaportal on close.
- --context in offscreen_vtjh48nu passed menu and flyout interaction, volume editing, timer limits, link creation and removal, hover, visibility, undo and VMF export.

Piston property labels still fall back to English in the Czech UI. The grip screenshots verify movement, without establishing exact retail shading, animation, hit tolerances or controller behavior. Physical input, GPU, Steam services, macOS and Windows runtime checks remain open.

## Device state on connection changes

The first standard input switches off laser emitters, bridges, funnels and paint dispensers, or retracts stairs. Removing the last one restores the device. Fields only change on last removal. Paint dispensers propagate the start state to the splat. Manual overrides survive unrelated and polarity edits, and deleting a sender counts as disconnecting its wires even when item IDs shift. Tests also cover missing serialized input counts.

The Linux add/remove pairs are 0xdbe20/0xdbec0, 0xdd480/0xdd520, 0xed370/0xed420, 0xde400/0xde540 and 0xebdd0/0xebe70. Their Mach-O counterparts are 0xbd910/0xbda20, 0xbeee0/0xbeff0, 0xd9d50/0xd9e80, 0xc1560/0xc1710 and 0xd7db0/0xd7ec0. Field RemoveInput is 0xcd550/0x9c860 and paint OnPropertyChanged is 0xde820/0xc1810. The REA unwind evidence in ~/puzzlemaker_bins/rea-fields.json includes ev_325ce16337bf825fabdee0397600e2fe63c7972f5ac7baff0a65a9891d9f00bd and ev_b3638063a59771fef37c07d87e93c08fe1e50b79463ccb2341e585246013d8fd. Static disassembly supplied behavior. Linux x86-64 build and all eleven standalone suites passed in field-pass-steam.log and field-palette.log.

## Field brushes, editor rendering and timed in-game retraction

- ELF 0xc8130, 0xc8a20, 0x62ce0 and 0x63200 correspond to Mach-O 0xa30a0, 0xa41a0, 0xcd20 and 0xd2a0. Long fizzlers have two 64-unit ends and one center strip. One-cell fields keep one solid. Both broad faces use the same material, with a direction-dependent L/R swap. Laser brushes hide the four narrow sides. The base emits six commands. The model names repeat the owner ID after the endpoint suffix at ELF 0xcbc16 and 0xc924f.
- RenderPlanes at ELF 0xc9b00 and Mach-O 0x9d240 provides the anchor gradient, state colors, selection strips and row outlines. RenderTranslucent (0xcb4e0/0x9eca0) draws additional emitters with alpha 100. RenderHandleLines (0xc9a70/0x9cd60) and DrawLine (0x110ef0/0x109040) use a screen-space width at each endpoint. The plane itself has no timed animation. Laser endpoints still use the selection mesh fallback. Exact retail hover, ghost, lighting and animated model parity remain open.
- REA verified the ELF function boundaries in ~/puzzlemaker_bins/rea-fields.json including ev_db6dc1b940e43c891bedfbf884584a72a3ad0b397b514586a5cf1836fb2ddeaa, ev_36d4fa5402252c251b8047ea5631869472026e54c44a29deab0b3a2415979874 and ev_5a04253cd2aa9119444e701b21f8fb47aae980c46ee72eda3ce78dbbc97171df. The Steam-enabled build passed all 67 Linux targets in field-pass-steam.log. All 32 palette maps compiled without leaks in field-palette.log. Czech --grips passed in offscreen_9ki5wral.
- The first --field-preview script missed the collapsed drawer and the second expected lowercase animation names. After correcting both checks, offscreen_ld12c7l1 passed. The mouse script creates a two-row fizzler, switches its state and type, wires a timed button and reloads the P2C. VBSP, VVIS and VRAD produced a playable map with two brushes and four emitters. Server inputs disabled both brushes at 4.70 s and enabled them at 8.90 s, with Close and Open animations at both ends. Pixel checks confirmed both rows disappearing and returning. The stock naming scheme shares relays across rows and duplicate inputs still report awaiting refire. The screenshots also showed texture discontinuities on the end sections.

## Texture alignment on exported fields

CExportPlane::Initialize (ELF 0xbb0d0, Mach-O 0x8b220) dispatches alignment 5 for fizzlers and 7 for visible laser fields. The texture basis starts on the world axes and rotates around V cross U. Vertical spans use 270 degrees for fizzlers and 90 for lasers. A Y span on a Z-facing surface uses 90 degrees. JustifyTextureUsingExtents mode 6 (0xbacc0/0x8aa90) fits one repeat on each broad face and aligns both minima. Fizzlers use 1024 texels. Laser fields use 512 with an extra 256 on V. Thin sides keep the ordinary world projection. The integer cardinal axes avoid trigonometric drift. Exact text formatting against original VMFs remains unverified.

REA retained 21 ELF range records in ~/puzzlemaker_bins/rea-fields.json, including ev_7c64b8dbebd3d21509e769db025944482ee464254fa24abd63640b42c6ed20b7 and ev_dd25e491294b4ccd80ded8feb598da3eafc17b619f35d94e3f6e1b26543463b6. The session reports open=false and cleanup_pending=false. No original binary was executed.

The 67-target Steam-enabled Linux x86-64 build in field-uv-steam.log and the eleven standalone suites in field-uv-linux.log passed. The barrier test covers both horizontal orientations, the fitted center and end strips and the laser half-repeat. Czech --field-preview in offscreen_ifm_dski passed the two-row button cycle and no longer showed rectangular patches at opposite ends. Replaying the added BSP texinfo checks on the saved outputs rejected the old mapping in offscreen_ld12c7l1 and accepted the corrected one in offscreen_ifm_dski. Only the vertical fizzler received this in-game check. Horizontal and laser alignment still need direct visual comparison with the reference.

## Routing indicator dots through connection points

This supersedes the earlier weighted search between tile centers. The editor, budget calculator and VMF writer now use the same per-connection layout from editoritemconnectionantline.cpp. No changes were made to the public IPuzzleMaker interface or the save format.

- GetAntLineNode and NeighboringSurfaces (ELF 0x67200 and 0x67570, Mach-O 0x20460 and 0x21850) use 8 by 8 dot centers per exposed tile. A fold takes two half steps. IsValidAntLinePosition (0x683e0 and 0x21470) tests inward-facing occupied quarters, the antline collision bit and goo. IsCollidingWith (0x7c2e0 and 0x31ce0) suppresses the link between intersecting endpoints. The editor reuses the generated placement volumes.
- RecomputeConnectionPoints (0x81790 and 0x32580) transforms interior and exterior leads. The rail override (0xe9900 and 0xd29c0) adds four points on each edge via 0xe91a0 and 0xd2260. ConnectItemToConnectionPoint (0x7f380 and 0x34910) promotes unused points in the selected group by one priority level.
- RecomputeAntLine, FloodMap and ComputeAntLinePath (ELF 0x89040, 0x89c70 and 0x889d0, Mach-O 0x39460, 0x39f70 and 0x3a3a0) search outward from receiver leads. The integer buckets pop equal costs newest first. Moving straight costs 1 and turning costs 10. CanCrossNode (0x87730 and 0x3baf0) distinguishes the two in-plane directions. Search state resets between links while occupied axes persist. An unreachable link can fall back to paired signs without changing the saved visibility or game I/O.
- DrawAntLine (0x86bc0 and 0x3ac50), AddAntLinePathSegment (0x88800 and 0x3b890) and ExportIndicatorDotOverlay (0x878a0 and 0x3c0b0) use one corner at the sender and each planar turn. Straight runs span coplanar tiles and split at folds. VMFOverlay (0xefc10 and 0xe0460) collects the backing side IDs in coordinate order via 0x118790 and 0x73d20. Export reverses the order of the runs while keeping the sender-to-receiver V axis. A single toggle drives the sender's named overlays.
- REA saved 37 evidence records in ~/puzzlemaker_bins/rea-antline-grid-final.json including ev_ec286e6504e9ef948bee8dc18a82f31c4a486f7d927a3cfc90983ab0a6f64eeb, ev_771d735eef93540941166be4c444eab982dff698fae2591b514551cbb045acd1 and ev_0e71bdca8d4d099adbd7186e05729f93c06db9f02cdddf036efe5eb9c13c0e2b. Binary session status was open=false and cleanup_pending=false.

The Steam-enabled Linux x86-64 build passed all 67 targets in ant-fine-final.log. The twelve standalone suites passed in ant-fine-final-linux.log including full instance assembly, VBSP, VVIS, VRAD and the expected edict limit exit code 2. A further VMF test verified automatic signage across a solid partition and preservation of the door output. An external deterministic probe in ~/puzzlemaker_bins/probe-items/probe.cpp checked 700 orientations and obstacle combinations. Every adjacent dot on 693 routes had Manhattan distance 16 in Hammer units. All seven suppressed pairs intersected.

Czech SDL offscreen runs used the isolated NO_STEAM copy. The preview in offscreen_07jn1elf passed compiler cancellation and retry, entrance walk, button press, door opening and timed closing. The BSP overlay lump retained four straight strips of 2, 17, 6 and 19 dots, three corners and valid backing faces. Closed and open screenshots showed cyan and orange along the same route. After adding pairwise collision suppression, offscreen_2byivrpv passed the context menus, visibility, undo and VMF checks. Hover changed 158 sampled pixels toward orange and all 158 reverted. The default offscreen_tumcwuod scenario passed puzzlemaker_show, save_dev, load_dev, export, undo/redo, co-op, platforms, barriers, gel and screenshots.

Open comparisons include the receiver checkmark and timer panels, sign placement at folded or obstructed edges, partial embedding hull side IDs and exact routing order in dense chambers. The test data establish internal consistency and playability on Linux. Direct overlay-by-overlay comparison against retail maps, hardware input, macOS and Windows builds remain outstanding.

## Receiver panels, signage and generated instance wiring

This closes the checkmark and countdown work from the previous routing milestone on Linux. Generated indicators live in layout and export state, outside the chamber and its P2C history.

- GetIndicatorPanelType (ELF 0x875f0, Mach-O 0x3b6e0) reads the sender delay. A nonempty delay other than "0" selects a countdown, except for a cube dropper with exactly one standard input. Untimed links use checkmarks at both exit types and on receivers with multiple inputs of the current type. GetInputCountForType (0x7a5f0 and 0x2d560) counts logical connections including hidden ones. Standard and polarity counts are independent.
- SignagePanel_t::Init (0x8a040 and 0x3dba0) takes the midpoint between two transformed dot centers. RecomputeConnectionPoints folds the two coordinates separately and advances both when the first sample is obstructed. A receiver shape beside a panel shifts outward by 32 Hammer units. Tests cover inner and outer folds, the 8 and 16 unit offsets at the seam, a blocked shape with its panel retained, a square spanning two flat tiles and stable priority after a group promotion.
- DrawSignage (0x87000 and 0x3b150) uses a 0.1125 voxel half extent and 0.02 normal offset. The editor draws the unchecked or timer texture and any matching symbol in a separate pass after the dots. A selected endpoint on a link with no visible indicators gets a three-pixel guide (0x8747a and 0x3abea). The editor invalidates the layout during extent previews and on cancellation.
- AddIndicatorItems (0x94f10 and 0x540e0) creates a toggle for each sender with standard or polarity outputs, including hidden links. Both shape overlays and dots use the sender's named indicator target (0x8800c, 0x8802b and 0x88042). CreateIndicatorPanelItem (0x880a0 and 0x3c9d0) supplies the plane orientation, timer flag and delay. The stock panel instance contributes 9 entities, 2 brushes and 12 sides. The toggle and panel relay inputs use the standard output. The timer only receives activation, while a checkmark gets both transitions. Generated IDs follow chamber objects, point lights, toggles, then panels. Deleted factory entries can leave gaps in retail IDs that the current compact chamber indices cannot represent.
- REA saved 46 evidence records in ~/puzzlemaker_bins/rea-indicator-panels.json, including ev_7f2440eb0cc90a471105772053b03763eec1741bbdfcc490f7a0d6bd71654f39, ev_8af7fa8d4d516ee6f1a6b8b02195401d0f295c114d7515429e042b61686e0beb and ev_71dddcd7e42605eaa2ac29b578b7c936048aa63bb76c506b0b01e7a8c8040195. Session status was open=false and cleanup_pending=false.

The Steam-enabled Linux x86-64 build passed 67 targets in indicator-panels-update.log. The isolated NO_STEAM Czech context run in offscreen_bwj837uv passed visibility switching, P2C round trips, editor hover and compile checks. The receiver panel and two named shape overlays survived VBSP in signage mode. A hidden link retained its door wiring and toggle without a panel or indicator overlays. All 158 sampled hover pixels returned to their original color.

The thirteen standalone suites passed with PETI_TEST_PALETTE=1 in indicator-panels-linux.log. VBSP assembled all 32 palette maps without leaks. The dedicated VMF run in panels-vmf-only.log also checked the new untimed map, including both input proxy destinations in the compiled entity lump. The expected VBSP entity-limit failure returned code 2.

- Czech preview offscreen_kx4i6vpj canceled and restarted VBSP, then compiled and loaded the chamber. Pressing the pedestal triggered indicator_panel11-indicator_panel.Start and @exit_door.Open at 9.00 seconds. The door closed at 13.10. Replaying the added JPEG check measured 272 of 273 pixels in the expected cyan, orange and cyan states. The older panel-free capture offscreen_07jn1elf failed this check with only 111 cyan pixels.
- The separate checkmark BSP from the VMF fixture ran with fast HDR lighting via ~/puzzlemaker_bins/ant-vmf/checkplay.py. In checkplay_fnnh_60n, triggering the pedestal's activation and deactivation relays reached indicator_panel9-indicator_panel.Check at 3.33 seconds and Uncheck at 4.93 seconds. Screenshots confirmed an orange check and cyan cross. This ran via relay commands, without a physical button press.
- Remaining work includes partial embedding hull faces, dense multi-wire comparisons with retail exports, exact IDs after deletions, physical controller and GPU validation, macOS and Win64 builds and online publishing.

## Embedding hulls, surface materials and overlay attachment

The peti-vmf obligation remains open. This pass covers the stock door, observation room, laser and faith plate recesses. The Linux ELF provided the function boundaries and control flow. The unstripped Mac binary supplied the second view and member names.

- GenerateEmbeddingHull (ELF 0x62500, Mach-O 0xbf40) omits faces adjoining the same item's occupied or embedded cells. The shell still has a tiled outward plane when another solid is behind it. ExportWorldSolidsForItem (0x7c620 and 0x33950) emits the shell before its explicit EmbedFace strips. Each strip samples the cell half a voxel along the normal, rounded away from zero at ties. The co-op exit tests the upper tile while the cap ID comes from the lower door anchor.
- GenerateEmbeddingHullSolid (0x621f0 and 0xc670), GenerateRectangularSolid (0xbbd70 and 0x8cbe0), Initialize (0xbb0d0 and 0x8b220) and JustifyTextureUsingExtents (0xbacc0 and 0x8aa90) give a four-unit bevel on stock pieces. The rear fits a full repeat of backpanels_cheap, the edges project squarebeams with U scale 0.15 and a 17 texel offset. The face normal selects the texture axes. Both full and partial solids use this path.
- GetSurfaceMaterial (0x66cc0 and 0x1f810) and GetGridTypeFromString (Mach-O 0x10fb10) distinguish 1x1, 2x1, 2x2, 4x4, 4x4_Checkered and default. HasSmallGridItem (0x6afd0 and 0x1f590) tests light panel mounts and both endpoints of every hazard row. VMFFace (0x6b230 and 0x167c0) uses black_wall_metal_002b beside goo even for horizontal planes.
- AddAdditionalFace (Mach-O 0x13ce0), GetAllFaceIDsForSurface (0x73d20 and 0x13d50), VMFOverlay (0xefc10 and 0xe0460) and the bounds walk (0x118790) explain why all strips in a cell receive the same overlay. The exporter now preserves spatial order between cells and insertion order within each cell. VMF tests cover four wall directions and a ceiling with each catcher supplying four extra IDs for the sender dot and its outgoing strip. Partial IDs can precede a smaller ordinary tile ID.
- REA saved 15 records in ~/puzzlemaker_bins/rea-embedding-hull.json, including ev_ee9ea4c434923b28ba37db9e721bb9cec4ef84241d76728d79a7c6df1d7b4352, ev_6f2cd28b66cb2382353121cd9e537f2bf371f5b03e8e7bd2580d31984eee1da3, ev_f4cff82c10320ed3f4e57c05240d89b7d0cb2c2d97872c54808dd19fc66b5228 and ev_744f340a456dbaf3a55bb2c16f82367ae021c3f9cb79becfe796b01242dae7a6. No binary session or cleanup remained pending.

Linux x86-64 with Steamworks built 67 targets in hull-final-build.log. All 13 standalone suites passed in hull-final-linux.log including VBSP, VVIS, VRAD and expected entity-limit exit 2. A previous run counted the new 90 degree beam projections in the barrier test. That test now checks the entity section separately. check_embedding_hull.py compares the 188 room blocks and 180 embedding brushes with newchamber.bsp, ignoring generated bevels and preserving multiplicity. The older offscreen_qxaypzj7 preview failed on 164 brushes. The new compiled fixture matched all 2,208 authored plane equations and materials. The three entrance corner brushes also matched texture projections to two decimal places. VBSP can remap unused texinfo, so this check excludes UVs elsewhere.

Czech SDL offscreen tests in the isolated NO_STEAM copy passed context menus, connection visibility and 158 restored hover pixels (offscreen_yuisr4cx), plus editor input, save_dev, load_dev, undo, co-op and export (offscreen_65uzc_a3). The plate test (offscreen_xg8ll2jz) passed aim, height, undo, vertical snap, P2C reload and trigger speeds. Each of the three pictograms in both the angled and vertical BSP referenced faces 1142 and 1143. Before this change each pictogram received only one of those faces.

Known differences remain. The retail overlay collector initially includes the lattice ID even on a removed wall. We only serialize references to emitted sides and allocate ordinary sequential IDs on hidden hull planes outside the usable lattice. Hidden sides of ordinary world blocks retain nodraw as seen in the stock BSP. The comparison does not establish identical VMF numbers, instance geometry, UVs on every face, liquid depth or lighting. The single-height versus multi-height goo material choice and column fill identified at ELF 0x61d30 and Mach-O 0xb740 remain to be implemented with the goo volume model.

The compiled vertical launch in offscreen_uy20xkzc reached a peak view height of 502.87. The launch animation and helper trigger activation and reset all fired. The final palette rerun in ~/puzzlemaker_bins/hull-verify/palette.log built all 32 maps using VBSP with the 1750 entity limit. Every map produced a BSP and portal file without a leak. The standalone VMF suite also passed with vmf.cpp and its test compiled with Clang undefined behavior traps, excluding vptr (hull-ubsan/results.log).

## Flooded chambers, liquid surfaces and trigger volumes

The peti-items, peti-renderer and peti-vmf obligations remain open. The ELF unwind ranges, disassembly and corresponding named Mach-O functions support these changes.

- FloodFillGoo and ValidFloodPos (ELF 0x74770 and 0x6abf0, Mach-O 0x27c50 and 0x27de0) visit the six neighbors through air up to the seed height. State 2 is the surface and state 1 is submerged. A higher source can replace a lower surface. CItemGoo::Flood and Validate (0xdb4c0 and 0xdb650) require an active, supported seed. Recomputing from the chamber after edits, history or load avoids serializing derived cells. All six faces of wet cells block antlines (0x683e0).
- Validate (0x7da30) distinguishes submerged items from invalid mounting. The editor allows repairs while HasErrors prevents compilation. Angled and clear hinges (0xbe280) and downward panes (0xc5c70) may touch state 2. Piston platforms (0xe50f0) test one step along local up from the occupied cells. Rail platforms (0xea000) test world up. Both need every probe to be wet to flag submersion.
- RenderGooSurfaces (0x74a60, Mach-O 0x27f70) tints the floor and exposed walls with RGBA (129,158,167,150). The top quarter of the surface row stays dry. The picker for CanAnchorOnGoo uses z + 1 (0x754c1, Mach-O 0x285e8) while the tint ends at z + 0.75. The opaque and translucent marker models both stay upright (0xdb1e0 and 0xdb280). Moving a cube dispenser stops the partner above liquid (0xd6500 and 0x6e420). Paint dispensers use the floor.
- VMFWorld and CreateGooSolid (0x704d0 and 0x61d30, Mach-O 0x14ca0 and 0xb740) export a brush per exposed column down to the local floor. The top has unit texture scale at 96 units above the cell base. Multiple distinct heights among seeds still on the surface select the cheap material (Mach-O 0x15310). ExportItemsToVMF, CreateGooTriggers and CreateGooTrigger (0x95280, 0x8ce30 and 0x61ac0) join continuous Y runs per Z and X, center the origin in the first voxel, and end damage and dissolve brushes at offsets 77 and 26 respectively.
- REA saved 23 records in ~/puzzlemaker_bins/rea-goo-volume-final.json including ev_7c48e0c366bd5ac0c973126727a8653a11842f41440760a7991f77f74b02adc2, ev_041d7a006c76d059bb2fe524cf8de9927047f15c68ab2d60f74e2acf2b5e7c2c and ev_14c2a1806edab9ebe8441f8a5e8931bc12cabd1f34cbf422a08e314195239c3d. No binary session or cleanup remained pending.

Linux x86-64 with Steamworks built all 67 targets (goo-platforms.log). The stepped pool test covers six liquid brushes and four trigger brushes, budget deltas, split rows, distinct heights, invalid seeds, movement, undo, redo and P2C reload. A separate volume test used Clang undefined behavior traps without vptr on a 25³ grid and a submerged tunnel. The palette goo chamber compiled with VBSP at 412 of 1750 entities and produced a portal file without a leak (goo-palette/compile.log).

All 14 standalone suites passed with VBSP, VVIS, VRAD and the expected entity-limit exit 2 (goo-platforms-linux.log). The pool test also passed with itemgoo.cpp, editoritembase.cpp, vmf.cpp and the test harness compiled with Clang undefined behavior traps excluding vptr (goo-ubsan/results.log).

The isolated NO_STEAM Czech SDL offscreen run at 640×480 (offscreen_hg8adah1, --goo-preview) changed 3,005 pixels toward the liquid tint. A palette drag selected (4,3,2) over a two-cell-deep column and created the dispenser at (4,3,5). The test saved and reloaded the chamber, compiled it through VBSP, VVIS and VRAD and checked all four brush model bounds and both dissolve outputs. The script fired the entrance relay to release a real cube. The first and replacement cubes received SilentDissolve at 8.60 and 11.33 seconds and both fired the autorespawn relay. In the next cell, the player activated OnHurtPlayer at 11.40 seconds and the view dropped from 361 to 14 units. The earlier ent_create probe produced a cube without a model and was discarded. This test does not exercise walking through the entrance.

The scoped REA obligation ledger ev_6ed7de3d76c6727946d07875238e904b768f9a73d8c9effd31d91158ade57f79 in ~/puzzlemaker_bins/rea-goo-with-ledger.json binds the three liquid obligations to source hashes. All three are implemented and open. Local tests do not establish original positive and negative case coverage. Compare intersecting basins and covered tunnels against original P2C and VMF pairs, and test cell-edge drags, marker blending and lighting on a hardware GPU. macOS, Win64 and live Steam were not run in this pass.

VBSP compiled all 32 palette maps at the 1750 entity limit. The batch received SIGTERM during map 29. The four incomplete maps were compiled again, then all 32 BSP and PRT files were checked for nonzero size and absence of leak files (goo-all/palette.log and goo-all/palette-resume.log).

## Glass and grating frames, pane cutouts and lighting

- RecomputeCollisionVoxels (ELF 0xc09b0, branch 0xc0b48, Mach-O 0x92f00 and 0x93083) skips solid cells within a span. The anchor must still be valid. Occupancy, picking, drawing and export now agree on these cutouts. The viewport uses the same border decisions for adjacent tiles (RenderFrames 0xc3c80 and 0x935a0).
- Export, ExportSurfaceBrushes and the brush writer (ELF 0xc04d0, 0xc00f0 and 0xbf900, Mach-O 0x96210, 0x96a00 and 0x96e30) emit named clip instances before the pane brushes. Each 128 × 128 × 0.5 brush sits 63 units behind the cell center. Gratings share an origin 122 units forward of the anchor center. Glass rotates its texture axes 45 degrees at scale 0.15 (0xbb600). Grating uses world axes at scale 0.25 (0xbb368).
- ExportAllFrames (ELF 0xc2280, call 0x9584b, Mach-O 0x97790) follows indicators. ExportFrame and ExportFrameEdge (0xc0ee0 and 0xbff70, Mach-O 0x97980 and 0x98dd0) use all eight stock left and right corner, straight, short and convex variants. Face ownership follows item ID and edges are shared by unordered face pairs (VoxelFaceHasBarrier 0xbf750 and 0x933d0, EdgeVoxel::GetEdge 0x99140 on macOS). The frame basis covers 24 axial rotations (0x115360 and 0x10eb20). A solid diagonal can require a convex cap even on an internal seam.
- Each anchor emits target<ID>-lighting at 128 × (cell + 0.5 − 0.45 × forward). The closest free tile to the extent midpoint wins, retaining the anchor on a tie and otherwise the first minimum in XYZ order (ELF 0xc1c18–0xc1e70). Entity budgeting follows the export path, adding 15 entities for an isolated single tile.

Linux x86-64 with Steamworks built all 67 targets (frame-final.log). All 15 standalone suites passed with VBSP, VVIS, VRAD and the expected entity-limit exit 2 (frame-final-linux.log). The frame suite covers orientations, lighting, counts, same and mixed materials, perpendicular joins, cutouts and restoration. Clang undefined behavior traps excluding vptr passed for the frame test with itembarrieranchor.cpp, editoritembase.cpp and vmf.cpp (frames/ubsan/results.log).

check_frame_props.py reads the compiled BSP v21 static prop lump v9 and checks models, origins, rotation bases and lighting origins against the stock instance templates. The paired 3 × 2 glass and grating spans matched 48 frame props, 12 pane bounds and 24 texture projections. The cutout matched 23 frame props including both convex variants.

Czech SDL offscreen at 640 × 480 with NO_STEAM passed --grips (offscreen_7wwqmqsy) and --frame-preview (offscreen_06v76k47). The latter dragged out a 2 × 3 pane, saved and reloaded the P2C, compiled and loaded the map and matched 24 frame props. After positioning the player in each lane, forward movement stopped at X = 495.97 against the expected clip boundary at 512 with a 16-unit hull radius. The adjacent open lane reached X = 649.10. A previous run stopped at the same coordinate and reached X = 653.97 in the open lane.

REA saved 14 ranges and the scoped obligation ledger ev_ee70d7a505bdfc1222a92e73a373e8580b0db885d16d273643416e66952c2462 in ~/puzzlemaker_bins/rea-frames-with-ledger.json. No binary session or cleanup remained pending. The item, renderer and VMF frame obligations remain open for comparisons against matching retail P2C and VMF pairs, especially complex intersections. Editor frames still use procedural strips and glass tint. Hardware GPU, macOS, Win64 and live Steam were not tested in this pass.

## Retail Linux v14 saves and door variants

The original 32-bit Steam editor on CachyOS produced two offline autosaves. The test added one glass tile at (3,2,0) to a fresh 8 × 6 × 4 chamber, then undid the edit. The game was closed normally after capture. Both files are private fixtures outside git in ~/puzzlemaker_bins/retail/fixtures on the build VM.

| File | Bytes | SHA-256 |
| --- | ---: | --- |
| base.p2c | 5728 | 4a1fc8ef6ec8e4a5f3356877b7b34c5a733536a79f280172294dcdfedee5f7ba |
| glass.p2c | 6908 | 434f91ff99d1886e5c56448ced2a6d811248ad7a02c8ee3bf68a0c18128eb1a7 |

- The first replay loaded the file but failed export. CItemBaseDoor::SaveExtraData writes DoorInstanceID as a float, while LoadExtraData consumes an integer (ELF 0xdad70 and 0xdad00, Mach-O 0xb6f20 and 0xb6ea0). The reader now normalizes integral values such as 6.000000 before VMF selection. The writer emits float selectors, Facing, ConnectionVisiblity and the item properties in factory order. Malformed, non-finite and fractional selectors are rejected. The creation-time selector for a missing or -1 value is restored in the follow-up below.
- New rooms pair the two entry doors at indices 0 and 1, the exits at 2 and 3, then the observation room at 4. Both variants start at the same position and orientation. OnCreated calls RandomInt once per door (ELF 0xd9170, Mach-O 0xb6e60). Creation and export use the same corridor counts, excluding frames and elevators. The menu reuses the stock preview, whereas an in-editor reset marks it dirty (Mach-O 0xebb99). An untitled room leaves the localized default to the save dialog.
- The positive boundary layer of the stock room has zero Solid bits. Out-of-room collisions still use Grid::Solid. Extending the volume keeps the old boundary solid until it is carved.
- REA recorded the five ELF ranges and the scoped door ledger ev_7fa330b0f4eff8276d7cea5c2eeb0fe88721dd8a5de257c963f2c24fb21796fb in ~/puzzlemaker_bins/retail/rea-doors-with-ledger.json. All three obligations are implemented and open. These inspections used no binary session.

The Steamworks x86-64 build passed (retail/final-build.log). Run `PETI_RETAIL_DIR="$HOME/puzzlemaker_bins/retail/fixtures" bash src/puzzlemaker/tests/run_linux.sh` to repeat the native replay. All 16 suites passed, including expected VBSP limit exit 2 (retail/final-tests.log). Each capture retained all 140 voxel rows, all nine metadata fields and all item and link records. Both native serializations also matched the original SHA-256 byte for byte. Placing the pane with Chamber::Place on the captured base reproduced glass.p2c except Timestamp_Modified, including all three handles, and produced the same VMF as loading the glass save. Synthetic variations of these captures exported all 28 solo and four co-op corridor combinations and rejected out-of-range frame indices (retail/variants.log).

The isolated NO_STEAM Czech client at 960 × 540 loaded, saved and exported both files (retail/pair_d52trn0p). Only Timestamp_Modified changed during save. The VMFs matched the standalone replays exactly. Both used door_entrance_7 and door_exit_2. Both compiled through VBSP, VVIS and HDR VRAD without leaks. The base matched the 368 shell and embedding brushes of newchamber.bsp. This check excludes instanced corridors and entities. The glass BSP matched all 12 frame transforms and lighting origins. A first timed-door run received SIGTERM before screenshot validation. The complete retry (offscreen_x7nrkc5u, --preview) passed cancellation, retry, entrance walk, button I/O and panel color changes. The new doorexit2 counter opened the exit at 8.80 seconds and closed it at 12.90. A missing exit_door_areaportal target warning remains. The stock BSP also has a Close output with no corresponding target name.

Retail puzzlemaker_export, puzzlemaker_save_dev and F9 reported write errors on CachyOS. The console showed a mixed-separator sdk_content\maps path. Correct casing, available space, writable directories and a literal backslash directory were checked. No OS error identified the cause. The comparison tool checks a sibling VMF when available and explicitly reports a missing reference. It compares oriented brush planes, surface properties, world keys, entity records and overlay attachments independently of numbering. Synthetic changes to planes, materials, UVs, lights, spawn settings and attachments were detected. No matching retail VMF was obtained. Direct VMF parity, original co-op and older saves, hardware rendering on the reconstructed client, macOS and Win64 remain open.

## P2C property restoration, paired doors and exit signage

The Linux and macOS property tables agree on all 176 strings across 44 entries. CEditorItemFactory::SetUpItemPropertyData (ELF 0x8dce0, Mach-O 0x42500) starts at factory offset 0x200 with stride 0x44. Each record contains the P2C key, instance variable, script name and fallback string at +0x00, +0x10, +0x20 and +0x30. These offsets describe the i386 evidence only. The native catalog stores separate defaults for placement and import.

- [x] ReadDataFromKeyValues (ELF 0x95fe0, Mach-O 0x52070) creates the item, reads only the defaults applicable to its type, then calls LoadExtraData. The lookup at 0x96c89 and 0x52343 uses the fourth field. Saved values override it. The writer follows factory order (0x92140 and 0x51d70). Tests cover cube auto-drop and respawn, paint type, funnel start and rail direction and activation. Raw parser tests can omit the catalog. Client loads and retail replays always supply it.
- [x] OnCreated (0xd9170 and 0xb6e60) now runs the same door selection logic on load as on creation. LoadExtraData (0xdad00 and 0xb6ea0) retains the roll on an absent or -1 selector. The new save test seeds the engine RNG and checks the chosen instances across reload.
- [x] Switching modes transfers VoxelPos and Angles (0xd97dd and 0xb7113). LocalPos, Facing and corridor choice belong to each variant. Only standard links move (0xd948e and 0xd952e). The first and last standard inputs change the exit state (0xd81f0–0xd8462). A paired chamber requires a partner on both ends (0xd7760). Legacy solo-only chambers remain supported. Both mode flags remain synchronized for the current UI.
- [x] The solo entrance and exits use corridor-specific export (0xd86d0 and 0xd8e70). Their frames use voxel centers (0xef990). The co-op entrance delegates to ordinary slot zero (0xdae20, 0x78600, 0xef800), with no separate frame or spawn override. Elevator keys follow 0xd8bf0 and 0xd8980. The door test checks both portal colors, both spawn modes, a stale co-op slot and an offset corridor.
- [x] FindExitSignagePoints (0xd9900 and 0xb87d0) takes two remaining wall positions in the lowest available group after indicator routing. The renderer and VMF writer share the result. Solo signs precede the frame (0xda720), co-op emits none (0xdb130). Tests cover folded walls, a low ceiling, claimed ports, reversed arrows and unavailable pairs. VMFOverlay writes angles from BasisU and BasisNormal (0xf007c and 0xe0b79). Tests reconstruct all three axes for parsed overlays.

REA evidence is retained outside git in `~/puzzlemaker_bins/door-pass/rea-final.json`. The two obligation ledgers below bind five active obligations to the implementation. The FDEs identify function boundaries. Behavioral conclusions also use disassembly and tests. The obligations remain open for original fixture comparisons.

- P2C defaults and door switching `ev_9fc8c48afe4b5e1ec02b15d73f648942dc3fd98f5e9063a755bfcb5de278b157`
- Door instances, exit signs and overlay angles `ev_aab9d1703ec6c6c16e7cffa5ed21ccb022d9b8136ff5a7c95fe2fd002243d6e8`

The Steamworks x86-64 build passed (`door-pass/overlay.log`). Both original v14 captures again round-tripped byte for byte. Synthetic variations covered 28 solo and four co-op corridor combinations. A co-op variant with exit 3 built through VBSP, VVIS and HDR VRAD without leaks (296 entities). The native suite also compiles a chamber after switching to co-op and checks the entity lump for exactly one enabled spawn per team. The Czech offscreen client upgraded the synthetic v9 file, preserved each backup and selected both corridors. A second load and save kept the v14 data except the modification timestamp and produced identical VMF text (`offscreen_v11s6_yo`).

All 17 native suites passed with PETI_RETAIL_DIR set, including the deliberate VBSP limit exit 2 at 35 of 32 entities (`door-pass/combined-tests.log`). An earlier run overlapped a change to the test driver and ended with a shell parse error after the last suite. The complete rerun used the final driver. The timed preview (`offscreen_d_2ro11j`) passed cancellation and retry, entrance walk, button I/O and panel colors (273 cyan, 272 orange, 272 cyan pixels). The door opened at 8.87 seconds and closed at 12.97. The missing exit_door_areaportal warning persists.

The first general offscreen run (`offscreen_bmxaghuq`) found a stale gel assertion requiring adjacent VoxelPos and Angles. The output contained the correct LocalPos between those fields. The check now reads and validates all three fields by name. All nine paired client P2C and VMF exports from this run matched standalone replays byte for byte. VBSP also compiled the client co-op export without a leak and preserved the Add and Subtract outputs targeting doorexit3-counter (321 entities). These cross-checks exercise the reconstructed client and library together. Original VMF comparison and a live two-player run are still outstanding.

The complete Czech client rerun (`offscreen_z_2frhcc`) passed editing, undo and redo, co-op toggling, wiring, platforms, glass, grating, fields, gel and screenshot checks. All nine paired exports matched the standalone replay again. The final v9 upgrade rerun (`offscreen_gtfz5s7a`) passed with the overlay angle changes included.

## Stock chamber placements, light layers and typed item data

- [x] CEditorItemFactory::ExportItemsToVMF (ELF 0x95280, Mach-O 0x53570) visits layers in Z, X, Y order. The calls at 0x95499 and 0x53943 add lights in that order. AddLightInstanceItem (0x93bb0 and 0x53f20) rejects solid cells and coordinates with either low bit set. The previous loop interleaved floors on maps taller than four cells. A five-layer VMF regression checks all seven origins with one blocked grid point.
- [x] CItemPistonPlatformExtent writes EndHandle as an integer after the common fields, including ConnectionVisiblity (ELF 0xe7010 and 0xe7050, Mach-O 0xd08f0 and 0xd0940). Missing means start on either extent. Any nonzero value means end. The piston test covers omitted fields, duplicate starts, a negative flag, reversed connections and pulling the correct grip.
- [x] CItemBarrierHazard::LoadExtraData (0xcd800 and 0x9cb90) parses property 5 with V_atoi and calls the common reader. The preview and VMF export now agree for 01, 1.000000 and 0x1. CreateHazardEntities (0xc8f70 and 0xa2840) emits a cleanser for 0 and a laser for 1. Other values keep both emitters with skin 2 but produce neither trigger. RenderPlanes (0xc9c6f and 0x9d395) initializes the seven plane colors to white before applying the two known palettes. Tests retain the saved value, Facing and visibility, and check exported triggers, skin and materials.

The shared evidence bundle is `~/puzzlemaker_bins/filepass/rea-final.json`. REA ledger `ev_3b9c6f88320c61dd3a2e35bc6fd1205dfaa76601e8a1c399ee19a7ed1dbd47a4` records three active obligations for additional retail fixtures. File offsets and control flow were checked by disassembly alongside the REA function ranges.

### Compiled reference

The stock map uses positions reproduced by entrance 6 and exit 1. Comparing compiled candidates for all seven entrances and all four exits identified that pair, then the native door test exported the same configuration directly. The optional `--instances` check in check_embedding_hull.py compares the 368 shell and cutout brushes plus 13 records from newchamber.bsp. It checks six door transforms, the player start, four interior point lights and both signs including texture, UV points, axes and backing plane material. Synthetic changes to a light, spawn, door, sign position and sign attachment all failed this check as expected.

The shipped map has 401 entity records and the SDK compilation has 408. Differences include the door blocker, extra triggers and logic branches, and a different playtest manager origin. The test only compares the stated subset. No new retail VMF was obtained. The Linux write probe calls the filesystem at 0x7131e before reporting failure at 0x71788. The macOS QFile::open path at 0x29204 writes a one-byte buffer first. File-open diagnostics were unavailable on CachyOS, so the exact failing path and OS error remain unknown. The retail game stayed closed.

The Linux x86-64 Steamworks build passed (`filepass/final.log`). All 17 native suites passed with both original v14 captures, the new stock comparison, VBSP, VVIS, VRAD and the entity limit error path (`filepass/final-tests.log`). The final viewport palette and piston role assertions were exercised in the Czech NO_STEAM client (`offscreen_w0odbr2f`, --grips). Drag, undo, redo and cancel checks passed. The piston, rail, glass and field maps all compiled with VBSP and their P2C and VMF outputs matched standalone replays byte for byte. The unknown-type white palette was checked statically only.

## Editing official saves in the native client

The new `--retail-edit` scenario exercises the two Linux v14 captures listed above through the editor, including simulated pointer and keyboard input. In the isolated NO_STEAM checkout, run `PETI_LANGUAGE=czech TMPDIR="$HOME/puzzlemaker_bins" python3 src/puzzlemaker/tests/run_offscreen.py --retail-edit "$HOME/puzzlemaker_bins/retail/fixtures"`. The test uses unique copies under sdk_content and requires the SDK instances and FGD.

- [x] Open base.p2c, drag a pedestal button from the palette, set its timer to four seconds and wire it to the existing exit. Preserve the room and door variants. Verify the panel and counter Add and Subtract targets in the compiled BSP.
- [x] Open glass.p2c, select the existing pane and change it to grating. Only the barrier type and modification timestamp changed. Undo restored the original data apart from the timestamp. VBSP emitted the grating material.
- [x] Save both edits, reload each one in the client, save again and compare all lines apart from the modification timestamp. Check the original input copies are unchanged.

Run `offscreen_20w26jl3` passed. Both maps also passed separate VVIS and HDR VRAD runs. The Steamworks x86-64 build passed in `compat/build.log`. These checks cover two editable v14 saves. A compiled BSP alone does not provide the source P2C.

## Playing a native editor BSP in the official client

The reconstructed client created and compiled `offscreen_d_2ro11j_preview.bsp` using the timed pedestal test. The 3,807,192-byte BSP had SHA-256 `cf30a5a9db4774a5c7d7f9016b8c5add68c446c9bbbf5195b6a70bcbb3ec3f3c` on both hosts. This test used the native editor's own new map, separate from the two imported P2C fixtures.

- [x] Load the unmodified BSP locally as `peti_compat_741490d6` in the official Linux Portal 2 client on CachyOS with Steam offline. Verify player spawn and forward movement.
- [x] Verify the pedestal with the normal Use key as well as a console activation. The indicator changed color, the exit opened, the timer advanced and the exit closed again.
- [x] Quit the game, confirm the process and window exited, and remove the temporary installed map. All 54 monitored save and configuration files retained their hashes. Screenshots remain on CachyOS under `~/puzzlemaker_bins/retail/peti_compat_741490d6-*.png`.

Lighting looked dark and the console reported an environment relay warning at spawn. Neither prevented the observed gameplay. The test excluded the autosave trigger and did not verify chamber completion, Workshop distribution, co-op or opening native P2C output in the official editor.

## Hammer VMF compatibility and overlapping recesses

- [x] Run the native VMF exports through the repository's CChunkFile reader and writer, shared by Hammer and VBSP. Check positive, unique side IDs and one plane and two texture axes per side with the numeric formats used in CMapFace::LoadKeyCallback. Compare every line after normalizing CRLF. This covers repeated output keys and the connection separators.
- [x] Reproduce the entry door and small observation room at (3, 0, 2) emitting the same beveled wall twice. Both front faces had ID 4382. VBSP built this map without a leak. The new chunk test rejected the old export in hammer/extended.log, and CheckBrushes also failed on it. Track full faces per cutout voxel across objects and leave the separate EmbedFace strips alone. This is a compatibility fix for native exports. The behavior of the original exporter in this case remains unknown.
- [x] Re-export the 32 individual palette fixtures. Only ITEM_SECONDARY_OBSERVATION_ROOM_0.vmf changed, from 401 to 400 solids. The two edited v14 captures from offscreen_20w26jl3 also passed the shared reader and writer. The timed map retained 368 solids and 24 entities, and the grate map retained 369 solids and 25 entities. The rewritten maps compiled with VBSP without leaks.

The shared file test cannot establish that the Windows editor loads the document, resolves its instances or displays the expected geometry.

The Linux x86-64 build passed in hammer/hull-build.log. All 18 suites passed with PETI_TEST_PALETTE=1 and the two v14 captures in PETI_RETAIL_DIR (hammer/hull-tests.log). All 32 palette maps compiled without leaks. The chunk test read and rewrote 45 files including the palette.

## Opening and saving in Valve Hammer

- [x] Download the official Windows Portal 2 Authoring Tools with the existing Mac Steam session (app and depot 629, manifest 780654472080164614). Run Hammer in an isolated CrossOver bottle with the Windows game and SDK files. Open the two native editor exports above and save copies as peti_timedroundtrip.vmf and peti_grateroundtrip.vmf. Verify the input hashes remained unchanged and close Hammer. The process exited and the CrossOver wrapper returned 1. Some viewports were black, so this does not verify rendering fidelity.
- [x] Compare the actual copies returned from the Mac under ~/puzzlemaker_bins/hammer/saved on Ubuntu. All solid and entity IDs and all 2,208 timed and 2,214 grate side IDs and planes matched. The 15 and 21 instance references respectively and the five timed connections survived. Hammer rounded some UV offsets and wrote additional entity defaults. The file trace covered all 21 timed and 23 grate direct and nested instance files.
- [x] Compile both Hammer saves with Linux VBSP, VVIS and HDR VRAD. Neither leaked. Each had one info_player_start at (-2180, -2436, -128) after expansion of the instances. The timed map retained 420 entity records and the grate retained 397. Comparing the multisets of source targetname, output key and ESC-separated value gave no differences across 305 timed and 276 grate outputs.

Hammer's problem checker reported no player start in both top-level documents, unused angles on nine timed and two grate overlays, and bad I/O for button5 without naming a specific connection. The start resides in transition_entry.vmf. In the compiled timed BSP the three activation and two deactivation outputs on the button proxy reach the door counter, indicator toggle and timer panel via their corresponding proxies.

- [x] Load the Hammer-saved timed chamber in the official Linux Portal 2 client on CachyOS with Steam offline. The BSP SHA-256 matched Ubuntu (`0bcc991293e2f11e8c73dabf6b87159b1819152dc47ca75a600032cdc1b8e277`). Spawn and movement succeeded. After teleporting near the pedestal and disabling cheats, normal Use opened the exit and changed the indicator. The door was open at 3.80 seconds, resetting at 4.14 and closed by 5.25. The environment relay warning remained. The Steam crash handler logged a discarded diagnostic upload attempt. Portal 2 exited normally, the temporary installed copy was removed and all 56 monitored files kept their hashes. Screenshots remain on CachyOS under ~/puzzlemaker_bins/retail/hammer-28104743-*.jpg. This test did not cover level completion or playing the grate map.

## Native to retail and back, timed pedestal

The starting P2C came from offscreen_x7nrkc5u, a new chamber made in the native client. Replaying it with the current archive reproduced all bytes. Copies and logs are in ~/puzzlemaker_bins/roundtrip on Ubuntu, outside git.

- [x] Load native.p2c (SHA-256 `31c0ce5a01d359580c71d38e18ec12349a529bc1c958869d9af0e60948f17203`) in the official Linux editor with Steam offline on CachyOS. The first autosave matched except for Timestamp_Modified. Increase pedestal 5 from four to five seconds in the retail UI. Retail enabled timer sound. No other change beyond the modification timestamp. All 58 monitored files matched after closing Portal 2 and removing test files.
- [x] Verify saved/edited.p2c (SHA-256 `1f6bf930ba81349af210a4299ba6132681f873d925ecf29361c3cf95f7d9caeb`) with `compare_retail.py --timer-edit 5 4 5 1 native.p2c saved/edited.p2c`. All 140 voxel rows, six item records and three links including 5 to 2 matched the expected edit. The native standalone replay preserved all bytes. VBSP, VVIS and HDR VRAD passed and the BSP has Delay 5 and TimerDuration 5.
- [x] Run the Czech NO_STEAM client with `run_offscreen.py --reopen FILE` on the returned v14 file (offscreen_ruv5_uc3). Two saves matched the original except for timestamps. Both VMFs and the standalone replay matched byte for byte. VBSP produced a portal file without a leak.
- [x] Match CItemPedestalButton::OnPreExport (ELF 0xe28f0, Mach-O 0xc9f80). Set sound when an output has an end panel of type 1, including on an edited P2C save. Preserve existing flags on a clean reload. REA range evidence `ev_63d38f3a519ed0ce55d49a6371d543a339a519f3a9baac26ed2fbe492c3a9db9` is in roundtrip/rea-confirmed.json. The v14 edit suite also passed with the new sound assertion in offscreen_j249s0xe.

## All 32 palette entries in one chamber

- [x] Generate a 12 × 9 × 5 chamber with a lowered goo basin, all 32 distinct active palette variants, 60 serialized items including handles and paired devices, and 35 links including 10 user connections. The fixture in complex_test.cpp goes through placement, volume editing, track extension, barrier resizing, property and wiring APIs. It validates the budget and requires byte-identical P2C and VMF on a save, parse, restore and re-export cycle.
- [x] Fix faith plate speed drift from 169.706 to 169.705994 on reload. ELF 0xcfedc uses %g at 0x1f7338. Keep the compact spelling when it reproduces the same float and preserve extra precision otherwise. The shipped TargetName field misspells DefaultValue. Apply the load fallback on creation too. REA range evidence `ev_e6f8ca559369ec3f31d8b944d30ac20d6e126fb9ec5d91b0e6f41aad987474d5` is in roundtrip/rea-confirmed.json.
- [x] Cut one mounting voxel behind each lift track tile. The SDK single, bottom, middle and top instances extend behind local Z -64 to -96. The previous map lost all three rail props during VBSP. Check their positions in the static prop lump alongside the expanded item markers, all ten pairs of on/off routes through instance proxies and the six independent indicator toggles. The fixture uses 891 of 1750 entities. The compiler reported duplicate %keywords in the two stock catapult signage materials. VBSP, VVIS and HDR VRAD all succeeded.
- [x] Fix a client crash after loading the full chamber. GDB stopped at CVertexBuilder::Position3fv with 30,954 vertices in the current batch. Changing per-lock limits alone still crashed. The queued renderer has a shared 16 MiB per-frame vertex arena. Submit opaque batches with owned vertices through the render call queue so dynamic uploads run on the render thread. Czech SDL offscreen at 640 × 480 rendered the room and passed --reopen (offscreen__kcokt7m). Both VMFs matched the standalone export byte for byte and the resulting BSP passed check_complex_bsp.py. The separate --grips scenario also passed.
- [x] Steamworks Linux x86-64 build and all 19 standalone suites passed with PETI_TEST_PALETTE=1 and the v14 capture directory. The shared VMF file check covered 46 maps. Logs under ~/puzzlemaker_bins/roundtrip include build4.log, full.log, gdb.log and reopen32c.log. The --reopen scenario now accepts the path of any canonical v14 fixture produced by the native writer.

### Retail tests and fixture revisions

The first version, palette32.p2c, used one of each palette entry. The official editor's autosave preserved all 60 item records, 35 links, 240 voxel rows and the title. The modification timestamp and field order differed. Speed 169.706 became 169.705994, with identical float32 bits. The native writer now places the title after Coop as observed. The optional compare_retail.py --resave check accepts that equivalent float spelling, verifies the modification timestamp format and rejects an actual change to 169.706024. The strict replay mode remains available. The returned save reopened in the native client in offscreen_rxkiw4f6. It generated the same VMF as before the retail visit and passed the compiled map checker.

The official client on CachyOS spawned a player and responded to movement. Using the pedestal opened and closed the exit. The floor button drove the funnel and stopped the platform, which resumed on release. Direct relay tests exercised the bridge, stairs, catcher and cube variants. The paint dispensers also worked. The console reported missing model names for four weighted cubes, although all five variants rendered. There was also an environment relay refire warning. The horizontal laser reached the catcher but passed above the floor relay. The editor showed red outlines at the entrance and near the small observation room. The original process exited, the temporary copies were removed and all 58 monitored files matched. Steam remained offline and recorded an automatic diagnostic upload attempt as discarded.

The revised fixture, paired.p2c, retains all 32 distinct variants, adds a second laser aimed down at the relay, and moves the secondary window from (3,0,3) to (6,0,3). The sphere button drives both lasers. The current complex_test.cpp therefore expects 61 item records and 36 links, including 11 user connections. The budget reads 0.56. Ubuntu compiled 911 entities, with no leak. The NO_STEAM client in offscreen_mj9do190 reloaded the new chamber twice, produced byte-identical VMF to the standalone exporter and passed the revised BSP checks. The input and compiled map SHA-256 values were `547e1a635d1c242ee13e88c814146ff46e8e7e737f25cdfbc7626a813ad1a318` and `8a1b440cace137018c8ffc751d187029a64453cd91b6522039b3ca0ac3024a87`.

The revised BSP worked in the official Linux game. With a ball from the dispenser on button 8, both lasers turned on. The ceiling beam powered relay 30, the piston rose and the hazard barrier shut off. The test did not manually fire the relay. The unmodified revised P2C opened in the official editor without red placement warnings. Portal 2 exited normally on CachyOS. Both installed copies were removed and all 58 monitored files, including 11 saves, retained their hashes. Steam stayed offline. Evidence on that host is in ~/puzzlemaker_bins/retail/paired_6b9fa317.

The returned autosave (saved/paired.p2c, SHA-256 `053140a718b7e989f861ed78df7c2778709fa39fae2267c48f896a678f6086ae`) differs only in the modification time and equivalent float32 catapult speed spelling. The --resave check matched all 240 voxel rows, 61 items and 36 links. The native client reopened this retail file in offscreen_obnan7d4 and reproduced the original paired.vmf byte for byte. Its compiled BSP passed the 11-link, 6-indicator and rail checks. Final Steamworks build finalbuild.log and all 19 suites in finaltests.log passed, including 46 VMF rewrites. The tests exercise selected interactions, not every device state or puzzle completion.

### Five-position lasers, platform handles and generated instances

- CEditorItemBase::SetConfig and Rotate (ELF 0x793c0 and 0x792a0, Mach-O 0x2c4e0) change the emitter, catcher or relay variant in place. Config 11 centers it. Configs 0, 9, 18 and 27 select an offset with a clockwise turn relative to its current basis. The footprint and instance encode displacement. The local position, wiring and properties survive. Shift+R steps out and rotates, Alt+Shift+R centers. These bindings are native additions. The original five-position mouse control remains open.
- Piston copy and move (ELF 0xe4dc0 and 0xe4ff0) measure both handles before projecting the stroke onto another surface. This also preserves the untouched level when editing an imported item with stale parent properties. Extended Y tracks retain slots 1 and 3 and their original child angles (ELF 0xe7a80, Mach-O 0xd1480). An enclosed forward end gets the bottom grate instance (ELF 0xe86af and 0xe89dc, Mach-O 0xd3af0).
- Paint dropper pre-export (ELF 0xde990, Mach-O 0xc1fc0) adds a temporary placement helper at the splat. A faith plate target (ELF 0xd3db0, Mach-O 0xb1a40) exports the target instance with a portal helper and bullseye. Vertical launches that fall short of the ceiling skip that instance. These generated objects stay out of the P2C.
- Linux x86-64 build and regression evidence is under ~/puzzlemaker_bins/visualpass. The laser suite covers three device types on six mounting surfaces, the four offsets, recentering, blocked positions, history and VMF stability after a P2C round trip. Piston, rail and VMF tests cover stale levels, slot order, closed and open rail ends and helper generation. All 32 palette fixtures compiled without leaks in gameplay_tests.log before the longer run received SIGTERM.
- Run offscreen_vrkt0tde reopened the previous official autosave saved/paired.p2c. All 240 voxel rows, 61 items and 36 links matched after saving twice. Both new VMFs were byte-identical to each other. VBSP produced 941 of 1750 entities. check_complex_bsp.py verified the four independently enabled gel helpers, plate target and bullseye, 11 device connections and six indicators. The new VMF intentionally adds instances compared with the earlier export. Retail VMF equality and playing this revised BSP in the official client remain unverified.
- A separate run without the optional palette loop completed all 20 suites (final_tests.log), including 14 VMF chunk round trips, BSP geometry and wiring checks, VVIS, VRAD and the entity limit error path. The full chamber now reports a budget of 0.58.

### Voxel lighting and studio doors and windows

- VertexShading (Linux 0x11e0a0, Mach-O 0x11f2b0) samples the neighboring cells at each corner. Floors also sample the next layer below the room's upper two rows. Walls weight overhangs twice and leave the top edge of the room clear. Ceilings have zero occlusion. DrawTexturedSquareXYShaded (Mach-O 0x120bd4) uses 100, 95, 88 and 72 percent brightness and an averaged center vertex. The native implementation computes the levels during mesh generation. Picking still uses the two original triangles.
- The six stock door and observation models now use their compiled MDLs, materials and default sequence in the color and depth passes. CPuzzleModel::SetupBones (Linux 0x109070, Mach-O 0x1047f0) accumulates the sequence before applying the 1/128 world scale. Skipping that step left the entry ring edge-on. The authoring mesh still supplies picking, outlines and fallback drawing. The neutral ambient cube is a visual approximation. Original lighting on hardware, other animated models, anti-aliasing and full menu animation fidelity remain open. Linux range evidence is under ~/puzzlemaker_bins/visualpass/rea.json.
- Steamworks Linux x86-64 build passed (visualpass/finalbuild.log). In the isolated NO_STEAM client the Czech UI test offscreen_78k2uetn measured a 41-level contrast between the floor edge and interior and found the blue observation glass, entrance rim and visible floor through the entrance. The new checks rejected the original flat render offscreen_ema8s5ng and all three intermediate renders. Zoom bounds, menu, co-op, undo and redo also passed.
- offscreen_s2sduzdn exercised dragging piston, track, glass and field handles. The process received SIGTERM while compiling the last exported map after game exit. Rerunning the complete verification section on the captured frames and saves passed all four compilations (visualpass/grips_check.log). offscreen_i1ul3ss2 passed targeting, height drag, undo, snapping, reload, trigger speeds and compiled helper checks. In offscreen_3zxgqdx5 the locally built game launched the player vertically, reached a peak view height of 503.80 and reset the helper after activation. The stock arrival elevator logged an unresolved //Stop input. No remote game or Steam login was used for these tests.

### Official Linux client on CachyOS, revised palette chamber

The offline Steam installation of app 620 ran both BSPs from the previous paired autosave test. The raw file is the unmodified VBSP output from offscreen_vrkt0tde. VVIS and HDR VRAD ran on its copy with the editor flags. Both files retained the same entity lump (SHA-256 `5e1db4729356b9b30f6c7ee8da2e818b01e792d60c0cb709ba55d3e426d88667`). The compiled map checker passed again. The receiving host verified the archive and both BSP hashes.

| File under ~/puzzlemaker_bins/visualpass/retail_c5d85baf on the build VM | SHA-256 | Official client |
| --- | --- | --- |
| peti_c5d85baf_raw.bsp | `c5d85bafc9f970c8edb769a1ef476c4a490f20e1b594d25d98aecbe2cdbd53af` | Spawn and movement passed, mat_fullbright 1 |
| peti_c5d85baf.bsp | `83225a5e6aa6007f0ee6006c26c4cb119c5e5f246bcfa6f347115251a71f8768` | Spawn and movement passed, mat_fullbright 0 |

- The angled plate fired automatically. A centered launch landed on the target rings and came to rest at X 595.73. Walking onto the near edge led to a stop at X 537.32. Both stayed on Y 448. The target center is X 576. Rest positions include motion after contact.
- Portal gun shots aimed 20 units off center visibly snapped under all four gel streams. Exact portal origins were not recorded.
- The dispenser was triggered directly. Placing the ball on the switch activated both lasers, lit the relay and raised the piston without forcing those outputs.
- The client logged a cubemap fallback, missing cube model names, unknown playtest_manager, a missing entry teleport template and an environment relay refire error. Their causes remain open. The checks cover selected interactions and do not establish full puzzle completion.
- Evidence on CachyOS is under ~/puzzlemaker_bins/retail/peti_c5d85baf, including flight.csv, the landing and gel screenshots, relay_after.jpg and runtime-filtered.log. Portal 2 exited normally with no remaining game processes. Temporary installed copies were removed. All 58 monitored files including 11 saves were unchanged and Steam remained offline.

### Retail warning fixes for PeTI instances

The test deployment renamed both BSPs after compilation. The engine resolves embedded cubemaps by the installed BSP basename. The previous files still packed textures under maps/offscreen_vrkt0tde_again. Keep the same basename from VMF through deployment. The compiled chamber test now checks each LDR and HDR sample path against the packed files. It failed on both renamed copies. The native editor already retains the basename.

VBSP applies the following corrections to matching instance records under instances/p2editor/ during expansion. The input VMF and the installed SDK files are unchanged.

- The four weighted cube variants get the model used by SetCubeType before the game precaches them. Each dispenser precaches both templates before logic_case selects its spawner. The type 6 dispenser's unused weighted template gets the standard box model. Monster boxes use the retracted or deployed model matching StartAsBox. Existing explicit models and legacy weighted cube skins are preserved.
- The seven solo entry corridors retain the global teleport and the template's portal gun. The dangling local teleport key is removed only when both real entities exist and there is no corresponding local teleport.
- The elevator sends its environment selection once. The receiver's refire policy stays intact.
- When the FGD does not declare playtest_manager, the global PeTI instance drops the unsupported recorder and its three recording outputs. The end-of-level vote stays connected.

The same paired VMF produced 940 entities. Comparing the entity text to the previous unlit build found precisely the changes above. The final Linux x86-64 build and 20 suites passed, including 14 VMF chunk round trips. Separately, all seven entry variants compiled without leaks and passed the new checks. A chamber with both droppers and loose cubes passed checks on all 15 cube and monster templates. A separate compilation with identically named instance files under instances/custom retained their original cube and teleport keys. Local evidence is under ~/puzzlemaker_bins/warning_fix and ~/puzzlemaker_bins/cube_warn. The stock duplicate %keywords diagnostics for two catapult signage materials still occur at compile time.

The first offline retest on CachyOS (retail/peti_fix_ab559eb5) cleared the cubemap, recorder, teleport and relay diagnostics. Missing model reports remained for five monster boxes and the unused type 6 weighted template. Both portal colors worked, the five dispensers produced visible cubes when triggered directly and the ball switch drove both lasers and the piston. A separate r_shadowlod client cvar diagnostic appeared during dispenser testing. The second build added exactly six model keys to the entity lump.

Final offline test on CachyOS (~/puzzlemaker_bins/retail/peti_checked_60d54987, counts.csv and runtime-filtered.log) recorded zero occurrences of all five targeted warning categories on both map loads. Movement worked in the lit map. Directly triggering dispenser 18 produced a visible Frankenturret that the player could pick up. Portal 2 exited normally after each retest. Both cleanup checks confirmed no game processes left, temporary installed maps removed, all 58 monitored files including 11 saves unchanged and Steam offline.

The final build artifacts are in ~/puzzlemaker_bins/warning_fix/complete on the build VM. The SHA-256 values are `471a629d561f30fc63e926f1d8921e65512eea198345bfd82f096de68a44ed4a` for peti_checked_raw.bsp and `a64ae2a48c2339e20e2fa22f498e6986231f8f676b1d2f2adfd60e99a65152ca` for peti_checked_hdr.bsp. Existing maps require recompilation with the updated VBSP for the instance fixes.

## Indicator fallback on crowded surfaces

- [x] RecomputeAntLine (ELF 0x89040, branches 0x897fc, 0x89b3c and 0x89be6, Mach-O 0x39e06–0x39f4c) claims each available endpoint independently. A missing socket no longer suppresses the other end's sign or exit timer. Advance the shape index before trying to shift a sign beside a panel (Mach-O 0x96d0).
- [x] The new antline_obstacles regression failed on the previous implementation. In the stock case ten angled panels exhaust one pedestal's ten sockets. The obstructed fifth receiver leaves a single sender sign. The eleventh link gets an exit panel and receiver sign. VBSP produced 646 entities, 22 overlays including all 20 button signs and a portal file without a leak. See ~/puzzlemaker_bins/densewires/inspect.py and try.bsp.
- [x] The Linux x86-64 build and 20 suites passed with both retail fixtures under ~/puzzlemaker_bins/complex_edit (build2.log, tests.log). VVIS and HDR VRAD compiled peti_densewire.bsp there. Entrance teleport, gun and environment trigger checks passed.
- [ ] Compare routing tie breaks against retail on other dense chambers. The fallback tests cover available sockets and shape order.

## Placement, paired items and five-way mouse handles

- [x] SetValidPos (ELF 0x7aa80, Mach-O 0x2da70) preserves orientation along the same face and carries tangent forward vectors onto new planes. A parallel forward vector turns through 90 degrees about the cross product of the normals. Apply DesiredFacing when arriving on a wall from the floor or ceiling. New items begin with +X forward and +Z up (Mach-O 0x2b9ad). The wall emitter in the retail capture below has angles 0 0 90. The laser suite tests 24 axial starts against all six destination normals and preserves fine yaw on the same plane.
- [x] Loose cubes reserve the physics collision mask. Enabling the dispenser clears that mask at the landing point (ELF 0xd4120 and 0xd5ec0). Copying a cube or gel dispenser creates a new linked pair with the selected variant, without duplicating external links (0xd6410 and 0xddf80). Copying a faith plate or its target keeps the mounting face and selects the other end for placement (0xd2d10 and 0xd3a10). The tests exercise blocked destinations, linkage and export.
- [x] DrawHandleSelection5Way and DrawHandleSelectionQuad (ELF 0x121f50 and 0x121b80) drive a planar hit test. Draw the diamond on the selected laser and the five-way guide while dragging. Retain the current preview through gaps between the five hit regions. A successful drag commits one history entry.
- [x] Linux x86-64 build and 20 suites including both earlier retail fixtures passed (~/puzzlemaker_bins/complex_edit/build3.log and tests3.log). The complex regression used all 32 palette entries, 61 items and 36 links. REA evidence is in complex_edit/rea.json and placement-pass/rea.json.
- [x] Czech SDL offscreen at 640 × 480 passed --laser-grips (offscreen_wwma_s5q). The emitter visited all four offsets and the center, with undo, redo, cancellation, copy, reload and export. The catcher retained its orientation on a drag to another tile. The relay also snapped to the edge. The --catapult run (offscreen_6kfsbsq4) copied the target and moved its paired plate independently. Reloading produced two angled triggers. The --grips run (offscreen_mf8f03ju) passed piston, track, pane and field checks.
- [ ] Check controller input and pixel-level parity of handle animation on the other platforms. Mouse tests here use the Linux client.

## Editing a stepped retail chamber with live connections

- [x] Created two v14 autosaves in the official Linux editor using Steam offline on CachyOS. Both use an 8 × 6 × 4 room with a two-tile ledge, glass, wall laser, cube dispenser, floor button and angled panel. The second version also has a timed pedestal. The first client run ended normally with all 58 monitored files restored. Private inputs are in ~/puzzlemaker_bins/complex_edit/saved on the build VM.
- [x] Replayed layout.p2c and wired.p2c without edits. The 9 metadata fields, 140 voxel rows and all 14/15 item and 6/10 connection records matched respectively. No retail VMF was captured. The following VMF comparisons test stability across native reloads.
- [x] Ran the native Czech client with `--reopen layout.p2c --invert-face 315 180` (offscreen_zvrqz2cf). Only Portal1 Z2 Y6 changed, by mask 0x1000, apart from modification time. The reloaded export built peti_tileedit.bsp with 454 entities.
- [x] Ran `--reopen wired.p2c --offset-laser 237 226 240 230 258 228` (offscreen_os_iro9n). Emitter 9 moved from center to edge on the back wall at (2,5,1) with angles (0,180,-90). Only type, rotation and modification time could change. All ten links survived. Button 10 feeds the exit, panel 13 and laser 9. Pedestal 14 supplies the second exit input for three seconds. The laser entity moved from X 320 to 351.9 in the compiled level. VBSP produced 507 entities.
- [x] Each edited chamber saved twice and produced two identical VMF files. The standalone reader and writer reproduced the clients' edited P2C and VMF byte for byte. VBSP, VVIS, HDR VRAD and check_peti_entrance.py passed on both. Artifacts and logs are under ~/puzzlemaker_bins/complex_edit. The SHA-256 of peti_wireedit.bsp is `a4bc62b5a0d82b9ec6b17ab184470f9761da27116329e8a3077410c77ce5f153`.

## Dense button proxy limit

- [x] The compiled ten-panel chamber exposed a separate limit in func_instance_io_proxy. The server implements 30 numbered channels. The original VBSP result addressed channels 31 through 34 for four timer panels. check_dense_bsp.py rejects that BSP on OnProxyRelay34.
- [x] For over-limit instances under instances/p2editor, MergeIOProxy shares each identical source event across its destinations. Each outgoing action keeps its parameters, delay and fire count. Normal maps keep their previous channel assignment. The new peti_densefixed.bsp (`0bd995aef650a01560ddce6b5dab34a57824857726eaa2fc403e9c2739ecfe54`) passes entry checks and dispatches all 34 actions through two channels in the entity lump. Existing BSPs need recompilation to pick up this fix.
- [x] Linux build and 20 suites passed with the two new v14 captures (build4.log, tests4.log). run_linux.sh builds dense.vmf with the SDK assets present and checks the compiled action counts, destinations and relay numbers. The VMF chunk round trip covered 15 maps.

### Official offline client confirmation on CachyOS

- [x] The original editor reopened peti_wireedit.p2c with the laser on the right edge, all four user links and no initial placement warnings. Its autosave changed only the modification timestamp. The original game spawned a player and allowed movement in peti_wireedit.bsp. Standing on the floor button powered the laser and angled panel. Firing the pedestal's press input from the console while standing on the button opened the exit for about three seconds. The peti_tileedit map passed spawn. Captures are under ~/puzzlemaker_bins/retail/wire_b36e266b on CachyOS.
- [x] Traced the red laser warning in postmap1.jpg to a second emitter occupying the same surface. See the controlled reproduction below.
- [x] The old peti_densewire map opened its exit but left the timer cyan. In peti_densefixed a normal use-key press deployed panels, opened the exit and started the amber countdown on indicator_panel28. The door closed and the timer reset to cyan. A console repeat verified deployment and reset of all ten panels. No unhandled input or relay warnings were reported in the corrected run. See ~/puzzlemaker_bins/retail/densefixed_0bd995ae on CachyOS.
- [x] Portal 2 exited after both gameplay runs. No remaining game processes or temporary installed maps. Steam stayed offline and all 58 monitored files including 11 saves matched their baseline.

## Overlapping laser warning

- [x] The retail editor reproduced the rightward laser move from wired.p2c. Its save matched peti_wireedit.p2c except for modification time. Loading the BSP alone did not reproduce the warning. Pressing C with the emitter selected created an overlapping copy. The retail context menu reported “Neplatná pozice” (invalid position). The new capture also contains a portalability edit in Portal1 Z1 Y6. Keep that independent edit when repairing the overlap.
- [x] The native client switched from newchamber to peti_wireedit while the editor was visible (offscreen_q1ltige7). Both captures show a clean emitter. The save immediately after the switch only changed modification time. All 15 items and 10 connections survived.
- [x] The retail duplicate.p2c capture (SHA-256 `3da988f38b95d8b1811ad32b17b06b178132c5f7c45f34c1ceb64e89b77299ee`) has two offset emitters at (2,5,1) with identical rotation, local offset and saved connection count of one. Only emitter 9 has a real input. Native validation reports InvalidPosition on both and NoConnections on 15. CheckValidStartingState counts live inputs (ELF 0x7d1f0 and 0x7a5f0). Validate checks intersections separately (ELF 0x7da30, Mach-O 0x2e651). Mach-O 0x122400 copies and selects the duplicate immediately. REA evidence and private captures are under ~/puzzlemaker_bins/laser_warning.
- [x] The original native hit test selected the first coincident mesh. Delete lost the button-to-laser link (offscreen_3n5o8gpd). Prefer an unwired, deletable copy at an identical placement for both mouse selection and the context menu. This is a native repair aid. No item is automatically removed on import.
- [x] In offscreen_kiw1aa8o, `--reopen duplicate.p2c --remove-duplicate 245 225` removed only 15. Undo matched all 16 original records and 10 links. Redo restored the edited chamber, both VMF exports matched, and VBSP produced a portal file without leaks. The standalone laser test also checks the repaired VMF against its pre-duplication baseline.
- [x] Linux x86-64 build and all 20 suites passed, including both unmodified retail captures and 15 VMF chunk round trips. Logs are in ~/puzzlemaker_bins/laser_warning/build.log and all.log.

## Physical playthrough of peti_wireedit

- [x] On CachyOS the official offline Linux client started peti_wireedit.bsp in a fresh session with the editor closed. Normal player inputs took the player from the entrance elevator to the cube. Placing the cube on the floor button powered the laser and raised the angled panel. The player activated the three-second pedestal, used portals, crossed the exit and rode the departure elevator. No entity activation commands, cheats or movement shortcuts were used for this run.
- [x] The earlier red warning came from console keystrokes that reached the active editor. The controlled C-key test confirmed the duplicate and its invalid-position message. See ~/puzzlemaker_bins/retail/walk_6dc193df on CachyOS for reason2.jpg, warning.p2c, crossing.jpg, elevator2.jpg and positions.csv (30 samples). The build VM has the elevator capture at ~/puzzlemaker_bins/laser_warning/saved/finish.jpg.
- [x] Portal 2 exited normally, Steam remained offline, temporary installations were removed and all 90 monitored files matched their original hashes.

## macOS arm64 Release on Apple M1

- [x] At `b5686cba`, `python3 devtools/build_portal2_macos.py --arch arm64` from `src` built the Xcode 27.0 All scheme and packaged Release in 6m51s without source changes. The linker warned about `g_CCLanguageLookup` alignment in engine and client and deprecated `-bind_at_load`.
- [x] `file` and `lipo` verified arm64 in all 28 packaged binaries, including the universal Steamworks 1.53a library. The static archive contained all 22 objects. `nm` found 168 matching PuzzleMaker definitions in the client and no unresolved PuzzleMaker symbols. `otool` confirmed no separate PuzzleMaker dylib dependency.
- The initial package omitted the map compilers. It was built without launching the game.

## macOS map tools and native solo preview

- [x] Add VBSP, the VVIS and VRAD launchers and libraries, shaderapiempty and fgdlib to the macOS group. Package and install the three executables in `bin` and the three dynamic libraries in `bin/osx64`. Preserve the stock FGD files and instance library.
- [x] Fix Clang errors from pointer truncation in brush and winding allocation, POSIX file enumeration and VRAD static prop lighting. VHV offsets remain 32-bit and vertex data starts and ends on 512-byte boundaries.
- [x] On the Mac, a private game copy launched the editor with 42 definitions and 32 palette slots. Loading the Linux v14 `peti_wireedit.p2c`, saving and reopening changed only Timestamp_Modified. The VMF matched Linux byte for byte (SHA-256 `0570fa1b8f08a78989c241b33d8cea6f1c5524481ebe81faa12f7259ba94e97e`). The first preview loaded the generated BSP. Player movement changed Y from -96 to 98.93. Portal 2 returned RUN_OK (3).
- [x] Rebuilt Linux x86-64 and ran `src/puzzlemaker/tests/run_map_tools.py` against the same VMF. The updated tools preserved the entity and visibility lumps and all 144 VHV headers. The checker rejected an intentionally misaligned first mesh offset. Control files and logs are under `~/puzzlemaker_bins/mac-arm/`.
- The initial Apple Silicon build reported 402 clusters and 318890 HDR samples. Changing the requested thread count left the PRT identical. VBSP forces one thread after parsing the options. On Linux, rebuilding VBSP with `-mfma -ffp-contract=on` reproduced the Mac PRT hash `7a66f2053857d31698a2d5191e0027a63438e6c7fb7882eaa302b0c50ae072de`. Keeping FMA enabled and switching to `-ffp-contract=off` restored the Linux baseline of 399 clusters and 1027 portals. Disable contraction only for the macOS VBSP target.
- [x] A second Linux control, `peti_densefixed`, gave 426 clusters with contraction and 415 without. The latter matched the previous PRT byte for byte. The full compile passed the solo checks, 127 VHV files and the 34-action pedestal test. The checker also rejected a wrong BSP version, empty visibility or HDR data, an invalid cluster offset and a bad vertex offset.
- [x] The final arm64 Release package passed installation in an isolated copy with a space in its path. All 35 manifest hashes matched and a second dry run proposed zero changes. The stock installation and checkout were left untouched.
- [x] Both the packaged standalone tools and `puzzlemaker_compile_and_preview` produced the same PRT as Linux for wireedit (SHA-256 `70a8258b34ffc42c1e5d306173a7095743f3a4ac9178ec38864bd3361f278c38`). The results matched on 399 clusters, 1027 portals, 320513 HDR samples, 144 valid VHV files and 560184 bytes of collision data with 71 models and 74 solids. The editor switched to the new BSP, the player moved 199 units and Portal 2 exited normally. No game or compiler process remained.
- [x] Traced the five M1 Qhull diagnostics to four axis-aligned point sets in VBSP collision generation. A diagnostic Linux build using stderr reproduced the three coplanar facets and two flat-input messages. All four point sets succeeded with the existing QJ retry. Exactly flat sets now start with that retry. Thin 3D inputs retain their original first attempt.
- [x] Recompiled peti_wireedit on M1 and Linux. No Qhull errors, 399 clusters, 320513 light samples, 144 VHV files, 71 physics models and 74 solids. The M1 portal file retained its previous hash. The 560184-byte Linux PHYSCOLLIDE lump matched the unmodified Linux control byte for byte (SHA-256 `0c970e5fae8c5f1bf9a2fe250ba672a6437955e70fccb7578c054384a1cf6949`). This does not establish cross-platform byte identity for the whole BSP.
- [x] The map checker now validates the signed 32-bit dphysmodel_t fields, each length-prefixed solid and the list terminator. Four negative controls covering truncation, negative size, wrong count and trailing bytes were rejected. Logs and controls are under `~/puzzlemaker_bins/p0/`.

## P0 macOS package rollback

- [x] The installer records the original and installed hashes and modes for managed files. It stages on the game volume, keeps .old backups and refuses to replace modified files. Restore with `python3 devtools/install_portal2_macos.py --restore` from src, using the same game path. Run with `--dry-run` first. Legacy installs without a receipt support only verified launcher/tool restoration with a matching package.
- [x] All six installer tests passed on Linux and Apple Silicon. On a private APFS copy of the stock game, arm64 install preview, install and repeat preview reported 36, 36 and 0 changes. Restore reported the same sequence. All 35 manifest paths returned to their starting contents, modes or absence. Four sentinels were unchanged, the receipt was removed and backups remained. The user's live Steam installation was excluded.

## P0 cancellation, test shutdown and editor smoke tests

- [x] Linux NO_STEAM `--preview` waits for the map load and uses a bounded testscript command to catch VVIS and VRAD in flight. In `offscreen_1zlw7k5t` system call tracing confirmed all three children received SIGKILL and were reaped with wait4 after Escape. The trace is in `~/puzzlemaker_bins/cancel_p0/trace2.log`.
- [x] Repeated on the rebuilt Linux client in `offscreen_bd_tn97u`. Escape canceled VBSP, VVIS at 55.3% and VRAD at 50.8%. Retrying the same chamber ran all tools and loaded the preview. The entrance walk, scripted button press, exit door open at 9.00 and close at 13.00, and cyan/orange/cyan indicator images passed. No game or map tool process remained. New chambers randomize corridor instances, so compare cluster counts only for a fixed VMF.
- [x] General Czech SDL offscreen test at 640 × 480 passed in `offscreen_wqebk4gk`. The old gel expectation predated the tangent-axis mounting change. The updated test checks the -X forward direction (0 180 -90) and compares the entire dispenser record before and after the splat moves. Palette editing, undo, redo, save, reopen, export, co-op, barriers, gel and screenshots passed.
- [x] On M1 quitting the application during a pending testscript crashed in the script manager destructor after filesystem shutdown. Host shutdown now closes the script first. Quitting with an outstanding checkpoint in the rebuilt arm64 package exited normally (RUN_OK 3).

## P0 editor lifecycle and recovery

- [x] Linux x86-64 Release and the isolated NO_STEAM build passed. Twenty suites in `src/puzzlemaker/tests/run_linux.sh` passed with both original stepped chambers, the complex 61-item map, the expected VBSP entity-limit exit 2 and 15 VMF chunk round trips. See `~/puzzlemaker_bins/p0/final-tests.log`. The real filesystem test simulated a writer dying with an incomplete staging file, a 256-byte write limit and a replaced autosave. The prior save survived the failed writes and another chamber's recovery file survived cleanup.
- [x] On M1 the initial UI run reproduced duplicate ordinary saves, recursive blurred thumbnails, placeholder description text, failed deletion in the wrong search path and File → Exit opening the pause menu. Normal saves now retain the filename. The dialog checks for a failed save before leaving, switching or publishing. The engine omits dialog overlays on the editor's thumbnail frame. A completed preview can be reused on save-and-exit. My Chambers owns its pending reads, processes them on the UI thread after completion and uses MOD for user files.
- [x] Normal Community Test Chambers → Create Test Chambers on an isolated Apple Silicon install opened the editor. Input came from process-targeted Cocoa mouse and keyboard events with the game modules unchanged. A zero-byte P2C was skipped without rewriting it, a missing JPEG showed no spinner, and both old duplicate entries could be deleted. A floor button saved with a clean 960 × 540 thumbnail. After restarting, adding a cube and saving retained one file, ID 1798918404, with the original creation time. Renaming left the JPEG byte-identical. Deleting removed the test chamber.
- [x] After 120 seconds a new unsaved chamber with a cube wrote its recovery files. The isolated test process was killed and relaunched. My Chambers offered recovery with the correct thumbnail. Saving the recovered cube created a visible named file, ID 1798918706, and removed the hidden P2C and JPEG. Adding a button and saving on exit retained that ID, updated the thumbnail and returned to the community menu.
- [x] Apple Silicon solo playthrough with normal movement and sv_cheats 0 on a simple menu-created chamber. The preview exit restarted the chamber. In the full export the player entered the departure elevator and rose from Z -48 to +132 before the fade. This run used the earlier arm64 build during recompilation. The more complex wired chamber has a separate official CachyOS playthrough above.
- [x] Relaunch showed exactly one recovered chamber with the cube and button. UI deletion removed both files. The final Release client skips registered development-only statistics hooks that the dispatcher rejects. A final editor open/close showed neither unknown Puzzle Maker command. The direct Mac checks used scoped input with sound disabled. Unrelated cl_thirdperson, joy_* and sdl_displayindex messages remain. The wired map compiled and loaded on M1. Its full solution on M1 remains untested.
- [x] Final arm64 package and isolated install matched. The Mac combined patch SHA-256 `39d8657cb61ea5e620431430bad36315822814afd3a721a25b6a5c642656e862` matched `git diff --binary b5686cba -- src ':!src/puzzlemaker/tests'` on Linux. Mac logs and captures are in `/Users/vavrinakm/Developer/portal2-arm64-b5686cba.XPixiN/p0/`. All owned game, input harness and compiler processes were closed.
- [ ] Physical keyboard, mouse and controller usability on hardware, live Steam Cloud conflict handling and Workshop publication remain outside these isolated tests.

### DualSense navigation and Steam Input on macOS

- [x] Compared the installed PS5 profile for app 620 and the local Steam layout. Both map Cross and Circle to select and cancel in MenuControls. In PuzzleMaker those buttons send Enter and Ctrl+Z and the D-pad scrolls. The welcome screen previously requested PuzzleMaker and Back requested FPSControls. Neither binding supports normal menu navigation.
- [x] Keep MenuControls through the community screens, chamber list, save and rating dialogs, including Workshop overlay failures. Welcome initially focuses BtnPlayTestChambers and reuses the selected button on return. A paused BSP preview uses FPSControls on resume even when the editor session is still active.
- [x] Linux x86-64 build passed. An isolated GCC ASan/UBSan harness in `~/puzzlemaker_bins/pad/` exercised the macOS polling and selection functions with synthetic Steam data. The previous build failed six of eight checks. All eight passed after the change, covering a pending layout before first connection, a held press, action deactivation, the next press, handle refresh, reconnect, removal of a second pad and removal of all pads in split screen. This test exercises event generation independently of VGUI and Bluetooth.
- [x] In an isolated arm64 Release test with a Bluetooth DualSense detected by Steam, temporary instrumentation fed only active digital actions into the normal polling path. Two Down presses from Solo reached Community. Select opened the welcome panel on BtnPlayTestChambers. Two more Down presses and Select opened My Chambers. Down selected the saved test chamber. Cancel returned to BtnTestChambers and then BtnCommunity with MenuControls retained. Both test sessions closed normally.
- [ ] Repeat with physical buttons in a normal Steam launch. Open an existing chamber, pause, return, then open a preview and resume play. Check that the editor uses scroll/undo and gameplay uses jump/use. Pause and return requested the expected layouts, but Steam kept reporting MenuControls when the sandbox requested PuzzleMaker. Steam logged no app 620 controller focus change for this direct launch. Both spellings of PuzzleMaker resolved to handle 3. A separate HID read failure coincided with the DualSense disappearing from the macOS device list. The event tests do not establish the cause of the disconnection.
- [x] Clean arm64 rebuild matched all 35 pre-instrumentation package files byte for byte. Combined source diff from b5686cba excluding tests matched Linux SHA-256 `f6eb363fbd48ed994cccad66429b92e6eb61d3e773c86b83f9356aa04446890f`. Updated only client.dylib, inputsystem.dylib and the receipt in Steam. Verified all package files and a no-op repeat install. Rehearsed both rollback stages on a separate copy. The live game stayed closed.

### DualSense after exiting the campaign

- [x] Replayed the reported path in an isolated M1 install on sp_a1_intro5. Pause, navigate down four times to Exit to Main Menu, then confirm. On 72fa88bb the pause window requested MenuControls at 43.461 s, its close handler requested FPSControls at 43.462 s and the main menu requested MenuControls at 43.494 s. The transient layout change was reproducible. Sustained loss of input was not reproduced with simulated button presses.
- [x] A pause window now restores play controls only while GameUI is hidden and a playable level is loaded. Movement processing defers its resume transition across disconnect and menu background frames. The Linux x86-64 build passed. A standalone harness in `~/puzzlemaker_bins/mapreturn/` ran the two production transition paths with scripted visibility and level state. All nine cases passed, including returning to the editor, resuming a playable preview and starting a campaign after a background map.
- [x] Repeated the campaign exit on the patched M1 client. Only level entry requested FPSControls. All six layout requests during exit were MenuControls. Focus returned to BtnPlaySolo. Down moved to BtnCoOp, Up returned to BtnPlaySolo and Select opened SinglePlayer on BtnContinueGame. No save was opened or written by the test. The test game and tools closed.
- [x] The user confirmed that the DualSense responds in the main menu after leaving the campaign on the Mac with fix `4e6b798f`. The isolated test verified request order and VGUI routing with simulated inputs. Steam continued to report MenuControls during gameplay in that directly launched test instance.
- [x] Installed the clean arm64 Release client and receipt after backup. All 35 files matched, code signing verified and the repeat installer dry run reported no changes. Restoring to 72fa88bb and then P0 was tested on a private copy. No live launch, Steam settings or user saves were involved.

### Pedestal mounting height and overlapping editor frame

- [x] Traced the 1680 × 1050 report to chamber cell (2,2,2), yaw −90°. The stock instance origin (320,320,320) matched the saved puzzle. Its prop_button landed at (320,368,264) over a floor at Z=256. The switch001 mesh starts at local Z≈0. The intervening eight units are an invisible func_noportal_volume.
- [x] VBSP corrects the SDK pedestal_button.vmf child named button at local (−48,0,−56) before transforming the instance. Its base now sits at Z=−64 in instance space. The portal blocker, relays, P2C records and VMF placements stay unchanged. A different child origin, including an already corrected template, does not match the fixup.
- [x] The compiled all-palette regression rejected the previous Z=136 over Z=128. Recompiling the same VMF changed only the pedestal origin in the entity lump. BSP plane, face, model, brush and brushside lumps matched byte for byte. Linux x86-64 Release build and run_linux.sh passed, including timer wiring and 15 VMF round trips.
- [x] The property rows and click targets share a frame inset. The right rim stops at the footer, which stacks hints, budget bar and numbers using font height. Czech offscreen runs at 640 × 480 and 960 × 540 passed. The widescreen regression checks the lower-right hint strip and the margin next to the properties and clicks + to change the saved timer from three to four seconds.
- [x] On M1 arm64 Release at 1680 × 1050, the property controls cleared the frame by eight pixels and the hint remained visible across the bottom. On a private copy of the reported chamber, + and − changed the delay from 3 to 4 seconds and back. The test game was closed afterwards.
- [x] Rebuilt the reported preview VMF privately with macOS VBSP, VVIS and VRAD. Of 475 BSP entities only button9-button's origin changed, from (320,368,264) to (320,368,256). Geometry, portal blocker and wiring matched. Verified the Steam update and rehearsed rollback to 4e6b798f in a sandbox. The existing save and cached BSP were left intact. Rebuild with F9 to pick up the fix. Physical interaction with the switch in that chamber remains untested.
- [x] Linux Czech offscreen preview passed on retry with the pedestal at (528,448,0). Canceled each compiler stage, rebuilt, walked through the entrance and sent Press to the button. The exit opened at 8.97 s and closed at 12.97 s. Captures confirmed cyan, orange and cyan indicator states.

### Live Steam Workshop upload

- [x] The user uploaded a test chamber to Steam Workshop and confirmed that it passed Steam's automated check for harmful content. The user then deleted the test item. This manual test covered the initial upload. Updating an existing item and downloading and playing it from another account remain unverified.

### Steam Cloud scope and local chamber transfer

- [x] On the M1, app 620's local UFS metadata contained one Auto-Cloud rule for campaign saves in portal2/SAVE/{64BitSteamID}/*.sav and their TGA siblings. Both available cloud logs agreed. The last upload completed successfully and all nine local cache entries, including seven campaign saves, matched their recorded hashes. This was an offline inspection of local evidence. No server query or second-device conflict was attempted.
- [x] The user's editable P2C and matching JPEG were under update/puzzles/<user> and absent from the sync records. Workshop used mymaps for the BSP and preview. Preserve these scopes. A Workshop upload does not back up the editor source.
- [x] Added the standalone portal2_chambers.py tool. On M1 the local backup captured one P2C/JPEG pair. A read-only live comparison found two identical files. Both restored byte-for-byte to an empty private folder. Repeat preview found nothing to add. The originals retained their hashes, inodes and modification times. No personal map or backup left the Mac.
- [x] On Linux, backed up and restored two retail v14 fixtures and a test JPEG. The offscreen client reopened the restored wired chamber, preserved 8 metadata fields, 140 voxel rows, 15 items and 10 connections over two saves, exported identical VMFs and compiled the BSP. Results are in ~/puzzlemaker_bins/offscreen_5c_pibok. Seven transfer tests passed on Linux and M1, including conflicts, corrupt ZIP contents, rollback after a failed link and account isolation.

### Clean Apple Silicon distribution verification

- [x] Built arm64 Release on M1 in a separate checkout with a newly generated Xcode project, derived data and products, reusing local dependencies. The source delta from b5686cba excluding src/puzzlemaker/tests matched c8588a6a (SHA-256 67e346c4a67422fc5108dc3f620865fa35c2f8971db43291c8b18fb3fb607e4e). The package contained 33 arm64-only binaries, a universal Steam API runtime and the launcher script. All 34 Mach-O products passed local arm64 signature verification.
- [x] Added read-only installer --verify. On an isolated stock APFS copy it matched all 35 installed package files and located four FGD files and 95 distinct catalogue and nested instances. Installed and restored twice. All 3,741 stock hashes and modes matched afterwards. Only the two original launcher backups remained. Repeat restore planned zero changes.
- [x] The installed VBSP, VVIS and VRAD built a solo map in the isolated copy. The entry checks passed with 160 visibility clusters, 303338 HDR samples and 129 VHV files. No game launch on the clean Mac build or changes to the live installation. The local Mac logs are under p0/clean-dist. This covers the local build and installer, excluding public distribution and first launch on another Mac.
- [x] All 14 Python tests passed on M1 and Linux. The Linux x86-64 build completed all 67 targets and all 20 editor suites passed, including 15 VMF round trips. Logs are in ~/puzzlemaker_bins/delivery.

### Workshop storage loss after cloud staging

- [x] Reproduced a null ISteamRemoteStorage call in the previous PublishFile update path with GCC UBSan after two successful simulated cloud writes. PublishFile now returns false after the existing error dialog when storage is unavailable. New submissions also require SteamUtils for the app ID.
- [x] Linux x86-64 Steamworks client rebuilt and linked. An isolated harness compiled the actual PublishFile body with fake Steam and UI services. All eight cases passed across new submissions and updates with storage missing, context missing, utilities missing and all services present. No live uploads. Logs and harness are under ~/puzzlemaker_bins/remote-storage-fix.
