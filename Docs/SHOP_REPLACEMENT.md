# Shop replacement at full backpack capacity

Implemented on `feature/shop-replacement`, based on clean `playtest03/hotfix` at `5712b44`, 17 November 2026. Local changes only; no merge or push.

## Player behavior

After any completed Villager interaction, open **Trade**. The shop shows Bani, capacity including equipped items, and a replacement selector. At four owned items, choose the item to surrender, then click the shop item labeled **Replace [old] with [new] â€” [price] Bani**. At spare capacity, ordinary buying remains the default; optional replacement also works.

The player pays the incoming item's full existing authored price: Boots/Staff/Lantern 3 Bani, Garlic/Pelin/Iron Cross/Martisor 2. There is no resale refund or trade-in credit. Selecting or cancelling a replacement does not alter ownership or charge Bani. Surrender happens only when the complete purchase succeeds.

If the old item is equipped, the incoming item takes the same slot immediately. If it is unequipped, the existing slots remain unchanged and the new item stays in the backpack. The two-slot restriction and four-owned-item cap are preserved. A successful purchase clears the selection, so another exchange requires a fresh explicit choice. Closing the shop also clears it.

Duplicate targets, the same old/new item, invalid stock, unowned/stale surrender choices, insufficient Bani, closed/remote shops, pending advice/recovery and active map travel remain blocked. Rejection changes no money, ownership, equipment, clock or history. An item genuinely surrendered earlier may be bought again at normal price.

The selector labels equipped items. Offers show the old and new names, price and refusal reason. The panel is height-bounded and scrollable for smaller windows. No sell screen or new stock/economy framework was added.

![Full backpack, explicit replacement selector](Evidence/ShopReplacement/shop-full-choose-replacement.png)
![Completed replacement: balance updated, capacity still four](Evidence/ShopReplacement/shop-replacement-complete.png)

## Implementation and compatibility

The authoritative purchase resolver accepts optional `ItemToReplace=None`. Existing callers retain ordinary purchase behavior. A replacement reuses the owned-array position, transfers an occupied slot and deducts Bani only after all validation; ownership never exceeds capacity, even transiently. Controller/subsystem movement and transition guards remain in force.

One existing `ItemPurchased` event records each success. Its optional `ReplacedItem` field defaults to None for old/ordinary events, while replacement event IDs include the surrendered item. The journey report explains the exchange and payment. Normal purchase IDs, prices, seeded starting inventory and ordinary recovery hashing are unchanged; no rules-version bump or inventory migration is needed for the optional field.

Equipment effects are read from the updated slots by the existing authoritative travel/folklore resolvers. No duplicate item units, extra equipment slots, Food/time grants or replacement-only folklore rules are introduced. The shop-availability presentation reads a const state reference rather than copying histories per offer.

## Validation

- **44 native tests pass**, including the previous 41 and three focused shop cases. One test retains existing shared-biome comment GUID warnings.
- **840 legal exchanges** cover every three- and four-owned-item subset of the seven types, every owned surrender and every unowned incoming item. Both equipped slots and unequipped backpack choices are covered.
- Failure tests compare the entire run snapshot: duplicate/same/invalid targets, unowned/invalid old items, insufficient Bani, stale choices, wrong/closed shop, pending advice/recovery, expired run and over-capacity state. Exact balance, repeat click refusal and legitimate repurchase are checked.
- The authoritative Heavy Fog travel quote updates immediately when an equipped Staff is replaced by Lantern. History and journey text retain the old/new items and full price.
- **201 live PIE checks pass** across free, paid and declined advice and Clear/Rain/Heavy Fog. They exercise the real villager widget, full-capacity equipped and unequipped exchanges, no-charge failures, selection cancellation/reset, Bani accounting, four-item ownership, two slots, Graveyard entry/return persistence, F7 constraints and seeded New Run resets.
- Native Editor and Windows Shipping targets compile. Full, selected and completed widget states were rendered separately from the test suite; the committed images show the complete full/completed panels. The capture-only helper disables Slate caching for reliable offscreen repaint; no project rendering setting is changed.

Live tests use the existing explicit transient fixture (extra test Food/deadline and accelerated board presentation), restore it afterward and save no assets. No new cook/package or physical-input release playthrough is claimed. No board/Graveyard geometry, bell puzzle, generator, weather, advice or other gameplay rules were modified.

After committing the source, the normal combined-source Editor build and Shipping verification passed again. All **44 native tests** also passed again, with a separate four-seed board smoke sample.

## Reproduce and evidence

Compile with the installed UE 5.8 tools. Use `-NoUBTMakefiles` after adding test sources so the source list is regenerated. Run editor automation `RomanianPCG`; focused cases are `RomanianPCG.Run.Shop.ReplacementLoadouts`, `AtomicReplacementFailures` and `ReplacementEquipmentAndHistory`. Run `Tools/validate_p0_inventory.py` in a disposable editor on `/Game/TopDown/Lvl_TopDown` for the live matrix. Reports/logs stay under ignored `Saved/BoardValidation/`.

Detailed results and hashes are in [Validation.json](Evidence/ShopReplacement/Validation.json).

## Exact files changed

- `Docs/Evidence/ShopReplacement/Validation.json`
- `Docs/Evidence/ShopReplacement/shop-full-choose-replacement.png`
- `Docs/Evidence/ShopReplacement/shop-replacement-complete.png`
- `Docs/SHOP_REPLACEMENT.md`
- `RomanianPCG/Source/RomanianPCG/BoardInventoryRules.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardNavigationController.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardNavigationController.h`
- `RomanianPCG/Source/RomanianPCG/BoardNavigationTypes.h`
- `RomanianPCG/Source/RomanianPCG/BoardRumorWidget.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardRumorWidget.h`
- `RomanianPCG/Source/RomanianPCG/BoardRunPresentation.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardRunRules.h`
- `RomanianPCG/Source/RomanianPCG/BoardRunSubsystem.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardRunSubsystem.h`
- `RomanianPCG/Source/RomanianPCG/BoardShopReplacementTests.cpp`
- `Tools/validate_p0_inventory.py`
