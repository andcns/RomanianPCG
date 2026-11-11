# Romanian Countryside PCG — deterministic game-loop handoff

Prepared 11 November 2026 from the current local source, Unreal Blueprint graph inspection, effective project settings and recorded validation. **This is a handoff document, not a new gameplay implementation.** Existing functionality and proposed work are labelled separately.

## 1. Project and production decision

Romanian Countryside PCG is a non-combat, run-based procedural puzzle adventure in Unreal Engine 5.8, structurally inspired by Hand of Fate. Players choose branching routes on a generated 3D countryside board, receive information and modifiers, manage preparation/resources/time, and enter playable third-person biomes. Knowledge, items, conditions and decisions solve encounters. There is no combat.

The intended loop is:

**Generate run → choose route → gather information → manage resources → enter biome → apply folklore knowledge → resolve challenge → receive consequence → continue the same run.**

Procedural generation should recombine authored, valid possibilities. It should not randomly produce requirements that the player had no reasonable opportunity to understand or satisfy. Low-poly Romanian rural silhouettes, economical geometry and low-resolution textures support the visual direction. Do not invent folklore rules during technical integration.

The deadline is **1 December 2026**. Prioritise one complete playable run and the Graveyard slice. Additional biomes, elaborate progression and a broad generic framework are post-jam work.

**Graveyard generation is now accepted and frozen for major changes.** The remaining environment work is bringing in Andrei's authored church, bell tower and selected scatter assets, adding street lights and environmental VFX, and implementing the actual gameplay loop. Do not reopen layout, terrain, scatter density, scale or pacing without a reproducible blocker or an explicit new request. The board presentation is also an accepted milestone.

Ownership: Andrei-Constantin owns art direction, environment/PCG, authoring Blueprints and technical art; Abi owns core gameplay/run state/interactions/resources/progression; Robert owns supporting gameplay/procedural integration and tools, coordinated with Abi; Vlad owns sound and audio. Coordinate gameplay file ownership before editing it. Do not commit or push without an explicit request.

## 2. Exact checkout and runtime context

- Repository: `D:\RomanianPCG\Repo`.
- Project: `D:\RomanianPCG\Repo\RomanianPCG\RomanianPCG.uproject`.
- Active branch at inspection: **`hotfix/graveyardFootprint`**.
- HEAD: **`fac25efeed6f6d8996a8517e26b6292f4bc58f75`**. The accepted Graveyard work is currently local, uncommitted changes on top of it; this commit alone does not contain the complete current result.
- Project association: UE **5.8**; running editor inspected: **5.8.4**.
- Board map: `/Game/TopDown/Lvl_TopDown`.
- Graveyard map: `/Game/RomanianPCG/Maps/LVL_Biome_Graveyard`.
- Both maps are listed in `DefaultGame.ini` under MapsToCook; a current packaged-build loop is still unverified.
- Current Graveyard preview was retained at seed **74567**, TerraceRise **230**, reservations and both scatter layers enabled. The generator and generated mesh assets were saved. The user's already-unsaved map remains unsaved.

Recheck branch, working tree and effective settings before implementation. Do not switch branches, pull binary assets or overwrite the dirty map while Unreal is open. The ChatGPT project's mirrored `sources/` files are reference material only.

PCG and PCG Extended Toolkit are enabled, but the working board and Graveyard runtime generation described here use saved Blueprint logic and instanced meshes. Python supplies editor authoring/baking/validation; the game does not run these Python authoring scripts to generate a board or encounter.

## 3. Board topology: what exists

`/Game/RomanianPCG/Board/BPs/BP_BoardGenerator` owns geometry records and road connectivity.

