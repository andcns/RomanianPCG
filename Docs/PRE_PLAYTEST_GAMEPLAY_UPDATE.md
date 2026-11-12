> Current follow-up: [Final pre-playtest gameplay pass](FINAL_PRE_PLAYTEST_GAMEPLAY_PASS.md) adds qualitative previews, one optional recovery offer, feedback and recorded journey reports. This document and its evidence describe an earlier snapshot.

> Follow-up: [Gameplay checklist audit, redundancy cleanup and current board-loop report](BOARD_LOOP_REVIEW.md). Evidence below describes the pre-cleanup snapshot; behavior-preserving cleanup has its own evidence in `Docs/Evidence/LoopAudit/`.

# Romanian Countryside PCG — Pre-Playtest Gameplay Update

11 November 2026 · Unreal Engine 5.8.4 · native rules version 4

Implemented on `dev/gameLoop` over clean HEAD `483449e44aa0b1518560cfac6e60378c78e09696` (already two commits ahead of origin). The committed Food implementation was preserved as the baseline. No commit, push, branch switch, reset or map save was performed. Accepted board/Graveyard generation, project config, Abi's puzzle and all Content assets remain unchanged.

## Resulting loop and connected systems

Generate and certify a board → choose a forward road → commit a departure movement quote → animate travel → apply time/Food and one-time arrival effects → resolve any paid rumour choice or enter the ungated Graveyard → restore the same board/run → continue to Finish or time expiry.

- Ordinary movement requires `3 × BaseTime` Food. Full coverage pays normal time and full Food; insufficient positive or zero Food pays double time and no Food. Rest always costs exactly 1 time and no movement Food.
- A departure quote carries both charges across phase/day changes. HUD previews, controller commitment and solver use `QuoteMove`; the next move reads the new phase/weather. One day is 12 units. An affordable final-unit Finish wins.
- Free rumours reveal and record information with no exchange charge. Detailed rumours wait for Pay or Decline. Pay spends the full price and learns; unaffordable Pay is disabled. Decline costs exactly one additional time unit and learns nothing. A pending choice blocks dismissal/navigation; removed popups are recreated. Resolution and arrivals are idempotent.
- Initial certification simulates resources, rewards and both rumour choices. The initial deadline remains best valid route cost plus two typical moves. Difficulty stays automatic at 3–5 / over 5–8 / over 8–12 days; there is no selector or pre-run label.
- `InitialDeadline` and initial difficulty remain fixed. `EarnedTimeExtension` accumulates validated, unique-source grants; `CurrentDeadline = InitialDeadline + EarnedTimeExtension` controls expiry and Finish. `TryGrantAdditionalDays(1, SourceEventID)` adds 12 units exactly once, including after map returns. `BoardGrantDay` is a development-only console test command.
- The GameInstance subsystem retains frozen rules, graph, resources, visited arrivals, known rumours, pending choice, deadlines, daily weather and ordered transaction history across maps. Map return reconstructs the recorded board assignment and applies no arrival transaction again.
- `AssessRemaining` reuses the certification solver from the current node, including current resources, departure conditions, unclaimed rewards and pending decisions. It exposes cheapest remaining time, remaining allowance, slack, viability and deficit. `AssessRecovery` provides hidden Healthy/LowSlack/NeedsRecovery/Unknown pressure and a stable decision seed. It creates no events and changes no committed facts.

No new UObject service or event-director framework was introduced. The existing rules/subsystem/controller/widget split remains: pure rules own transactions and simulation; subsystem owns authoritative session state and frozen graph; controller owns movement/UI events; widget presents the decision. Small reflected records expose assessment/history to future procedural logic.

## Exact changed files

Under `RomanianPCG/Source/RomanianPCG/`:

| File | Purpose |
|---|---|
| `BoardNavigationTypes.h` | Separate deadlines, pending/resolved rumour state, event history, certificate choices and hidden assessment records. |
| `BoardRunRules.h`, `BoardRunRules.cpp` | Authoritative Food/Rest quote, explicit rumour transaction, day grants, append-only weather, resource-aware certification and remaining/recovery assessments. |
| `BoardRunSubsystem.h`, `BoardRunSubsystem.cpp` | Persist frozen graph/state and expose transactions/assessments across maps. |
| `BoardNavigationController.h`, `BoardNavigationController.cpp` | Pay/Decline routing, fixed movement preview, pending-choice guards/reopening, expiry events and developer day grant. |
| `BoardRumorWidget.h`, `BoardRumorWidget.cpp` | Native Pay/Decline controls, affordability binding, hidden-until-paid detailed placeholder and post-resolution Continue. |
| `BoardRunTests.cpp` | Updated clock/Rest and certificate-choice replay/navigation regressions; unchanged full 518-seed requirement. |
| `BoardFoodEconomyTests.cpp` | Full/exact/insufficient/zero Food, rollover, Rest, free/pay/decline, duplicate prevention and expiry. |
| `BoardRecoveryTests.cpp` (new) | Validated/idempotent extensions, invariant initial state, extended forecast, current-deadline win/loss and resource-aware viability/recovery fixtures. |

