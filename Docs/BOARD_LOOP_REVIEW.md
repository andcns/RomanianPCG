> Current follow-up: [Final pre-playtest gameplay pass](FINAL_PRE_PLAYTEST_GAMEPLAY_PASS.md) adds qualitative previews, one optional recovery offer, feedback and recorded journey reports. This document and its evidence describe an earlier snapshot.

# Romanian Countryside PCG â€” Gameplay Checklist Audit and Board Loop Report

11 November 2026 Â· Unreal Engine 5.8.4 Â· gameplay rules version 4

## Audit conclusion

The most recent changes match the **Now â€” Before playtesting** priority: corrected movement/Food, absolute Rest costs, explicit rumour choices, extendable deadlines and resource-aware route assessment are implemented. They prepare the board loop for human playtesting.

The full checklist is **not all complete**. Meaningful folklore content, an actual adaptive recovery director, playable recovery opportunities and an unassisted human Start-to-Finish test remain open. The recovery assessment and grant transaction are foundations for the next prototype; they do not currently give a struggling player extra opportunities.

This audit preserved every existing working-tree change, board/Graveyard generator, Blueprint asset, map, config and Abi puzzle file. It removed redundant native helpers/calculations, then rebuilt and reran validation. No commit, push, reset or branch switch was performed.

## Checklist against the live implementation

Checked means implemented and covered by the recorded checks. Unchecked items state their actual remaining work; deferred items were not silently added during this audit.

### 1. Movement economy and Rest

- [x] Ordinary Travel, Rumour and Encounter movement requires `3 Ã— BaseTime` Food.
- [x] Sufficient/exact Food: charge normal base time and the full movement Food requirement.
- [x] Insufficient positive or zero Food: charge double base time and **zero Food**. Retain the insufficient balance; never create Food debt.
- [x] Rest always costs **1 time unit / 2 hours**, with **no movement Food**, regardless of phase, weather or hunger.
- [x] Food reaching zero alone does not cause failure.
- [x] Quote movement once on departure and retain that quote across phase/day changes. Keep movement and interaction charges separate.
- [x] Authored Travel rewards apply once, after valid arrival. Generated eligible farm rewards remain +6 Food; Rest grants no automatic Food.

### 2. Rumours

- [x] Free information is revealed and recorded with no exchange payment/time penalty, including at zero Food.
- [x] Detailed rumours present Pay Food or Decline for exactly one additional time unit.
- [x] Disable/refuse payment when the full post-movement exchange price is unaffordable.
- [x] Decline learns nothing, spends no exchange Food and can expire the run. Hunger/weather never multiply that penalty.
- [x] Prevent repeated payments, resolution and rewards. An unresolved popup cannot be dismissed to bypass the decision; removing it recreates the pending choice.
- [x] Clearly distinguish free/detailed placeholder messages and hide detailed information until paid.
- [ ] Replace generic placeholder messages with meaningful, actionable Romanian folklore information. The transaction mechanics are ready; authored folklore is not implemented.

### 3. Time and difficulty

- [x] Automatically certify starting deadlines: Easy 3â€“5 days; Medium over 5â€“8; Hard over 8â€“12.
- [x] No difficulty selector or label before beginning the run. The existing active-run HUD shows the assigned class.
- [x] Separate InitialDeadline, EarnedTimeExtension and CurrentDeadline. Initial deadline/class remain fixed.
- [x] One additional day adds **12 time units**, not twelve real-time hours.
- [x] Positive, unique-source grants persist across maps and cannot be claimed repeatedly. Win/loss uses CurrentDeadline.
- [x] Provide development-only `BoardGrantDay` for testing; no ordinary player button or recovery event is added.

### 4. Route viability and fairness

- [x] Provide an on-demand remaining-route assessment from the current node. It is not a continuously scheduled gameplay director.
- [x] Simulate remaining allowance, Food, departure phase/weather, terrain, unclaimed Food rewards, insufficient-Food penalties, pending rumour choices and forward routes.
- [x] Return cheapest remaining time, remaining allowance, slack, viability and deficit; keep these exact facts out of the player HUD.
- [x] Permit intended hunger play; starting Food need not fund the entire route.
- [x] Certify at least one optimal route within the initial budget without optional additional days.
- [x] Update/revalidate certification using the corrected economy and legal Pay/Decline alternatives. Do not fund the worst route or inflate deadlines to force passing results.
- [ ] Establish human fairness/readability: mathematical feasibility does not yet prove that players receive enough information to recognise good decisions.

