# Board data handoff

The road generator is ready to serve as the shared foundation. Freeze topology here while Abi and Robert build gameplay and Andrei builds environment scatter in separate consumers.

The saved `BP_BoardGenerator` now exposes five public Blueprint functions and an `OnBoardGenerated` event dispatcher. These additions preserve the existing seeded graph and visible roads. No gameplay or environment scatter has been added.

## Connect a consumer

Keep a reference to the **placed or spawned BP_BoardGenerator actor**.

On your consumer's BeginPlay:

1. Bind your refresh event to **OnBoardGenerated**.
2. Call **GetBoardData** immediately after binding.
3. If **IsReady** is true, initialise from the returned data. This handles consumers that start after the board.
4. On every **OnBoardGenerated**, call the getter again and refresh your own generated state.

Generation is synchronous. `BoardReady` becomes true only after topology validation, road rendering and handoff tile sets have completed. The dispatcher fires after that. A board with unsupported dimensions stays unready and exposes empty data through these accessors.

Do not call RegenerateBoard from an OnBoardGenerated listener. Let the run controller request generation; let listeners consume the result.

## Public functions

| Function | Outputs and purpose |
| --- | --- |
| **GetBoardData** | IsReady, BoardTiles, BoardEdges, StartID, FinishID, Seed, Version. Returns empty arrays and endpoint IDs `-1` when unready. |
| **GetTileData(TileID)** | Found and Tile. Supports both road and terrain tiles. Check Found before using the record. Invalid IDs return Found=false. |
| **GetConnectedTileIDs(TileID)** | Actual connected neighbours from explicit edge pairs, in either direction. Empty for invalid IDs, terrain or an unready board. |
| **GetScatterTileIDs** | IsReady, RoadTileIDs, NonRoadTileIDs, JunctionTileIDs. Road IDs include Start and Finish. Junctions have at least three connections. |
| **GetAxialCoordinates(TileID)** | Q and R for an existing valid TileID. This original arithmetic helper does not check validity; use GetTileData first for an unchecked input. |

Treat returned topology as read-only. Store encounter states, visited nodes, pawn position and scatter instances in your consumer. Do not modify the generator's Tiles, Edges or internal mask arrays.

Cache the board/scatter snapshots once per notification. Request connected neighbours when a route choice changes rather than polling the graph every frame. The small board does not need a per-frame update loop.

## Existing tile and edge contract

| Field | Meaning |
| --- | --- |
| TileID | `R * GridWidth + Q`. It matches the tile array index within one board. |
| HexColumn | **Axial Q**. Existing field name preserved. |
| HexRow | **Axial R**. Existing field name preserved. |
| WorldPosition | World-space tile anchor. Do not add the generator's location again. Use an appropriate surface offset or trace for placement. |
| isStart / isFinish | Endpoint flags, also identified by StartID / FinishID. |
| isPath | Tile belongs to the traversable road graph. |
| Edge.Tile_A / Edge.Tile_B | Explicit connected TileID pair. The graph is undirected. |
| Seed + Version | Current topology is version 3. Matching seed, dimensions and version reproduce matching connectivity. |
| MainRouteTileIDs | Ordered simple Start–Finish backbone for inspection after BoardReady. It is one route through the graph, not the complete movement policy. |

Tile IDs identify positions within one generated board. Regeneration replaces the run data; the same ID does not mean the same encounter or object in another run. The Tiles and Edges arrays are not ordered journeys; MainRouteTileIDs is deliberately ordered. Mesh instance IDs are rendering details.

Start remains on axial Q=0 and Finish on Q=GridWidth-1, with seeded rows on those edges. Always use the returned StartID/FinishID or flags; do not hardcode endpoint tile IDs. The main route now bends with the seed. Version 3 changes earlier seed layouts while preserving the getter signatures.

## Abi and Robert: gameplay entry point

For a pawn at CurrentTileID:

```text
GetConnectedTileIDs(CurrentTileID)
→ offer those connected TileIDs as movement choices
→ GetTileData(ChosenTileID)
→ use Tile.WorldPosition as the placement/movement anchor
```

Your controller decides travel rules, visited state, encounter placement and consequences. Connected neighbours are undirected adjacency, not a forward-only policy. Do not infer forward travel from TileID order, screen direction or road mesh proximity.

The old GeneratedBranchCount field is retained for compatibility and means **independent loops + 1**, not the total number of possible journeys. Use the actual graph for gameplay.

## Andrei: environment scatter entry point

```text
GetScatterTileIDs
→ NonRoadTileIDs
→ GetTileData for each candidate
→ use WorldPosition and axial Q/R as scatter inputs
```

Reserve **all road hexes**, including Start, Finish and junctions, when placing large props. NonRoadTileIDs are candidate tile centres, not a clearance guarantee: check the full prop footprint, any within-tile scatter offset and its collision bounds against the reserved road area. Do not assume a tree is safe merely because its pivot is on a non-road tile.

BoardEdges plus the two endpoint tiles' WorldPosition values also provide road segment anchors for exclusion tests. Reserve extra space around junctions and endpoint pads to keep route choices visible. Imported road meshes curve inside their hexes, so reserving entire road hexes is the conservative first scatter rule.

Use a **separate scatter RandomStream/seed**. Adding trees or changing their density must not consume the topology stream. Clear your previous generated scatter before rebuilding on a board notification.

These are Blueprint data accessors. A native PCG point-data bridge or scatter graph is a separate consumer and is not included in this handoff.

## Ownership and stopping point

- **Andrei:** board topology, road presentation, environment generation and art-facing scatter rules.
- **Abi and Robert:** run/gameplay state, movement policy, encounters and integration using this contract. They allocate their programming packages between themselves.

Do not add encounter fields to the tile geometry structure yet. Use separate records keyed by TileID. Keep the working road generator stable while consumers develop.

The handoff adds no runtime Python dependency. Generation and all public accessors are saved Blueprint logic.
