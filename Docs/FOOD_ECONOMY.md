# Food economy — rules version 4

11 November 2026. Current contract for the pre-playtest update on `dev/gameLoop`, based on HEAD `483449e44aa0b1518560cfac6e60378c78e09696`. This supersedes version 3's partial-food movement, hungry Rest and automatic paid-rumour exchange. Historical evidence in `Evidence/FoodEconomy/` remains unchanged; current final-pass evidence belongs in `Evidence/FinalGameplayPass/`; earlier version 4 evidence remains under `Evidence/PrePlaytest/`. See [final gameplay pass](FINAL_PRE_PLAYTEST_GAMEPLAY_PASS.md).

## Movement

Departure terrain, phase and daily weather determine BaseTime. The controller obtains **one movement quote** at commitment and carries its time and Food charges through arrival.

| Ordinary Travel / Rumour / Encounter movement | Time charged | Food charged |
|---|---:|---:|
| CurrentFood >= 3 × BaseTime | BaseTime | 3 × BaseTime |
| CurrentFood < 3 × BaseTime, including a positive balance | 2 × BaseTime | 0 |
| Rest, under every condition and at every Food balance | **1** | **0** |

A base-2 move costs 2 time and 6 Food from balances 8 or 6; it costs 4 time and no Food from balances 4 or 0. Insufficient Food is retained. Food never becomes negative; hunger alone does not end a run. Rest grants no automatic Food.

One time unit is two hours, three units form a phase, and twelve form a day. A move crossing a phase or midnight retains its departure quote; the next quote uses the resulting phase and weather. A Finish arrival using exactly the last available unit succeeds. An over-budget Finish or time exhausted elsewhere expires the run.

The authored terrain table and weather probabilities are unchanged. Clear is most forgiving; the ordering is Rest < Farm Fields < Hills < Mountain Path < Marshland < Forest. Fields peak on rainy afternoons; Hills peak on heavy-fog evenings.

## Food rewards and tuning

Valid non-terminal Travel arrivals can grant `FoodGain` after paying for movement. Generated fruit-farm rewards remain restricted to Farm Fields. Expired arrivals grant no reward. Arrived NodeIDs prevent replaying a reward or movement charge. Resources, arrival records and frozen authoring values live in the GameInstance subsystem across maps.

| Setting | Default |
|---|---:|
| Starting Food | 30 |
| Eligible farm reward | 6 |
| Reward chance on eligible Travel/Farm Fields nodes | 35% |
| Paid-rumour chance | 40% |
| Paid-rumour price | 3 Food |

These are provisional playtest values. Seed/NodeID overrides retain `FoodGain` and `RumorFoodPrice` (-1 generated; 0 explicitly disabled). Separate seed domains preserve board, terrain, weather and encounter identities. No fruit-farm art is spawned by these gameplay labels.

## Rumour decisions

Movement and information exchange are separate transactions. Destination previews use the authoritative movement quote internally, showing only sufficient/insufficient supplies or the Rest exception, plus the explicit information price; an optional decline is not silently included in movement time.

Free rumours (`RumorFoodPrice == 0`) reveal and record their placeholder information on arrival, with no additional Food or time, even at zero Food.

Detailed rumours (`RumorFoodPrice > 0`) create a pending choice after movement:

- **Pay Food:** enabled only if the full exchange price is affordable *after movement*. Spend that amount, reveal information and record the Rumour NodeID. No additional time.
- **Decline:** spend exactly 1 additional time unit, no exchange Food and learn nothing. This fixed penalty ignores hunger, phase and weather and can expire the run.

The native popup uses existing widget architecture. Free and detailed placeholder messages are distinguished. Detailed information remains hidden until payment succeeds. Continue appears after resolution. Dismissal is refused while a paid decision is pending; removing the widget causes the controller to recreate the pending choice. Movement is also blocked by authoritative pending state. A second payment/decline or repeated arrival cannot resolve the transaction again. Custom replacement widgets should use `IsChoicePending`, `CanPay`, `PayFood`, `Decline` and `CloseRumor`; they must not invent another resolution path.

`FBoardRunRules::ResolveRumor` is shared by UI/runtime and route planning. It records paid/declined transactions, source IDs, amounts and integer state snapshots in deterministic order. Learned information and resolved outcomes are never rerolled on map return.

## Deadlines, certification and recovery foundation

See [board budgets](BOARD_DIFFICULTY_BUDGETS.md). Initial certification uses corrected movement, unclaimed Food rewards and **both legal paid-rumour choices**. A certificate contains the forward route and the IDs on which to pay. Saving Food by declining can be better later; always buying information is not assumed optimal.

The generated initial allowance remains the cheapest complete journey plus two typical moves. Optional time recovery is not needed to certify a new board. Starting Food need not cover every move; hunger is part of the simulated route economy.

The run now separates `InitialDeadline`, `EarnedTimeExtension` and `CurrentDeadline`. A unique validated day grant adds twelve units without changing initial difficulty. Hidden remaining-route and recovery assessments use the same transactions. They are absent from the player HUD. The final pass adds one optional, deterministic traveller offer: default 6 Food for one 12-unit day, at most once per run, with explicit acceptance or free decline. Default offer chances are Healthy 0%, LowSlack 20%, NeedsRecovery 60%, Unknown 0%. See the [final report](FINAL_PRE_PLAYTEST_GAMEPLAY_PASS.md) for decision points, persistence and tests.

## Deferred interactions and limits

`TrySpendFood` remains an atomic helper for future authored offerings; weather conditions and offering prices are TBD. It does not implement a puzzle or make an offering repeat-safe by itself. Abi's puzzle and the ungated Graveyard exit are untouched.

The final pass adds a minimal recovery director, immediate feedback and a terminal report of captured transactions. No merchant, inventory/equipment, weather reroll, new biome, final narrative rumour or puzzle-result integration is added. State persists across maps during the session, not disk Save/Continue. Human balance, packaged-build, audio and performance testing remain separate from the recorded automated checks.