### 5. Adaptive procedural events â€” Next / Later

- [x] Minimal hidden pressure assessment: Healthy, LowSlack, NeedsRecovery or Unknown, with a reproducible decision seed.
- [x] Detect low slack or a positive time deficit when assessment is requested. An unknown/bounded-search failure is distinguished from proven impossibility.
- [x] Supply an exactly-once time-grant API and recorded event history for a future authored recovery event.
- [x] Preserve committed geometry, terrain, visited outcomes, learned information and seeded event inputs.
- [ ] Build an actual recovery director that schedules assessments and adjusts event probabilities.
- [ ] Author the **first optional recovery opportunity** with a meaningful choice and stable source-event ID.
- [ ] Increase optional recovery probability when struggling. There is currently no probability adjustment.
- [ ] Add event/merchant gameplay that awards days. Only the API and developer test method exist; the merchant is deferred.
- [ ] Expand adaptive Rest/resources/weather. Existing weather is frozen; changing it later needs an explicit design for uncommitted facts and updated certification, not a hidden reroll of the current schedule.
- [ ] Validate invisible adaptation without guaranteed victory once those events exist. Current assessment and day grants are hidden/dev-only, but there is no live adaptation to validate yet.

### 6. Technical readiness

- [x] Preserve accepted board and Graveyard generation, and Abi's puzzle implementation/ungated exit.
- [x] Fully rebuild/restart the authoring editor; no Live Coding used as proof of native loading.
- [x] Verify board â†’ Graveyard â†’ board resources, deadlines, forecast, visited arrivals, learned information and transaction history through automated integration checks.
- [x] Validate movement, rumours, time grants, resource-aware route calculations, seeded generation and replay.
- [x] Previously perform an assisted interactive board Start-to-Finish run using visible arrows and rumour buttons; verify loaded version 4 and starting Food 30.
- [ ] Perform a complete **unassisted human** Start-to-Finish playtest, including walking to the Graveyard exit. The previous interactive check used scripted placement on the exit trigger and is not counted as this item.
- [ ] Test a packaged build, audio, performance and human economy balance; these are not implied by the automated results.

## Redundancy cleanup performed

| Change in this audit | Reason |
|---|---|
| Remove native-only `FBoardRunRules::Quote` and `QuoteNodeTime` | Both merely returned `QuoteMove(...).TimeCost`; neither was a reflected Blueprint function. There is now one internal movement formula. |
| Keep `GetMoveCost` / `GetDestinationCost` as thin delegates to full quote APIs | Preserve existing Blueprint/script callers without keeping another calculation path. |
| HUD uses the already-obtained quote for both time and Food | Avoid recalculating the same destination quote a second time for its label. |
| HUD uses one run-state snapshot for resources/status | Avoid repeated copies of forecast, history and arrival arrays just to read scalars. |
| Remove `BeginRun`'s duplicate settings validation | `PrepareBoard` validates before certification; invalid boards still fail. Other boundary checks remain. |
| Return Rest's absolute quote immediately and compute RequiredFood once | Avoid looking up phase/weather for a condition-independent Rest cost and repeated multiplication in ordinary quotes. |
| Existing native tests call the full quote directly | Preserve meaningful rule/certificate assertions after removing the aliases. The paid-arrival assertion now explicitly verifies no automatic interaction penalty before a decision. |

Six native files changed in this follow-up: `BoardRunRules.h`, `BoardRunRules.cpp`, `BoardRunSubsystem.cpp`, `BoardNavigationController.cpp`, `BoardRunTests.cpp`, and `BoardFoodEconomyTests.cpp`. Gameplay semantics, rules version, seed domains, public reflected functions and generation tuning are unchanged.

### Blueprint audit â€” retained for verified reasons

No Blueprint was demonstrated redundant in the audited board/runtime set:

- `BP_BoardGenerator`, `BP_BoardEnvironmentGenerator`, `BP_BoardFences` and `BP_BoardNaturalScatter` have live map/external-actor or inter-Blueprint references. These are accepted procedural systems, not abandoned copies.
- `BP_TopDownGameMode` appears unreferenced in the Asset Registry but is still the **GlobalDefaultGameMode** in `Config/DefaultEngine.ini`. It references `BP_TopDownController`; deleting either would break that fallback. The board map separately uses native `BoardNavigationGameMode`.
- `BP_TopDownCharacter` is loaded by the native board GameMode and is the board pawn.
- The Graveyard map also has no Asset Registry referencer, but native `BoardBiomeTravel.cpp` opens it by path. This demonstrates why zero registry referencers alone cannot justify deletion.

