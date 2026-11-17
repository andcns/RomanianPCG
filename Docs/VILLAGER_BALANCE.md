# Fewer Villagers, earlier preparation

Implemented locally on `balance/fewer-villagers`, based on shop replacement commit `93c7bc0`, on 17 November 2026. No merge or push. Work is AI-assisted under Andrei's direction; it does not change the team's ownership or credits.

## Changed behavior

Production arcade boards now select a small, seeded number of Villagers instead of stacking random Villager rolls with entire mandatory knowledge frontiers:

| Graph section | Final placement |
|---|---|
| Early: progression below 1/3 | Two or three Villagers, free advice |
| Middle: progression from 1/3 to below 2/3 | One to three Villagers; seeded targets favor one (50%), then two (35%), then three (15%) |
| Late: progression at least 2/3 | No generated Villagers |

Allowances apply to the **whole graph section**, not to every branch or every player route. Branch choice can skip Middle Villagers. Travel must occupy more than half of each section, so a section with limited room receives fewer Villagers rather than crowding out Travel. Tiny custom test graphs may have fewer than the usual allowance; a tiny opening may tie Travel/Villager counts to keep its free lesson. All 2,048 production boards tested had two or three Early and one to three Middle Villagers, with a strict Travel majority in every section.

The opening first tries to preserve a complete free-knowledge frontier at two or three graph moves. If shortcuts put part of that frontier in Middle, or the frontier would exceed the allowance, placement tries the other depth and then an earlier frontier. Additional opening stops use their own deterministic seed stream. This keeps free advice in the opening instead of introducing extra free Villagers farther into a run. All paths on all tested boards have free opening knowledge.

Middle selection prefers preparation opportunities around graph progression 0.44–0.53, within the existing branching graph. The normal authored advice price remains three Food; shops still use Bani. Advice decisions, shop availability after every interaction, replacement purchasing, capacity, inventory and recovery rules are unchanged.

The existing Graveyard reservations are made before thinning Villagers. Every tested seed retains the same Graveyard nodes, node positions, road links, progression values and precomputed weather tracks. Converted Villager locations become ordinary Travel nodes and receive the existing Travel economy/folklore assignment; no new rewards, travel formulas or resource grants are introduced. Existing opening-frontier terrain is retained; newly selected opening Villagers use Farm Fields, and new Middle Villagers on Rest use Farm Fields for a valid encounter terrain.

Explicit seed/node authoring overrides retain precedence, including custom Villager overrides. They can deliberately exceed the generated placement rules. Production settings currently contain none. Legacy non-arcade generation is unchanged. Candidate weights remain candidate weights; final placement imposes the limits above. The tutorial remains seed 175 with its original locked tracks, and receives the same updated placement rules as other boards.

## Deterministic comparison

Fresh native audits used the accepted Blueprint board generator and authoritative gameplay resolvers on identical seeds: 0–2046 plus the minimum signed integer. Neither audit grants resources. Both use production starting Food/Bani, the original deadline formula, conservative empty-slot certification, and seven fixed equipment configurations per seed.

| Measurement | Before | After |
|---|---:|---:|
| Villagers per board, mean | 9.23 | **4.06** |
| Villagers per board, range | 2–19 | **3–6** |
| Villagers per certified route, mean | 4.00 | **2.21** |
| Early Villagers, mean | 2.54 | **2.44** |
| Middle Villagers, mean | 5.19 | **1.61** |
| Late Villagers, mean | 1.49 | **0** |
| Travel share, Early / Middle / Late | 69.25% / 44.85% / 72.08% | **70.49% / 76.72% / 88.80%** |
| Certified / successfully replayed | 2,048 / 2,048 | **2,048 / 2,048** |
| Boards with free Early knowledge on every path | 2,006 | **2,048** |
| Visible-cost novice policy wins | 76.51% | **77.73%** |
| Seeded random-route policy wins | 78.53% | **80.15%** |
| Fixed loadouts finishable | 14,325 / 14,336 | **14,325 / 14,336** |