1. Generate an axial hex grid; the intended size is **8 × 8**, with both dimensions at least six. `TileID = R * GridWidth + Q`; existing `HexColumn`/`HexRow` fields mean axial Q/R.
2. Initialise its random stream from `GenerationSeed`.
3. Choose seeded Start and Finish rows on opposite axial edges: Start Q=0, Finish Q=GridWidth−1. Never hardcode endpoint tile IDs.
4. Build a bending, ordered Start–Finish backbone (`MainRouteTileIDs`). A seeded bend/shortcut arrangement guarantees a fork and rejoin, then additional detours grow through unused hexes between existing route vertices. Later detours may attach to earlier branches. It targets **two or three independent loops**, with at most **64** additional detour attempts.
5. Record explicit undirected edges, reciprocal road-mouth masks and the appropriate road mesh/60° orientation. Spatial proximity does not create an edge.
6. Validate connectedness, bounds, neighbour relationships, reciprocal masks, endpoint count, Finish reachability and independent-loop count; render and finish the handoff sets before reporting readiness.

Runtime topology is **version 3**. The Blueprint default object's ungenerated `TopologyVersion=0` is not the generated topology version; `GenerateSeededRoads` explicitly sets 3. Matching seed, dimensions, relevant controls and generator revision reproduces the topology. An algorithm/content update is not guaranteed to preserve old seeds.

The board clears previous generated instances before rebuilding and does not require actor Tick for topology. Roads are visual NoCollision overlays; underlying tiles provide the board surface. `GeneratedBranchCount` is a compatibility field meaning `GeneratedLoopCount + 1`, not the number of possible player journeys.

Public contract:

| API/data | Meaning |
|---|---|
| `GetBoardData` | IsReady, Tiles, Edges, StartID, FinishID, Seed, Version. Unready boards expose empty data and −1 endpoints. |
| `GetTileData(TileID)` | Found flag and tile record; check Found. |
| `GetConnectedTileIDs(TileID)` | Actual undirected adjacency, not forward gameplay policy. |
| `GetScatterTileIDs` | Road, non-road and junction sets plus readiness. |
| `GetAxialCoordinates` | Q/R helper; validate unknown IDs first. |
| `MainRouteTileIDs` | Ordered backbone, one valid route through the entire road graph. |
| `BoardReady`, `OnBoardGenerated` | Topology handoff readiness and completed-generation notification. |

Consumers bind `OnBoardGenerated` first, then immediately query `GetBoardData`; this handles consumers starting before or after the board. Refresh after each notification. Do not call regeneration recursively from the listener. Treat geometry arrays as read-only. WorldPosition is already world-space. Store gameplay state separately.

`BoardGenerationToken` is assigned with **NewGuid** during handoff and changes on regeneration. It helps consumers recognise a rebuild; it is **not** a deterministic RunID, encounter identity or save key. Counts, actor references and mesh instance indices are also not stable gameplay IDs.

## 4. Board environment: what exists and what it means

Environment consumers are separate from topology:

| Asset | Responsibility |
|---|---|
| `BP_BoardEnvironmentGenerator` | Terrain mix, paths, river/bridge, tree clusters and structures. |
| `BP_BoardNaturalScatter` | Grass, plants, flowers, mushrooms, crops, rocks, logs, verges, riverbank vegetation and sparse water props. |
| `BP_BoardFences` | Scattered path/river fences and cluster/post treatment. |

They use independent seeded streams/offsets rather than consuming the topology stream. Current graphs include separate seed inputs for terrain/tree/building work, river, paths, natural layers and fences. Repeated generation clears/replaces their instances. Changing a visual density should not change route topology or encounter results.

The accepted board presentation includes a roughly 55% dirt/40% grass/5% stone land mix, coherent patches, stone/dirt modular paths, rivers/bridges, a 52-mesh/11-family tree palette, houses/mansions/tents, vegetation and fence clusters. Full-footprint exclusions protect roads, river crossings, reserved terrain and boundaries. Non-road tile centres are candidates, not automatic placement clearance. Decorative objects do not acquire gameplay meaning merely by existing.

**Readiness has two levels:** the topology handoff is synchronous, but some natural dressing is staged with timers, including extra logs, banks/water and fence requests. `OnBoardGenerated` does not mean every decoration has finished. Gameplay should depend on validated graph/encounter readiness. Add an explicit environment-complete signal only if gameplay actually needs it; do not use an arbitrary delay as the correctness contract.

## 5. Gameplay navigation is a second graph

