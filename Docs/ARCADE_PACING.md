# Arcade pacing, weather and tutorial preset

**Villager balancing update:** Generated Villagers are now limited to two or three Early, one to three Middle, and none Late; Travel is the majority in every tested section. The candidate-weight/frontier description and Villager counts below are historical and superseded by [the balance report](VILLAGER_BALANCE.md). Seed 175 and its locked weather tracks are retained.

**Current menu behavior:** Tutorial is now a permanent explicit menu choice; New Journey is procedural from the first launch. The automatic-first-run and preference-persistence descriptions below record the original implementation and are superseded by [the menu update](MAIN_MENU_AND_BUILDS.md). Seed 175, its locked tracks and the measured gameplay rules remain unchanged.

Implemented on `feature/arcade-pacing`, based on local `2f20682`. No merge or push is performed. Validation completed on 17 November 2026. Implementation and testing are AI-assisted under Andrei's direction; this report does not attribute the work to Abi, Robert or Vlad.

## Behavior changed

The accepted 8×8 board generator, roads, scatter systems and content assets remain unchanged. Native metadata assignment now uses the existing graph progression value: first third **Learn**, second third **Prepare**, last third **Endure**. It does not use fixed map coordinates.

Terrain weights in Rest/Farm/Hills/Mountain/Marsh/Forest order are:

| Stage | Authored weights |
|---|---|
| Early | 18 / 62 / 18 / 2 / 0 / 0 |
| Middle | 12 / 32 / 26 / 16 / 8 / 6 |
| Late | 10 / 15 / 20 / 20 / 18 / 17 |

Seeded Travel/Villager/Encounter candidate weights are 80/20/0, 58/32/10 and 58/17/25. Seeded knowledge cuts guarantee free knowledge within the first two or three actual moves on every path, and place paid preparation knowledge around graph progression 0.44–0.53. Random villagers remain possible. Early villagers give free advice; later villagers normally charge the existing authored Food price. A free opening lesson remains free if a shortcut crosses a global stage boundary. Existing advice, Bani shops, four-owned-item capacity, three seeded starters and two equipment slots are retained.

Generated Travel folklore presence uses 0.2× / 1× / 1.8× the authored chance, so the default 25% becomes 5% / 25% / 45% on eligible locations. Activation conditions, resolver priority, protection, one-time histories and consequences are unchanged. Weather, time, terrain, equipment reductions, Food, hunger and pending-delay formulas are unchanged.

### Seeded stage weather

Three weather tracks are precomputed at New Run using independent seed streams. Target Clear/Rain/Heavy Fog weights are **75/20/5**, **40/40/20**, **20/35/45**. Day zero is Clear. After two adverse days a Clear relief day is required, including when switching tracks. These constraints intentionally change the realised percentages from the raw targets.

`DailyWeather` now contains committed days up to the current day in arcade mode. Future possibilities are stored in `EarlyWeatherTrack`, `MiddleWeatherTrack`, and `LateWeatherTrack`. A successful arrival can advance the pending graph stage; the next day boundary selects from that precomputed track. Days crossed during a committed journey retain the departure-stage selection. A retreat does not prematurely advance the stage, and returning to an earlier node does not rewind weather progression. Existing days are never rerolled. No weather rule reads Food, Bani, mistakes, success rates or player-performance metrics.

Slow opening travel continues to use the Early track even at later calendar days. Equipment or route decisions can change the day on which a location is reached; that naturally changes which predetermined daily entry applies. This is deterministic scheduling, with no performance-based adaptation.

### At most two Graveyards

Arcade placement allows at most **two Encounter nodes on the entire generated graph**, normally one Middle and one Late, rather than blocking entry after a counter reaches two. Some routes visit one or neither. Authored overrides exceeding the cap fail validation explicitly. Board folklore remains available on other eligible Travel nodes.

Run-owned encounter seeds are selected deterministically to avoid the same layout among the placed encounters. The existing generator and all eight layouts are preserved. The layout-seed prediction contract was checked against the actual unmodified Blueprint for 12 seed cases covering all eight variants. Map travel now reads the persisted encounter seed, with the original seed path retained for legacy fixtures.

A real cold-load defect was reproduced: entrance collision could still be preparing when the initial floor probe ran, causing a return to the board without biome entry. The game mode now waits up to eight seconds, retrying the same entrance without regenerating it. The loading cover remains active. Puzzle, bell, exit-completion and reward logic are untouched.

## Certificate confidence and measurement scope

