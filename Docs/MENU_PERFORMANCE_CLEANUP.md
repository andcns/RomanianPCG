# Permanent tutorial menu and performance cleanup

Work on `feature/menu-performance`, based on `67748d3`, validated 17 November 2026. Local commits only; no merge or push. Work is AI-assisted under Andrei's direction, without attributing programming or audio work to teammates.

## Main menu behavior

The four main choices are **New Journey, Tutorial, Settings, Quit**. Tutorial is always available and launches seed **175** with the same three locked weather tracks, normal resources, seeded starting items, capacity, travel, folklore and Graveyard rules. Choosing it again resets to the identical starting state. New Journey selects a procedural seed from the first launch, avoiding both 175 and the current run seed. The automatic first-run flag, preference writes and unused configuration include were removed. An old `StartedPresetV1` INI entry is ignored.

Settings uses Unreal's existing `UGameUserSettings`: Display (Fullscreen/Borderless/Windowed), Quality (Low/Medium/High/Epic/Cinematic) and Frame limit (30/60/120/Unlimited). Controls edit a draft; Apply commits and saves it, while Back/Escape discards it. Custom quality remains intact unless changed. The existing visual style and pattern texture are reused. Starting either journey disables further selection, and both flow through the original `RunSeed` initialization path. No gameplay tutorial UI is added.

![Four menu choices](Evidence/MenuPerformance/menu-four-options.png)
![Settings](Evidence/MenuPerformance/menu-settings.png)

## Native cleanup and actual optimization

Native controller and HUD reads now use `GetRunStateView()`, a const reference to the existing authoritative state. The Blueprint-facing `GetRunState()` still returns its normal copy. Per-frame status, pending-decision, destination-card and HUD reads therefore avoid copying all transaction histories, assignments and weather arrays. Presented arrival snapshots remain explicit copies at travel commitment. No cache of gameplay results or costs was introduced, so quotes/equipment/folklore cannot become stale.

The Graveyard HUD now keeps a weak reference to the tagged exit marker and re-discovers it if invalid. This removes the repeated actor search while a valid exit exists. The HUD belongs to one world; it cannot retain the old map through travel. An obsolete random-stream include was removed. Settings label arrays use specific names to avoid a collision with the inventory widget under Unreal combined-source compilation. These changes preserve timing, conditions, ownership, purchases and transition contracts.

In the representative late-run microbenchmark, 50,000 full-state copies and scalar reads cost **53.60 ms**, or about **1.07 microseconds per read**. Reference reads were below meaningful timing resolution (the compiler can simplify the loop). This demonstrates avoidable copying, not an FPS speedup claim. Eight real board samples measured native generator calls at **4.13–18.82 ms** and certification at **0.116–0.296 ms**. These samples exclude the full scene's decorative loading.

## Blueprint organization, without rewriting accepted generators

Exactly five assets were edited: BoardGenerator, BoardEnvironmentGenerator, BoardFences, BoardNaturalScatter and LightingController. Changes comprise **11 completely disconnected nodes**, **two unused duplicate tree variables** (`TreeScatterStream_0`, `TreeMeshFootprintRadius_0`), **124 previously Default/uncategorized members**, and **eight graph layouts**. No Blueprint class, map, mesh, material, palette, scatter rule, exposed variable name or callable function was removed. All project-owned Blueprint variables now have explicit categories; imported template/animation/control-rig categories remain as authored.

Surviving node classes, names, titles, pin defaults and exact pin-to-pin links were compared before and after edits and compilation; every comparison passed. Original files were backed up locally. The long serial palette graph is folded into numbered alternating rows, pure inputs sit near consumers, and existing author notes are retained. This is presentation cleanup; disconnected-node removal does not claim a runtime generation speedup.