The native module now contains `BoardNavigationGraph`, `BoardNavigationController`, `BoardNavigationSettings`, `BoardNavigationTypes`, `BoardBiomeTravel` and `BoardRumorWidget`. **Lvl_TopDown's World Settings override selects `/Script/RomanianPCG.BoardNavigationGameMode` directly.** The project's global default still names `BP_TopDownGameMode`, which inherits ordinary GameModeBase; that Blueprint is not what activates the native navigation controller. Preserve/check the map override when creating another board map.

`FBoardRoadSnapshot` reads the Blueprint contract and backbone. `FBoardNavigationGraph::Build` then:

- Sorts adjacency for stable processing, begins from the backbone and inserts the generated detours into an ordered network.
- Directs connections forward through that ordering, so fork options lead toward Finish without gameplay cycles or backtracking.
- Makes Start, Finish and junctions mandatory stops; splits intervening road chains by distance into additional gameplay stops.
- Samples the allowed spacing band to approach the target route length while respecting geometry and distinct clickable branch destinations.
- Builds curved road-following movement polylines and reports shortest/longest/mean route move counts.

Thus a **TileID is not a gameplay NodeID**. Mandatory stops carry `AnchorTileID`; intermediate stops use −1 and may lie between tile centres. Node IDs depend on topology, dimensions, geometry and navigation settings. Use `GetAvailableDestinations`/`SelectDestination` for player choices, not the board's undirected neighbour list. Do not infer travel from numeric ID order or screen direction.

Movement follows the accepted link at a configured speed; the controller drives board pawn transforms and a walk animation, then stops at the destination. Arrival consumes **one turn per gameplay hop**, irrespective of physical length. Frame time drives animation/movement interpolation; it should not become a gameplay random input.

Current effective settings, read from the live settings object:

| Setting | Current value |
|---|---:|
| RandomizeSeedOnNewRun | true |
| TargetMoves / typical range | 16 / 12–20 |
| Minimum/maximum node spacing | 190 / 1,050 cm |
| StartingDays / TurnsPerDay | **2 / 4** |
| Starting Bani / Food | 10 / 5 |
| TravelSpeed | 380 cm/s |
| Travel / Rumor / Encounter weights | **34 / 33 / 33** |
| EnableGraveyardEncounter | true |
| NodeTypeOverrides | empty |
| Custom RumorWidgetClass | unset; native placeholder used |

**Do not mistake native defaults or older documents for effective configuration.** Native defaults use five days and weights 70/20/10, but project config currently overrides these. Two days × four turns gives **eight moves**, shorter than the intended 12–20-route pacing. This can make normal routes expire before Finish; validate and deliberately rebalance the budget for the playable loop. No settings were changed for this handoff.

## 6. Node assignment, events, time and resources

`AssignNodeTypes` uses a separate `FRandomStream(BoardSeed)`, walks the navigation node array and independently rolls Travel, Rumor or Graveyard from relative weights. Start and Finish are excluded. Seed+NodeID overrides are applied afterwards. Disabling Graveyard removes its generated weight and prevents Graveyard overrides. All-zero weights leave Travel nodes.

This is reproducible for the same graph, ordering and settings, but there is currently **no content director guaranteeing clue-before-challenge order, minimum encounters, obtainable required items or a solvable folklore combination**. Independent weighted type rolls do not provide those guarantees. Adding nodes can shift subsequent sequential draws.

The controller exposes:

- Readiness/current seed/current node, available destinations, outgoing IDs, navigation nodes, turn state and resources.
- `OnNavigationReady`, `OnNodeSelected`, `OnPawnArrived`, `OnTurnConsumed`, `OnRunTimeExpired`, `OnFinishReached`, `OnBoardResourcesChanged`.
- `AdjustBoardResources(BaniDelta, FoodDelta)`, clamped to 0…MAX_int32. No automatic Food cost or general inventory system is implemented in this native slice.

Current arrival ordering is important: commit destination → increment MovesCompleted → calculate turn state → broadcast PawnArrived → broadcast TurnConsumed → handle Finish, otherwise expiration, otherwise automatic Graveyard entry or Rumor popup. Finish on the final available move succeeds. An expired non-Finish arrival restarts instead of opening its encounter. Navigation selection is blocked while travelling, displaying Rumor, notifying listeners, travelling between maps or restarting.

