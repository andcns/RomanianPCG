# Generated difficulty and stable journey budgets

**Food-rule update:** [Food economy � rules version 3](FOOD_ECONOMY.md) supersedes the flat Food-per-move, automatic Rest food, hungry-Rest exemption and historical balance figures below. The generated deadline formula and duration bands remain in use.

11 November 2026 — `dev/gameLoop`, rules version **2**. This supersedes the fixed 32-day economy and phase-sized costs described in `MILESTONE1_BOARD_RUN.md`. That report and its evidence remain as historical records.

## Deadline contract

Every board is certified before navigation becomes ready. Its deadline is calculated from the **cheapest complete route under its actual generated weather and starting resources**. It does not use the most expensive route or hypothetical worst weather.

For the selected route:

```text
C = actual total cost of the cheapest valid route
M = number of moves on that route
average move = ceil(C / M)
deadline = C + BudgetLeewayMoves * average move
```

`BudgetLeewayMoves` defaults to **2**. All calculations use integer time units. There is no full-day rounding, minimum-day padding, or later deadline adjustment. Food spending, preparation, taking a bad fork and entering/exiting an encounter cannot increase the deadline.

| Difficulty | Allowed deadline |
|---|---|
| Easy | 3–5 days |
| Medium | Over 5, up to 8 days |
| Hard | Over 8, up to 12 days |

Exactly 5 days is Easy; exactly 8 is Medium. These are deadline bands: efficient play can arrive earlier. Difficulty is assigned from the certified board's cost and available time; it is not an independently rolled label or a claim about unimplemented puzzle complexity.

The settings expose minimum journey days, the three upper thresholds and leeway moves. The default ranges are 3/5/8/12. Invalid ranges are rejected. `StartingDays` is removed from settings and project config.

## Time scale and costs

The existing authored clock remains **Morning → Noon/Lunch → Afternoon → Evening**. Each phase now contains **3 time units**, and each day contains **12**. One cost point means **two hours**, rather than a whole phase. Runtime travel labels show hours; the HUD shows difficulty, total journey allowance and remaining days.

The existing 72-entry terrain/weather/phase cost table is preserved numerically and remains configurable:

- Rest always costs **1 unit / 2 hours**, even when hungry.
- Clear fields cost **2 units / 4 hours**; their unique peak remains rainy Afternoon.
- Clear forest costs **6 units / 12 hours**; the highest default forest cost is **12 units / 24 hours** before hunger.
- Hills still peak uniquely in heavy-fog Evening. For every identical condition, Rest < Fields < Hills < Mountain Path < Marshland < Forest; Clear is most forgiving.

A hop is quoted at departure. Its cost is frozen while the pawn moves. Integer division advances days and phases correctly, retaining partial phases. Food use and Rest supplies are unchanged: one Food per completed move, then three Food on a valid non-terminal Rest arrival. Hunger doubles non-Rest base costs. Final-unit Finish succeeds; an over-budget Finish fails.

## Forecast before budget

The complete forecast is assigned **before** route certification. Its authored five-day clusters use calendar bands:

- Days 1–5: early Clear/Rain patterns.
- Days 6–10: middle patterns including Heavy Fog.
- Days 11 onward: late patterns with more Heavy Fog.

The default forecast covers the full twelve-day planning horizon plus its boundary. The final deadline does not feed back into weather generation. This removes the former circular dependency between starting days, weather progression and movement costs. Weather remains fixed for each day and frozen during a Graveyard visit.

## Generation and rejection

`FBoardRunRules::FindCheapestRoute` explores the forward graph with the same `Quote` and `Arrive` transitions used during play. Search state includes elapsed time, Food and the forecast; a cheap next click alone is insufficient. Sorted destination IDs and a documented tie rule make the result repeatable. The exact search is bounded at 512 nodes and 100,000 visited route states; it never accepts an uncertified partial result.

If the optimal cost plus the two-move margin falls outside 3–12 days, generation tries up to **eight deterministic terrain assignments**, including the original assignment. Node types, overrides, road topology and weather stay fixed. Both excessively taxing and excessively trivial assignments are constrained; a trivial board does not simply receive extra time to reach the three-day minimum.

Two bounded authored fallbacks are available if those assignments fail:

1. Reserve a field route along the shortest hop path, using Rest only at eligible existing Travel nodes. Other branches remain intact.
2. Use moderate Hills terrain with Rest endpoints to lift a trivially cheap board into the allowed duration bands.

Every fallback is solved and checked again. Node types and explicit encounter overrides are preserved. If no assignment can meet the constraints, navigation remains unready and logs an explicit rejection. Custom settings can therefore be rejected; the system never silently presents an unproven board as solvable. In the 518-seed default sweep, ten boards needed ordinary terrain reassignment and **none needed a fallback**.

## Frozen state and replay

