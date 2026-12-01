# Mărțișor arrival Food and cards

Implemented against `7f5028ccc3e83353f40134fe5d5f8446bfa7f421` (`improveb playability and debugging`), branch `playtest02/hotfix`, 16 November 2026. The actual checkout was clean before this work. The request's `dev/lore&travelSystem` branch name was stale; no branch switch, commit or push was performed.

Backup: `C:/Users/Andrei/.codex/.chatgpt-projects/g-p-6a8a5ca429a08191af236cdb5de7a85a/artifacts/martisor-food-backup-7f5028c/` (Source, Tools, Docs and initial status).

## Behavior

One shared arrival Food quote is used by the destination card, committed movement and existing route simulations. It reads the existing node `FoodGain`, primary FarmFields terrain or exact `Environment.Farm` tag, departure phase and real equipped slots.

| Original reward | Farm + Morning, missing Mărțișor | Farm + Morning, equipped |
|---|---|---|
| 0 | Lose up to 1 Food, floor zero | No Food change |
| Positive N | Reward blocked; no extra penalty | Gain N+1 Food |

Other places/phases retain the original reward. Travel Food affordability, equipment reductions, hunger and time calculations are untouched. Travel is debited first; the arrival adjustment follows; existing folklore resolves afterward. Mărțișor is not consumed. Selecting/carrying it has no effect. Either equipped slot works.

The original reward, bonus, actual penalty and signed Food adjustment are stored inside the existing movement transaction. Departure metadata/equipment are frozen at commit. Preview/cancel do not apply Food. The existing visited-node guard prevents repeat rewards/penalties, including Iele re-entry and map return. Replay starts fresh.

The detailed destination card shows movement spending separately from original reward and adjusted arrival Food. The next two layers of type-only floaters retain their existing transparency and positions. Normal cards hide unresolved folklore assignments; `BoardNavDebug` retains the explicit debug view. Previously resolved active folklore can still be identified. Existing visible reward data stays visible; no discovery system was added.

## Validation

See [machine-readable results](Evidence/MartisorFood/summary.json), native reports and filtered actual logs in [Evidence/MartisorFood](Evidence/MartisorFood).

- Narrow baseline: 29/29 native tests passed before edits.
- UE 5.8 Development Editor build succeeded. Existing engine `GetMovementBase` deprecation warning remains.
- Full `RomanianPCG.Run`: 31/31 passed, zero warnings/failures in the automation report.
- New native matrix: 864 combinations across Farm Travel/Villager/Encounter, all four phases, three weather types, original rewards 0/1/2/6, Food 0/5/100 and equipped/missing. Additional tagged Hills, non-Farm, integer cap, committed boundary, cancellation, duplicate callback, replay, card and journey assertions passed.
- New PIE: eight cases, 168 checks; real inventory selection/equipping in both slots, positive/zero reward, all three roles, natural Morning departure at elapsed 2 arriving Noon at elapsed 4, snapshot lock and two actual Farm Graveyard round trips.
- Existing PIE regressions: folklore (protection, overlap blessing, retreat/re-entry, Muma queue/consumption), 504 travel quotes across three weather types, camera/cards/floaters (44 checks), free/paid villagers (355 checks), inventory and Graveyard round trip (58 checks), and Muma delay through Graveyard (27 checks). Actual results/counts are in `summary.json`.
- `git diff --check` passed. Content/Config, imported textures, PCG graph/generation, travel quote formulas and Graveyard puzzle files have no changes.

Representative actual transaction reasons:

```text
Farm + Morning + Martisor: Base reward +2, bonus +1, gained 3 Food.
Farm + Morning, no Martisor: Base reward +2 blocked, gained 0 Food.
Farm + Morning, no Martisor: No reward, lost 1 Food.
Farm + Morning + Martisor: No reward; prevented -1 Food, Food change 0.
Farm + Morning, no Martisor: No reward, lost 0 Food (floor zero).
```

The movement record separately retains `FoodSpent=6`, `OriginalReward=2`, `Bonus=1`, `FoodDelta=3` for the equipped positive-reward example. These are arrival facts, not a change to the 6-Food movement debit.

## Screenshots

Actual rendered PIE captures from transient seed-7 fixtures; no image editing or assets saved. The card is fully visible. The editor's running-Python notice and existing viewport edge clipping of other HUD panels are present in these captures.

![Positive reward blocked](Evidence/MartisorFood/missing-card.jpg)

![Positive reward with equipped Mărțișor](Evidence/MartisorFood/equipped-card.jpg)

![No reward, missing Mărțișor penalty](Evidence/MartisorFood/zero-card.jpg)

## Manual PIE

