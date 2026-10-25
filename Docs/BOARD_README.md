# Board and seeded roads

Current implementation: `BP_BoardGenerator` in Unreal Engine 5.8. This is a Blueprint generator; it does not currently use a PCG graph for the board logic.

## What works now

- An **8 × 6 stone hex board** with unique tile IDs.
- Seeded generation of **1, 2 or 3 complete Start-to-Finish routes**. All routes share the same Start, split, merge and Finish.
- Connected roads rendered from the existing Kenney hex-kit meshes, including turns, junctions and endpoint pads.
- Automatic editor preview when the seed or tile radius changes, plus generation on BeginPlay.
- Board scale suitable for the existing full-size mannequin: approximately **6 m between neighbouring tile centres**. Tile thickness stays 20 cm; the character and rig are unchanged.

Encounter nodes, route selection, pawn movement on the board, encounter execution and run persistence are **not implemented yet**.

## How to use it

1. Open `Content/TopDown/Lvl_TopDown` and select the placed `BP_BoardGenerator`.
2. Change **Board → Generation → Generation Seed** to preview another road layout.
3. Use **Regenerate Board** to rebuild the same seed. Play/Simulate also rebuilds it.
4. Adjust **Board → Dimensions → Hex Radius** to change tile spacing and the matching road scale together. Radius is in centimetres; the current value is `346.410162`.

Useful examples: seed `0` gives one route, `3` gives two, and `10` gives three. The same seed and dimensions reproduce the same layout with the current algorithm. Algorithm changes can change that result.

`GridWidth` and `GridHeight` are Blueprint defaults, currently 8 and 6. Both must be at least 6. The generator logs a warning and skips rebuilding if that requirement is not met. Moving the generator moves the board; keep actor rotation and scale at their defaults because rotated/scaled board transforms have not been validated.

## How generation works

`RegenerateBoard` runs this pipeline:

```text
Validate dimensions → Cache road components → GenerateHexGrid
→ VisualizeBoardTiles → GenerateSeededRoads → RenderConnectedRoadNetwork
```

`GenerateHexGrid` creates tile records with `TileID = Row * GridWidth + Column`. Their world positions use the existing hex layout.

`GenerateSeededRoads` resets a Random Stream from `GenerationSeed`, chooses the route count and which lanes to use, then generates each lane column by column. Upper, middle and lower row bands keep routes apart until their shared merge. This is controlled variation inside an authored layout, rather than an unrestricted maze generator.

Each connection adds an `ST_BoardEdge` and reciprocal road-mouth bits. The renderer uses those bits to select the mesh and its 60-degree rotation. **Adjacent tiles do not automatically connect.** Mesh lookup tables are saved defaults, components are cached once per rebuild, and old instances are cleared before rendering. There is no per-frame generation or actor tick.

## Using the path data

Keep a reference to the generated **actor instance**, rather than reading the Blueprint class defaults. Read its data after `RegenerateBoard` has completed. There is no generation-complete dispatcher yet; avoid relying on another actor's BeginPlay order.

| Data | Meaning / use |
| --- | --- |
| `Tiles` — array of `ST_BoardTile` | Every hex tile, including tiles without roads. |
| `TileID`, `HexColumn`, `HexRow` | Tile identity and grid coordinates. IDs currently match array indices within one generated board. |
| `WorldPosition` | World-space tile centre. Use for markers or pawn targets; do not add the generator's location again. Add a suitable height offset above the surface. |
| `isStart`, `isFinish`, `isPath` | Find the endpoints and filter tiles belonging to the road network. |
| `Edges` — array of `ST_BoardEdge` | Actual connected pairs, stored as `Tile_A` and `Tile_B`. |
| `GeneratedBranchCount` | The generated number of complete routes: 1–3. |

For example, build a neighbour list like this (pseudocode):

```text
For each Edge:
    Neighbours[Edge.Tile_A].AddUnique(Edge.Tile_B)
    Neighbours[Edge.Tile_B].AddUnique(Edge.Tile_A)
```

Use `Edges` to check legal connections, and `Tiles[TileID].WorldPosition` for placement. Treat the current connection data as undirected unless gameplay explicitly defines a forward-travel contract. Neither the `Tiles` array nor the `Edges` array is an ordered journey, and sorting tile IDs does not produce one. Multiple routes form loops in the undirected graph.

`RoadMasks`, direction bits, mesh indices, yaws and cached components are rendering/generation internals. Gameplay should use tile IDs, flags and edges, not mesh instance indices or mesh names. Regeneration replaces the board data; reset any node/pawn references associated with the previous layout.

## Next: encounter nodes with logic — proposed, not built

**Must Have:** add a small node-generation step after the road graph exists, without changing the road generator.

1. Select eligible `isPath` tiles with spacing rules. Preserve Start/Finish pads and keep junction choices readable.
2. Create a separate node record keyed by `TileID`: node type, encounter definition, and visit/resolution state. Keep encounter content separate from the tile geometry struct.
3. Choose authored definitions from a Data Table or Data Assets: **Dialogue/Information**, **Modifier**, or **Biome**. Authors supply requirements, choices and outcomes; generation chooses valid placements.
4. Use a separate seeded Random Stream for encounter placement so adding encounter draws does not change the road layout.
5. Spawn a reusable `BP_BoardNode` marker at the tile position. It holds the tile ID and presents the encounter; a run/gameplay controller owns resources, time, inventory and consequences.
6. On arrival: check requirements → present encounter/choices → apply the selected outcome → record resolution → allow the next route choice. There is no combat.

For forward-only travel, generate explicit **outgoing tile IDs** while building each lane. This preserves split/merge direction and avoids accidentally offering another incoming branch as a way forward. Do not infer forward direction from tile ID or screen position.

**Must Have validation:** nodes only occupy valid road tiles; IDs are unique; every offered route reaches Finish; required information/items are obtainable before a dependent biome puzzle. Use simple authored rules for the first playable run.

**Should Have:** a generation-complete event, node-type colours/labels, and debug display of tile IDs, connections and failed placement rules. **Post-Jam:** richer encounter combinations and deeper progression once the short run works.

Andrei owns the PCG/art-facing board and marker presentation. Coordinate the node data and run-state contract with Abi and Robert; Vlad owns encounter audio and atmosphere.

## Verification so far

The cleanup preserved identical networks across 52 tested seeds, including the full 1–3 route range. Checks covered connectivity, tile IDs, endpoint flags, mesh selection/rotation and overlay placement. A newly spawned board and editor simulation also passed. The Blueprint compiled without warnings/errors. A packaged build has not been verified.