The certificate uses authoritative `QuoteMove`, `Arrive`, `ResolveFolklore`, and rumour decisions through the shared movement projection. It includes departure weather/phase, Food debits, hunger, queued delay, retreat/re-entry, protection and overlapping effects. It follows actual road links and replays its chosen route again under the final exposed deadline before accepting a board.

Generation deliberately proves a conservative route with **empty equipment slots, no shop purchases and no recovery grant**. The owned starting items and Bani are still available to the real player. Therefore a positive certificate proves a real win without requiring a particular folklore item; it is not a claim that every fixed loadout or route wins. The legacy field name `OptimalRouteCost` is retained for compatibility, and means the minimum found under that conservative policy, not the globally fastest inventory-aware journey.

The audit additionally checks all seven empty/single/pair configurations of each seed's three starting items. A simple visible-cost policy buys available travel gear using normal Bani, chooses equipment using visible quotes, pays for advice only with a Food reserve, and uses the existing recovery resolver when offered. Four seeded random-route variants use the same preparation policy. These are reproducible first-time-player proxies, not human-playtest results. Movement and encounter transaction recording is shared with live play so recovery rolls use the same history.

The first pacing sweeps rejected several **short, finishable** boards because the old three-day minimum was an assignment rejection filter. Diagnostics showed winning routes in every rejected attempt; these were easy shortcuts, not unwinnable boards. Arcade mode now accepts them using the original **certificate cost + authored leeway moves** formula. It does not pad time or grant resources. The hard maximum remains 12 days; the original minimum-duration filter remains in legacy mode. The last authored repair also respects Early/Middle/Late terrain instead of flattening the board to Hills. The final sweep needed no repairs.

## Measured results

The fair legacy comparison uses the preserved legacy generation/weather mode and rules-version-7 recovery RNG, with live-equivalent transaction recording. An initial pre-change audit was also retained locally. The final sample includes seeds 0–2046 and the minimum signed integer; the baseline sample uses 0–1022 and that edge seed. Percentages below use their stated sample sizes.

| Measurement | Legacy baseline | Final arcade |
|---|---:|---:|
| Seeds certified and replayed | 1,024 / 1,024 (100%) | **2,048 / 2,048 (100%)** |
| Certificate replay failures | 0 | **0** |
| Fixed starting equipment configurations finishable | 7168 / 7168 | **14325 / 14336** |
| Visible-cost policy wins | 79.88% | **76.51%** |
| Random-route policy wins, four samples per seed | 75.93% | **78.53%** |
| All graph paths include free knowledge | 793 / 1,024 | **2,048 / 2,048** |
| Maximum Graveyards on any graph path | 12 | **2** |
| Maximum adverse-weather streak on verified journeys | 4 | **2** |
| Placed encounter layouts unique | Not constrained | **2,048 / 2,048 boards** |
| Boards retaining different route lengths | 1,024 | **2,048** |

One time unit is two hours. Certificate journey time is **10–117 units**, median **61**; exposed deadlines are **14–135 units**, median **71**. Certificate slack is **4–18 units**, median **10**. Travel Food debit is **24–78**, median **54**, excluding NPC exchanges and arrival rewards/penalties. Searching starting Food 0–60 at every integer, under the conservative certificate policy, found minima **0–60**, median **26**, 90th percentile **46**. Zero Food can be viable because hunger increases travel time rather than ending a run. These Food minima are scoped to that policy; purchases, recovery or other equipment plans can change them.

Actual verified-route progression, aggregated across the final sample:

| Band | Mean travel units / move | Mean travel Food / move | Villagers / paid, all generated nodes | Clear / Rain / Fog departures |
|---|---:|---:|---:|---|
| Early / Learn | 2.07 | 5.86 | 5210 / 0 | 99.94% / 0.03% / 0.02% |
| Middle / Prepare | 3.90 | 7.12 | 10631 / 10576 | 83.56% / 11.85% / 4.59% |
| Late / Endure | 7.25 | 1.71 | 3057 / 3050 | 59.83% / 21.92% / 18.25% |

Mean primary-terrain ordinal rises **0.94 → 2.04 → 2.53**. Generated folklore-bearing nodes rise from **70** Early to **2,446** Middle and **3,194** Late across the sample. The actual departure percentages differ from raw track targets because the first day is Clear, track changes wait for a day boundary, relief days apply, and the certificate selects routes. Early travel is substantially gentler; late pressure remains. Visible-cost greediness is less successful than in the legacy sample, while random-route samples improve slightly. Normal runs are not guaranteed forgiving under every decision policy.

