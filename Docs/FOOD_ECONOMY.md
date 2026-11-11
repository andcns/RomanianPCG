# Food economy — rules version 3

11 November 2026, `dev/gameLoop`, baseline commit `5ea24c406d675358ccec76159cbb3966ed3f8196`. This replaces the provisional flat Food-per-move and automatic Rest-food rules. The generated difficulty/deadline formula and four-phase clock remain in place.

## Movement

The terrain, departure phase and departure day's weather determine a **base time cost**. Time and food are quoted once when committing the move.

| Food at departure | Movement time | Food charge |
|---|---|---|
| Greater than zero | Base time cost | Three times base time cost |
| Zero | Twice base time cost | Zero |

For a base-2 move this means **2 time + 6 food** while fed, or **4 time + 0 food** while hungry. Hunger never doubles a food charge. Food never becomes negative and reaching zero Food does not fail the run.

Hunger is checked at commitment. If a positive balance cannot cover the full nominal travel-food cost, the remaining food is consumed and clamped to zero; that move retains its quoted normal time. The next move starts hungry. This preserves the departure-state cost contract.

The latest general hunger rule also applies to Rest: its authored **base** remains 1 in every condition, charging 3 Food while fed; at zero Food it costs 2 time and no Food. The earlier special exemption that kept hungry Rest at 1 time is superseded.

One time unit remains two hours. The ordinary terrain/weather/phase table is otherwise unchanged, including rainy-Afternoon fields and heavy-fog Evening hills. Expiry of the generated time allowance is the failure condition; the existing affordable final-unit Finish success rule is retained.

## Travel-node food gains

Some Travel nodes grant an authored `FoodGain`, applied **after** movement costs. Generated fruit-farm rewards are restricted to Farm Fields and default to **+6 Food**. They are not attached to every Travel node. Rest grants no food automatically.

Arrival records prevent duplicate spending, rewards or information if an arrival is accidentally requested twice. Closing UI and rebuilding/returning from a map do not repeat effects. An expired arrival cannot grant food. Food gain is clamped safely at MAX_int32.

## Rumours

Each Rumour node has an authored `RumorFoodPrice`:

- **0:** information is free, including when Food is zero. There is no exchange-time penalty.
- **Positive and affordable after movement:** the full price is paid and information is gained.
- **Unaffordable after movement:** exactly **1 additional time unit** is spent, no exchange food is taken and no information is gained. Partial trade payment is not accepted.

The one-unit failed-exchange penalty is independent of terrain, phase, weather and hunger. It is separate from reaching the node: a hungry base-2 trip to an unaffordable paid rumour costs 4 movement time + 1 exchange time, with zero food charged. The penalty can exhaust the remaining time and expire the run.

For this board-loop implementation, the exchange resolves automatically on arrival after the displayed route cost/price is committed. There is no separate pay/decline dialogue choice yet. Prices are shown on destination labels. `GetDestinationCost` now includes a predictable failed-exchange time penalty; `GetDestinationMoveQuote` exposes base time, movement time and food separately so the controller never charges the penalty twice.

The run records successfully learned Rumour NodeIDs and the last trade result. The native popup gates its placeholder clue through that result: denied information is not displayed. Dismissing it does not repeat payment, time expenditure or learning. Custom replacement widgets can use `WasInformationGained`, `GetRumorMessage` and the exposed result; they must honour that outcome when presenting their own content.

## Provisional authoring values

These amounts/chances are editable in Project Settings → Board Navigation. They are starting values for playtesting, not a settled food balance.

| Setting | Default |
|---|---:|
| Starting Food | 30 |
| Travel food reward | 6 |
| Reward chance on eligible Travel/Farm Fields nodes | 35% |
| Paid-rumour chance | 40% |
| Paid-rumour price | 3 Food |

Thirty starting Food represents five clear-field moves at six Food each; the previous five Food would not cover one such nominal charge. The fixed movement-food multiplier is 3.

Existing seed/NodeID type overrides now also accept `FoodGain` and `RumorFoodPrice`: -1 preserves the generated value and 0 explicitly disables that effect. Positive gains belong to Travel nodes and positive information prices to Rumour nodes. Generated rewards/prices use independent seed domains, without consuming board/terrain/weather/biome random streams. They are reconstructed from frozen run settings on return.