Time is currently derived from MovesCompleted and settings. Arriving spends a turn. Closing Rumor and spending real time in Graveyard do not spend more board turns. At expiration, the controller broadcasts the event and reloads the board after 1.5 seconds with a fresh budget. New-run seed randomisation is enabled by default; it avoids immediately reusing the previous seed. With randomisation disabled, use the placed GenerationSeed for debugging.

Finish currently broadcasts completion and has no outgoing links; a complete end-of-run rewards/progression/menu flow still needs implementation. Rumor currently presents a fixed debug sentence and Continue. A Widget Blueprint derived from `BoardRumorWidget` can replace it and receives the Rumor Node. This is not a finished dialogue, knowledge journal or consequence system.

## 7. Entering Graveyard: actual implementation

`UBoardBiomeTravel` is a **GameInstanceSubsystem**, surviving map changes within the running game process. On arrival at a Graveyard node, the controller passes this return snapshot:

`BoardSeed, NodeID, MovesCompleted, PawnRotation, Resources(Bani, Food)`.

The subsystem refuses another entry while an encounter state is active. On first use it calls `BiomeSeeds.GenerateNewSeed()`; each entry takes a fresh non-negative integer from that stream. It stores the return snapshot and opens the fixed Graveyard map with native `AGraveyardTravelGameMode` selected through level options.

**Determinism gap:** that stream is not derived from BoardSeed, NodeID or a recorded RunSeed, and its state is not saved. The same board and route in a new session need not generate the same Graveyard. The stream also persists across board restarts within one GameInstance; it is not explicitly reset per run. The generated environment is reproducible once its actual encounter seed is supplied, but the current board→encounter seed selection is not a complete replay contract.

The travel GameMode defers encounter pawn spawning until it prepares the map on the next tick. It finds the generator by the `Seed`/`RegenerateTerrain` interface, applies the encounter seed and regenerates. It reads `PreviewPlayerStart`, finds a unique `Biome.Landmark.Exit`, probes for walkable ground with the character capsule, then spawns the third-person preview character with the entrance yaw and game input. Missing generator/start/exit/player/floor causes a logged error and return to the board rather than leaving the player stranded.

The next-tick callback handles the present lifecycle; it is not a generic asynchronous generation-ready protocol. If future generation becomes asynchronous, replace assumptions with an explicit readiness/result contract.

Opening the Graveyard map directly uses its preview mode and authored seed rather than creating a board encounter context.

## 8. Graveyard generation: accepted implementation

`BP_GraveyardBiomeGenerator` chooses from **eight authored layout families** using a stream seeded with `Seed`. The existing regeneration graph also draws a rim-inset value. Forest, courtyard dressing and grass select among **three authored variations per layout** from freshly seeded streams; compatible selections preserve their shared exclusion footprints. This is a controlled family/bake system, not an arbitrary new landscape generated from scratch for every integer seed. Multiple seeds can select the same layout/dressing combination.

Editor authoring lives in `Tools/GraveyardFootprint`. It derives paths, terrain meshes, simple collision and placement buffers, then saves those into Unreal assets. Runtime Blueprint regeneration clears/rebuilds destination components and applies those baked buffers using the chosen layout, yaw and TerraceRise. Packed uniform scatter stores local X, Y, base Z, yaw, scale and terrace weight; runtime Z is base Z + rise × weight. Non-uniform objects use full transforms. Seed alone is insufficient if content, rise, controls or bake revision change.

Reusable shared components are `BP_BiomeRoutes`, `BP_BiomeLargeScatter`, `BP_BiomeGrassScatter`, `BP_BiomeTrailBoundary` and `BP_BiomeLandmarks`. The host owns its terrain/layout/palette; shared components apply batches or query role anchors. Keep temporary visual reconstruction separate from persistent puzzle state.

Accepted environment constraints:

