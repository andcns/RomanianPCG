# P0 folklore, feedback, inventory and villager purchasing

Baseline verified: `playtest02/hotfix` at `92618c12d8e91087c37017eef209ea5901ad625e`, clean working tree. The user's revised priorities supersede the original bell/five-item request. No bell implementation, puzzle integration, generator, map, Blueprint or other content asset is edited.

## Resulting behavior

- Normal New Run: three distinct items from the seven existing equipment types, selected deterministically from the run seed using a separate random stream. Two empty equipment slots; choose the equipment before travelling. Maximum four owned items, including equipped items. Swapping and unequipping preserve ownership and cost no Food, Bani or time.
- Existing villager window: after free advice, paid advice or declining, **Trade (optional)** opens fixed stock. **Continue** skips/closes trading. The shop shows each price, balance, owned count/capacity and the reason an item cannot be bought. Expired journeys retain their existing terminal behavior.
- Prices: Boots, Shepherd's Staff and Lantern cost **3 Bani** each; Garlic, Pelin, Iron Cross and Martisor cost **2 Bani** each. These prices live in `FBoardRunRules::ItemPrice` for straightforward authored tuning. No selling, crafting or new merchant node.
- Purchasing is one synchronous transaction: authorization, item validity, duplicate, capacity and funds checks precede both the debit and ownership change. Failed purchases change nothing. Purchased items are recorded in journey history. All seven units remain unique.
- Game-instance run state owns items, equipped slots, Bani and the debug flag. Loading a Graveyard/returning does not generate inventory. A New Run clears those values and reproduces its seed's starting inventory.
- Development **F7** while idle on the board unlocks all seven owned items and capacity seven for the current run. Both HUDs and the backpack explicitly show **DEBUG INVENTORY ACTIVE**. It does not add a third equipment slot, alter the starting random stream, charge resources or advance time. New Run removes the override. Shipping has no F7 binding; both callable unlock actions refuse/do nothing and capacity ignores the debug flag. No private Shipping override has been introduced.

## Folklore and presentation fixes

`ProjectMove` captures departure phase/weather, exact equipment, travel quote and arrival Food, then calls existing `Arrive` and authoritative `ResolveFolklore`. Runtime commitment, route certification and villager lookahead share this sequence. The resolver's precedence and exactly-once history are unchanged.

Certification receives the generated folklore assignments before searching. After an Iele retreat it continues from the resolved pawn node and includes the paid re-entry in the certificate. The path bound permits one retreat/re-entry per node while retaining the 100,000-state ceiling. Future Muma delays, hunger ordering, Food penalties and overlapping protections/blessings therefore affect projections. Remaining-route assessment first checks the actual deadline, including reachable blessing days; a bounded extended horizon remains available for deficit estimates.

Arrival feedback combines the travel time, travel Food spent, net arrival Food and final balance, with hunger, consumed/queued delays, protection, blessing or retreat explanations. It no longer overwrites Food feedback with an inactive folklore diagnostic. Messages wrap and remain visible for 14 seconds. Detailed reasons still appear in logs and journey history.

Cards explicitly distinguish **Travel terrain** (cost) from authored **Features**, including a Farm/Martisor feature or Forest edge when the primary terrain differs. Hidden presence is still hidden during normal play. This is a card-clarity fix; environmental dressing and terrain generation are not rebuilt.

Shipping disables the native board-debug toggle/default and engine on-screen debug messages. Player-facing HUD/feedback remains available.

## Changed files

Source filenames below are in `RomanianPCG/Source/RomanianPCG/` unless given a longer path. `Tools/` paths are relative to the repository root.

- `RomanianPCG/Source/RomanianPCG/BoardRunRules.{h,cpp}`: shared movement projection, folklore-aware bounded certification/assessment, inventory initialization and villager shop authorization lifecycle; rules version 7.
- `BoardInventoryRules.cpp`: seeded three-item selection, capacity, authored prices, purchase validation and atomic transaction.
- `BoardNavigationTypes.h`: owned item array, run-scoped debug flag, authorized shop node and purchase event; existing enum values preserved by appending the new event.
- `BoardRunSubsystem.{h,cpp}`: ownership checks for equipment/legacy debug bridge, purchase boundary, close-shop and development unlock; transition guards and Shipping screen-message suppression.
- `BoardVillagerAdvice.cpp`: reuse the shared projection while retaining existing authored advice behavior.
- `BoardNavigationController.{h,cpp}`: F7 binding/action, purchases/resource notifications, restored pending shop presentation, close-shop lifecycle, combined wrapped feedback and debug indicator. Graveyard entry/return and puzzle integration code remain unchanged.
- `BoardInventoryWidget.{h,cpp}`: show owned items, live capacity, equipped slots and debug status; reject unowned selection.
- `BoardRumorWidget.{h,cpp}`: optional trading in the existing native villager panel, prices/balance/capacity/reasons and transaction feedback. Blueprint-callable helpers remain available to a custom villager widget.
- `BoardRunPresentation.{h,cpp}` and `BoardNodeDebugPresentation.cpp`: concise combined outcomes, purchase history, explicit travel-terrain/feature labels.
- `BoardP0Tests.cpp`: starting inventory/purchase matrix, ownership/debug/reset, future folklore certification and combined feedback regression tests.
- Existing native tests updated only where needed: `BoardFolkloreTests.cpp`, `BoardMartisorTests.cpp`, `BoardTravelEquipmentTests.cpp` explicitly unlock their all-gear test fixtures; `BoardNodeCardTests.cpp` expects the clarified labels; `BoardRunTests.cpp` replays certificates with folklore; `BoardVillagerAdviceTests.cpp` skips the optional shop before continuing.
- `Tools/validate_p0_inventory.py`: disposable real play-session checks for normal inventory, shopping and map round trips in Clear/Rain/Heavy Fog.
- Existing gear-focused play validators `validate_inventory.py`, `validate_folklore.py`, `validate_folklore_transition.py`, `validate_martisor.py`, `validate_travel_equipment.py`: explicitly unlock development fixture gear rather than assuming seven free production items. Existing generator/asset scripts remain unchanged.

