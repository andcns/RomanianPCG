# Milestone 1: deterministic board run

**Historical report:** the fixed 32-day budget and phase-sized costs below are superseded by [Generated difficulty and journey budgets](BOARD_DIFFICULTY_BUDGETS.md), rules version 2.

Implemented 11 November 2026 on `dev/gameLoop`, starting at `94613f5511b3d5a48ca1380f729193de8085adb8`.
The working tree was clean on inspection. The live editor is UE 5.8.4 and was left on the Graveyard map; it reported no dirty maps or content packages at inspection. No branch change, pull, commit, push, map save, Blueprint edit or puzzle edit was performed.

This supersedes the **implementation status** in the 11 November `GAME_LOOP_HANDOFF.md`; that historical handoff is retained unchanged.

## Play rules

- Four phases follow the existing lighting assets: **Morning → Noon (the authored Lunch preset) → Afternoon → Evening → next Morning**.
- The initial budget is **32 days / 128 phases**, Food 5, Bani 10. A movement and a time phase are separate counters.
- A move is quoted from its **destination terrain, departure phase, departure day's weather, and Food at commitment**. The quote is frozen while the pawn animates. A multi-day move spends that many phases in one transaction; each intervening day uses the already assigned schedule. The following decision uses the arrival day's weather and phase.
- Food > 0 uses the base cost. Food = 0 doubles the base cost, **except Rest, which always costs exactly 1**. A completed hop consumes 1 Food, clamped at zero. An affordable non-terminal Rest arrival then grants 3 Food. These resource values are configurable.
- Bani/Food can also change through the existing `AdjustBoardResources` API at stable board stops, including arrival listeners. Values clamp to 0..MAX_int32. No Bani shop, inventory or dialogue economy is included.
- Exactly exhausting the budget at Finish succeeds. Exhausting it elsewhere, or quoting more than the remaining budget even for Finish, expires the run. Terminal arrivals cannot spend again, enter an encounter, or grant Rest supplies.
- Finish/expiry remain visible. **Enter** starts a new run; **R** replays the same seed. `ReplayRun(Seed)` is also Blueprint-callable. A board travel URL can supply `?RunSeed=1111` for a fresh deterministic run.
- Rumour remains the existing placeholder popup. Closing it costs nothing. Graveyard time is frozen; entry/exit grants no puzzle reward and spends no additional phases. **Exit remains ungated.**

## Authoring and generation

All tuning is exposed in **Project Settings → Board Navigation**, stored through the existing Game config system. No new binary Data Asset is required. `UBoardNavigationSettings` supplies complete native defaults; an active run duplicates its tuning so loading another map cannot change it.

Base phase costs below are ordered **Morning / Noon / Afternoon / Evening**. For each identical phase/weather condition the terrain hierarchy is strict. Clear is strictly cheaper than either adverse weather on every non-Rest terrain.

| Terrain | Clear | Rain | Heavy Fog |
|---|---|---|---|
| Rest | 1 / 1 / 1 / 1 | 1 / 1 / 1 / 1 | 1 / 1 / 1 / 1 |
| Farm Fields | 2 / 2 / 2 / 2 | 3 / 3 / **4** / 3 | 3 / 3 / 3 / 3 |
| Hills | 3 / 3 / 3 / 3 | 4 / 4 / 5 / 5 | 5 / 5 / 6 / **7** |
| Mountain Path | 4 / 4 / 4 / 4 | 6 / 6 / 7 / 7 | 7 / 7 / 8 / 8 |
| Marshland | 5 / 5 / 5 / 5 | 8 / 8 / 9 / 9 | 8 / 8 / 10 / 10 |
| Forest | 6 / 6 / 6 / 6 | 9 / 10 / 11 / 11 | 10 / 11 / 12 / 12 |

Invalid tables fail before a run starts with a specific logged reason: duplicate/missing rows, broken ordering, non-positive/excessive costs, Clear no longer most forgiving, fields/hills losing their unique authored peaks, invalid terrain weights, unsupported phase count, negative food rules, or incomplete weather bands.