Other files:

- `Tools/validate_board_run.py`: full board/Graveyard runtime, independent cost/optimum checks, popup removal/resolution, seeded histories and replay.
- `Tools/validate_board_navigation.py`: preserved navigation sweep with explicit legal certified rumour choices.
- `Tools/validate_graveyard_transition.py`: preserved two-return regression plus extension/history persistence and grant deduplication.
- `Docs/FOOD_ECONOMY.md`, `Docs/BOARD_DIFFICULTY_BUDGETS.md`: current version 4 contracts; prior evidence remains historical and unchanged.
- `Docs/PRE_PLAYTEST_GAMEPLAY_UPDATE.md`: this handoff.
- `Docs/Evidence/PrePlaytest/native-tests.json`, `runtime.json`, `navigation.json`, `graveyard-transition.json`, `verification.json`: results, full replay states, exact paths/hashes and live-check scope.

## Validation actually performed

| Check | Actual result |
|---|---|
| Full Editor Development native build | Passed against the real repository project, with authoring editor closed. No Live Coding. Final build 156.57 seconds. |
| Native automation | **12/12 passed**; one existing Blueprint comment NodeGuid warning in the generation sweep. |
| Existing certification sample | **518/518** seeds; 30 Easy / 321 Medium / 167 Hard; deadlines **3.33–12 days**. Nine ordinary terrain reassignments, zero fallbacks. No deadline inflation or weakened seed requirement. |
| Deliberately poor alternatives | 1,119 / 1,942 exceeded their board deadline. Initial budgets do not fund every bad route. |
| Two final fresh processes | Each completed **8 runs**, **26 Graveyard visits**, **2 Pay / 4 Decline / 12 free** rumours and **10 Food rewards**. Full reports byte-identical. |
| Existing navigation regression | Passed **37 distinct seeds**, repeats and **4 complete certified routes**. |
| Dedicated Graveyard regression | Passed **2 round trips**; earned **12 units**, initial deadline/difficulty, weather/certificate and event history survived; duplicate source rejected after return. |
| Git whitespace check | Passed. |

Native cases include sufficient/exact/insufficient-positive/zero Food; hungry Rest; multi-phase/day accounting; legal final Finish; free/pay/explicit affordable and unaffordable decline; fixed decline penalty, duplicate refusal and decline expiry; invalid/duplicate day grants; future forecast blocks; Finish/expiry against CurrentDeadline; healthy, low-slack, unfinishable and restored viability; resource-dependent optimal route ordering; remaining evaluation beginning at the current node. Runtime initial assessments were checked against an independent Python resource-aware optimum.

Reproduction: build `RomanianPCGEditor Win64 Development` with the project path and `-NoHotReloadFromIDE -gather`, then run the `RomanianPCG.Run` automation group. For runtime evidence use `UnrealEditor-Cmd <project> /Game/TopDown/Lvl_TopDown -unattended -nullrhi -nosound -ExecutePythonScript=<absolute Tools/validate_board_run.py>`. The other scripts document their PIE invocation. Run one editor against the writable project at a time and inspect their JSON `passed` field, not just process exit codes.

## Interactive authoring-editor smoke check

The original editor had no dirty maps/content before closing. It was rebuilt and restarted on `/Game/TopDown/Lvl_TopDown` with `-NoLiveCoding`. Reflection confirmed **rules version 4**, the new deadline fields and **Starting Food 30**. No second project editor was running.

Seed 11 was selected through a developer replay setup. All ten board moves were selected through the visible route arrows at normal speed 380. Pay and Continue controls were clicked in the actual rendered widget. Two Graveyard entries came from board arrows; **exits used scripted placement on the existing ungated overlap trigger**, so this is an assisted interactive smoke check, not a manual walking or human balance test. State was read through Unreal Python.

Observed:

- Rest: +1 time, no Food spent.
- One developer day grant: InitialDeadline 52 unchanged, EarnedTimeExtension 12, CurrentDeadline 64; classification stayed Easy.
- Graveyard round trip: complete exported run state unchanged across return.
- Insufficient positive Food: 12 Food versus a 15-Food requirement → +10 time instead of 5, Food remained 12, with correct rollover into the next day's weather.
- Detailed rumour 31: pending at elapsed 29, Food 12, no knowledge; clicking Pay spent 3 Food, retained elapsed 29, and recorded learned NodeID 31.
- Exact threshold: Food 9 paid the normal 3-time/9-Food move, then received its +6 reward.
- Free rumour 33: learned with no extra exchange time/Food and visibly labelled free placeholder.
- Finish: **Succeeded at elapsed 42**, Food 6, known rumours 31 and 33. This matches the original optimal cost; the initial allowance itself was sufficient.
- **R** replay restored seed 11, the same certificate/weather, InitialDeadline/CurrentDeadline 52, zero earned extension and Food 30.

