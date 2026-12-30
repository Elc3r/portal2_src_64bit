# Portal 2 64-bit macOS — Feature & Fix Parity Checklist

Tracking checklist derived from [portal2_patchnotes.md](portal2_patchnotes.md) comparing our October 2015 source baseline (`8f052273`) against:

1. **Last 32-bit macOS build (`2022-01-31`, Depot `623`, Steam Build `8114571`)** — 22 updates ahead of baseline.
2. **Current Steam release (`2026-12-07`, Steam Build `27196539`)** — +22 additional post-macOS updates.

---

## Part 1 — Parity with Last macOS Build (`2017-01-24` – `2022-01-31`)

### 1.1 Engine, Stability & Crash Fixes

- [x] **Support >32 threads on multi-core/multi-CPU systems** *(2018-03-05)*
  - `MAX_THREADS_SUPPORTED` bumped to `128` (`src/public/tier0/threadtools.h`), `MAX_THREAD_IDS` synced (`src/tier0/threadtools.cpp`), `CResourceAccessControl::MAX_THREADS` raised (`src/datacache/resourceaccesscontrol.cpp`), `IterRangeParallel` raised to `TP_MAX_POOL_THREADS` (`src/public/vstdlib/jobthread.h`), and thread-pool clamping/affinity shift hardened (`src/vstdlib/jobthread.cpp`).
- [x] **Guard against maps with corrupt mark surfaces** *(2022-01-31)*
  - Added runtime bounds checks on `pLeaf[i].firstmarksurface + j` and `outCount < realCount` with cleanup before `Host_Error` in `Mod_LoadMarksurfaces` (`src/engine/modelloader.cpp`).
- [x] **Fix crash when loading invalid/corrupt VPKs** *(2021-03-01)*
  - Validated VPK header fields, version, `m_nDirectorySize`, file bounds, directory entries/strings/part descriptors, and chunk handle bounds in `src/vpklib/packedstore.cpp`.
- [x] **Fix crash when playing a demo without the corresponding map** *(2021-03-01)*
  - Validated demo map availability in `CDemoPlayer::StartPlayback` (`src/engine/cl_demo.cpp`) and `CBaseClientState::ProcessServerInfo` (`src/engine/baseclientstate.cpp`), fixed missing `return false` on netchannel creation failure, and fixed `s_nMapLoadRecursion` leak on `CMapLoadHelper::Init` error (`src/engine/modelloader.cpp`).
- [x] **Fix demo playback for Workshop maps** *(2021-05-17)*
  - Preserved `maps/`-relative path in demo header when recording (`src/engine/cl_demo.cpp`) and added Workshop map path normalization/resolution (`CL_ResolveWorkshopMapName`) during demo playback (`src/engine/baseclientstate.cpp`, `src/engine/cl_demo.cpp`).
- [x] **Show an error dialog when launched without Steam running** *(2017-07-28)*
  - Implemented native macOS `CFUserNotificationDisplayAlert` in `Sys_MessageBox` (`src/engine/sys_dll.cpp`), fixed `CFStringCreateWithCString` encoding in `src/launcher/launcher.cpp`, tracked `SteamAPI_InitSafe()` result in `src/engine/cl_steamauth.cpp`, and showed an error dialog and aborted startup in `CEngineAPI::SetStartupInfo` (`src/engine/sys_dll2.cpp`) when Steam is not running (bypassable with `-nosteam` / `-textmode`).
