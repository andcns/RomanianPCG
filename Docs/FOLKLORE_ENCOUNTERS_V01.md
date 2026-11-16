# Folklore Encounters v0.1 — review handoff

> Current correction: Iele belong **at** the crossroads, and Rest/Villager/Merchant roles never have folklore. See [IELE_CROSSROADS_FIX.md](IELE_CROSSROADS_FIX.md). This document and its evidence below describe the original v0.1 implementation; its predecessor/Rest eligibility statements are superseded.

Implemented on 16 November 2026 in `D:/RomanianPCG/Repo`, branch
`dev/lore&travelSystem`. Inspected starting HEAD:
`399ac20fe3753b109db9d2212743fb7824d07e04` (`visual debugging for items`).
The working tree was clean when inspected; the earlier report of uncommitted
inventory work was not assumed current. No commit, push, pull, reset, asset save,
Graveyard puzzle edit, or board-geometry edit was performed.

The pre-edit source/UI, Config, Tools, Docs and seven imported textures were copied
to the chat workspace under `artifacts/folklore-backup-399ac20`. Texture SHA-256
hashes were recorded before editing and checked again afterward.

## Behavior and decisions

Presence and activation are separate reflected data. Generation stores
`FolkloreAssignments` in `FBoardRunState` and `FolklorePresence` on navigation
nodes. The run seed and **Gameplay NodeID** feed a versioned, domain-separated
integer seed; feature assignment and each entity use isolated streams. Nothing
consumes geometry, terrain, weather, food or recovery RNG. Travel presence defaults
to **25% per eligible entity**. Eligible Encounter nodes guarantee eligible presence.
Start, Finish and Rumor nodes receive no folklore presence. Rest terrain does not
automatically disqualify a Travel node from topology-based Iele.

The independent generated burial-feature chance defaults to 25%, limited to
Forest/Marshland Travel nodes. Existing Encounter burial tags remain. Authored
`FGameplayTagContainer` location features can be supplied on the existing node
override rows; they are merged with final terrain metadata. This is metadata only.
`BeforeCrossroads` now supports Travel and Encounter nodes, following exactly one
direct Gameplay NodeID edge to a junction with two or three **distinct** forward
destinations. It does not skip intermediate stops or count decorative TileIDs.

On board return the run restores stored presence and frozen environmental metadata;
it does not execute the folklore assignment stream again. Equipment swaps,
previews, weather progression and map transitions do not reroll presence.

Resolution uses the frozen departure phase, weather, actual two equipped slots and
run-owned node metadata. A prepared arrival is provisional; the live run publishes
it once when the pawn arrives. Cancellation discards that provisional result.

| Active condition | Selected consequence/protection |
|---|---|
| Strigoi: seeded presence + BurialGround + departure Evening | Missing Garlic: -1 Food after travel debit/reward, floor zero. Garlic: protected. |
| Iele: seeded presence + directly BeforeCrossroads + departure Evening | Missing Pelin: relocate to committed origin, zero extra time/Food. Pelin: protected. |
| Muma: seeded presence + Forest tag + Heavy Fog + departure Afternoon/Evening | Missing Iron Cross: queue +2 folklore time. Iron Cross: prevents the new effect. |
| Both Strigoi and Iele active, both Garlic and Pelin equipped | +1 Food and +1 deadline day through the existing extension API; no clock rewind. |
| Both Strigoi and Iele active, either item missing | Resolve only Strigoi: Garlic-only protects; Pelin-only or neither loses up to 1 Food. |

Priority is **existing terminal run outcomes > overlap blessing > Strigoi > Iele >
Muma**. Protection resolves the selected rule; it does not fall through to another
penalty. This deterministic order prevents a compound penalty and preserves the
requested Strigoi/Iele priority. Muma suppression and nonstacking are explicit in
the literal debug reason.

Muma's existing pending effect never stacks. A normal non-Rest movement reserves
and applies it **after** equipment adjustment and hunger: fed `base + 2`, hungry
`2 * base + 2`. Required Food remains `3 * base`. A protected arrival does not erase
an old pending effect. A newly visited Muma location may queue a fresh effect after
the previous effect was spent getting there. Quotes report `FolkloreTimeCost`
without consuming it. Rest, invalid selections, cancellation, map transitions and
the zero-cost retreat cannot spend it.

