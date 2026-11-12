# Romanian Countryside PCG — Final Pre-Playtest Gameplay Pass

11 November 2026 · Unreal Engine 5.8.4 · rules version 4 · `dev/gameLoop`

Baseline HEAD: `483449e44aa0b1518560cfac6e60378c78e09696`. Existing uncommitted work was preserved. No branch change, reset, merge, commit, push, Content/Config edit, map save, generator edit or Abi puzzle change was made. This document supersedes the earlier reports' statements that recovery offers and journey reports are still deferred.

## How the board loop works now

1. Generate the accepted board and its forward road graph from a seed. Existing progress-weighted node assignment, terrain assignment, five-day weather clusters and certification remain in place. Before navigation opens, certify a complete resource-aware route using the real movement, reward and rumour rules. Its initial allowance is the cheapest valid journey plus two typical moves of leeway, automatically classified Easy (3–5 days), Medium (>5–8) or Hard (>8–12). No optional recovery is required by certification; no difficulty selector was added.
2. Begin with **30 Food and 10 Bani**. The board HUD shows resources, day, phase, weather and remaining deadline. Only forward reachable destinations are selectable. Their types, known rewards and exchange prices remain visible. Future movement prices are qualitative.
3. On selection, the authoritative subsystem commits one departure quote and records its origin, destination, terrain, weather, day/phase and exact charges. The pawn travels; conditions are not recalculated halfway through. Sufficient Food means `BaseTime` time and `3 × BaseTime` Food. Insufficient Food, including a positive balance below the full requirement, means double time and **no Food spent**. Rest always costs **1 time and 0 Food**. Food cannot become negative.
4. Arrival applies the frozen charge, advances phase/day correctly and records actual charged time, Food and eligible supplies gained. An expired arrival receives no reward. A final Finish move using exactly the remaining time succeeds; exhaustion elsewhere loses. The same rules feed play, initial certification and remaining-route assessment.
5. Free rumours reveal placeholder information without an exchange charge. Detailed rumours require an explicit choice using post-movement Food: pay the full shown price (normally 3 Food, **no additional conversation time**) or decline for exactly **1 additional time unit**, no exchange Food and no information. Decline can expire the run. A removed pending widget is recreated; unresolved choices block navigation, and resolved transactions cannot pay out again.
6. Encounter nodes enter the existing Graveyard. Run state, forecast, visits, learned rumours, deadline extensions and recovery state live in the GameInstance subsystem across maps. The existing exit remains ungated; this pass adds readable exit guidance and a marker, without changing the puzzle, geometry or trigger. Puzzle results currently apply no additional consequence.
7. After completed node resolution, before the next board choice, the hidden director may offer **A Traveller's Offer**. Accepting surrenders the full authored Food price (default 6) for one extra 12-unit day. Declining is free. There is at most one offer per run, including declined offers. It is optional, not a guaranteed rescue.
8. At Win or Loss, a scrollable report presents the experienced journey and its actual transactions. Close the report to see the high-contrast result banner. Enter begins a new run; R replays the seed. Replaying identical outcomes also requires identical choices and recorded external inputs.

One time unit is two hours; three units form a phase and twelve a day. Weather and terrain costs are unchanged: Clear is most forgiving, Rest < Farm Fields < Hills < Mountain Path < Marshland < Forest, with authored non-linear phase interactions. Starting Food is not promised to cover the route. Bani is displayed and recorded but no merchant has been implemented.

## Visible and hidden information

| Normal player presentation | Internal/developer information |
|---|---|
| Food, Bani, day, phase, weather, remaining deadline | Exact current authoritative quote |
| Reachable arrows and node types | BaseTime, movement Food requirement and hunger multiplier |
| Supplies sufficient | Remaining-route minimum, slack/deficit and certificate |
| Insufficient Food — travel will take longer; travel is still possible | Pressure classification, event seed, probability and roll |
| Rest — short journey, no Food required | Unchosen routes and outcomes |
| Known Food rewards; explicit rumour/recovery exchange prices | Future weather and undiscovered information |