- Original overall envelopes retained; approximately **40% front forest / 60% rear cemetery** (cemetery fractions roughly 58–62%). Eight layouts retain their shape/spur/circuit identity.
- Spawn and crypt/hint are in the forest. Crypt centre is at least **60 m from spawn** and at least **45 m off the central approach axis** in local coordinates; the actual hint is around 59–68 m direct from spawn across layouts.
- Church and bell are in the cemetery. The bell centre is **5 m inside both rear and side fences**, encouraging traversal to a far corner. Exit remains at the rear fence centre. Hint→bell and bell→exit journeys remain substantial; these placements do not enforce visit order.
- Church clearance is **28 × 20 m**; bell reservation **5.2 × 5.2 m**. Existing landmark models remain placeholders.
- Dense grave groups, flowers and fence bushes; courtyard dressing is now **1.5×** its previous scale, with corresponding spacing/masks. Soil beds are 330 cm deep. Current bake contains approximately **289–430 grave markers** and **661–742 flower instances** per layout/choice. Markers face into their beds.
- Courtyard grass is enlarged; forest grass size is retained. Both grass groups have their former 54 m cutoff removed and visibility verified to 300 m. Occlusion/frustum culling still applies; rendering cost has not been benchmarked.
- Simple collision supports ground, fences, landmark proxies, accessible headstones/markers/signs. Decorative foliage/flowers/soil/scatter have no collision or overlap generation. Boundary scatter is non-interactive. Gameplay exit triggers own their overlaps separately.

Landmark identity comes from unique tags: `Biome.Landmark.Entrance`, `.Exit`, `.Hint`, `.Secret`, `.Church`, `.Bell`, `.Lore`. `FindLandmark` returns no result for missing/duplicate roles. Runtime gameplay should query anchors after generation, not depend on mesh/component instance indices. When replacing art, preserve role anchors, valid approach/interaction space, grounding and appropriate simple collision.

**Puzzle status:** the intended crypt/clue→bell→exit experience is design intent. A functioning bell-sequence/folklore puzzle implementation was not located in this checkout. The inspected preview pawn supplies walking/look/sprint input, not that interaction loop. Preserve the intended concept and confirm its exact rules in the game-loop design chat; do not assume the old request to “preserve the bell puzzle” proves its logic is present here.

## 9. Exiting and restoring the board

The travel GameMode creates an OverlapOnlyPawn trigger at the Exit role, tagged `Graveyard.EncounterExit`. Its half-extents are 170 × 170 × 45 cm, with vertical placement accounting for capsule half-height. Overlapping with the controlled pawn calls return if `CanExitGraveyard()` allows it.

**Currently `CanExitGraveyard()` always returns true.** It is a Blueprint-pure query, not an existing BlueprintNativeEvent override. There is no puzzle-completion gate. Return has no success/failure/outcome payload and no reward/cost transaction.

Return sets the subsystem's returning flag and opens the board map. Before BeginPlay, the board navigation GameMode reapplies the captured board seed. The controller rebuilds road/navigation/type data; if it sees the wrong seed, it requests regeneration with the stored one. It restores the captured node, completed moves, resources and pawn facing, places the pawn at that node, then clears the pending return snapshot. Readiness is broadcast with the restored node. It does not replay PawnArrived just to restore the board, so the same encounter is not automatically entered again on return.

This assumes the same dimensions, settings, generator/content revision and node construction. The snapshot has no topology version/settings fingerprint and does not store the full graph. If the saved node is invalid after regeneration, code logs an error and falls back toward the default start state rather than performing a migration. Stronger identity/compatibility validation belongs in persistence work.

## 10. Saving: precisely what is present

There are three distinct meanings of “save” in the project:

| Kind | Current behaviour |
|---|---|
| Unreal asset/map saving | Stores authoring, defaults, meshes and preview properties on disk; not player progress. |
| In-session map travel preservation | GameInstanceSubsystem retains the small return snapshot while OpenLevel replaces the World. Implemented. |
| Player Save/Continue across closing/restarting the game | No implementation was found in the native source or inspected core Blueprint graphs; asset registry inspection found no Blueprint SaveGame/GameInstance subclass assets. Not demonstrated or validated. |

The travel snapshot is a native optional struct, not a SaveGame object. Closing the application loses it. It does not contain visited/resolved encounters, encounter seed assignments, inventory, clue knowledge, weather/day-phase state, puzzle progress, reward claims or a run history. Lighting functions named SaveCurrentAsDay/Night save visual presets into authoring variables; they are not game-run saves.