Iele preserves the real movement's debit, clock, visited node and destination in
history, then records a separate forced relocation to the prior node. Controller,
run NodeID and pawn location agree. No synthetic arrival, quote or map transition
is performed for the retreat. The player can pay to traverse the rejected node
again; that traversal gives no repeated supplies, folklore or encounter entry.
The existing route assessor recognizes this legal re-entry without changing edges.
Each node's first eligible arrival is recorded even when its seeded entities are
inactive; revisits never reactivate that node's folklore.

Movement history now separates hunger, folklore time, folklore Food delta and final
resolved NodeID. Logs/report text distinguish presence from activation and explain
the exact condition/protection/priority. The inventory layout and free swap rules
are retained; only Garlic, Pelin and Iron Cross descriptions/feedback changed.
Martisor remains explicitly pending. The turn popup also shows signed folklore
Food adjustments and deadline extensions correctly.

## Validation evidence

Machine-readable evidence is in `Docs/Evidence/FolkloreV01/`. Full working logs and
the native automation export remain in `RomanianPCG/Saved/BoardValidation/`.

| Check | Result |
|---|---|
| Pre-change native `RomanianPCG.Run` baseline | 19 passed, 0 failed |
| Development Editor build with UE 5.8 | Passed |
| Final native `RomanianPCG.Run` suite | 23 passed, 0 failed; includes four new folklore tests |
| Folklore PIE matrix | 150 real movements across 13 fresh PIE runs; repeated-seed presence matched |
| Folklore coverage | 8 active Strigoi resolutions, 1 Garlic+Pelin blessing, 1 retreat, 3 Pelin protections, 10 Muma queues, 9 Cross protections, 9 delay consumptions, 1 paid re-entry |
| Departure boundary coverage in PIE | 43 Evening departures and 22 Noon departures; native checks include Evening crossing midnight |
| Existing travel-equipment PIE baseline | 504 quote checks, 30 movements, 102 metadata nodes, 8 midnight crossings |
| Existing inventory PIE | 58 checks passed, including real widget callbacks, both map transitions, swaps and replay reset |
| Rendered inventory check | Actual mouse clicks selected/equipped Garlic in slot 1 and Pelin in slot 2; wrapped descriptions/feedback remained readable; Food 60 and the starting clock stayed unchanged |
| Representative Graveyard PIE | Seeds 7 and 1111 passed entry/exit, graph, resources, clock, seed and generated-layout preservation |
| Pending Muma through Graveyard | See `folklore-transition.json`: natural Afternoon approach, real Muma arrival, positive pending effect retained across both transitions and spent on next ordinary move |
| Protected assets | All seven item textures unchanged by SHA-256; no Content or Config changes |

The native resolver matrix covers both node types, all four Garlic/Pelin loadouts,
zero-Food flooring, weather/phase eligibility, Cross protection, nonstacking and
overlap suppression. Commitment tests cover cancellation, equipment locking,
duplicate arrival, paid re-entry, replay reset, deadline extension and history.
Delay tests cover fed, zero-Food and positive-shortfall cases, repeated previews,
actual Rest retention and one-time consumption. Generation tests sample 300 seeds,
guarantee Encounter presence, check Travel variation and RNG independence, and
check two/three/four-choice and duplicate-link topology.

Test fixtures deliberately change transient tuning and sometimes grant additional
test days/Food. They are not default-balance playtests. No fixture saves assets or
Config. The transition fixture uses an authored Forest environmental feature on a
Marshland node to isolate tag-based rules; it reaches Afternoon through ordinary
travel, with no clock/state injection.

## Exact changed files

Paths are relative to the repository root.

