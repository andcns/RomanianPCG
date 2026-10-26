# Board generation milestone

The current board uses **BP_BoardGenerator in Unreal Engine 5.8**. It generates an 8×8 stone hex board, seeded branching/rejoining roads and explicit data for gameplay and environment consumers. The topology is Blueprint logic; no runtime Python or PCG graph is required to generate the board.

See [BOARD_DATA_HANDOFF.md](BOARD_DATA_HANDOFF.md) for the public Blueprint functions, readiness event and integration instructions.

## Use and test

1. Open `RomanianPCG/Content/TopDown/Lvl_TopDown`.
2. Select the placed `BP_BoardGenerator`.
3. Change **Board → Generation → Generation Seed** to preview another layout. Try `4`, `7`, `1111` or `12345`.
4. **Regenerate Board** repeats the current seed. BeginPlay generates the same graph in Play/Simulate.

Grid Width and Grid Height must each be at least six. The intended jam size is **8×8**. Keep actor rotation and scale at their defaults. Hex Radius controls both tile spacing and the matching XY mesh scale; the current radius gives approximately six metres between neighbouring centres. Existing stone thickness and character scale are preserved.

## Generation and rendering

The generator creates axial hex records, builds a guaranteed Start–Finish trunk, then grows detours between vertices on the existing graph through unused hexes. Later detours can attach to earlier branches. It targets two or three independent loops, makes at most 64 attempts and guarantees at least one loop with an authored fallback.

Every edge joins true hex neighbours. Road-mouth masks select the matching Kenney mesh and 60-degree rotation. Nearby tiles connect only when an explicit edge joins them. The trunk and endpoint row are authored and fixed; detour shapes and junction locations vary with the seed.

Regeneration clears previous instances. Mesh components are cached once per rebuild and use instancing. The board has **no actor Tick work**. Road overlays use **NoCollision** and do not contribute to navigation; the underlying stone tiles provide the physical surface. This avoids duplicating collision/navigation work on the visual overlays.

Runtime validation checks reachability, reciprocal road mouths, bounds, all road tiles in one connected component, two endpoints and the expected independent-loop count. Consumers become ready only after validation, rendering and handoff tile sets finish.

## Shared data

- `Tiles`: all records, with TileID, axial Q/R under the existing HexColumn/HexRow names, WorldPosition and path/endpoint flags.
- `Edges`: undirected connected pairs `Tile_A` / `Tile_B`.
- `GetBoardData`, `GetTileData`, `GetConnectedTileIDs`, `GetScatterTileIDs`, `GetAxialCoordinates`: public accessors.
- `BoardReady` and `OnBoardGenerated`: readiness and completed-generation notification.

Treat topology as read-only. Gameplay owns encounters, visited state, movement policy and resources separately. Scatter owns its instances and a separate random stream. Non-road tile centres are candidates; prop footprints still need road clearance.

`GeneratedLoopCount` counts independent loops. The compatibility field `GeneratedBranchCount` means loops + 1; it is not a count of every possible journey. Seed layouts from the old lane algorithm are intentionally different in topology version 2.

## Repeatable validation

With exactly one board in the map, run the repository's `Tools/validate_board.py` through Unreal's **Execute Python Script** command. It also works while Simulate is running.

The script checks 37 seeds and five repeat cases, tile IDs and axial coordinates, valid edges, Start–Finish connectivity, road masks, the public accessors, scatter sets, mesh placement/counts, disabled board Tick and road collision/navigation settings. It restores the original seed and writes `RomanianPCG/Saved/BoardValidation/latest.json`, which Git ignores. It does not save assets or rewrite Blueprint graphs.

The current milestone has also passed exact mesh/rotation checks, forced fallback tests at 6×6, 8×8 and 10×8, a fresh actor test, invalid-input/readiness tests and a Blueprint notification listener test. A packaged build has not been verified.

## Commit scope

Include the generator Blueprint, the TopDown map, the board's changed external actor asset under `Content/__ExternalActors__/TopDown/Lvl_TopDown`, both board documents and `Tools/validate_board.py`. The external actor contains the placed board's saved properties; it must travel with the map. Binary Unreal assets use Git LFS.

Do not include Saved, Intermediate, DerivedDataCache, crash reports or local authoring helpers. Do not switch branches or pull binary asset changes while Unreal is open.

Andrei owns topology, roads and environment presentation. Abi and Robert build gameplay consumers using the handoff contract. Encounters, economy, movement, scatter implementation and a packaged playable run remain outside this milestone.