The GameInstance run state stores the deadline, difficulty, optimal cost, margin, terrain-assignment attempt, certified route and daily forecast. The route is debug proof data, not automatically shown as a player solution. `GetRunState` and `GetConditions` expose the record to Blueprints.

On encounter return the board reconstructs the **recorded terrain assignment** using the captured seed and frozen rules. It does not solve a new budget or reapply arrival effects. The seed hash domain remains revision 1 so this clock revision does not unnecessarily reroll existing encounter identities. Rules version 2 distinguishes the new timing contract. Replay assumes the same geometry, navigation revision and tuning.

Accepted board and Graveyard generation assets are unchanged. Abi's puzzle files are untouched and exit remains ungated. No commit, push, map save, editor restart or branch switch is performed.

## Validation

- UE **5.8.4 Editor Development** build passed in the isolated test project using the exact installed source/config and read-only access to the existing Content.
- All **7 native tests** passed, including exact global route selection, partial-phase/multi-day accounting, exact-budget Finish/expiry, frozen resources/rules, deterministic assignment/weather, bounded repair/rejection and generated deadlines.
- **518 generated seeds**: 0..511, -1, MIN_int32, MAX_int32, 1111, 12345 and 74567. Every board had a certified route with the exact configured margin.
- Distribution: **110 Easy, 339 Medium, 69 Hard**. Deadlines **3.00–11.50 days**. Ten boards needed ordinary terrain reassignment; zero fallbacks.
- **1,125 of 1,942 alternative routes** exceeded their individual board deadlines. Budgets do not cover every poor route choice.
- The native sweep reconstructs every recorded assignment, checks deterministic budgets/classes/forecasts/solutions, and replays every certified route through the actual rule transitions. It also verifies a deliberately unaffordable all-Forest board, a deliberately trivial board, and explicit rejection of an impossible oversized journey.
- Runtime/fresh-process comparison and existing navigation/transition regression evidence are recorded in `Docs/Evidence/DifficultyBudgets/verification.json` and `runtime.json`.
- Two fresh processes each completed eight full journeys (seeds 6, 2, 0 and reassigned seed 11, each replayed twice), with twenty actual Graveyard visits per process. Their full reports matched exactly. The existing navigation regression passed 37 distinct seeds and four certified played routes; the existing Graveyard regression passed two further round trips with generated deadlines and difficulty preserved.

Representative verified deadlines:

| Seed | Class | Best route cost | Deadline | Margin |
|---|---|---:|---:|---:|
| 6 | Easy | 48 units / 4 days | 56 units / 4.67 days | 8 units |
| 2 | Medium | 70 units / 5.83 days | 82 units / 6.83 days | 12 units |
| 0 | Hard | 86 units / 7.17 days | 98 units / 8.17 days | 12 units |
| 11 | Easy, assignment 1 | 44 units / 3.67 days | 54 units / 4.50 days | 10 units |

## Files changed in this revision

Under `RomanianPCG/Source/RomanianPCG/`:

- `BoardNavigationTypes.h`: integer time units, difficulty and certification record.
- `BoardNavigationSettings.h/.cpp`: authored duration bands, leeway and cost-unit description.
- `BoardRunRules.h/.cpp`: certification, stable forecast, bounded assignments and clock scale.
- `BoardRunSubsystem.h/.cpp`: initialize only a certified board and freeze its plan.
- `BoardNavigationController.cpp`: certify on generation, restore recorded assignment, show difficulty/time.
- `BoardRunTests.cpp`: rule, certificate, repair and 518-seed tests.

Other modified files:

- `RomanianPCG/Config/DefaultGame.ini`
- `Tools/validate_board_run.py`
- `Tools/validate_board_navigation.py`
- `Tools/validate_graveyard_transition.py`
- `Docs/MILESTONE1_BOARD_RUN.md` (superseded-status notice only)

New files:

- `Docs/BOARD_DIFFICULTY_BUDGETS.md`
- `Docs/Evidence/DifficultyBudgets/native-tests.json`
- `Docs/Evidence/DifficultyBudgets/runtime.json`
- `Docs/Evidence/DifficultyBudgets/verification.json`

The verification file records exact paths and hashes for this revision. Historical Milestone 1 evidence is retained unchanged.

## Limits

Certification proves feasibility under the implemented time/Food/Rest rules and the generated forecast. It does not yet prove that information delivery makes the optimal decisions obvious or that future folklore puzzles are solvable. Adding puzzle costs, rewards, items, weather changes or paid waiting requires updating the certification transitions as well as runtime play.

There is no new wait action, inventory, difficulty-selection menu, disk Save/Continue or puzzle outcome system. Difficulty is currently an automatic board classification. Terrain remains gameplay metadata rather than a repaint of the accepted environment. Headless/editor checks do not replace a packaged Windows run, visual/HUD review, performance testing or human balance playtests.

The user's authoring editor retains its previously loaded module. Restart and rebuild it to load the new native structures; the session and map were preserved.