| File | Purpose |
|---|---|
| `RomanianPCG/Source/RomanianPCG/BoardFolkloreRules.cpp` | New isolated presence generation and minimal priority resolver |
| `RomanianPCG/Source/RomanianPCG/BoardFolkloreTests.cpp` | New native generation, resolver, commitment and delay tests |
| `RomanianPCG/Source/RomanianPCG/BoardNavigationTypes.h` | Presence/result data, pending delay, history breakdown, event types; rules version 5 |
| `RomanianPCG/Source/RomanianPCG/BoardNavigationSettings.h` | Two chance controls and authored environmental tags on node overrides |
| `RomanianPCG/Source/RomanianPCG/BoardRunRules.h` | Narrow folklore API and optional paid re-entry / restore-generation control |
| `RomanianPCG/Source/RomanianPCG/BoardRunRules.cpp` | Travel topology metadata, generation storage, post-hunger quote field, one-time consumption and re-entry assessment |
| `RomanianPCG/Source/RomanianPCG/BoardRunSubsystem.h` | Restore cached folklore metadata API |
| `RomanianPCG/Source/RomanianPCG/BoardRunSubsystem.cpp` | Authoritative frozen arrival integration, history/logs, cached restoration; requires valid movement commitment |
| `RomanianPCG/Source/RomanianPCG/BoardNavigationController.cpp` | Pawn/controller retreat synchronization, no transition on Travel/retreat/re-entry, restore cached presence |
| `RomanianPCG/Source/RomanianPCG/BoardInventoryWidget.cpp` | Literal active folklore descriptions/feedback only |
| `RomanianPCG/Source/RomanianPCG/BoardRunPresentation.cpp` | Separate folklore report/feedback and hunger status |
| `RomanianPCG/Source/RomanianPCG/BoardTurnResolutionWidget.cpp` | Correct arithmetic for negative extra Food and positive deadline extensions |
| `RomanianPCG/Source/RomanianPCG/BoardRunTests.cpp` | Existing resource fixture now uses an actual adjacent committed move; fixture leeway avoids its pre-existing minimum-duration fallback |
| `RomanianPCG/Source/RomanianPCG/BoardTravelEquipmentTests.cpp` | Travel predecessor metadata assertion |
| `Tools/validate_folklore.py` | New generated-board/inventory/arrival/retreat PIE matrix |
| `Tools/validate_folklore_transition.py` | New positive pending-effect map-transition and next-move PIE check |
| `Tools/run_validation_headless.py` | Small exit wrapper for existing disposable PIE validators |
| `Tools/validate_inventory.py` | Active literal labels; known walkable seed-7 transition fixture |
| `Tools/validate_travel_equipment.py` | Travel metadata contract; zero presence chance for the unchanged economy baseline |
| `Docs/FOLKLORE_ENCOUNTERS_V01.md` | This handoff |
| `Docs/Evidence/FolkloreV01/*` | Actual test reports and preservation/build summaries; exact files listed below |

Evidence files: `baseline-summary.json`, `native-summary.json`, `folklore-pie.json`,
`folklore-transition.json`, `inventory-debug.json`, `travel-equipment.json`,
`graveyard-transition.json`, `texture-preservation.json`, `build-summary.txt`,
`visual-ui-check.txt`.

No Blueprint, map, PCG graph, texture, inventory header/layout, Graveyard puzzle,
terrain cost table, resource economy or equipment limit was replaced. No carrying
limit or swap cost was added. Andrei retains PCG/environment authoring ownership;
Abi/Robert retain gameplay-system review ownership; Vlad retains audio ownership.

## Manual PIE checks

Use a disposable playtest settings profile and restore the original tuning after
testing. The automated scripts above apply transient defaults and restore them;
run them in a **separate test editor**, because they stop PIE and quit that editor.
Do not run their automatic-exit versions in an editor with unsaved art work.

For the concrete manual routes below, set fixed seed, Travel-only weights
`Travel=100, Rumor=0, Encounter=0` in both progress bands, disable random new-run
seeds, clear node overrides, StartingFood=10000, MinimumJourneyDays=1,
HardMaximumDays=30, and Early/Late terrain weights `[10,20,10,0,20,40]`.
Set TravelFolkloreChancePercent=100. Set every weather-cluster day to the listed
weather. Set the placed board generator's GenerationSeed before Play. These are
**test fixtures**, not the shipped 25% default. Enable existing connection/node-ID
debug labels if needed. `Log LogBoardRun Verbose` enables generated presence logs.