The accepted board generator and `BoardNavigationGraph` construction are unchanged. A separate metadata pass computes progress using **longest forward hop distances**:

`progress = hopsFromStart / (hopsFromStart + hopsToFinish)`

The forward DAG is traversed topologically, without assuming numeric NodeID order. Progress strictly increases through every fork and rejoin. Start/Finish remain Travel/Rest; the final hop therefore costs 1. Relative type weights interpolate between:

| Type | Start end of curve | Finish end of curve |
|---|---:|---:|
| Travel | 65 | 35 |
| Rumour | 30 | 20 |
| Encounter | 5 | 45 |

Existing seed/NodeID overrides remain supported. Disabling encounters removes generated and overridden encounters. All-zero type weights fall back to Travel. Terrain weights, in table order, interpolate from `[10,45,25,10,7,3]` to `[10,20,25,20,15,10]`; Rest weight is excluded on Rumour/Encounter nodes. All-zero terrain weights fall back to Farm Fields.

Terrain is **explicit gameplay metadata**, shown on destination labels with the quoted phase cost. It does not infer terrain from decorative trees/houses, and this milestone does not repaint the accepted environment to match it. Andrei can use the node metadata later to connect dressing to gameplay.

Weather uses authored **five-day patterns**, chosen once per block. Its difficulty band follows elapsed days relative to the initial day budget: first/middle/final third. Early defaults contain Clear and clustered Rain; middle defaults add Heavy Fog; late defaults contain more Heavy Fog. Every default pattern retains a Clear recovery day. Individual days need not get monotonically worse. Weather is daily, never rerolled on arrival or map travel.

## State, seed and ownership contracts

`UBoardRunSubsystem` is the GameInstance owner of seed, rules version, node, completed hops, elapsed/budget phases, resources, terminal status and the complete daily weather array. Blueprints can use Get Game Instance Subsystem → Board Run Subsystem → `GetRunState` / `GetConditions` / `GetMoveCost`.

`FBoardRunRules` holds the pure rules used by both runtime and tests. Version 1 seed derivation uses explicit wrapping uint32 multiplications and bit shifts, masked to a non-negative int32. Independent domain constants separate node types, terrain, weather blocks and biome seeds. No GUIDs, time, process hashes or shared random stream consumption enter these results.

The encounter seed is derived from **run seed + biome domain + NodeID + rules version**. Route selection and decorative random draws cannot reroll it. Replay is defined for the same topology/navigation/content revisions and settings; changing those may legitimately change node identities and results.

`UBoardBiomeTravel` retains only the map-return identity/facing. It uses the authoritative run subsystem rather than copying partial clocks/resources. Return reconstructs the board with the captured seed and frozen navigation/type settings, restores the node/facing, and does not replay arrival effects. Inconsistent return identity is rejected rather than silently resetting progress.

Runtime code calls the existing lighting Blueprint APIs after board initialization, arrivals and encounter preparation. No lighting Blueprint is modified. The board uses its four authored presets; the Graveyard's existing day/night API maps Evening to night. Gameplay weather remains the subsystem record, independent of VFX.

Abi keeps puzzle ownership. `CanExitGraveyard()` remains true. No clue, bell, puzzle, outcome or puzzle asset was edited. Future puzzle result integration should transact against the run owner and add an explicit exactly-once encounter-result contract; this milestone does not claim that contract or puzzle completion.

## Validation

The isolated test project uses the exact new Source/Config and reads the repository's Content through a directory junction. The user's existing editor was not closed, reloaded, saved, switched to another map, or used for PIE.

