# Board turn presentation and night transition — 13 November 2026

Repository: `D:/RomanianPCG/Repo`, project `RomanianPCG/RomanianPCG.uproject`, target Unreal Engine 5.8; verified installed runtime/build version `5.8.4-58902052`.
Branch: `playtest01/hotfixes`; starting HEAD `38821fd` (`menu`), initially clean and one commit ahead of its remote. No commit or push performed.

## Player flow

The existing node descriptions retain their type, authoritative estimated travel price, and known Food reward. Selecting a legal destination now reserves one journey and prepares its arrival result once. The top HUD grows, a mild background blur appears, and Time, Food, and Bani calculations reveal sequentially. The destination day/time title and lighting follow the same normalized progress. The HUD contracts and blur clears before the pawn walks. Arrival applies the prepared result once, then runs the established arrival events and encounters.

Default duration: 3 seconds. Space or another click completes the remaining presentation in at most 0.35 seconds of game time. Repeated skip requests do not restart it or change the quote. Zero Bani changes display honestly as `+ 0`; this change introduces no new Bani travel cost. Known travel Food gains are included only when the prepared result actually grants them. Counters use an arrow during counting and an equals sign once settled.

## Gameplay contract

- `CommitMove` remains the single departure quote. It evaluates the existing arrival rules once into an isolated pending snapshot, using the frozen run rules and departure conditions.
- The live run's node, clock, resources, arrival history and encounter state remain unchanged during presentation and walking.
- Physical `Arrive` transfers that pending snapshot, consumes it, and records the existing movement event/history once. The presentation cannot call the cost rules or spend resources.
- Resource changes, rumour resolution, and extra-day grants cannot mutate a reserved transaction. Duplicate selection and duplicate arrival remain guarded.
- The exact existing rules still decide deadline clamping, final-turn Finish success, expiration, hunger, Food rewards, rumours and weather. Generation, graph links, node assignment and seed derivation are untouched.
- Midnight and multi-day journeys use the prepared destination day/phase/weather. They do not reroll weather or recalculate the departure price. Intermediate days need not each play a separate animation.
- Deferred startup/refresh visual requests use the pending arrival conditions while a journey is committed, preventing them from overwriting the presentation target with departure conditions.
- Unpossessing the pawn cancels the reservation and presentation without charging it, and restores current run lighting. Map/world teardown removes the temporary widget. Biome iris transitions retain their existing ownership and coverage.

## Night diagnosis and fix

The actual placed `BP_LightingController` was inspected through Unreal, including its graph connections and placed-instance presets. Board Morning/Noon/Afternoon/Evening presets are populated. The board's evening directional intensity is 0.08 and skylight intensity 0.1; sampled interpolation stayed between nonzero endpoints. The skylight is movable, captured-scene, with real-time capture enabled. The post-process volume used histogram exposure with unoverridden EV limits of -10 to 20 and default adaptation speeds. The prior native blend interpolated exposure compensation but omitted exposure limits.