Average board-wide Villager count fell **56.05%**. Counts fell on 1,998 seeds, stayed equal on 31, and rose on 19 previously sparse boards because the new opening/Middle minimums deliberately provide preparation opportunities. This is an overall reduction with consistent caps, not a promise to subtract a Villager from every individual previous board.

No board failed certification; no certificate failed live-rule replay; no terrain repair attempt was required. All boards retain different route lengths, at most two Graveyard entries along any graph route, unique encounter layouts and at most two consecutive adverse committed weather days.

Certificate time ranges 10–117 units (median 59; before 61). Certificate Food debit ranges 24–84 (median 57; before 54). Food debit counts consumption and can exceed starting Food because normal Travel rewards replenish it. The conservative minimum starting Food remains 0–60, median 26. See the evidence JSON for full measurements and all fixed-loadout failure seeds. Eleven fixed loadouts still fail when equipment is never changed; these are difficult equipment/timing combinations, not unwinnable boards, because every corresponding seed has a verified empty-slot win and free equipment swaps remain available. The set of failing combinations changes; the report records both lists. Policy simulations are accessibility proxies, not human playtests or guarantees that every route wins.

## Verification and files

- Editor Development and Shipping builds: passed.
- Existing live tutorial validator: **272 checks passed** across beginner completion, optional two-Graveyard completion, exact seeded replay reset, and procedural New Journey from the menu. It uses production resources/rules and accelerates only movement presentation. Beginner finished in 31 units against a 59-unit deadline with seven Food remaining; the optional two-Graveyard route finished in 32 units with one Food. Shop availability, equipment restrictions and map-return persistence passed. Bell/exit eligibility is checked through the existing gate, never bypassed.
- All **45** native gameplay tests: passed (44 Success, one SuccessWithWarnings; zero failed/not run), including shop replacement, inventory, folklore, route certificates, weather, Graveyard layout/scale contracts and the new sparse-placement regression.
- New placement regression covers 64 seeded shortcut/branching fixtures, retry determinism, free opening knowledge on every route, one-to-three Middle variation, Travel majority, preserved roads/positions and explicit override precedence.
- The repeatable comparison verifies placement and graph/weather/Graveyard preservation on every seed. Summary and source report hashes: [Validation.json](Evidence/VillagerBalance/Validation.json).

Source changes are limited to `BoardArcadeRules.cpp` (final placement), a clarifying candidate-weight comment in `BoardNavigationSettings.h`, `BoardArcadeTests.cpp` (regression), and `Tools/analyse_villager_balance.py` (comparison). Documentation/evidence are this file, the summary JSON, the saved live tutorial report, and a superseding note in `ARCADE_PACING.md`. No Blueprints, maps, PCG/scatter assets, bell logic, widgets, travel formulas or shop code changed.

## Reproduce

Build `RomanianPCGEditor Win64 Development` with the installed UE 5.8 tools, using `-NoUBTMakefiles`. Run editor automation `RomanianPCG` on `/Game/TopDown/Lvl_TopDown`, with `-unattended -nullrhi -nosound -TestExit="Automation Test Queue Empty" -ArcadeSeedCount=2048 -ArcadeAuditLabel=villager-after` and a report export path. The focused native case is `RomanianPCG.Arcade.SparseVillagerProgression`. Capture the baseline audit before applying this change with label `villager-before`.

Run `Tools/analyse_villager_balance.py --before RomanianPCG/Saved/BoardValidation/arcade-villager-before.json --after RomanianPCG/Saved/BoardValidation/arcade-villager-after.json --output Docs/Evidence/VillagerBalance/Validation.json`. Raw reports and build logs remain under ignored `Saved/BoardValidation/`.

The native layout contract still emits the eight existing missing-comment-NodeGuid Blueprint warnings. Those shared biome assets are untouched. Builds also report the existing toolchain-preference and engine deprecation warnings. There are no new native test failures.

This is generation balancing; it does not package/cook a release or replace physical player testing. New placement applies when generating a journey. An already running editor must load the rebuilt code before testing it.