All paths contain free opening knowledge. On **2,006 / 2,048** boards, every path gets it while still inside the global first-third band; on 42 boards a shortcut can cross a global boundary before that first lesson. It still occurs within the first two or three actual moves. Shortcuts can compress learning beats; the tutorial candidate was chosen to avoid that problem.

The 11 fixed-slot failures occur on six seeds. They are not unwinnable boards: the empty-slot certificate wins on each. Keeping beneficial gear permanently equipped can change hunger, departure phase and weather timing; free idle swaps remain available.

| Seed | Fixed slots | Classification |
|---|---|---|
| 851 | Empty + Martisor | No route within that deadline with these slots fixed; no recovery/shop assumed |
| 851 | Martisor + Pelin | No route within that deadline with these slots fixed; no recovery/shop assumed |
| 871 | Empty + Martisor | No route within that deadline with these slots fixed; no recovery/shop assumed |
| 1108 | Empty + Boots | No route within that deadline with these slots fixed; no recovery/shop assumed |
| 1108 | Pelin + Boots | No route within that deadline with these slots fixed; no recovery/shop assumed |
| 1402 | Martisor + Lantern | No route within that deadline with these slots fixed; no recovery/shop assumed |
| 1743 | Empty + Martisor | No route within that deadline with these slots fixed; no recovery/shop assumed |
| 1743 | Garlic + Martisor | No route within that deadline with these slots fixed; no recovery/shop assumed |
| 1934 | Empty + Martisor | No route within that deadline with these slots fixed; no recovery/shop assumed |
| 1934 | Martisor + Iron Cross | No route within that deadline with these slots fixed; no recovery/shop assumed |
| 1934 | Martisor + Garlic | No route within that deadline with these slots fixed; no recovery/shop assumed |

## Locked first-run tutorial: seed 175

Candidates **175, 707 and 259** were compared using actual road/metadata diagrams and offscreen renders of the accepted generator. Seed 175 provides the simplest initial branch, free knowledge on either early branch, paid preparation information, a Farm-terrain Middle Graveyard and a second optional Late Graveyard. Its verified routes range from **13 to 19 moves**, preserving alternatives. Seed 707 has a denser choice structure and a much harsher final stretch; 259 has a busier early split and a higher minimum Food requirement under the conservative policy.

![Actual graph of tutorial seed 175](ArcadeProgression/Tutorial175.svg)

The preset uses the same generation, inventory, weather, travel, foliage and folklore rules as normal runs. The configuration locks **seed 175 and 31 entries for each of its three weather tracks**. Beyond those entries, ordinary deterministic generation continues if an unusually extended run reaches them. No tutorial UI or scripted puzzle substitute has been added.

The first automatic New Run selects the preset. Later automatic runs are procedural and avoid repeating the active/tutorial seed. Explicit seed replay reproduces it. Public builds persist `StartedPresetV1` in the existing GameUserSettings INI; editor play uses only a session flag and does not modify the player's preference file.

The conservative certificate costs **59 units** against **69** deadline units, with minimum starting Food **25** under that policy. All seven starting configurations and all four sampled random-route policies finish. The actual live visible-cost run finished in **33 units / 14 moves**, Food **1**, Bani **7**, with layout **2**. A second actual run took the optional route, visited layouts **2 and 1**, and finished in **33 units / 13 moves**, Food **4**, Bani **7**. Both used production starting resources and no time/Food grants.

## Validation and remaining risks

- Development editor and Shipping game targets compile successfully. After recording the source commit, normal combined-source Editor compilation and Shipping verification passed again, followed by all 40 native regressions with a separate 16-seed smoke sample. The full 2,048-seed results above remain the final full audit.
- **40 native tests pass**, including the full 2,048-seed audit, weather freezing/relief, first-run selection/locked tracks, short-board acceptance, authored encounter-cap rejection and actual eight-layout generator contract. One test reports eight pre-existing missing-NodeGuid warnings in shared-biome Blueprint comment nodes; no assets were resaved.
- The production-rule end-to-end validator passes **312 checks**: actual first-run menu selection, purchases and ownership, frozen commitments, weather history, one- and two-Graveyard routes, map persistence, win, exact replay and subsequent procedural New Run.
- Ordinary travel/folklore formulas and prior gameplay tests are retained. Older authored test fixtures explicitly select legacy pacing/weather so their constant-weather or all-Encounter setups remain meaningful. A test-helper naming collision exposed by clean Unreal unity compilation was corrected without changing game behavior.
- Offscreen scene captures used an inspection-only camera exposure to compare route geometry; they do not certify live HUD readability or final lighting. Captures are under ignored `Saved/BoardValidation/TutorialViews/`.
- First-time-player accessibility still requires human testing. The 76.5% visible-cost-policy result and fixed-slot exceptions are retained as risks, not presented as universal accessibility.
- Public packaged first launch/restart, cooking, cold loading on another PC, physical input and submission playthrough remain release checks. The preference persistence code compiles in Shipping but was not exercised through a newly packaged executable. The bounded eight-second readiness wait will still log and use the existing failure path for genuinely invalid or unusually slow entrance generation.
- All eight layouts were generated to verify the seed contract; this task did not re-walk every layout. Bell completion logic is unchanged, and the live tests use the existing exit gate without forcing puzzle completion.