The audit checked asset dependencies/referencers **and** native/config references. No `.uasset`/`.umap` was removed or resaved. Public Blueprint hooks, the frozen subsystem graph and the world controller graph were retained: they serve callers or different map lifetimes, rather than duplicate gameplay rules.

## How the board loop works

1. **Start a run.** Open `/Game/TopDown/Lvl_TopDown` and Play. A fresh seed generates the accepted 3D roads/board. Starting resources are 30 Food and 10 Bani; Bani is stored, but purchasing gameplay is not implemented.
2. **Assign gameplay facts.** The native navigation graph follows the generated roads and permits forward routes only. Node types are weighted by route progress: earlier routes favour Travel/information, later routes more encounters. Assign terrain, Food rewards and rumour prices from independent deterministic seed streams. These facts stay consistent for the run.
3. **Prepare weather.** Seed authored five-day Clear/Rain/Heavy Fog clusters. Later calendar bands bring stronger fog pressure; Clear stays most forgiving. Weather changes by travel day, not by real time spent in a biome. No adaptive reroll currently exists.
4. **Certify and budget.** Simulate complete routes with the real economy. For cheapest valid route cost C over M moves, assign `InitialDeadline = C + 2 Ã— ceil(C/M)` by default. Deterministic bounded terrain retries repair an assignment outside the authored duration bands without changing roads/node types. Reject a board that cannot be certified. Freeze its initial class and certificate.
5. **Choose a route.** The player sees outgoing arrows with terrain, movement time/Food and visible reward/information price. There is no backtracking and no display of the hidden optimal route or exact solvability. Clicking commits a departure quote; the pawn follows the road at its visual movement speed.
6. **Pay for travel and arrive.** Apply the committed time/Food once, advance the integer clock and record the arrival. Food sufficiency is tested against the full requirement. A base-2 move from Food 8 or 6 costs 2 time and 6 Food; from Food 4 or 0 it costs 4 time and no Food. Rest always costs 1 time and no Food. A valid Travel reward applies afterwards; an expired arrival grants no reward.
7. **Resolve the node.** Travel continues after its effect. A free rumour reveals a placeholder immediately. A detailed rumour blocks further travel until Pay or Decline. An Encounter opens the Graveyard using a seed derived from board seed plus NodeID; its exit remains ungated while Abi owns puzzle work.
8. **Return from the biome.** The GameInstance retains the run while the world controller is replaced. Rebuild the same board/recorded assignment, restore node/facing, and apply the persisted conditions. Do not charge the arrival, pay a rumour, grant Food or award days again.
9. **Assess or extend when requested.** Developer/future procedural code can request the shared resource-aware remaining-route solver. It projects a private copy to measure a deficit without changing the real run. A validated unique day grant increases CurrentDeadline by 12 units/day while leaving the initial deadline/class unchanged. No normal gameplay recovery opportunity calls it yet.
10. **End and replay.** Reaching Finish within the available allowance succeeds, including a legal last-unit arrival. Running out elsewhere, or an over-budget Finish, expires the run. Zero Food alone never loses. The terminal HUD offers Enter for a new run and R for the same seed. Same tuning/content plus the same route, rumour choices and grant IDs reproduce results; a seed alone cannot reproduce different external choices.

Time runs Morning â†’ Noon â†’ Afternoon â†’ Evening, three time units per phase and twelve per day. One unit represents two hours. All conditions preserve `Rest < Farm Fields < Hills < Mountain Path < Marshland < Forest`; Fields peak in rainy Afternoon, Hills in heavy-fog Evening. Departing conditions price a whole move even if it crosses several phases/days.

### Responsibilities

| System | Owns |
|---|---|
| Existing authored Blueprints / PCG | Board/Graveyard geometry, scatter, visuals and artist controls. |
| `FBoardNavigationGraph` | Road-following forward navigation and route connectivity. |
| `FBoardRunRules` | Movement/rumour/time transactions, seeded assignment/weather, certification and assessment. |
| `UBoardRunSubsystem` | Authoritative in-session resources, deadlines, frozen rules/graph, arrivals, knowledge and transaction history. |
| `ABoardNavigationController` / HUD | Player route selection, committed travel, navigation events, prices, resources and run result. |
| `UBoardRumorWidget` | Present the explicit rumour decision and its resolved information; authoritative payments stay in the rules/subsystem. |
| `UBoardBiomeTravel` / Graveyard travel mode | Seeded map entry, ungated exit and board return; no puzzle result/economy integration. |