- [x] **Fix memory leak on level transitions** *(2021-02-18)* — verified via Ghidra diff (`Depot 623`+`624`, macOS `2020-07-09` `3687515746568547273`/`3146312825669329686` vs `2021-03-02` `1536335892727569094`/`1859571951629532671`) and live on arm64 Release.
  - **Valve's original fix:** Release level material references and caches during `LevelShutdownPostEntity` in `CAutoInitBasicPropPortalDrawingMaterials` (`0x004770b0`, `src/game/client/portal/c_prop_portal.cpp`), `CPortalRender` (`0x004875a0`, `src/game/client/portal/portalrender.cpp`), `CAutoInitPortalDrawingMaterials` (`0x0045b500`, `src/game/client/portal/c_portal_base2d.cpp`), `CAutoInitPlayerSilhoutteMaterials` (`0x0046e9e0`, `src/game/client/portal/c_portal_player.cpp`), and `CAutoInitRopeShadowDepthMaterial` (`0x002d3700`/`0x002d3740`, `src/game/client/c_rope.cpp`). Add `CParticleSystemMgr::Shutdown()` (`0x007d7ad0`, `src/particles/particles.cpp`) called from `CHLClient::Shutdown` (`0x001e09e0`) and `CServerGameDLL::DLLShutdown` (`0x003adbf0`), release `g_material_WriteZ` in `CViewRender::Shutdown` (`0x0063d390`, `src/game/client/view.cpp`), and route `_rt_SmallFB0`/`_rt_SmallFB1` (and glow `_rt_FullFrameFB`) lookups through `GetSmallBuffer0()`/`GetSmallBuffer1()`/`GetFullFrameFrameBufferTexture(0)` (`src/game/client/rendertexture.cpp`, `c_portal_player.cpp`, `glow_outline_effect.cpp`, `viewpostprocess.cpp`).
  - **Port-specific fixes:** Balance TOGL surface references in `IDirect3DTexture9::GetSurfaceLevel` and reuse VTF resource buffers across texture loads; release temporary VScript handles, map resource lists, parsed address strings, and unsent client/server statistics.
  - On arm64 Release, alternating `sp_a2_laser_intro` and `sp_a2_triple_laser` reduced macOS `leaks` at the ninth load from 2,485,856 to 39,056 bytes (23,185 → 0 leaked `IDirect3DSurface9` objects), a 300-cycle VTF read test reported zero leaks, and a 4-map transition run (`sp_a2_laser_intro` → `sp_a2_bridge_intro` → `sp_a2_bts1` → `sp_a3_jump_intro`) with `mat_reloadmaterial` shut down with zero leaked portal/rope/silhouette/particle/writez material refs.

### 1.2 Security & Exploit Fixes (2017–2022)

- [ ] **Fix potential RCE when processing voice data** *(2019-12-16)*
  - Bounds/length validation in `CGameClient::ProcessVoiceData` (`src/engine/sv_client.cpp`) and `CClientState::ProcessVoiceData` (`src/engine/servermsghandler.cpp`).
- [ ] **Fix potential buffer overflow in closed captions** *(2018-10-31)*
  - Bounds checks for tag parsing and string copies in `src/game/client/hud_closecaption.cpp`.
- [ ] **Fix Squirrel VScript engine exploits (HackerOne)** *(2022-01-31)*
  - Audit and harden `src/vscript/languages/squirrel/` (VM bounds checks, sandbox escapes, memory corruption).
- [ ] **Backport general Source engine security/RCE patches** *(2017-01-24, 2017-06-30 One Up Security, 2017-11-30 sigsegv/PistonMiner, 2018-10-31, 2019-09-30)*
  - Harden netchannel / `SVC_*` / `CLC_*` / `UserMessage` parsing, BSP/MDL/VTF/VMT/demo loaders, and file-transfer / concommand restrictions.

### 1.3 Workshop, UGC & Steamworks SDK