Detailed machine-readable measurements, scoped failures, the selected preset and evidence hashes are in [Validation.json](ArcadeProgression/Validation.json). Full raw exports/logs remain in ignored `RomanianPCG/Saved/BoardValidation/`.

## Reproduce

1. Compile `RomanianPCGEditor Win64 Development` and `RomanianPCG Win64 Shipping` with the installed UE 5.8 tools. Use `-gather` after adding source files.
2. Run editor automation on `/Game/TopDown/Lvl_TopDown` with `-unattended -nullrhi -nosound`, `-ExecCmds="Automation RunTests RomanianPCG"`, `-TestExit="Automation Test Queue Empty"`, `-ArcadeSeedCount=2048`, `-ArcadeAuditLabel=release` and an automation report export path.
3. For the comparison, run `RomanianPCG.Arcade.Audit` with `-ArcadeSeedCount=1024 -ArcadeLegacyAudit -ArcadeAuditLabel=legacy-final`.
4. Run `Tools/analyse_arcade_audit.py` with Python. It checks certification, replay, free knowledge, encounter cap, unique layouts and weather streaks, then writes the summary and candidate metadata.
5. Run `Tools/validate_arcade_progression.py` through `-ExecutePythonScript=<absolute path>` in a disposable editor on `/Game/RomanianPCG/Maps/LVL_MainMenu`. Only presentation speed is accelerated.
6. For visual comparison, run `Tools/capture_tutorial_candidates.py` on the board map using the ordinary renderer with `-RenderOffscreen`, omitting `-nullrhi`. No map or content asset is saved.

## Files changed

Production changes are concentrated in native settings/types/rules, first-run selection and the existing transition file. `BoardArcadeRules.cpp` contains the small metadata/weather helpers. The audit, dedicated native tests, analysis, capture and playthrough scripts are validation tools. Other changed test files only make their legacy fixture mode explicit, plus the P0 helper-name fix. Complete paths relative to the repository root:

- `Docs/ARCADE_PACING.md`
- `Docs/ArcadeProgression/Tutorial175.svg`
- `Docs/ArcadeProgression/Validation.json`
- `RomanianPCG/Config/DefaultGame.ini`
- `RomanianPCG/Source/RomanianPCG/BoardArcadeAuditTests.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardArcadeRules.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardArcadeTests.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardBiomeTravel.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardBiomeTravel.h`
- `RomanianPCG/Source/RomanianPCG/BoardCrossroadsTests.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardFinalPassTests.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardFolkloreRules.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardFolkloreTests.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardFoodEconomyTests.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardMartisorTests.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardNavigationController.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardNavigationSettings.h`
- `RomanianPCG/Source/RomanianPCG/BoardNavigationTypes.h`
- `RomanianPCG/Source/RomanianPCG/BoardP0Tests.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardRecoveryTests.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardRunRules.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardRunRules.h`
- `RomanianPCG/Source/RomanianPCG/BoardRunSubsystem.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardRunSubsystem.h`
- `RomanianPCG/Source/RomanianPCG/BoardRunTests.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardTravelEquipmentTests.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardVillagerAdviceTests.cpp`
- `RomanianPCG/Source/RomanianPCG/MainMenu.cpp`
- `RomanianPCG/Source/RomanianPCG/RomanianPCG.Build.cs`
- `Tools/analyse_arcade_audit.py`
- `Tools/capture_tutorial_candidates.py`
- `Tools/validate_arcade_progression.py`
- `Tools/validate_folklore.py`
- `Tools/validate_folklore_transition.py`
- `Tools/validate_graveyard_transition.py`
- `Tools/validate_inventory.py`
- `Tools/validate_martisor.py`
- `Tools/validate_p0_inventory.py`
- `Tools/validate_travel_equipment.py`
- `Tools/validate_villager_tutorials.py`
