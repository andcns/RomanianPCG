# Visual inventory / equipment debug milestone

Implemented in `dev/lore&travelSystem`, based on `829e701` (`inventory basics`). The working tree was clean except the seven user-imported PNG texture assets before this task. Batch A was already committed at inspection; no existing work was discarded. No commit or push was made.

## Use

In board PIE, click **BACKPACK / Open** at the bottom left. Select an item row and click **Equip into slot 1** or **Equip into slot 2**. **Unequip slot 1/2** clears either slot. The two adjacent small boxes always show the equipped icons; clicking either opens the panel. The backpack closes it. There are exactly two slots.

All seven items are available without acquisition. Swaps and clearing are free and unlimited while idle on the board, including before the next route choice. Moving the same item into the other slot clears its previous slot. Item duplication across slots is prevented. Movement commitment, map transitions, and pending decisions temporarily prevent edits; these are transaction/input guards, not swap limits. A finished run is read-only. Replay/new run clears equipment.

The final UI was enlarged approximately 20% following Andrei's feedback. Native Slate uses the existing HUD's dark panels and warm highlight color, bottom-left placement, viewport DPI scaling, an internal scroll region, and preserved icon aspect ratios. UI buttons do not take keyboard focus and handle mouse presses. Board route click handling ignores the visible inventory geometry. The UI is shown on the board; equipment is kept in the game-instance run subsystem through Graveyard maps and restored to the new board widget after return.

## Authoritative state and travel

`FBoardRunState.EquippedItems` contains two fixed fields (`Slot1`, `Slot2`). Only `UBoardRunSubsystem::EquipItem` writes gameplay equipment. `GetTravelEquipment()` derives the three Batch A booleans from those item identities each time; the mutable `DebugTravelEquipment` run-state field is removed.

`QuoteMove` remains the shared price function. The only price-path change is reading the derived equipment and copying the exact slots into the quote. Commitment copies both exact item slots and the existing resolved modifier flags into movement history. Its pending-arrival state remains frozen, and equipment edits are rejected until commitment completes or is cancelled.

| Item | Literal implemented effect |
|---|---|
| Boots | Rain + Forest/Marshland: -1 base time |
| Shepherd's Staff | Farm Fields/Hills/Marshland: -1 base time; Boots + Rain + Marshland changes Staff contribution to -2 |
| Lantern | Heavy Fog + non-Rest destination: -1 base time |
| Garlic | Effect pending; no effect applied |
| Pelin (wormwood) | Effect pending; no effect applied |
| Iron Cross | Effect pending; no effect applied |
| Martisor | Effect pending; no folklore/food effect applied |

Authored terrain × departure weather × departure phase pricing, minimum-one clamp, full-food affordability threshold, hunger doubling, zero Food spending on unaffordable travel, Rest's 1 time / 0 Food exception, board graph, generation, and Graveyard transition code are preserved. No additional-day item effect, acquisition, food reward, cooldown, swap cost or swap count was added.

The development command `Board.TravelEquipment <Boots> <Staff> <Lantern>` now bridges to these same two slots in Boots/Staff/Lantern order. Three true flags are rejected without changing state. `0 0 0` clears both slots. The command remains excluded from Shipping; the functional inventory itself is available in builds.

## Verified imported textures

All seven were inspected through the live Asset Registry as `Texture2D`. Their exact package names under `/Game/RomanianPCG/Art/ThirdParty/pngwing/` are:

- `ICON_boots_temp`
- `ICON_sheperdsStaff_temp` (the imported spelling)
- `ICON_lantern_temp`
- `ICON_garlic_temp`
- `ICON_wormwood_temp` (underscore, not hyphen)
- `ICON_ironCross_temp`
- `ICON_martisor_temp`

The widget holds hard references so these textures participate in cooking. None of these imported assets, maps, Blueprints, graphs, or generators was edited or resaved. Their existing attribution/licensing status was not changed.

## Exact source and validation files

Paths below are relative to `D:/RomanianPCG/Repo/`.