## Deadlines and validation

The exact route certifier uses the same transition as gameplay: movement time and food → time-expiry check → food gain or rumour trade → possible one-unit exchange penalty. The cheapest-route calculation therefore includes hunger, farm rewards, paid information and failed exchanges. Each accepted board still receives its fixed cheapest-route cost plus two average moves of leeway, within the 3–5 / 5–8 / 8–12 day bands. Resource changes during play do not enlarge the deadline.

Evidence is under `Docs/Evidence/FoodEconomy/`:

- UE **5.8.4 Editor Development build passed** in the isolated test project.
- **10 native tests passed**, covering all terrain/weather/phase food quotes, zero-food behaviour, partial travel food, free/paid/denied rumours, fixed one-unit penalties, no duplicate effects, expiry, seeded replay and complete board certification.
- **518/518 generated boards certified**: 32 Easy, 323 Medium, 163 Hard. Deadlines 3.00–12.00 days; eight boards needed an ordinary terrain reassignment and none needed a fallback. 1,112 of 1,942 alternative routes exceeded their board deadlines.
- Two fresh processes each completed **8 full runs**, replaying seeds 11, 3, 0 and reassigned seed 28. Full histories, knowledge, food, forecasts, budgets, node metadata and encounter signatures matched exactly.
- Each process exercised **2 paid information trades, 12 free rumours, 4 denied exchanges, 10 farm grants and 26 Graveyard visits**. Denied UI messages were checked for absence of the clue, and dismissal was checked for no further state changes.
- Existing navigation regression passed 37 distinct seeds and four played certified routes. Existing Graveyard regression passed two further round trips with the new food deductions restored correctly.

## Offerings and later purchases

No encounter offering weather condition or amount is assigned: those remain TBD. `UBoardRunSubsystem::TrySpendFood(Amount)` is an atomic helper for future authored interactions; it refuses negative/unaffordable payments without spending food or time and does not fail the run. The caller must own its weather/interaction conditions and any once-only offering guard. This is not an implemented offering puzzle.

Abi's puzzle and the ungated Graveyard exit remain untouched. The wandering-traveller shop is deferred; no purchase menu or prices are invented. Adding mandatory offering costs or other encounter consequences requires including those transitions in future route certification.

## Changed files

Under `RomanianPCG/Source/RomanianPCG/`:

- `BoardNavigationTypes.h`: quotes, per-node economy, arrival/knowledge records and trade result.
- `BoardNavigationSettings.h`: provisional food tuning and per-node overrides.
- `BoardRunRules.h/.cpp`: food-aware movement, outcomes, determinism and route certification.
- `BoardRunSubsystem.h/.cpp`: frozen food quotes and future payment helper.
- `BoardNavigationController.h/.cpp`: committed charges, accurate preview and resource labels.
- `BoardRumorWidget.h/.cpp`: information gating and trade feedback.
- `BoardRunTests.cpp`: updated economy and restoration checks.
- `BoardFoodEconomyTests.cpp` (new): focused food, rumour and reward tests.

Other changes:

- `RomanianPCG/Config/DefaultGame.ini`
- `Tools/validate_board_run.py`
- `Tools/validate_graveyard_transition.py`
- `Docs/BOARD_DIFFICULTY_BUDGETS.md` (superseded food-rule notice only)
- `Docs/FOOD_ECONOMY.md` (new)
- `Docs/Evidence/FoodEconomy/native-tests.json` (new)
- `Docs/Evidence/FoodEconomy/runtime.json` (new)
- `Docs/Evidence/FoodEconomy/verification.json` (new, exact paths and hashes)

The unchanged navigation harness was rerun. No generator assets, map, puzzle files, commit, push or branch change are part of this revision. Historical evidence is retained.

## Remaining limits

Food amounts, reward density and rumour prices still need human playtesting. Rumour content is still the existing placeholder, with genuine payment/knowledge gating. Food-source labels are gameplay metadata; this does not place new fruit-farm art in the accepted environment. No disk Save/Continue, offering conditions, traveller shop or additional puzzle consequences are included. Headless/editor validation does not replace packaged, visual/HUD, performance or audio checks.

The author's open editor was preserved. Restart/rebuild it to load the new native structures and rules.