1. Open `/Game/TopDown/Lvl_TopDown`, start PIE and inspect a Farm destination during Morning. Its card separates `Travel: ... Food` from arrival Food.
2. Open Backpack, select Mărțișor without equipping: the missing-item outcome remains. Equip slot 1 or 2: a positive original reward N previews N+1; a zero reward previews protection from -1. Clear the slot to compare. Travel spending stays the same.
3. Commit movement and try changing equipment: the committed result stays frozen. Check the journey report after arrival for original reward, modifier and actual Food outcome. A Morning departure still applies after crossing into Noon.
4. For guaranteed reproducible cases, run `Tools/validate_martisor.py` in a disposable editor. It temporarily uses Farm-only gameplay terrain, Clear weather, seed 7 and existing node overrides, then restores defaults and quits without saving assets. This is a test fixture, not a production generation change.
5. Run the automation group `RomanianPCG.Run` for the full native matrix. Existing `validate_folklore.py`, `validate_travel_equipment.py`, `validate_node_camera.py`, `validate_villager_tutorials.py`, `validate_inventory.py` and `validate_folklore_transition.py` cover the surrounding flows.

Example command (adjust local UE path if necessary):

```powershell
& 'C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe' 'D:/RomanianPCG/Repo/RomanianPCG/RomanianPCG.uproject' /Game/TopDown/Lvl_TopDown -unattended -nullrhi -nosound '-ExecutePythonScript=D:/RomanianPCG/Repo/Tools/validate_martisor.py'
```

## Limits and compatibility

- Existing generation/overrides author positive Food rewards only on Travel nodes. Villager/Encounter Farm nodes currently have original reward zero and now receive the requested penalty/protection. The shared rule handles positive rewards for all three roles; positive Villager/Encounter cases were tested natively using the existing node Food field. No new reward-authoring/generation system was introduced.
- The current game exposes `FoodGain` on immediate destination cards; there is no existing concealed-reward/reveal flag to honor. No hidden folklore presence is exposed by normal reward cards.
- The route certifier's algorithm and generated geometry/weather/reward streams are unchanged. Its existing shared arrival simulation now includes this requested mechanic. Different Food balances can legitimately change later hunger, route cost/certification and deadline results; freezing old numerical results would make the certificate inconsistent with gameplay. No independent route rewrite or recosting was added.
- GameInstance state persists through world transitions. Disk SaveGame/reload support was not present and was not added. Old in-session records with no new arrival detail retain their legacy reward feedback.
- Existing authored environment metadata can differ from visual dressing. Gameplay uses those authored tags; this milestone does not redress/rebuild the board.

## Exact changed files

All source paths below are under `RomanianPCG/Source/RomanianPCG/`:

| File | Change |
|---|---|
| `BoardArrivalFoodRules.cpp` (new) | Shared pure arrival Food calculation and literal reasons |
| `BoardRunRules.h` | Arrival Food quote declaration |
| `BoardRunRules.cpp` | Apply arrival adjustment after travel debit through existing once-only arrival |
| `BoardNavigationTypes.h` | Food outcome detail inside existing movement record |
| `BoardRunSubsystem.cpp` | Freeze/store arrival outcome and log final facts |
| `BoardNodeDebugPresentation.cpp` | Compact Food rows and normal-card folklore concealment |
| `BoardRunPresentation.h` | Explicit debug reveal argument |
| `BoardNavigationController.cpp` | Pass actual debug mode to card formatter |
| `BoardRunPresentation.cpp` | Recorded Food reasons in movement feedback/journey |
| `BoardInventoryWidget.cpp` | Replace pending Mărțișor effect text |
| `BoardMartisorTests.cpp` (new) | Matrix, committed state, history/card and replay coverage |
| `BoardFoodEconomyTests.cpp` | Isolate ordinary reward tests to Noon; preserve existing economy assertions |
| `BoardNodeCardTests.cpp` | Updated compact Farm Food expectations |
| `BoardRunTests.cpp` | Correct Morning Farm blocked reward expectation |

Other changed files:

- `Tools/validate_martisor.py` (new): transient eight-case real inventory/arrival/Graveyard PIE fixture.
- `Tools/validate_folklore.py`: independent arrival Food expectation before existing lore effects.
- `Tools/validate_travel_equipment.py`: independent Morning Farm adjustment after unchanged travel quote assertions.
- `Tools/validate_node_camera.py`: normal cards conceal unresolved lore; existing camera/floater checks retained.
- `Tools/validate_villager_tutorials.py`: account for Farm arrival Food; use game replay instead of editing placed editor actor seed.
- `Tools/validate_inventory.py`: real Mărțișor description expectation and clean editor shutdown after disposable validation.
- `Docs/MARTISOR_FOOD.md` (this report), plus the enumerated reports, logs and three screenshots under `Docs/Evidence/MartisorFood/`.

Commit is pending user approval. No commit or push was performed.
