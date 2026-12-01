# Graveyard footprint at 80% scale

Implemented on `feature/graveyard-scale`, based on `037953e`, 17 November 2026. Local work only; no merge or push.

All eight existing Graveyard layouts now use a **uniform 0.8 scale**. Dimensions, route lengths, prop dimensions and terrain height are 20% smaller. Ground area is 64% of the previous area. Uniform scaling preserves slopes, shapes, seed selection, relative spacing and the cemetery/forest proportions. The player and movement settings remain unchanged, so walking the same route takes approximately 20% less movement time; puzzle/interaction time is unaffected.

The class root default and the placed map generator are both 0.8; a fresh generator instance was checked at exactly 0.8, with no double scaling. No meshes, terrain bakes, scatter buffers, routes, grave/tree counts or seed streams were replaced. The original preview seed **74567** is retained. Every tested seed produces the same local geometry signature and component instance counts before and after scaling. Landmark world positions and collision extents scale by 0.8.

The cemetery share below is the existing authored cemetery polygon relative to the layout envelope, not canopy cover. It is unchanged. Main-route figures are plan distances along the existing centreline, excluding optional clue detours and interaction time; their vertical distances also scale uniformly.

| Layout | Main route before | After | Cemetery share, unchanged |
|---|---:|---:|---:|
| 0 | 192.0 m | 153.6 m | 58.92% |
| 1 | 140.8 m | 112.6 m | 58.16% |
| 2 | 140.8 m | 112.6 m | 61.45% |
| 3 | 230.4 m | 184.3 m | 60.76% |
| 4 | 147.2 m | 117.8 m | 61.91% |
| 5 | 140.8 m | 112.6 m | 60.36% |
| 6 | 147.2 m | 117.8 m | 60.80% |
| 7 | 217.6 m | 174.1 m | 59.84% |

## Spawn and exit integration

The native exit overlap volume inherits the generator scale, keeping it proportional to the smaller gate. Exit rules, completion checks and board consequences are unchanged.

The first real-walk test exposed a preview spawn issue: the entrance shrank vertically but the player capsule stayed full-size, leaving the old preview centre too low. The existing `PositionPreviewStart` MakeVector Z offset was changed from **-22 to +3 world cm**. The authored entrance is 125 local cm high: `125 × 0.8 + 3 = 103`, retaining the previous `125 - 22 = 103 cm` player-start centre. This edits one existing pin literal; **all 18 generator graphs retain their wiring**, and layout generation remains unchanged. The map preview was regenerated and saved. Native encounter spawning continues to use its existing floor probe.

The diagnostic sweep's 100 cm capsule clearance is now applied in world units, because the player capsule does not shrink with the biome.

## Verification

- Twelve deterministic seed cases, including minimum/maximum signed integer seeds, cover all eight layouts. Local mesh/instance signatures and counts match their full-size baseline; landmark positions and collision bounds match the 0.8 transform.
- **9,174 ground queries and 4,587 full-size capsule sweeps pass**, including every route, crypt clue approach, church/bell apron, boundary exclusion and deterministic rebuild.
- **49 real CharacterMovement walks pass across all eight layouts, with zero falling frames**. The harness teleports only to the beginning of each independent route, then walks its segments. Its runtime speed requests are test controls; no movement asset/default was edited, and recorded wall-clock test durations are not player completion-time estimates.
- **321 live progression checks pass** through completed one- and two-Graveyard journeys, map return, ownership/Bani persistence, replay and New Journey. Three actual entries confirm biome scale 0.8, exit scale 0.8 and player scale 1.0.
- **41 native tests pass** with a 16-seed board smoke sample. Editor Development and Windows Shipping compile successfully. Existing shared-biome comment GUID and newer-than-preferred compiler warnings remain.

No bell puzzle behavior, Villager work, board generation, travel formulas, inventory, weather, audio or other biome assets were modified. Uniform scale intentionally makes props smaller too. A newly cooked package and a physical-input submission playthrough were not performed.

## Exact files changed

- `RomanianPCG/Content/RomanianPCG/Biomes/Graveyard/BP_GraveyardBiomeGenerator.uasset`: root default 0.8 and existing preview-spawn Z literal.
- `RomanianPCG/Content/RomanianPCG/Maps/LVL_Biome_Graveyard.umap`: placed generator scale, regenerated saved preview and preview start; original seed retained.
- `RomanianPCG/Source/RomanianPCG/BoardBiomeTravel.cpp`: proportional exit trigger scale.
- `Tools/GraveyardFootprint/validate.py`: world-unit capsule clearance.
- `Tools/validate_graveyard_scale.py`: disposable geometry, real-walk and live-transition validation with progress/spawn checks; suppresses Python cache writes.
- `Tools/GraveyardFootprint/README.md`: current scale/check instructions.
- `Docs/GRAVEYARD_SCALE_80.md` and `Docs/Evidence/GraveyardScale/Validation.json`: behavior, measured route reduction, raw check summaries and evidence hashes.

Run `Tools/validate_graveyard_scale.py` in a disposable UE 5.8 editor with `-GraveyardScaleCheck=geometry` or `walk` on `LVL_Biome_Graveyard`, or `live` on `LVL_MainMenu`. No validator saves assets. Reports are in ignored `Saved/BoardValidation/GraveyardScale/`; the live mode also writes the existing `Saved/BoardValidation/arcade-playthrough.json`.

Detailed evidence: [Validation.json](Evidence/GraveyardScale/Validation.json).