## Validation

Validation completed on **17 November 2026**, using fresh results for this change.

| Check | Result | Local evidence under `RomanianPCG/Saved/BoardValidation/` |
|---|---|---|
| Development editor compilation | Passed | `p0-editor-final-build.log` |
| Shipping game compilation | Passed | `p0-shipping-build.log` |
| Entire RomanianPCG native suite | **35 passed, 0 failed, 0 not run** | `P0NativeFinal/index.json`, `p0-native-final.log` |
| Seeded starting inventory/purchase native test | 512 seeds, three distinct items; atomic failure checks | Included in native suite |
| Future folklore native matrix | 144 weather/phase/Food/equipment/overlap combinations, plus tight deadlines/blessing viability | Included in native suite |
| Normal inventory + optional shops + three weather round trips | **126 checks passed**, free/Clear, paid/Rain, declined/Heavy Fog; normal capacity four on both maps | `p0-inventory.json`, `p0-inventory-pie-final.log` |
| Existing inventory UI and equipment regression | **61 checks passed** | `inventory-debug.json`, `p0-debug-inventory-pie.log` |
| Existing folklore regression | **148 moves passed**; penalties, blessing, retreat/re-entry, protection and queued/consumed delay covered | `folklore-pie.json`, `p0-folklore-pie.log` |
| Existing Martisor/Food regression | **176 checks passed across 8 cases** | `martisor-pie.json`, `p0-martisor-pie.log` |
| Existing travel/equipment regression | **504 quotes and 30 moves passed** | `travel-equipment.json`, `p0-travel-equipment-pie.log` |
| Existing Muma delay through Graveyard and next movement | **28 checks passed** | `folklore-transition.json`, `p0-folklore-transition-pie.log` |
| Python syntax and diff whitespace | Passed | Six changed play validators parsed; `git diff --check` |

Generated-board sweep: Certified 518 seeds. Easy 85, Medium 341, Hard 92. Budgets 3.00..11.67 days. Adjusted terrain 7, fallback 0. Losing alternatives 1114/1899.

The first native run passed 33/35. It found a card test that still banned the newly intentional terrain label and a missing loss count in the updated route-walk test. Both test corrections were rebuilt before the final 35/35 run. The new P0 tests passed in both runs. The normal inventory validator also now detects reset from fresh run state rather than assuming Gameplay Start NodeID zero.

`Docs/P0_VALIDATION_RESULTS.json` records the fresh result summary and hashes of the six play-session reports. Full engine logs and automation exports stay in ignored `Saved` output rather than versioning build products.

Reproduce with the installed UE 5.8 build tools and `RomanianPCG.uproject`: compile `RomanianPCGEditor Win64 Development` and `RomanianPCG Win64 Shipping`; run editor automation `Automation RunTests RomanianPCG` with `-TestExit="Automation Test Queue Empty"`. Run each of `Tools/validate_p0_inventory.py`, `validate_inventory.py`, `validate_folklore.py`, `validate_martisor.py`, `validate_travel_equipment.py`, and `validate_folklore_transition.py` in a separate disposable editor on `/Game/TopDown/Lvl_TopDown` using `-unattended -nullrhi -nosound -ExecutePythonScript=<absolute script path>`. The scripts restore transient defaults and stop their own PIE sessions; they do not save assets.

All play checks used headless rendering. The F7 **action** was exercised through its controller API; the physical key binding and public Shipping refusal were checked in source/compilation. A rendered readability pass, physical-key input check, packaged Shipping playthrough and another-PC launch remain release checks. No claim is made that all eight Graveyard layouts were newly walked; no layout geometry was changed.

## Scope and ownership

Implementation and validation are AI-assisted under Andrei's direction. This report does not attribute these changes to Abi, Robert or Vlad. Abi's possible bell work is outside this change. Artist-facing board/biome authoring, geometry, content assets, folklore activation rules, travel pricing and the two-slot equipment contract remain in their existing systems.

These changes do not package or publish a new playtest. A new packaged build and a human readability/input pass are separate release checks. The local commit containing this report records the focused implementation and validation; nothing is pushed automatically.
