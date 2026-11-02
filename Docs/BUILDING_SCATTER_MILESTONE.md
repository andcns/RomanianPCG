# Standalone buildings: scatter v3

BP_BoardEnvironmentGenerator now scatters unit-house, unit-mansion and unit-tower from Kenney_HexKit alongside tree clusters. It does not use the pre-dressed building-* hex meshes. Those remain available for future authored landmarks.

## Controls

- Building Density: probability of selecting a building instead of a tree-cluster candidate on each non-road tile. Default 0.22; clamped 0-1.
- Min / Max Building Scale: default 5 / 7, uniform.
- Existing tree Density still controls cluster occupancy on remaining tiles.
- Existing Road Clearance and Height Offset apply to buildings too.

Each selected building hex has one centred building, random yaw and equal random chance of house/mansion/tower. Some seeds may omit a type. A building hex cannot also receive trees. Oversized candidates leave the tile empty; there are no unbounded retries.

All three meshes have a ground-level pivot. Their conservative common XY footprint radius is 35.4 cm before scale (covers the mansion, the widest mesh). Radius times scale plus Road Clearance must fit within the tile incircle. This preserves roads, junctions, endpoints and board edges. The rule assumes the existing regular board and flat 20 cm stone surface.

ISM_Houses, ISM_Mansions and ISM_Towers use instanced rendering, NoCollision and no navigation contribution. Clear Scatter clears all four components and both generated counts. Construction, BeginPlay and board notifications rebuild the complete environment. Seed changes are deterministic but scatter v3 intentionally differs from v2 layouts. Board topology is unchanged.

Tools/validate_environment_scatter.py runs the tree regression and combined tests: five seeds, all building types, repeat transforms, notifications, actual mesh footprint bounds, one building per hex, no building/tree shared hexes, zero/full density, oversized scales, cleanup and unchanged topology. It restores the user's seed/settings. At current seed 65 and tree density 0.7: 50 trees, 3 mansions, 1 tower. Other tested seeds produced houses, mansions and towers.

River generation is not included in this milestone. Packaged build not tested. Existing engine-version note in TREE_SCATTER_MILESTONE.md still applies.