Final editor state: open on the board map, PIE stopped, native version 4 loaded, **no dirty maps or content packages**. No assets were saved.

## Outstanding limitations and next task

No gameplay failures were found in the performed checks. Human balance testing, walking to the Graveyard exit, packaged build, audio and performance remain unverified. Disabled Pay and Decline/expiry were exercised by automated shared-rule/controller/widget checks, not by a second manual mouse run. The existing Finish banner has weak contrast over the patterned backdrop; no major UI redesign was added. The existing board Blueprint comment missing NodeGuid warning remains, since resaving the accepted generator is outside this change.

There is no disk Save/Continue migration, actual recovery event, merchant, equipment/inventory, weather reroll, new biome, folklore/puzzle result integration, final rumour narrative or journey report. Biome puzzle time/Food consequences are not certified yet. Exact assessment is bounded (512 nodes / 100,000 states) and returns Unknown on evaluation failure; future event weighting must handle Unknown conservatively. Replay requires identical tuning/content and the same player/event inputs, including grant IDs.

**Next implementation task — Should Have, after the first human economy playtest:** author one optional recovery opportunity that consumes the existing hidden assessment and grants time through a stable source-event ID. Keep its chance optional and outcome frozen; do not add a merchant or full adaptive director yet. First record player route choices, understanding of hunger/rumour prices and remaining margin on a fixed seed set.

## Concise manual playtest checklist

1. Open the board map and Play; confirm Food 30. Choose ordinary moves with enough, exact, insufficient positive and zero Food. Check previews against actual Food/time; Rest must always be 1 time / 0 Food.
2. Cross an afternoon/evening and midnight boundary; the committed charge must stay fixed and the next preview must use the new phase/day weather.
3. Visit free and detailed rumours. Pay once; decline another. Test disabled Pay when poor, reopening/dismissal without free resolution, no hidden clue before payment, and a decline using the last time unit.
4. Enter the Graveyard from the board, **walk** to its ungated exit, and compare Food, elapsed time, visited/learned IDs, initial/current deadline and grant history before/after. Repeat with a learned rumour already present.
5. In a development run use `BoardGrantDay`; remaining allowance must rise by exactly one day while initial class/deadline stay fixed. Developer scripting can retry a fixed `TryGrantAdditionalDays` source ID to confirm refusal of duplicates.
6. Finish or exhaust the run, then use R replay. Repeat the same choices and debug events; compare costs, weather, learned information and results. Review the small rumour buttons and Finish text at the target game resolution.

## Exact Git working-tree status

```text
## dev/gameLoop...origin/dev/gameLoop [ahead 2]
 M Docs/BOARD_DIFFICULTY_BUDGETS.md
 M Docs/FOOD_ECONOMY.md
 M RomanianPCG/Source/RomanianPCG/BoardFoodEconomyTests.cpp
 M RomanianPCG/Source/RomanianPCG/BoardNavigationController.cpp
 M RomanianPCG/Source/RomanianPCG/BoardNavigationController.h
 M RomanianPCG/Source/RomanianPCG/BoardNavigationTypes.h
 M RomanianPCG/Source/RomanianPCG/BoardRumorWidget.cpp
 M RomanianPCG/Source/RomanianPCG/BoardRumorWidget.h
 M RomanianPCG/Source/RomanianPCG/BoardRunRules.cpp
 M RomanianPCG/Source/RomanianPCG/BoardRunRules.h
 M RomanianPCG/Source/RomanianPCG/BoardRunSubsystem.cpp
 M RomanianPCG/Source/RomanianPCG/BoardRunSubsystem.h
 M RomanianPCG/Source/RomanianPCG/BoardRunTests.cpp
 M Tools/validate_board_navigation.py
 M Tools/validate_board_run.py
 M Tools/validate_graveyard_transition.py
?? Docs/Evidence/PrePlaytest/graveyard-transition.json
?? Docs/Evidence/PrePlaytest/native-tests.json
?? Docs/Evidence/PrePlaytest/navigation.json
?? Docs/Evidence/PrePlaytest/runtime.json
?? Docs/Evidence/PrePlaytest/verification.json
?? Docs/PRE_PLAYTEST_GAMEPLAY_UPDATE.md
?? RomanianPCG/Source/RomanianPCG/BoardRecoveryTests.cpp
```

All changes are unstaged. HEAD remains unchanged; no commit or push was made. The status block includes untracked evidence files individually.