Precise experienced movement costs appear **afterward in the terminal report**, as requested, rather than in destination previews. The existing debug view remains developer-only/opt-in. Previews call the same quote API using current departure conditions; commitment freezes a fresh quote. Hunger feedback is nonblocking. Notifications distinguish Rest, hungry travel, supplies found, rumour payment/decline and recovery.

Generated gameplay terrain is not currently tied reliably to the accepted decorative tile visuals. To avoid false claims, ordinary terrain labels default off (`bShowTravelTerrainLabels`); an author may enable them only once those visuals and metadata agree. Rest is still identified explicitly. The report states the terrain actually charged. No accepted generator or art was rebuilt to hide this mismatch. Meaningful route knowledge and folklore content remain a human-playtest limitation.

## Director and persistence

| Assessment | Default offer probability per eligible unchecked decision |
|---|---:|
| Healthy | 0% |
| LowSlack | 20% |
| NeedsRecovery | 60% |
| Unknown | 0% |

These are exposed tuning values, not established balance. LowSlack uses the existing typical-move margin; NeedsRecovery is a proven positive deficit. Unknown is never interpreted as failure. Assessment uses the existing resource-aware route solver, without mutating the active run, and is evaluated at discrete resolution boundaries rather than every frame.

A separate integer-derived event stream hashes the existing assessment DecisionSeed with domain `0x4f464652` and NodeID. It does not consume board, terrain, weather or biome randomness. Checked decision nodes, offered status, roll, seed, price and outcome persist in run state. The stable source ID is `recovery/traveller/<run seed>`. The same seed and recorded run inputs reproduce the same event decisions across processes.

Offers cannot occur at Start/Finish, during travel, inside the Graveyard, during an unresolved rumour, after expiry or without an eligible onward board choice. Removing the decision popup cannot bypass it. The first offered opportunity exhausts the per-run offer allowance, whether accepted or declined. Acceptance validates full affordability and resolves on a private state copy: Food deduction and the existing exactly-once day-grant API commit together, or neither applies. InitialDeadline and initial difficulty remain fixed; CurrentDeadline includes earned units. Later map transitions cannot reroll or duplicate the reward. No roads, metadata, visited outcomes, known information or established weather are rewritten.

## Architecture and recorded journey

`FBoardRunRules` retains economy, assessment and transactions. `UBoardRunSubsystem` owns committed movement/history and runtime map boundaries. The existing controller coordinates movement and decision timing. A small presentation formatter reads quotes/history; it does not implement a second economy. One native decision widget serves the recovery choice and scrollable terminal report; the existing rumour widget remains responsible for rumour presentation. No dialogue framework, second solver or procedural event framework was introduced.

Movement commitment captures departure facts; arrival stores actual charged time, Food spent and rewards. A sequenced event history orders movements, encounters, rumour exchanges, day grants, recovery and other resource adjustments. The report includes:

- Seed, result, elapsed time, initial deadline, earned days, final deadline and remaining time.
- Remaining Food/Bani; visited-node and Graveyard-entry counts.
- Chronological origin/destination, terrain, departure day/phase/weather, base time, hunger penalty, quoted/actual time, movement Food and rewards.
- Separate paid/declined/free rumour entries, only learned placeholder information, actual Graveyard entries and offered/accepted/declined recovery.

Historical prices are never reconstructed from current conditions. Hidden assessment/rolls, future forecasts, unvisited routes and unlearned paid clues are omitted. No disk save or permanent journal is added. Future encounter consequences must use recorded authoritative transactions before being advertised in this report or included in certification.

## Exact changes in this pass

Paths below are relative to the repository; earlier dirty changes remain separate and preserved.

Modified native files under `RomanianPCG/Source/RomanianPCG/`:

- `BoardBiomeTravel.cpp`: pending-decision/travel boundary guards, Graveyard entry recording and existing HUD integration.
- `BoardNavigationController.cpp`, `BoardNavigationController.h`: committed quote use, qualitative destinations, feedback, decision scheduling, popup restoration, report and readable exit/result/arrow presentation.
- `BoardNavigationSettings.cpp`, `BoardNavigationSettings.h`: configurable recovery weights/price and explicit terrain-label visibility setting.
- `BoardNavigationTypes.h`: persisted recovery state, sequenced events and movement records.
- `BoardRumorWidget.cpp`: larger readable existing popup, explicit exchange feedback and paid/decline prices.
- `BoardRunRules.cpp`, `BoardRunRules.h`: deterministic offer/atomic resolution using existing assessment/day grant and common event recording.
- `BoardRunSubsystem.cpp`, `BoardRunSubsystem.h`: frozen movement record, runtime decision/map guards and history APIs.