The A/B probe showed that disabling adaptation changes the look; faster adaptation did not provide a reliable fix. Board presentation now overrides both EV limits to the same value and interpolates them together with lighting. This removes the independent eye-adaptation/recovery clock, as described in [Epic's exposure reference](https://dev.epicgames.com/documentation/unreal-engine/auto-exposure-in-unreal-engine?lang=en-US). Exposure compensation still comes from the authored Blueprint presets. This deliberately changes the board's brightness; Andrei approved prioritizing a working transition over matching the old look.

The previous blend also created material snapshots by parenting a dynamic material to another dynamic material. Unreal rejects that parent and logged warnings. Snapshots now use the authored material/constant parent and copy the current uniforms into independent transient instances. Final rendered validation produced no invalid-parent warnings.

Real-time skylight capture and Lumen remain enabled. No per-frame recapture calls, lighting rebuild, content resave, or project-wide rendering changes were introduced. The inspection does not prove that exposure was the sole historical cause; both confirmed exposure behavior and invalid snapshot construction were addressed.

## Artist controls and ownership

In Project Settings → Board Navigation, the new presentation properties are:

| Control | Project value | Owner |
|---|---:|---|
| `TurnResolutionDuration` | 3.0 seconds | Andrei: UI pacing |
| `BoardExposureEV100[0]` — Morning | 0.0 | Andrei: board exposure |
| `[1]` — Noon | 1.0 | Andrei |
| `[2]` — Afternoon | -1.0 | Andrei |
| `[3]` — Evening | -4.0 | Andrei |

Lower EV values brighten the scene. The evening project override was brightened from the initial native fallback of -2 after rendered review. The array is ordered Morning, Noon, Afternoon, Evening. Existing Blueprint light, fog, backdrop, colour and compensation presets remain Andrei's controls. These native defaults live in `BoardNavigationSettings.h`, with project tuning in `Config/DefaultGame.ini`.

Andrei owns presentation/art direction and the new widget's appearance; Abi owns run rules/resources; Robert owns controller sequencing and transaction integration. Vlad retains audio ownership; no audio assets or credits changed. The native widget is reusable presentation infrastructure, not a new gameplay owner. No Blueprint assets were edited.

## Exact repository files changed

| Path relative to repository root | Change |
|---|---|
| `RomanianPCG/Config/DefaultGame.ini` | Duration and four editable exposure values |
| `RomanianPCG/Source/RomanianPCG/BoardNavigationSettings.h` | Presentation controls |
| `RomanianPCG/Source/RomanianPCG/BoardRunSubsystem.h` | Pending arrival snapshot and cancellation API |
| `RomanianPCG/Source/RomanianPCG/BoardRunSubsystem.cpp` | Prepare once/apply once and consistent pending visuals |
| `RomanianPCG/Source/RomanianPCG/BoardNavigationController.h` | Presentation lifecycle and skip API |
| `RomanianPCG/Source/RomanianPCG/BoardNavigationController.cpp` | Selection → presentation → movement; input/lifecycle cleanup; HUD handoff |
| `RomanianPCG/Source/RomanianPCG/BoardVisualTransition.h` | Coordinated progress and destination-day caption |
| `RomanianPCG/Source/RomanianPCG/BoardVisualTransition.cpp` | Fixed/interpolated board exposure, valid sky snapshots, shared presentation clock |
| `RomanianPCG/Source/RomanianPCG/BoardTurnResolutionWidget.h` | New display-only widget |
| `RomanianPCG/Source/RomanianPCG/BoardTurnResolutionWidget.cpp` | Expansion, blur and sequential snapshot counters |
| `RomanianPCG/Source/RomanianPCG/BoardFinalPassTests.cpp` | Reserved result, mutation blocking, and exact arrival assertions |
| `Tools/validate_turn_resolution.py` | New PIE presentation/fast-forward/midnight/cancellation regression |
| `Tools/validate_board_night_transition.py` | New rendered dusk/dawn diagnostic |
| `Docs/BOARD_TURN_PRESENTATION.md` | This handoff |

## Verification

- Development Editor builds passed. Only the RomanianPCG module and its dependencies affected by these headers were compiled; no clean, engine, plugin, cooking or lighting rebuild was requested.
- All 16 `RomanianPCG.Run` automation tests passed, including clock/deadline/Finish rules, Food, recovery and committed journey history.
- Rendered turn-resolution PIE test passed: normal duration, sequential capture frames, stationary pawn during calculation, unchanged run during presentation/walk, lighting/title progress synchronization, fixed EV, repeated selection blocked, skips at progress 0 / 0.25 / 0.55 / 0.8, single charges/rewards/history entries, multiple day boundaries with scheduled weather, and unpossess → possess → reselect.
- Existing caption/lighting-retarget/moving-pawn regression passed.
- Existing rendered Graveyard transition regression passed for board seeds 7 and 1111: same graph restored, one movement recorded, correct Bani/Food, time extension not duplicated, source/destination covered, titles and input locks preserved.
- The no-rendering (`-nullrhi`) Graveyard regression failed entrance-floor validation for encounter seed 1635827150 and returned safely to the board. The same seed and the second seed passed with rendering enabled. This is a limitation of that test configuration; do not report the NullRHI run as passing. No generation changes were made to bypass it.
- Final rendered Afternoon → Evening → Morning diagnostic passed. It verified the correct source phase, equal EV limits throughout, nonzero light intensities, bounded interpolation, stable exposure after completion, unchanged gameplay state and real-time skylight capture remaining enabled. Viewport captures were inspected through the transition and after settling; no black dip followed by exposure recovery was observed. Night remains deliberately dark and can be tuned with the exposure controls.
- `git diff --check` passed. No packaged build was produced or tested.

Evidence and original source backups are in the task workspace's `turn_resolution/` folder. Main evidence: `turn-resolution.json`, `native-tests/index.json`, `time-regression.json`, `biome-rendered-result.json`, `night-transition.json`, rendered PNGs and build/test logs. High-resolution probe captures are exploratory A/B evidence; final visual review uses ordinary viewport captures including the UI.

The new validators run in an idle `Lvl_TopDown` editor. They modify only transient test settings and PIE objects, restore settings and stop PIE. They write reports under `Saved/BoardValidation` when run from repository `Tools`. Set `RENDER_EVIDENCE=True` for the turn validator to capture the UI. The night validator requires rendering. Neither validator quits an authoring editor unless explicitly invoked with `QUIT_TEST_EDITOR=True`; do not use that option over unsaved work.

Remaining review: tune the four board exposures and UI styling in play, and perform packaged-build acceptance before shipping. No new save-to-disk system or audio was added.