| Graph | Duplicate node positions before | After |
|---|---:|---:|
| BP_BoardEnvironmentGenerator / RenderSurfacePathHalf | 4 | 0 |
| BP_BoardEnvironmentGenerator / PlaceSpacedStone | 67 | 0 |
| BP_BoardEnvironmentGenerator / PrepareTreePalette | 0 | 0 |
| BP_BoardNaturalScatter / TryGrassCandidate | 0 | 0 |
| BP_BoardNaturalScatter / TryMediumCandidate | 0 | 0 |
| BP_BoardNaturalScatter / ScatterMediumGroup | 0 | 0 |
| BP_BoardNaturalScatter / TryVergeCandidate | 0 | 0 |
| BP_LightingController / ApplyEnvironmentVisuals | 0 | 0 |

Bell/puzzle assets, Graveyard generator/scatter assets, Villager rules and all maps remain unchanged. Compatibility functions and callbacks are retained even when no internal call site is visible: native reflection, config, maps and authoring scripts can invoke them. The audit identified **694 reference-free candidates**, which is insufficient proof of redundancy. They include intentional authoring/template assets; none were deleted or moved. Asset pruning would not automatically improve runtime performance, especially for assets already excluded from a map cook.

## Project-wide check and measurements

The read-only audit inspected **1,080 registered /Game assets**, including 22 ordinary Blueprints, one animation Blueprint and three control-rig assets. It checked K2 graphs, compiler diagnostics, variable categories, actor ticking, package references, redirectors and large assets. RigVM graph semantics and third-party plugin internals were not rewritten. Board and biome generator actors already have ticking disabled; no blanket tick disabling or rendering-quality reduction was needed.

The final offscreen renderer run completed and exited cleanly across **32 cases**: Main Menu, Settings, Clear/Rain/Fog on Morning and Evening boards, and all **eight Graveyard layouts × three weather states** at Evening. Screenshots were captured separately so capture resources do not contaminate timings. The real profile viewport was **1245×550**; UI captures were **1280×720**. This is editor + PIE on the available RTX 4060, with editor pacing visible near 8.33 ms. It is not a packaged-game or lower-end-PC performance guarantee.

- Mean measured application-frame intervals across the 32 warm samples: **8.33–8.49 ms**. Largest sampled interval: **49.02 ms**, including a collection hitch.
- Whole CSV capture, including loading and transitions: GPU time median **2.25 ms**, 95th percentile **3.13 ms**; RHI draw calls median **115**, 95th percentile **148**, maximum **204**. These counters include editor work.
- Editor process physical memory median **4602 MB**, maximum **4935 MB**; local GPU usage reached about **1778 MB**. These are process/profile counters, not isolated packaged-game budgets.
- The largest frame in the unfiltered capture was **3.53 seconds** during first map loading. The pre-baked Graveyard generator is **100,806,742 bytes** on disk. The loading cover already handles this journey boundary, but cold loading and packaged size remain release risks. Its accepted data representation was preserved.
- Sampled boards contained 168 instance components / 2,536 instances; sampled Graveyards had 61 instance components / roughly 8,343–11,804 instances. Instancing and accepted visibility rules remain intact.

## Verification and explicit failures

| Check | Result |
|---|---|
| Editor Development compilation | Passed |
| Windows Shipping compilation | Passed |
| Native suite including performance test | **41 passed**, one test retains existing Blueprint comment GUID warnings |
| Seed sweep after cleanup | **2,048/2,048 certified**; every exported seed row is identical to the previous final audit |
| Menu integration | **53 checks**, New Journey → Tutorial → Tutorial → New Journey, settings draft/cancel/apply |
| Production live progression | **312 checks**, completed one- and two-Graveyard routes, ownership/Bani persistence, replay and normal New Journey |
| Renderer profile | **32 cases complete**, clean exit |
| Post-cleanup graph audit | No inspection errors or graph compile errors; zero duplicate node coordinates in the eight reorganized graphs |
| Historical tree/building validator | **Fails before and after cleanup** at the old `ISM_Trees` mesh/collision assertion |
| Historical terrain/river validator | **Fails before and after cleanup** at the old grass/dirt/road ownership assertion |