- [x] **Update Steamworks SDK headers & interfaces** *(2017-09-08, 2022-01-31)*
  - Updated from 1.35 to [1.53a](https://github.com/rlabrecque/SteamworksSDK/tree/37e939ea0d938b43a0466d0aa6ed4619c300a7c7) with `SteamController008`, `SteamInput006`, `SteamUGC016` and 64-bit Steam Cloud quotas. Existing Workshop transfers still use `ISteamRemoteStorage`.
- [x] **Remove 100 MB Workshop level file size limit** *(2021-05-17)*
  - Chunked `ISteamRemoteStorage::UGCRead` in `CUGCFileRequest::Steam_OnUGCDownload` (with `EnsureCapacity`) and streamed uploads via `FileWriteStreamOpen` / `FileWriteStreamWriteChunk` / `FileWriteStreamClose` in `CUGCFileRequest::StartUpload` using `k_unMaxCloudFileChunkSize` chunks (`src/game/shared/ugc_utils.cpp`), matching Valve's Steam client chunking contract.
  - Also synthesized a zeroed secondary model header (`EnsureStudioHdr2`) in `src/datacache/mdlcache.cpp` for legacy v44 `.mdl` props packed in Workshop maps with `studiohdr2index == 0`, preventing the 64-bit `Studio runtime pointer requires a secondary model header` engine error. Verified live on Steam with a 389 MB Workshop map (`moneyquest1_rm.bsp`, ID `3860474129`).
- [ ] **Fix >32-bit Workshop IDs in voting & quick queue + fix missing thumbnails in map voting dialog** *(2020-07-09 — implemented, needs live Steam test)*
  - [x] Added 64-bit `Portal2_GetCurrentCommunityMapID()` using `strtoull` (`src/game/shared/ugc_utils.h`, `src/game/shared/ugc_utils.cpp`) replacing `atol(cm_current_community_map.GetString())` across `basemodpanel.cpp`, `portal_player_shared.cpp`, and `vscript_server.cpp`.
  - [x] Fixed 64-bit-to-`int` subtraction truncation in `SortMapSubscriptionTimes` (`basemodpanel.cpp`), `CommunityMapListSortFunc`, and `QueueHistoryListSortFunc` (`vcommunitymapdialog.cpp`).
  - [x] Removed the shadowing local `CUtlBuffer srcBuf;` in `RateMapDialog::ThumbnailLoaded` (`src/game/client/portal2/gameui/portal2/vratemapdialog.cpp`) that cleared the JPEG buffer before decoding.
  - [x] Enabled community map loading screens (`vloadingprogress.cpp`) and Bendy player model detection (`portal_player_shared.cpp`) under `PORTAL2_WORKSHOP`. Verified live in-game thumbs-up voting syncing to Steam for Workshop ID `3860474129`.
  - [ ] Live Steam test: finish a queued PeTI map, verify the thumbnail renders in the Rate Test Chamber dialog, and advance to the next map via Next Puzzle.
- [ ] **Remove subscribed map download limits + raise history queue limit to 500 with `cm_max_history_chambers` convar** *(2020-07-09 — implemented, needs live Steam test)*
  - [x] Added `cm_max_history_chambers` (default `500`, `FCVAR_ARCHIVE`) and `cm_max_quickplay_maps` (default `50`, `FCVAR_ARCHIVE`) in `src/game/client/portal2/gameui/portal2/basemodpanel.cpp`, keeping subscribed map enumeration uncapped and offsetting history queries (`m_nTotalQueueHistoryEntriesOffset`) to fetch the most recent entries. Verified both convars live on ARM64 Release.
  - [ ] Live Steam test: open the History tab in Community Test Chambers and launch a Quick Play queue.
- [ ] **Support per-map particle manifests (`maps/<mapname>_particles.txt` & `particles/map_manifest.txt`) for Workshop levels** *(2021-02-18 — implemented, needs live Steam test)*
  - [x] Implemented `ParseParticleEffectsMap` (`src/game/shared/particle_parse.h`, `src/game/shared/particle_parse.cpp`) called from `CHLClient::LevelInitPreEntity` (`src/game/client/cdll_client_int.cpp`) and `CServerGameDLL::LevelInit` (`src/game/server/gameinterface.cpp`). Checks `maps/<mapname>_particles.txt`, `maps/<basename>_particles.txt` (for `workshop/<handle>/<mapname>` paths), and `particles/map_manifest.txt`, restricting entries to the `particles/` directory. Verified both manifest paths and path-traversal rejection on client and server in ARM64 Release.
  - [ ] Live Steam test (optional): load a Workshop map with packed custom particles and verify they render cleanly.
- [ ] **Fix Cave Johnson voice lines not progressing in queued Workshop levels** *(2021-02-18 — implemented, needs live Steam test)*
  - [x] Replaced `atol` with 64-bit `Portal2_GetCurrentCommunityMapID()` in `GetMapIndexInPlayOrder` and `SetMapAsPlayed` (`src/game/server/vscript_server.cpp`), ensured `scripts/` exists before saving `scripts/vo_progress.txt`, and fixed `KeyValues` cleanup on I/O failure. Verified >32-bit Workshop ID (`3000000001` / `3000000002`) persistence and reload in `vo_progress.txt` via VScript on ARM64 Release.
  - [ ] Live Steam test: play 2 queued PeTI singleplayer maps back-to-back and verify Cave Johnson advances lines and writes both 64-bit IDs to `update/scripts/vo_progress.txt`.

### 1.4 Gameplay & Rendering

- [x] **Fix unlit custom maps leaving `mat_fullbright 1` stuck for the rest of the session** *(2021-05-17)*
  - Tracked auto-forced fullbright (`s_bForcedFullbright`) in `src/engine/gl_rmisc.cpp` and reset `mat_fullbright` to `0` on subsequent lit maps (`R_LevelInit`) and level shutdown (`R_LevelShutdown`).
- [x] **Fix `OnFiredPortal2` entity output never firing** *(2021-02-18)*
  - Fired `m_OnFiredPortal2.FireOutput( pPlayer, this )` in `CWeaponPortalgun::SecondaryAttack` (`src/game/shared/portal/weapon_portalgun_shared.cpp`).
- [x] **Make portalgun viewmodel receive dynamic lights (projected textures)** *(2021-02-18)*
  - The first-person portal gun receives projected lights from the BSP leaves it overlaps. Each light contributes once across those leaves. Verified on ARM64 Release in `sp_a2_triple_laser` with red and green projected light, `r_flashlightmodels 0` and the light switched off.
- [x] **Improve client-side prediction for co-op play** *(2021-02-18)*
  - Compared [Linux depot 661](portal2_patchnotes.md#complete-linux-depot-661-manifest-history-steamdb-20142026) in Ghidra, from `7885214689180019651` to `123750221137126242`. Addresses below are ELF offsets from the image base.
  - Valve switched remote players to full-precision origins and marked both players' origins as frequently updated (`server.so`, `DT_PortalNonLocalPlayerExclusive` at `0x8ed690` → `0x99aa30`). Commit `7c4efa91` already matched the tables and receive proxies. Portal 2 now also skips cell reconstruction for every player (`client.so`, `C_BasePlayer::ShouldRegenerateOriginFromCellBits` at `0x9c9330` → `0x9ecbb0`).
  - `CBaseViewModel::CalcViewModelView` (`0x78e2f0` → `0x7a66d0`) applies weapon lag after weapon bob, only with a weapon and outside prediction. The co-op `CPredictedViewModel::CalcViewModelLag` (`0x8ba310` → `0x8db3c0`) delegates to the base implementation. Replaying commands no longer advances weapon sway.
  - Verified on two arm64 Release clients over loopback. With `cl_predict 1`, `cl_showerror 2` and `net_fakelag 80`, the guest reported one tick-base correction and no origin differences during movement and turning on `mp_coop_doors`. Both players stayed active through `changelevel mp_coop_catapult_1`. Origin corrections still occurred during the transition and respawn.
- [x] **Investigate & fix macOS/Linux material rendering issue + misc. rendering/in-game optimizations** *(2019-09-30, 2021-02-18, 2021-05-17, 2022-01-31)*
  - Compared four pairs of [Linux depot 661 manifests](portal2_patchnotes.md#complete-linux-depot-661-manifest-history-steamdb-20142026) and cross-checked the named functions in Ghidra against the 32-bit macOS builds. The general performance notes do not enumerate every optimization.
  - **2019-09-30** (`825572871033348245` → `5585201154185682693`). In `libtogl.so`, `CreatePixelShader` (ELF offset `0x2e110`) changed the `phong_ps` shadow mask from `0x8010` to `0x0010`. Linux ToGL now compares depth on s4 only. Ambient occlusion on s15 uses ordinary texture sampling. macOS already selected s4.
  - **2021-02-18** (`7885214689180019651` → `123750221137126242`). Inlined ToGL matrix access and multiplication, preserving in-place products. The corresponding calls disappeared from `shaderapidx9.so` and from the macOS `UpdateMatrixTransform` and `SetVertexShaderModelViewProjAndModelView` paths. Also fixed the Linux/Windows ToGL matrix comparisons to check all 16 floats.
  - **2021-05-17** (`8541471664737811305` → `3564357265347082804`). `CMatRenderContext::DrawScreenSpaceQuad` in `materialsystem.so` (`0x7cbf0` → `0x62b00`) switched from four vertices and six indices to three of each. The same triangle covers undivided full-viewport rectangles, as in macOS `DrawScreenSpaceRectangle` at `0x84d80`. Partial and subdivided rectangles retain their quads.
  - **2022-01-31** (`1379718481839503052` → `5960252674756221864`). Inlined `VectorNormalize` with the original length return value and epsilon guard. The June Linux material system had 37 calls to the routine at `0xd30b0`. The January build drops that routine, and macOS `CalcHemisphereColor` computes the length and scale directly.
  - Verified the arm64 Release build on macOS. Standalone checks covered both ToGL sampler selectors and matrix implementations, plus 3,880 screen geometry cases. Linux gameplay remains untested.
  - Rechecked the FFmpeg exposure fix from `3c1e1539` in the arrival elevator of `sp_a2_triple_laser`. With `mat_disable_bloom 1`, switching `mat_force_tonemap_scale` from `1` to `4` kept the blue panel at mean RGB (76, 144, 162) while the floor brightened from (37, 41, 42) to (77, 84, 86). Restored automatic exposure with `mat_force_tonemap_scale 0` and bloom with `mat_disable_bloom 0`.

### 1.5 Controllers, Steam Input & Split-Screen

- [ ] **Add local co-op support for 1 controller + 1 mouse/keyboard player** *(2019-11-20)*
- [ ] **Add local co-op support from the community co-op map queue** *(2019-11-20)*
- [ ] **Implement 360° Spin action** *(2021-02-18)*
  - Currently only 180° `in_lookspin` exists in `src/game/client/in_joystick.cpp`.
- [ ] **Add digital controller navigation to Community Test Chambers browser & Workshop voting + fix stuck UI state transitions** *(2019-09-30)*
- [ ] **Allow inviting friends to co-op with a controller** *(2021-02-18)*
- [ ] **Fix mouse/keyboard ping & taunt breaking after using a controller** *(2021-02-18)*
- [ ] **Fix ping radial menu showing during controller quick-ping** *(2021-02-18)* (`src/game/client/portal2/radialmenu.cpp`)
- [ ] **Respect per-player input types in Game Instructor & per-player rumble in split-screen** *(2021-02-18)* (`src/game/client/c_rumble.cpp`, `c_gameinstructor.cpp`)
- [ ] **Make intro video skippable by any button on a Steam Controller** *(2021-03-01)* (`src/game/client/portal2/gameui/portal2/vattractscreen.cpp`)
- [ ] **Fix missing Challenge Mode footer buttons under Steam Input** *(2019-11-20)* (`src/game/client/portal2/gameui/portal2/vchallengemodedialog.cpp`)
- [ ] **Fix XInput options hidden when using a Steam Input controller in Gamepad config** *(2019-11-20)* (`src/game/client/portal2/gameui/portal2/vcontrolleroptions.cpp`)
- [ ] **Migrate from `ISteamController` (`SteamController008`) to `ISteamInput` (`SteamInput006`)** *(2018-05-21, 2019-09-30, 2021-03-01, 2021-06-02)*
  - [ ] Move initialization, shutdown, action sets and input polling to `ISteamInput` in `src/inputsystem/steamcontroller.cpp` and `src/game/client/in_steamcontroller.cpp`.
  - [ ] Show the active controller’s button glyphs in HUD hints and the main menu. Keep the macOS font fallback when Steam has no glyph.
  - [ ] Use each player’s Steam Input handle for vibration, haptics and the controller binding panel.
  - [ ] Test reconnects, radial menus and two-player split-screen on macOS with Steam Input enabled and disabled. Check for duplicate input from `GameController.framework`.

### 1.6 UI, Menus & Localization Code

- [ ] **Remove obsolete "Trading Coming Soon" button** *(2021-02-18 — implemented, needs live Steam test)* (`src/game/client/portal2/portal2_econ_ui.cpp`)
  - [x] Defensively hide/disable `TradingButton` in `CPortal2EconUI::ApplySchemeSettings` and remove the obsolete `trading` command handler (`ShowMessageBox("#P2Econ_TradingTitle", ...)` / `OpenTradingStartDialog()`).
  - [ ] Live Steam test: open Robot Enrichment / Econ UI and verify no Trading button or popup appears.
- [x] **Use higher-resolution player avatars throughout the game** *(2021-02-18)*
  - [x] Changed `CUIGameData::AccessAvatarImage` and `CGameUiAvatarImage::SetAvatarXUID` / constructor defaults from `MEDIUM` to `LARGE` (`src/game/client/portal2/gameui/portal2/uigamedata.h`, `uiavatarimage.h`, `uiavatarimage.cpp`) and upgraded `CAvatarImagePanel::SetAvatarBySteamID` (`src/game/client/vgui_avatarimage.cpp`) to prefer `eAvatarLarge` / `eAvatarMedium` over `eAvatarSmall`.
  - [x] Fixed `ImagePanel::PaintBackground` UAF crash in `CommunityMapDialog::UpdateAvatarImage` (`src/game/client/portal2/gameui/portal2/vcommunitymapdialog.cpp`, `vratemapdialog.cpp`, `uigamedata.cpp`) when switching Workshop maps while a `LARGE` avatar is still downloading asynchronously from Steam (matching Valve's `client.dylib` fix).
  - [x] Live Steam test: high-res avatars verified in menus, leaderboards, and switching between Community Test Chambers maps without crashing.
- [ ] **Fix wrong avatar shown in co-op after playing a Workshop level** *(2021-02-18 — implemented, needs live Steam test)*
  - [x] Record `m_xuidAvatarImage` in `CBaseModPanel::SetupCommunityMapLoad()` (`src/game/client/portal2/gameui/portal2/basemodpanel.cpp`) when the author's avatar is acquired so `SetupPartnerInScience()` properly releases it before loading the co-op partner's avatar.
  - [ ] Live Steam test: play a Workshop map, then enter online co-op and verify the partner's avatar is shown instead of the Workshop author's.
- [x] **Smarter default video settings** *(2021-02-18)* + **improved Advanced Video descriptions & dark panel UI text color** *(2021-02-18, 2021-03-01)* (`src/videocfg/videocfg.cpp`, `src/game/client/portal2/gameui/portal2/vadvancedvideo.h`, `vadvancedvideo.cpp`)
  - [x] Updated `CreateDefaultVideoKeyValues()` in `src/videocfg/videocfg.cpp` to default non-Intel GPUs to high quality (`mat_forceaniso 16`, `gpu_level 3`, `mat_antialias 4`) and desktop native resolution via `GetNearestFullscreenResolution` (verified live: regenerated `videodefaults.txt` at `2056x1329`, AF 16x, `gpu_level 3`, MSAA 4x on Apple Silicon).
  - [x] Wired live `LblDescriptionTitle` / `LblDescription` updates via `OnHybridButtonNavigatedTo` in `CAdvancedVideo`, removed legacy per-option warning modals, and applied `Color(201, 211, 207, 255)` when `UsesAlternateTiles()` is active (verified bit-for-bit identical to Windows `2026-12-07` `client.dll` and tested live in Steam).
- [x] **Fix Challenge Mode timer being cut off** *(2021-03-01)* (`src/game/client/portal2/hud_challenge_stats_panel.cpp`) — added defensive width check in `CHUDChallengeStats::PerformLayout()` complementing Steam's `portal2_dlc2/scripts/hudlayout.res`; verified live in Steam.
- [ ] **Fix text being duplicated on screen multiple times** *(2021-02-18)*
- [ ] **Improve controller button text contrast/padding & Steam Deck UI layout polish** *(2021-02-18, 2022-01-31)*
- [ ] **Verify non-English audio settings & RU/FR/ES/DE voice-over loading** *(2021-03-02)* (`src/game/client/portal2/gameui/portal2/vaudio.cpp`, `src/engine/sys_dll2.cpp`)

### 1.7 Benchmark CLI Tools

- [x] **Add `+bench_demo [name]`** (run demo and quit on completion) *(2021-05-17)* — registered `bench_demo` (`CL_TimeDemoQuit_f`, `.dem` autocomplete) in `src/engine/cl_demo.cpp` and added `+bench_demo` check in `src/engine/cl_main.cpp`; verified live in ARM64 Release dev build.
- [x] **Add `-bench_settings [name]`** (load `cfg/video_bench_{name}.txt`) *(2021-05-17)* — loads `cfg/video_bench_%s.txt` in `ReadCurrentVideoConfig` / `RecommendedVideoConfig` and guards `VerifyDefaultVideoConfig` / `CreateDefaultVideoConfig` / `ResetVideoConfigToDefaults` / `UpdateCurrentVideoConfig` in `src/videocfg/videocfg.cpp` so user `cfg/video.txt` is never overwritten; verified live with `-bench_settings low` in ARM64 Release dev build.

### 1.8 Already Addressed on 64-bit macOS

- [x] **Hi-DPI / Retina display awareness, scaling & window centering** *(2021-02-18)* — commits `f671cf9c`, `d5dfa0f0`.
- [x] **PlayStation / Switch / Xbox controller glyphs, XInput parity & Steam Input coexistence** *(2019-09-30, 2019-11-20)* — commits `1ac4f929`, `d5043320` (active slot tracking, single-player handoff, camera sensitivity, poll deduplication).
- [x] **Controller polling performance on macOS** *(2022-01-31)* — commits `8358d596` (HID notifications replacing periodic scans), `d5043320`.
- [x] **Workshop browsing & play enabled without PuzzleMaker** — commits `20a2b90a`, `3a59fac4`.

---

## Part 2 — Post-macOS Updates Worth Adopting (`2022-02-01` – `2026-12-07`)

Changes shipped for Windows/Linux after macOS support ended that are still relevant to our 64-bit macOS port:

- [ ] **Fix online co-op between 64-bit macOS and the official Windows build**
  - Steam P2P connected, but the game disconnected with `Server uses different class tables` regardless of which player hosted (macOS build `10272`, Windows build `10256`).
  - [x] Remove `CPointSurvey` and `DT_PointSurvey` from the client and server. Keep `StartSurvey` registered at ID 56 with a four-byte payload for compatibility with the official builds.
  - [x] Match the Windows handle and FOV flags and exclude the four base entity cell fields from `DT_Portal_Player`. With validation enabled, the ARM64 Release and Windows engines (Steam build `27196539` for Windows) both returned SendTable CRC `0x104B5C92` in an isolated test. All 235 tables and 1,468 properties produced identical CRC input.
  - [x] Match the nested player origin tables. Both players use full XY and Z coordinates with `SPROP_CHANGES_OFTEN`. All 2,920 properties checked across the send tables and their subtables matched Windows. The SendTable CRC alone did not catch the four origin differences.
  - [x] Test direct LAN connections in both directions with ARM64 Release and Windows under CrossOver Preview. Both players were active on `mp_coop_doors` and after a scripted `changelevel mp_coop_catapult_1`.
  - [x] Copy `portal2/bin/client.dll` from Steam into the development game during macOS setup. The ARM64 engine read the staged file using both client and server paths and returned the same CRC as the Steam copy.
  - [ ] Test Steam invites with each build hosting. Verify both players can complete a chamber and load the next map in sync.
- [ ] **Co-op & remote-player security / RCE / OOM / crash fixes** *(2023-03-14, 2023-03-25, 2023-04-26, 2024-01-05, 2024-02-02, 2024-06-03, 2024-06-24, 2025-01-20, 2026-06-26, 2026-09-29, 2026-12-07)*
- [x] **Disable "Find a Partner Online" public matchmaking** *(2026-12-07)* (`src/game/client/portal2/gameui/portal2/vpvplobby.cpp`, `vxboxlive.cpp`) — disabled `BtnQuickMatch` / `QuickMatch()` / `PVP_QUICKMATCH_XKEY` and hid `BtnQuickMatch` & `FB_YBUTTON` on PC (matching Valve's `2026-12-07` security update in `client.dll`); verified live in Steam Co-op lobby.
- [x] **Fix crash in sound mixer** *(2022-02-24)* — verified via Ghidra diff (`Depot 661`, Linux `2022-02-01` `7437943143215325558` vs `2022-02-24` `7964490413002623167`).
  - **Valve's exact fix:** The sole changed function in `engine.so` (`0x0023c080`, +16 B) is `CSentenceMixer::CSentenceMixer` (`src/engine/audio/private/snd_sentence_mixer.cpp`), fixing unsequenced UB `m_VoxWords[m_nNumWords] = pWords[m_nNumWords++];` (which wrote `m_VoxWords[1..32]`, leaving `m_VoxWords[0]` uninitialized and overflowing on 32-word sentences) by copying before incrementing `m_nNumWords`.
  - Also keep the channel aligned with the first playable VOX word, bound sentence expansion, handle missing/delayed/failed waves, skip incomplete channels during mixing, and avoid duplicate suppression for sentence mixers. Verified under ASan and UBSan.
- [x] **Fix stale material pointer crash** *(2022-02-24)* — verified via Ghidra diff (`Depot 661`, Linux `2022-02-01` vs `2022-02-24`).
  - **Valve's exact fix:** The sole changed function in `vguimatsurface.so` (`0x001092a0`, +19 B) is `CMatSystemTexture::SetMaterial(IMaterial *)` (`src/vgui2/vgui_surfacelib/texturedictionary.cpp`), incrementing `pMaterial->IncrementReferenceCount()` **before** `CleanUpMaterial()` so rebinding the same refcount-1 material cannot free it before incrementing (also hardened `ReferenceOtherProcedural`). Verified self-rebind under ASan and UBSan.
  - Also hold `CMaterialReference`s for ropes, hard light bridges, and excursion funnels, resolve paint variables per draw, and completed multi-map + `mat_reloadmaterial` runs on arm64 Release.
- [x] **Fix crash in controller vibration** *(2022-02-24)* — verified via Ghidra diff (`Depot 661`, Linux `2022-02-01` vs `2022-02-24`).
  - **Valve's exact fix:** `inputsystem.so` (`0x0000e400` → `0x0000e430`, `0x00009f70`, `0x0000bb40`) + `client.so` (`0x00845360`, `0x009a6350` → `0x009a6360`) check `GetConnectedControllers()` count and nonzero handle before `TriggerVibration` (preventing uninitialized stack handle reads) and differentiate single vs. split-screen via `IsSplitScreenActive()`.
  - Our port's `TriggerSteamInputVibrationForIndex` (`src/inputsystem/steamcontroller.cpp`) and `SetRumble` (`src/inputsystem/joystick_osx.cpp`) already enforce `m_unNumConnected` and nonzero handle checks and split-screen routing; additionally hardened `src/game/client/c_rumble.cpp` and `c_weapon_portalgun.cpp`. ASan/UBSan rumble tests and the macOS input system smoke test passed (physical motor output remains untested without hardware).
- [ ] **Verify/fix end credits subtitles and returning to main menu when credits finish** *(2026-06-26)*
- [ ] **Fix UI element scaling issue** *(2022-02-01)* and **menu visual bug with external controller** *(2022-07-21)*
- [ ] **Fix controller LED color on supported controllers** *(2022-12-15)* + **controller input bug fixes** *(2022-02-24, 2022-11-19)*

---

## Part 3 — PuzzleMaker (PeTI)

- [x] Link the native static editor into the Linux x86-64 client and run an offscreen editing, save, load and export test.
- [x] Check all palette entries, noncopyable items, boundary portalability and the light strip, laser catcher and fizzler combination in model tests.
- [x] Compile a chamber with stock instances, load the BSP and exercise a timed button and exit through server I/O on Linux x86-64.
- [ ] Verify controller switching, animated fizzlers, localized UI and live Steam avatar handling.
- [ ] Build and playtest the editor on macOS arm64, macOS x86-64 and Windows x64. See the [reconstruction ledger](puzzlemaker_reconstruct_ledger.md).
  - Encompasses PeTI fixes from `2020-05-01`, `2021-02-18`, `2021-03-02`, and `2022-01-31` (faster compiles, controller input, light strip + laser catcher + fizzler crash, fizzler retract animation, uncopyable item copy bug, boundary expand portalability, missing avatar crash, PeTI map selection text, game ↔ PuzzleMaker action set switching).

---

## Out of Scope / Not Applicable (N/A)

- **Vulkan / DXVK Native (`-vulkan`, DXVK 1.9.2a / 2.0)** *(2021-02-18, 2021-03-01, 2022-01-31, 2022-11-19)* — Last 32-bit macOS build used OpenGL/ToGL; Vulkan was Linux/Windows only.
- **Miles audio misaligned stack pointer crash** *(2022-01-31)* — 64-bit macOS uses native CoreAudio/AudioQueue + `minimp3` (`69938feb`, `32dfa109`), not Miles.
- **Windows / Linux-only fixes** — DX10 graphics bug, Windows caption language, Linux startup/BEEMod/credits/UTF-8/networking/launch crashes, Linux icon & `linux32`, Sixense MotionPack DLC.
- **Portal 2 Authoring Tools** — Hammer, Model Viewer, Face Poser, Publishing Tool (Windows-only).
- **Shipped content / VPK / localization updates** — Cavern full-bright material (`2017-01-24`), `a3_crazy_box` cubemaps (`2021-03-02`), Super 8 teaser obsolete URL (`2026-09-29`), localization strings (provided by the user's Steam game files).
- **Intermediate regressions absent from our 2015 baseline** — Falling turrets (`2021-05-19`), 32-bit OSX launch regression (`2021-06-02`), 2024 ping tool / split-screen regressions (`2024-01-05`, `2024-02-02`, `2024-02-05`).
