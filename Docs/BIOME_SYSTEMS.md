# Reusing the biome systems

The graveyard is the working example on `feature/biomes`. Its heightmaps, road meshes, landmark art and layout variants belong to the graveyard. The reusable components live under `/Game/RomanianPCG/Biomes/Shared`.

| Component | What the biome supplies |
| --- | --- |
| `BP_BiomeRoutes` | Mesh components, ordered route transforms, elevated flags and the range for each slot. `ApplyRouteSlot` handles orientation, flat or linear-ramp grade and batched instancing. |
| `BP_BiomeLargeScatter` | A seed and number of choices for `ChooseScatterVariant`. Use `ApplyPackedUniformSlot` for dense uniform-scale props and `ApplySlot` for explicit transforms such as buildings, terrain-relative props and non-uniform blockers. |
| `BP_BiomeGrassScatter` | Packed grass batches, the current seed and layout, the number of slots and choices, and the destination instancer. It supports an independent grass toggle. |
| `BP_BiomeTrailBoundary` | Pairs of terrain anchors, a mesh slot and its dimensions. Rails or gap fillers can follow variable grade using height weights at both endpoints. |
| `BP_BiomeLandmarks` | Scene components with unique role tags. Call `FindLandmark` with a role name to retrieve its component and world transform. A missing or duplicate role returns `None`. |

## Author a biome

1. Make a biome host Blueprint. Attach the shared components you need and add HISM or ISM slots for that biome’s palette. Keep terrain selection, palette and gameplay rules on the host.
2. Author the main route and optional branches or loops as connected cell walks. `Tools/BiomeAuthoring/route_network.py` can also connect waypoints through an allowed area using seeded shortest paths. `compile_network` turns the walks into logical connection masks and per-mesh recipes. The caller provides the direction lookup and its catalog of native connection masks.
3. Convert each route recipe into a local transform using the biome’s cell positions, scale and mesh rotation. For each mesh slot, pass its half-open range `[First, End)` to `ApplyRouteSlot`. The parallel elevated flags choose whether a piece follows the ramp. Use `ApplySlot` with explicit height weights for custom grade profiles, or supply a terrain-draped overlay mesh when a road crosses irregular slopes.
4. Use the planners in `Tools/BiomeAuthoring` for scatter bakes. `large_scatter_layout.py` accepts terrain bounds, route lines, protected areas and a ground sampler. `grass_layout.py` accepts projected road triangles, prop footprints and a terrain grade sampler. Supply the new biome’s mesh palette, exclusion areas and seed. The graveyard keeps three authored placements per terrain layout and selects one at runtime.
5. Tag role anchors on the host. Use `Biome.Landmark.Entrance`, `Biome.Landmark.Exit`, `Biome.Landmark.Hint` and `Biome.Landmark.Secret` where relevant. Graveyard also exposes `Biome.Landmark.Church`, `Biome.Landmark.Bell` and `Biome.Landmark.Lore`. Custom roles can use the same namespace. Gameplay should query the role through `FindLandmark` and handle an empty result.

Use one local coordinate frame for a layout. Local distances are Unreal centimetres. The host passes its chosen yaw and terrace rise to the components after it selects and builds the terrain. The route and scatter components replace the contents of the destination slot on each refresh.

## Packed scatter data

`packed_scatter.py` writes six values per instance in this order.

```text
local X, local Y, base Z, yaw in degrees, uniform scale, terrace weight
```

The runtime computes Z as `base Z + terrace rise × weight`. Pack one comma-separated string per mesh slot and variation. Keep the same slot order in the asset and the host. The graveyard uses layout-major, variation-major, slot-major order for both forest and grass. Use one seed draw for layers whose footprints must agree. For non-uniform scale or arbitrary rotation, pass regular transforms to `ApplySlot`.

For `BP_BiomeTrailBoundary`, use `pack_boundary` with pairs of anchors. Each anchor has local X, local Y, base Z and terrace weight. Pass the width, depth scale, height scale and pivot offset of the destination mesh to `ApplyBoundaryBatch`.

Landmark tags provide identity and position. Puzzle interactions, entrance handoff and exit conditions are separate gameplay responsibilities.