1. **Garlic/Pelin overlap:** seed 7, Clear, burial chance 100. Follow
   `0 → 6 → 7 → 8 → 1 → 18 → 2` with no travel equipment. Garlic protects the
   Evening arrival at node 1. At node 18 the elapsed clock is 23 (Evening).
   Equip Garlic and Pelin in the two actual slots, then select node 2. Travel
   costs 6 time / 18 Food. The result is +1 Food relative to the paid arrival and
   +12 deadline units; elapsed time becomes 29. No retreat. Repeat from a fresh
   run with Garlic only, Pelin only and neither: only the Strigoi rule resolves.
2. **Iele:** same seed/profile, burial chance 0 and Clear. Follow the same route.
   With no Pelin at `18 → 2`, pay the ordinary 6 time / 18 Food once and return
   to node 18 at no additional cost. Node 2 remains reachable. Pay to re-enter:
   no second folklore result, supplies or map entry. Repeat with Pelin: no retreat.
3. **Muma:** seed 11, Heavy Fog, burial chance 0. Follow
   `0 → 1 → 9 → 10 → 2`. Use Pelin for `9 → 10` to protect from Iele, then clear
   it. Node 2 queues +2 after its foggy Evening arrival. Previewing routes leaves
   it pending. Equip Iron Cross before `2 → 11`: that move costs `12 + 2 = 14`
   time / 36 Food, consumes the old delay and prevents a new Muma delay. Cross
   does not cancel an effect already pending. Repeat with Cross equipped before
   the original Muma arrival to prevent it entirely. Native tests cover hungry
   `2 * base + 2`, actual Rest, preview/cancel and nonstacking cases.
4. **Encounter/map persistence:** run the dedicated transition validator. Its
   ordinary Marshland approach reaches Afternoon, then an Encounter with authored
   Forest metadata triggers Muma. Check pending=2 inside Graveyard and after board
   return. Rest preview and invalid destination retain it; the next valid normal
   move records a separate +2 exactly once. No Graveyard puzzle change is needed.
5. **Normal play:** restore default chance 25 and original settings, then play the
   actual visual board with empty slots, travel equipment, and mixed folklore
   protection. Check food/clock feedback and route readability at normal speed.

Example repeatable command (PowerShell), from a separate test editor process:

```powershell
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' `
  'D:\RomanianPCG\Repo\RomanianPCG\RomanianPCG.uproject' /Game/TopDown/Lvl_TopDown `
  -unattended -nullrhi -nosound `
  '-ExecutePythonScript=D:\RomanianPCG\Repo\Tools\validate_folklore.py'
```

Use `validate_folklore_transition.py` for the pending-effect transition case.
For old regressions, use `run_validation_headless.py` with
`-BoardValidator=inventory`, `graveyard_transition`, or `travel_equipment`.

## Known limitations and scope

- Travel BurialGround metadata does not yet spawn matching graves/crosses or other
  authored visual clues. Forest and burial features may therefore be mechanically
  meaningful without adequate visuals. This is a known visual/metadata mismatch,
  not an automatic Graveyard transition. Authored PCG representation is a Should
  Have follow-up for Andrei; extra biomes/entities/progression are Post-Jam.
- Encounter is still the existing `Graveyard` enum value and playable map. Folklore
  runs before that existing flow. No new encounter map, entity actor or puzzle was
  added. Literal logs/debug descriptions supply v0.1 feedback and rumours.
- The existing budget certificate and terrain economics are preserved. The
  certificate does not predict future folklore consequences. The fixture's free
  horizon/resources must not be mistaken for a default-balance completion proof.
- Persistence follows the existing GameInstance run lifetime. No disk SaveGame
  system was added; a deliberate new run/replay resets outcomes and pending effects.
  Reproducing the same seed with the same frozen tuning reproduces presence.
- PIE automation used `-nullrhi`; a separate rendered preview confirmed the item
  descriptions and real mouse equipment controls. Niagara activation and rendered
  fog/rain transitions still require a dedicated visual weather pass.
- The original inventory transition fixture at board seed 11 encountered an
  entrance-floor validation failure (`Graveyard seed 1493663450`). It was changed
  to the independently passing seed 7 for this inventory regression. Seeds 7 and
  1111 representative round trips pass. The floor issue was isolated and the
  Graveyard generator/puzzle was left untouched.

**Commit pending approval. No commit or push performed.**