The last two failures were reproduced with the exact untouched task backups, then the edited assets were restored byte-for-byte and their hashes checked. They are not hidden, counted as passes, or fixed by changing the accepted generator. The [accepted board handoff](BOARD_LOCKED_BIOME_HANDOFF.md) documents the replaced unit-tree palette and explicitly warns that historical validators contain superseded terrain/dressing assumptions. The precise terrain assertion remains a diagnostic requiring a current art-contract review; this cleanup does not certify that old specification. No unrelated generator behavior was changed to satisfy it.

Existing shared-biome comment-node GUID warnings and the installed compiler's newer-than-preferred-version warning remain. Bell completion is unchanged. No fresh cook/package, physical-input run or second-PC benchmark is claimed. Public packaged settings persistence and release-frame pacing still need their normal submission playtest.

After committing the source, normal combined-source **Editor and Shipping builds passed again**, followed by **all 41 native regressions** with a separate 16-seed smoke sample. The full 2,048-seed and renderer results above are retained unchanged.

## Reproduce and evidence

Run `Tools/validate_main_menu.py` in a disposable editor on `LVL_MainMenu`, backing up/restoring Saved user settings for Apply tests. Run `Tools/validate_arcade_progression.py` there for live journeys. Run editor automation `RomanianPCG` with `-ArcadeSeedCount=2048 -ArcadeAuditLabel=menu-performance`; the CPU case is `RomanianPCG.Performance.StateReadsAndGeneration`. Run `Tools/audit_project.py` read-only on either map. Run `Tools/profile_runtime.py` on the menu with `-RenderOffscreen` and a real RHI; add `-MenuCaptureOnly` for the separate visual capture. Do not use `-nullrhi` for rendering measurements.

`Tools/cleanup_blueprint_presentation.py` is an explicit, bounded authoring utility, not a runtime dependency. It saves only its five listed assets, makes backups, and refuses to save if a surviving runtime graph signature changes. It is unnecessary for ordinary play or validation.

Detailed metrics, exact removals, layout comparisons, signatures, scoped failure traces and evidence hashes are in [Validation.json](Evidence/MenuPerformance/Validation.json). Full raw logs, CSVs and backups remain under ignored `RomanianPCG/Saved/BoardValidation/` and `Saved/Profiling/CSV/`.

## Exact files changed

- `Docs/ARCADE_PACING.md`
- `Docs/Evidence/MenuPerformance/Validation.json`
- `Docs/Evidence/MenuPerformance/menu-four-options.png`
- `Docs/Evidence/MenuPerformance/menu-settings.png`
- `Docs/MAIN_MENU_AND_BUILDS.md`
- `Docs/MENU_PERFORMANCE_CLEANUP.md`
- `RomanianPCG/Content/RomanianPCG/Board/BPs/BP_BoardGenerator.uasset`
- `RomanianPCG/Content/RomanianPCG/Board/PCG/BP_BoardEnvironmentGenerator.uasset`
- `RomanianPCG/Content/RomanianPCG/Board/PCG/BP_BoardFences.uasset`
- `RomanianPCG/Content/RomanianPCG/Board/PCG/BP_BoardNaturalScatter.uasset`
- `RomanianPCG/Content/RomanianPCG/Weather/BP_LightingController.uasset`
- `RomanianPCG/Source/RomanianPCG/BoardArcadeTests.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardNavigationController.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardNavigationController.h`
- `RomanianPCG/Source/RomanianPCG/BoardPerformanceTests.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardRunSubsystem.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardRunSubsystem.h`
- `RomanianPCG/Source/RomanianPCG/MainMenu.cpp`
- `RomanianPCG/Source/RomanianPCG/MainMenu.h`
- `Tools/audit_project.py`
- `Tools/cleanup_blueprint_presentation.py`
- `Tools/profile_runtime.py`
- `Tools/validate_arcade_progression.py`
- `Tools/validate_main_menu.py`