Added native files in the same directory:

- `BoardDecisionWidget.cpp`, `BoardDecisionWidget.h`.
- `BoardRunPresentation.cpp`, `BoardRunPresentation.h`.
- `BoardFinalPassTests.cpp`.

Modified tools: `Tools/validate_board_navigation.py`, `Tools/validate_board_run.py`, `Tools/validate_graveyard_transition.py`. Added `Tools/validate_recovery_offer.py`.

Documentation: updated `Docs/FOOD_ECONOMY.md`, `Docs/BOARD_DIFFICULTY_BUDGETS.md`; linked historical `Docs/BOARD_LOOP_REVIEW.md` and `Docs/PRE_PLAYTEST_GAMEPLAY_UPDATE.md` to this current report. Added this file, `Docs/HUMAN_PLAYTEST_CHECKLIST.md`, and `Docs/Evidence/FinalGameplayPass/` (exact evidence files and hashes in `verification.json`). No Blueprint was removed speculatively. Existing public APIs remain available; no duplicate movement formula was introduced.

## Validation

- A full Editor Development rebuild passed (82.65 seconds). Later focused rebuilds passed; the final link/rebuild after the report-reset correction passed in 2.32 seconds. One intervening link failed because the authoring editor held the DLL; after checking for unsaved work and closing it safely, the retry succeeded. No Live Coding was used as proof of class loading.
- **16/16 native tests passed** after the final correction: 15 clean successes and one success with the pre-existing board Blueprint comment NodeGuid warning. The accepted asset was not resaved. Native coverage includes current/exact/insufficient/zero Food previews, Rest, phase/day rollover, final legal Finish, pending choices, grant idempotence, viability, deterministic event rolls, atomic recovery choices, frozen committed quotes and captured report values.
- Existing board certification remains **518/518**, with **30 Easy / 321 Medium / 167 Hard**, **3.33–12-day** initial budgets, nine ordinary terrain reassignments and zero fallbacks. No deadlines were increased and no certification tests weakened.
- Default-weight tests checked **512 seeds** per assessment: **84 LowSlack offers and 299 NeedsRecovery offers**, matching the independent 20%/60% deterministic rolls exactly; Healthy/Unknown do not offer. Different seed samples may yield different counts.
- Navigation passed **37 distinct seeds and 4 complete routes**; the final rerun additionally verifies that the journey report opens after every same-controller regeneration. The dedicated transition test passed **2 board → Graveyard → board round trips**, including earned-time/event persistence.
- Two fresh processes each completed **8 runs and 26 Graveyard visits**, **2 paid / 4 declined / 12 free rumours**, and **10 Food rewards**. Their complete reports are byte-identical. The integration fixture deliberately grants a day in one run to test persistence; the separate 518-board certificate test requires no recovery. Board graph hashes and all 26 biome seed/signature records match the earlier pre-playtest evidence.
- Two more fresh processes each passed **4 recovery integration cases** (seeds 7 and 1111, accept/decline), with byte-identical state/report output. These fixtures force eligible probabilities to 100% and adjust resources to exercise popup restoration, insufficient affordability, atomic acceptance, duplicate refusal and map-return persistence. They test integration, not default event frequency; native tests above exercise the actual default probabilities.
- A rendered **assisted** seed-11 run used visible arrow clicks, showed sufficient/insufficient/Rest previews, two Graveyard entries/exits, an unaffordable paid rumour and explicit decline, free information, rewards, one naturally rolled default traveller offer, and the scrollable Win report. The offer charged 6 Food and added exactly 12 units. Finish: **49 time used; initial 52; earned 12; final 64; remaining 15; Food 0; Bani 10; 10 movements; 11 visited nodes; 2 Graveyard entries; 1 learned and 1 declined rumour**. Developer assistance depleted 21 Food to exercise hunger and placed the pawn on the existing exit trigger; this is not an unassisted human playtest. The report records that adjustment. Banner contrast and report scrolling were observed directly.
- Source comparison confirms `QuoteMove`, `AssignNodes`, `EnsureForecast`, `PrepareBoard` and `FindCheapestRoute` are unchanged from this pass's working-tree baseline. Added rules handle event state and reuse existing transactions. No Content or Config diff is present.
- The authoring editor was restarted on `/Game/TopDown/Lvl_TopDown` with the rebuilt classes and `-NoLiveCoding`: rules version 4, Starting Food 30, default recovery price 6 and weights 0/20/60/0 confirmed. PIE is stopped and no dirty maps/assets were found. Final exact Git status and whitespace checks are recorded in the evidence.