Do not advertise the existing round-trip prototype as disk persistence. A real SaveGame schema, load path and compatibility policy are still required if Continue is part of the jam scope.

## 11. Weather, lighting, items and puzzle conditions

`BP_LightingController` and `BP_Weahter_RainFX` provide visual infrastructure: day/night presets, board time-phase presets, fog/sky/light/post-process changes, board backdrop parameters and rain activation. Available functions include `ApplyEnvironmentVisuals(bIsNight, Weather)`, `ApplyBoardLighting(TimePhase)`, `ApplyBoardWeather(Weather)` and `UpdateBoardBackdrop(TimePhase, Weather)`. Rain follows the local character.

These are presentation tools. The inspected native travel snapshot carries no weather/time context, and the native controller contains no weather transition or preset integration. The lighting Blueprint's inspected BeginPlay flow uses preview values; no board-turn delegate binding was found there. A deterministic weather schedule and its transfer to/from the biome are not established by having those visual actors.

Gameplay needs one authoritative conditions record. Board/biome visuals should read it; puzzle rules should evaluate that same record. Avoid rolling gameplay weather independently in a level Blueprint or using VFX randomness as puzzle truth. Decide deliberately whether weather is fixed per run, day, node or encounter, and when it may change. Likewise decide whether biome time is frozen or consumes an explicit board-time cost; the current prototype freezes the budget during the visit.

Only Bani/Food are present in the inspected native resource record. A general item inventory, offerings, equipment flags, reliable/unreliable knowledge, dialogue choices and conditional folklore outcomes still require an agreed minimal implementation.

## 12. Proposed deterministic loop contract — not implemented yet

Keep the existing environment systems. Introduce a small authoritative run-state owner in gameplay that survives map travel, with a SaveGame representation if persistence is required. Do not put this state into tile geometry or decorative actors.

Recommended minimum records:

| Record | Contents |
|---|---|
| Run identity/config | Save schema version, RunID, master RunSeed, topology/navigation/content versions, generation settings or fingerprint. |
| Board progress | Current gameplay NodeID, MovesCompleted, resources, inventory, knowledge/choices, resolved-node states, success/failure/run status. |
| Encounter assignment | Stable EncounterID, source board node, definition ID/version, explicit biome seed, relevant condition/puzzle seed or authored selection, lifecycle state. |
| Active encounter | Entry/return context, conditions snapshot, puzzle progress if mid-encounter saving is supported, whether its result has been applied. |
| Result | EncounterID, Success/Failure/Abandoned/Error as agreed, costs/rewards/time changes and resolved-state changes. |

Use fixed, versioned seed derivation with separate domains for topology, node content, biome layout, puzzle, weather, rewards and cosmetics. Conceptually: `derive(RunSeed, domain, stable node/encounter identity, version)`. Define the actual integer algorithm and serialisation; avoid process-dependent hashes. For the small jam board, preassigning and storing each encounter's seed/definition is straightforward and avoids sequential-draw shifts when players take different routes. If mutable streams are used, save their state or completed draws.

Separate **world reconstruction** from **gameplay mutation**. Loading/rebuilding a level may reconstruct meshes and reapply saved state; it must not spend a turn, reroll a puzzle, grant a reward or resolve an encounter. Keep explicit lifecycle states such as Assigned→Entered→Resolved→ResultApplied, with a guard against applying the same EncounterID twice. These names are a proposal, not existing enums.

Define a completion transaction: evaluate the agreed puzzle → create one explicit result → apply resource/time/progress changes once in the authoritative run → restore the board at the correct node → checkpoint according to the save policy. Generation failure should use an explicit error/cancel path, not accidentally award success.

For jam scope, the simplest persistence policy is **checkpoint at stable board stops and completed encounter returns**, rather than serialising a moving pawn and half-played biome. If saving inside Graveyard is required, also persist its assigned seed, conditions and puzzle progress. Record a checkpoint before entering and use an atomic/recoverable save strategy around result application. The new chat should choose this policy before coding.