- UE 5.8.4 Editor Development build succeeded.
- All **6 native automation tests** in `RomanianPCG.Run` passed: cost matrix and invalid tuning; multi-day clock/exact-budget Finish/expiry; seeded clustered weather; progress weighting/replay/disabled and zero weights; resources/frozen rules/replay; real generated-board route budgets.
- Generated-board sweep, seeds **0..31**: **32/32** boards have an affordable route; **100/121** complete routes fit the **128-phase** budget; successful costs **26..127 phases**. The original 2-day/8-phase budget was incompatible. An initial 30-day trial covered 31/32 boards. This is sample balance evidence, not a proof for every seed.
- The accepted graph targets 12–20 moves but this sweep includes **9–22** moves. Its topology and spacing rules were preserved.
- Two fresh Unreal processes each completed seed 7 twice (**12 moves / 58 phases**) and seed 1111 twice (**12 moves / 63 phases**). Each process traversed four real Graveyard visits. Full run histories, weather arrays, resources, graph signatures, encounter seeds and sampled environment signatures matched exactly between processes.
- The existing navigation regression passed **37 distinct seeds**, repeatability checks and **four played routes**. The existing Graveyard regression passed **two round trips**, including grounded entrance spawning, regeneration signatures, ungated exits and restored graph/node/clock/Food/Bani/weather. Both scripts were updated from the previous one-turn-per-hop contract.
- Runtime and separate-process replay evidence is recorded alongside this document in `Docs/Evidence/Milestone1/`.

To rerun native tests on a built editor:

```text
UnrealEditor-Cmd.exe RomanianPCG.uproject /Engine/Maps/Entry -unattended -nullrhi -nosound -ExecCmds="Automation RunTests RomanianPCG.Run" -TestExit="Automation Test Queue Empty" -ReportExportPath=<report directory>
```

`Tools/validate_board_run.py` must run in a **disposable editor**, opened on `Lvl_TopDown`, using `-ExecutePythonScript=<absolute script path>`. It modifies only that process's transient settings/PIE worlds, accelerates pawn animation, completes/replays seeded runs and traverses the real ungated exit trigger. It saves a JSON report under that test project's `Saved/BoardValidation`; it does not save Unreal assets. Do not run it over an unsaved authoring session.

## Exact changed files

Existing files modified:

1. `RomanianPCG/Config/DefaultGame.ini`
2. `RomanianPCG/Source/RomanianPCG/BoardNavigationTypes.h`
3. `RomanianPCG/Source/RomanianPCG/BoardNavigationSettings.h`
4. `RomanianPCG/Source/RomanianPCG/BoardNavigationController.h`
5. `RomanianPCG/Source/RomanianPCG/BoardNavigationController.cpp`
6. `RomanianPCG/Source/RomanianPCG/BoardBiomeTravel.h`
7. `RomanianPCG/Source/RomanianPCG/BoardBiomeTravel.cpp`
8. `Tools/validate_board_navigation.py` (variable phase-cost assertions)
9. `Tools/validate_graveyard_transition.py` (progress weights, clock, Food and weather restoration)

New files:

10. `RomanianPCG/Source/RomanianPCG/BoardNavigationSettings.cpp`
11. `RomanianPCG/Source/RomanianPCG/BoardRunRules.h`
12. `RomanianPCG/Source/RomanianPCG/BoardRunRules.cpp`
13. `RomanianPCG/Source/RomanianPCG/BoardRunSubsystem.h`
14. `RomanianPCG/Source/RomanianPCG/BoardRunSubsystem.cpp`
15. `RomanianPCG/Source/RomanianPCG/BoardRunTests.cpp`
16. `Tools/validate_board_run.py`
17. `Docs/MILESTONE1_BOARD_RUN.md`
18. `Docs/Evidence/Milestone1/native-tests.json`
19. `Docs/Evidence/Milestone1/runtime.json`
20. `Docs/Evidence/Milestone1/verification.json`

## Remaining limits

- No disk Save/Continue, inventory, clue validation, puzzle rewards, outcome application, menu UI or new dialogue content. Bani changes only through explicit events/API.
- No guarantee that every possible seed has an affordable route, required clue or item. The tested defaults do not add generator retries or a content director.
- Terrain labels are gameplay assignments rather than a visual biome-generation contract.
- Validation is headless editor/native and PIE. A cooked/packaged Windows run, visual weather review, HUD readability at all resolutions and performance/audio testing remain unverified.
- The open authoring editor retains its already loaded native module. Structural native changes require restarting the editor to use the new code; the session was preserved rather than reloaded automatically.