| File | Purpose |
|---|---|
| `RomanianPCG/Source/RomanianPCG/BoardInventoryWidget.h` | New functional inventory widget API and texture ownership |
| `RomanianPCG/Source/RomanianPCG/BoardInventoryWidget.cpp` | Native UI, real callbacks, feedback, images, layout and pointer guard |
| `RomanianPCG/Source/RomanianPCG/BoardNavigationTypes.h` | Item enum, two-slot run state, exact quote/history snapshots |
| `RomanianPCG/Source/RomanianPCG/BoardRunSubsystem.h` | Authoritative equip/clear/query API |
| `RomanianPCG/Source/RomanianPCG/BoardRunSubsystem.cpp` | Guarded state changes, legacy bridge, precise equipment/commit logs |
| `RomanianPCG/Source/RomanianPCG/BoardRunRules.cpp` | Derive flags from slots and snapshot identities; price arithmetic unchanged |
| `RomanianPCG/Source/RomanianPCG/BoardNavigationController.h` | Widget lifetime reference |
| `RomanianPCG/Source/RomanianPCG/BoardNavigationController.cpp` | Add/remove widget and prevent route clicks through it |
| `RomanianPCG/Source/RomanianPCG/BoardTravelEquipmentTests.cpp` | Legal two-slot matrix, pending items, free swaps, invalid writes, exact commitment |
| `RomanianPCG/Source/RomanianPCG/BoardFoodEconomyTests.cpp` | Test constant renamed to avoid the combined compilation collision |
| `RomanianPCG/Source/RomanianPCG/BoardRecoveryTests.cpp` | Test constant renamed for the same build collision |
| `RomanianPCG/Source/RomanianPCG/BoardRunTests.cpp` | Test constant renamed for the same build collision |
| `Tools/validate_travel_equipment.py` | Existing Batch A PIE validator adapted to legal two-slot loadouts |
| `Tools/validate_inventory.py` | Focused widget/state/quote and real Graveyard round-trip PIE test |
| `Docs/INVENTORY_DEBUG_MILESTONE.md` | This implementation and validation handoff |

The test constant renames change no test logic; adding a source file exposed existing duplicate anonymous-namespace `Flags` names in Unreal's combined compilation. The full initial source tree and original travel validator are backed up at `RomanianPCG/Saved/InventoryDebugBackup/2026-11-15/`, alongside initial HEAD and git status.

## Verification

- UE 5.8 Development Editor build: passed, including the enlarged final widget. Existing engine `APawn::GetMovementBase` deprecation/compiler-version warnings remain.
- `RomanianPCG.Run` native automation: **19 passed, 0 failed**. Travel matrix covers every terrain × weather × departure phase × seven legal travel-equipment masks × four Food thresholds, plus clamp/midnight and commitment tests.
- Batch A PIE: **504 quotes**, **30 committed moves**, **8 midnight crossings**, passed.
- Focused rendered PIE: **58 checks**, including all seven selectable/equippable items, both slots, free replacement/clear, duplicate move, pending labels and no travel effects, rain/marsh synergy, Rest, baseline restore, legacy bridge, committed-edit rejection, exact movement history, real board → Graveyard → board persistence, unchanged graph/forecast, and replay reset.

Machine-readable reports are in `RomanianPCG/Saved/BoardValidation/InventoryNative/index.json`, `travel-equipment.json`, and `inventory-debug.json`. Logs are under `RomanianPCG/Saved/BuildLogs/` (`inventory-native.log`, `inventory-travel-pie.log`, `inventory-review-final.log`). These tests use transient settings and save no assets. Test-only Food/deadline changes are explicitly described in the PIE report.

Real mouse-click evidence, screenshots, final viewport sizes and final dirty-asset check are recorded in the completion evidence beside these reports. No packaged build/cook, controller navigation, or complete art review is claimed. Andrei keeps PCG/technical-art ownership; Abi and Robert keep gameplay/programming ownership; Vlad keeps audio ownership.

Final layout checks passed in a **1280×720 standalone editor game preview** and a **1748×898 PIE viewport**. The game preview also verified real mouse selection, free replacement with Garlic, the pending-effect label, clearing slot 1, and closing the backpack. Food remained 60 and no movement occurred during those clicks. The rainy PIE mouse test recorded exact slots Boots/Staff, elapsed time 0, Food 60, and a marsh quote of authored 8 → adjusted 5 time / 15 Food (reduction 3), versus the empty baseline 8 time / 24 Food.

Screenshots are in `RomanianPCG/Saved/BoardValidation/InventoryScreenshots/`:

- `inventory-enlarged-editor.jpg` — enlarged panel, all seven items, Boots + Staff equipped.
- `inventory-open-720p.jpg` — all seven items and both equipped icons at 720p.
- `inventory-pending-720p.jpg` — Garlic replacing Boots, explicit pending feedback.
- `inventory-closed-720p.jpg` — closed backpack, exactly two adjacent slots, one cleared.

`inventory-mouse-clicks.json` records the rainy PIE state and quote. `inventory-completion.json` records the layout checks, mouse actions, restored temporary settings, stopped PIE and **zero dirty maps/content packages**. Test previews were closed; the normal editor remains open. The working tree remains uncommitted, and imported assets remain untracked as they were at the start.