## Remaining limitations and next action

All requested playable features above are implemented; the director is a single authored optional event, not incomplete event-framework scaffolding. No feature outside the requested scope was added.

An **unassisted human Start-to-Finish playtest is still outstanding**. Automated scripts and assisted exit placement do not prove that a new player can navigate the Graveyard or understand the choices. Use [HUMAN_PLAYTEST_CHECKLIST.md](HUMAN_PLAYTEST_CHECKLIST.md), beginning on the board map, and record reasoning as well as bugs. Check small/resized screens and crowded arrow labels; this pass improves contrast/hit areas but does not redesign layout. Packaged-build, controller/accessibility, audio and performance testing remain unverified.

Rumours are clearly labelled placeholders; meaningful/actionable folklore is not delivered. Gameplay terrain versus decoration remains mismatched as described above. Bani has no spending loop. Puzzle consequences are deliberately excluded and the exit is ungated. No merchant, inventory, new biome/weather, adaptive weather, multiple boards, disk save, upgrades or broad director was implemented. Recovery availability and price require balance observations; 60% is never a guarantee and zero Food can make an offer unaffordable.

Recommended next task: run an unassisted human playtest and fix observed readability/navigation/economy problems before adding events or integrating puzzle consequences. The initial certified route must continue to work without recovery when those systems eventually change.

## Git state

Branch `dev/gameLoop`, HEAD `483449e44aa0b1518560cfac6e60378c78e09696`, still two commits ahead of its upstream. Nothing was staged or committed. The following is `git status --short`; the fully expanded untracked-file list is in `Evidence/FinalGameplayPass/git-status.txt`.

```text
 M Docs/BOARD_DIFFICULTY_BUDGETS.md
 M Docs/FOOD_ECONOMY.md
 M RomanianPCG/Source/RomanianPCG/BoardBiomeTravel.cpp
 M RomanianPCG/Source/RomanianPCG/BoardFoodEconomyTests.cpp
 M RomanianPCG/Source/RomanianPCG/BoardNavigationController.cpp
 M RomanianPCG/Source/RomanianPCG/BoardNavigationController.h
 M RomanianPCG/Source/RomanianPCG/BoardNavigationSettings.cpp
 M RomanianPCG/Source/RomanianPCG/BoardNavigationSettings.h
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
?? Docs/BOARD_LOOP_REVIEW.md
?? Docs/Evidence/FinalGameplayPass/
?? Docs/Evidence/LoopAudit/
?? Docs/Evidence/PrePlaytest/
?? Docs/FINAL_PRE_PLAYTEST_GAMEPLAY_PASS.md
?? Docs/HUMAN_PLAYTEST_CHECKLIST.md
?? Docs/PRE_PLAYTEST_GAMEPLAY_UPDATE.md
?? RomanianPCG/Source/RomanianPCG/BoardDecisionWidget.cpp
?? RomanianPCG/Source/RomanianPCG/BoardDecisionWidget.h
?? RomanianPCG/Source/RomanianPCG/BoardFinalPassTests.cpp
?? RomanianPCG/Source/RomanianPCG/BoardRecoveryTests.cpp
?? RomanianPCG/Source/RomanianPCG/BoardRunPresentation.cpp
?? RomanianPCG/Source/RomanianPCG/BoardRunPresentation.h
?? Tools/validate_recovery_offer.py
```

