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
- REA `ev_c9e28dc18e67f47ab4248f7329f978daa345df3023da060985f054fe6b15b09b` covers items 0x92140, version dispatch 0x114330 and compile paths 0xf99d0 and 0xfb270. Linux names use bin/linux32 and _linux. Mach-O contains _osx at 0x1947d7. GetKeyboardModifiers at 0xfd790 polls key codes 79–86. Shortcut behavior needs runtime comparison.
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
- [ ] Linux build, runtime, macOS and Windows checks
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
- The Linux tests passed VMF plane orientation, ID uniqueness, overlay references, entity budgets, preview and dev spawn options, cooperative doors, I/O, hazard relays, droppers and catapults. Routed antlines, variable geometry for platforms and glass, and lighting parity remain open. No compiled chamber comparison yet.

## Static client and runtime milestone

- VPC builds a native static library and binds the public interface through Connect. The existing engine panel controls visibility and Steam Controller action sets. NO_STEAM omits Workshop dialogs and keeps local editor, save and compile commands. Win64 uses Windows Imaging Component for PNG, Linux and macOS use libpng. Windows and macOS builds remain untested. The four modified PuzzleMaker menu, save, chambers and frame translation units passed Linux syntax checks with Workshop enabled.
- Linux x86-64 build and offscreen 640x480 runtime passed with the stock newchamber map. Runtime logs and screenshots are in the external run8 directory. The menu covers the editor without a map. Texture regeneration converts RGBA to the hardware format including BGRA. Both shadow settings displayed the textured chamber, palette and text. Save, load, VMF export, replacement autosave and JPEG capture ran. This used SDL offscreen and -nosound. It does not verify physical input, audio, shadows on hardware, live Steam or publishing.
- The toolbar, keyboard shortcuts, palette placement, camera, triangle picking, glow submission and simple link rendering share the client frame. Quarter turns on all six attachment normals pass tests. The UI is a new implementation. Original menus, effects, full controller behavior, antline routing and animated props are incomplete.
- Linux now builds fgdlib, shaderapiempty and the three map tools. The tools accept the shipped lowercase gameinfo.txt. The shell test passed all three stages on an instance-free room generated by the exporter. The full chamber reaches VBSP through IProcessUtils and returns status 1. This VM lacks portal2.fgd and the instances/p2editor VMFs, beginning with door_entrance_1.vmf. No playable compiled PeTI map verified. All 32 palette variants passed independent export checks. The deliberately truncated PNG emits a libpng error as expected.