Validate the authored run constraints: reachable Finish within budget, meaningful branch choices, required clue/item opportunities, valid condition combinations, critical interaction reachability, and legal fallback outcomes. Guaranteeing every random board is winnable is a design decision; if intended, implement a bounded validation/retry or authored assignment rule rather than assuming weighted rolls satisfy it.

## 13. Existing evidence and next acceptance tests

Recorded tests already cover version-3 topology repeatability/API checks, native forward navigation, and two board→Graveyard→board round trips (board seeds 7 and 1111) restoring graph/node/moves/Bani/Food. The round-trip harness deliberately uses its own five-day test configuration, not the current two-day balance. These tests show the travel mechanism, not a complete folklore encounter or disk save/load.

Graveyard evidence includes all eight layouts and 24 dressing combinations; the latest 12-seed static sweep passed **9,174 ground queries and 4,587 capsule sweeps**. Earlier movement tests walked all layouts; after the landmark pacing revision, two complete start→hint→bell→exit guided walks (seeds 6 and 124) passed with no falls/stalls. The latest scale revision repeated static clearances, not those complete walks. Eighteen generator graphs and 408 placeholder part scales/rotations are preserved. Grass visibility/persistence was checked through regeneration, renders to 300 m and Play mode. No packaged build/performance comparison is claimed.

For the actual deterministic loop, add acceptance checks for:

1. Same RunSeed/settings/version creates the same board, node assignments, biome seeds, conditions and puzzle inputs after closing and reopening the game.
2. Choosing a different route or adding decorative assets does not reroll an already assigned encounter.
3. Save/load at every supported checkpoint restores node, time, resources, knowledge, inventory and encounter lifecycle without replaying effects.
4. Success, failure, abandonment and generation errors return to the correct run/node, with consequences applied exactly once.
5. Final-turn Finish, timeout, new run and return-from-biome work with the chosen real budget.
6. Clue/item/condition requirements have valid acquisition paths or deliberate, readable failure outcomes.
7. Weather/time truth matches visuals and remains consistent through travel/load.
8. A packaged Windows build can complete a full board→hint/dialogue→Graveyard→result→board→Finish loop.

This handoff only performed read-only source/Blueprint/settings inspection. It did not rerun those gameplay tests, change generation settings or save Unreal assets.

## 14. Files to give the implementation chat

Primary native implementation, all under `RomanianPCG/Source/RomanianPCG`:

- `BoardNavigationGraph.h/.cpp`: road snapshot, forward graph, road curves, stop spacing and pacing.
- `BoardNavigationController.h/.cpp`: navigation lifecycle, events, node rolls, movement, turns/resources, timeout/Finish and automatic encounter entry.
- `BoardNavigationSettings.h` plus `RomanianPCG/Config/DefaultGame.ini`: native defaults versus project overrides.
- `BoardNavigationTypes.h`: navigation nodes, Bani/Food and travel-turn records.
- `BoardBiomeTravel.h/.cpp`: in-memory return snapshot, random encounter seeds, map travel, grounded spawn and ungated exit.
- `BoardRumorWidget.h/.cpp`: replaceable placeholder Rumor UI.

Relevant documentation: `Docs/BOARD_DATA_HANDOFF.md`, `BOARD_README.md`, `BOARD_NAVIGATION.md`, `BOARD_LOCKED_BIOME_HANDOFF.md`, `BIOME_SYSTEMS.md`, `GRAVEYARD_FOOTPRINT_REWORK.md`. Older milestones describe earlier states; source/effective settings and the latest revision sections take precedence.

Validation entry points: `Tools/validate_board.py`, `validate_board_navigation.py`, `validate_graveyard_transition.py`, and `Tools/GraveyardFootprint/validate.py` / `play_walk.py`. Read their prerequisites first; some start PIE, temporarily change settings or regenerate worlds. Do not run them over unsaved user work indiscriminately. Graveyard evidence is archived under `Tools/GraveyardFootprint/Evidence`, with separate landmark and visibility/scale revision folders.

The next task is to design and implement the smallest coherent run/encounter/save contract on top of these working generation and travel systems, while retaining the accepted board and Graveyard environment.
