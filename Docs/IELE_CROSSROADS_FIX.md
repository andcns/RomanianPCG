# Iele at crossroads; safe node roles

16 November 2026. Inspected current repository HEAD:
`c048bcc38e51b2cd24942a0f18f5d6601a4fb4e7`, branch `playtest02/hotfix`.
The existing uncommitted node-card/camera and villager-tutorial work was preserved.
Pre-edit Source, Tools, Docs, working-tree patch and status are backed up in the
chat workspace at `artifacts/crossroads-iele-backup`. No commit or push.

## Current behavior

- Iele eligibility uses the **actual crossroads node** with two or three distinct
  direct forward Gameplay NodeID destinations. It never skips intermediate stops
  and never substitutes the node before a junction. Duplicate edges do not add
  choices; invalid destinations/self-links fail closed.
- New reflected `bAtCrossroads` describes geometry independently of the node's
  role. Thus a Villager crossroads correctly says **Crossroads: Yes** and
  **Eligible folklore: None**. Legacy `bBeforeCrossroads` remains predecessor
  metadata for authoring only; it no longer controls folklore.
- **Encounter:** all location-eligible folklore is guaranteed present.
- **Travel:** location-eligible folklore uses the configured per-entity chance
  (default 25%). Rest terrain is excluded.
- **Rest, Villager interaction, Merchant:** never have folklore. Generation,
  runtime resolution and card formatting share one explicit role allowlist.
  This codebase currently has Travel, Encounter/Graveyard and Villager/Rumor enum
  values; no Merchant system was added. Other roles are rejected by default.
- Presence still uses the same isolated per-run/per-node/per-entity RNG domains.
  Time, weather and equipment activation still use the committed departure snapshot.
  Iele still require Evening; guaranteed presence does not imply active effects.
- Existing per-node folklore history prevents a second resolution. After Iele send
  the player back, returning cannot activate them again, even during the same
  Evening. The card now explicitly shows **present / resolved (inactive)** and
  cannot show an ACTIVE row for a resolved node.
- The forced retreat adds zero time/Food; each actual journey still pays its own
  ordinary travel quote. Movement history retains the committed destination and
  resolved position. Existing graph links, route assessment and pending movement
  handling are preserved. No villager dialogue-order change was needed.
- Pelin's inventory description, shared villager lesson, generated-presence log and
  arrival reasons now say **at Crossroads** and explain once-only return behavior.
  The Places lesson teaches the node-role restrictions.
- RulesVersion is now 6. Start/Finish exclusions, Strigoi priority, Garlic/Pelin
  blessing, Muma's post-hunger delay, normal equipment costs and Graveyard puzzle
  behavior are unchanged.

## Validation

Fresh evidence is in `Docs/Evidence/IeleCrossroads/`.

- Narrow pre-edit baseline: all four existing native folklore tests passed.
- UE 5.8 Development Editor build passed. Existing UE Character.h deprecation
  warnings remain; no project compilation errors.
- All **26 native run tests passed**, including role/Rest exclusions with authored
  conflicting tags, independent resolver rejection of stale assignments,
  Encounter guarantee at 0% Travel chance, Travel 0%/100%, junction topology and
  same-Evening forced-retreat/re-entry for Travel and Encounter roles.
- PIE folklore: **13 runs / 148 movements**, covering deterministic replay,
  Strigoi, real two-slot blessing, Iele retreat/Pelin protection/re-entry,
  Muma/Iron Cross/pending consumption, departure phase boundaries and graph/history
  preservation.
- PIE villager flow: **132 checks** with 100% Travel chance, including actual
  Villager crossroads, no seeded folklore/no folklore arrival effects, all six
  tutorials and existing free/pay/leave costs.
- PIE travel baseline: **504 quotes / 30 movements / 102 node metadata checks**,
  across Clear/Rain/Heavy Fog, eight midnight crossings and positive Food shortfall.
- PIE Graveyard round trip: **23 checks**, including a genuine Muma result,
  pending delay and complete run/history/equipment/presence preservation through
  both map transitions, then exactly-once delay consumption.
- PIE camera/card regression: **28 checks** covering corrected card metadata,
  bounded pan/orbit/zoom/reset and unchanged run/graph/quote/pawn state.
- No Content, map, Blueprint, texture or Config changes. Nothing staged.

## Files changed in this correction

Paths below are relative to `D:/RomanianPCG/Repo` and exclude already-existing
uncommitted work that this correction preserved.

- `RomanianPCG/Source/RomanianPCG/BoardNavigationTypes.h`
- `RomanianPCG/Source/RomanianPCG/BoardRunRules.h`
- `RomanianPCG/Source/RomanianPCG/BoardRunRules.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardFolkloreRules.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardRunSubsystem.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardNodeDebugPresentation.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardInventoryWidget.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardVillagerTutorial.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardCrossroadsTests.cpp` (new)
- `RomanianPCG/Source/RomanianPCG/BoardFolkloreTests.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardTravelEquipmentTests.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardNodeCardTests.cpp`
- `Tools/validate_folklore.py`
- `Tools/validate_travel_equipment.py`
- `Tools/validate_node_camera.py`
- `Tools/validate_villager_tutorials.py`
- `Docs/IELE_CROSSROADS_FIX.md` (this handoff)
- `Docs/VILLAGER_TUTORIALS.md`
- `Docs/NODE_DEBUG_CAMERA.md`
- `Docs/FOLKLORE_ENCOUNTERS_V01.md` (superseding note; historical evidence retained)
- `Docs/Evidence/IeleCrossroads/*` (fresh evidence)

## Manual PIE check and limits

1. Start a **fresh run** on `Lvl_TopDown`. Existing runs are not rerolled or migrated.
2. Inspect a junction's card: Crossroads must match its two/three direct forward
   choices. A Villager or Rest junction must have no eligible folklore.
3. Find seeded Iele at a Travel/Encounter crossroads. Leave in Evening without
   Pelin. Confirm one charged journey, then return to the previous node with no
   additional retreat charge. The node before the junction is not eligible solely
   because it precedes it.
4. Read the return card: Iele are resolved/inactive. Travel there again during
   Evening and confirm no second retreat or folklore-history entry.
5. On a fresh run equip Pelin in either actual inventory slot before leaving;
   confirm protection. Other active lore can take priority according to existing
   Strigoi overlap rules; inspect the card's selected outcome.
6. Confirm villagers show practical tutorials, camera WASD/arrows pan, right-drag
   orbit, wheel zoom and Home reset. Stop PIE without saving assets.

The board still uses authored environmental metadata; visible terrain/dressing
may differ from those tags. This correction does not change dressing or generation
geometry. Native Encounter retreat/re-entry tests isolate Iele from Strigoi to
exercise that branch; the PIE round trip separately verifies the real Graveyard
flow. A future Merchant role must remain outside the explicit folklore allowlist.

Commit is pending user approval. No commit or push was performed.