## Validation after cleanup

- Full real-project Editor Development rebuild passed (92.54 seconds; final focused rebuild after the paid-arrival test update: 6.17 seconds). No Live Coding, reset, asset save or simultaneous project editors.
- **12/12 native tests passed**, including the unchanged **518/518** board-certification sample. Distribution remains **30 Easy / 321 Medium / 167 Hard**, deadlines **3.33–12 days**, nine ordinary terrain reassignments and zero fallbacks. No deadline inflation or weakened certification requirement.
- Navigation regression passed **37 distinct seeds** and **4 complete certified routes**. Dedicated Graveyard regression passed **2 round trips**, including earned-day persistence and duplicate-grant rejection.
- **Two new fresh processes** each completed **8 full runs**, **26 Graveyard visits**, **2 paid / 4 declined / 12 free** rumours and **10 Food rewards**. The full reports matched each other **and the entire pre-cleanup runtime report byte-for-byte**, proving this cleanup preserves recorded gameplay behavior.
- The native suite still reports the existing missing NodeGuid on a board Blueprint comment; the accepted asset was not resaved.
- Git whitespace check passed. Source scan found no remaining references to the deleted internal aliases. No Content or Config change is present.
- The earlier rendered Start-to-Finish check and R replay remain recorded in the pre-playtest handoff; it used assisted exit placement. This audit reran automated full loops and restarted the authoring editor; it did not add a new unassisted human playtest.
- Final restarted authoring-editor state: board map open, PIE stopped, rules version 4 and Starting Food 30 confirmed; no dirty maps/assets.


Historical pre-playtest evidence remains in `Docs/Evidence/PrePlaytest/`; its hashes describe the earlier implementation snapshot. Current audit evidence and hashes are in `Docs/Evidence/LoopAudit/`. The follow-up changes are behavior-preserving cleanup, not a new gameplay rules version.

## Remaining limits and recommended next work

The board/resource/rumour/time loop works; the knowledge-based folklore puzzle loop is not complete. Placeholder information has no actionable puzzle role yet. No offerings, equipment, merchant, disk Save/Continue, puzzle-result consequence or adaptive event generator has been added. Pending/resolved state persists across maps within one session, not across application restart.

Learned rumours are currently stored as NodeIDs; there is no readable journal UI. Terrain/farm labels describe gameplay metadata: the revision does not repaint the accepted board to match every assigned terrain or spawn fruit-farm art.

The exact solver is bounded to 512 nodes and 100,000 visited states; invalid/bound-exceeded assessments report Unknown, not a fabricated deficit or free rescue. Mathematical solvability is tested, but information quality and human decision fairness require playtesting. The existing board Blueprint comment NodeGuid warning and weak Finish-banner contrast remain separate asset/UI cleanup items.

**Now â€” Must Have:** run an unassisted human economy/rumour playtest and record choices, confusion, Food conservation, and final margin. Do not call the human checklist complete based on native tests.

**Next â€” Should Have:** one optional deterministic recovery event, making a meaningful tradeoff and awarding one day through a stable `SourceEventID`. Freeze the outcome once revealed/resolved; repeat visits cannot reroll or pay it twice. Use the existing assessment rather than creating another movement model. Keep victory optional, not guaranteed.

**Later â€” Could Have / Post-Jam:** broader event weighting, wandering merchants, additional recovery choices, equipment and richer folklore. Adaptive future weather/Rest/resources need explicit rules for what remains uncommitted and updated certification before implementation.

Core design principle: the initial budget permits optimal completion; poor decisions can compromise the run. Future recovery can offer another chance, not assure success.

## Exact Git status after this audit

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
?? Docs/BOARD_LOOP_REVIEW.md
?? Docs/Evidence/LoopAudit/asset-references.json
?? Docs/Evidence/LoopAudit/native-tests.json
?? Docs/Evidence/LoopAudit/verification.json
?? Docs/Evidence/PrePlaytest/graveyard-transition.json
?? Docs/Evidence/PrePlaytest/native-tests.json
?? Docs/Evidence/PrePlaytest/navigation.json
?? Docs/Evidence/PrePlaytest/runtime.json
?? Docs/Evidence/PrePlaytest/verification.json
?? Docs/PRE_PLAYTEST_GAMEPLAY_UPDATE.md
?? RomanianPCG/Source/RomanianPCG/BoardRecoveryTests.cpp
```

HEAD remains `483449e44aa0b1518560cfac6e60378c78e09696`; all changes remain unstaged.
