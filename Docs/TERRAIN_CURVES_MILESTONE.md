# Full-depth terrain and curved river

## Geometry

VisualizeBoardTiles now uses uniform XYZ scale for stone hexes. River, grass and dirt hexes use the same proportions. At the default board size the scale is approximately 6, giving 120 units of tile depth. Tile bases move down so the upper surface remains at the existing tile anchor +20. Road visuals, prop placement, topology and encounter anchors retain their previous heights.

## River routing and rendering

EvaluateRiverCandidates evaluates straight routes and routes with one bend, at several possible bend positions. Routes must enter and exit through board boundaries. Curved routes receive a preference bonus; compatible bridge crossings retain their own preference. Straight routes remain a fallback where roads constrain routing. The river remains a single stream with at most one bridge crossing. Intersections are not used because branching is not enabled.

RiverDirections stores each tile's outgoing hex direction. RenderRiverPiece uses incoming/outgoing ports to select a straight, gentle-corner or sharp-corner Kenney mesh and its rotation. This makes rendering independent of the current route-search strategy and supports future routes with additional bends.

RiverMesh, RiverCornerMesh and RiverSharpMesh remain editable. Defaults are copies of the Kenney meshes configured for collision; original third-party meshes are unchanged.

## Terrain regions

Road tiles remain stone. River hexes replace the base stone tiles. Other hexes next to a river become grass, including places where the river and road influence overlap.

Away from the river, the road neighborhood is predominantly stone. A smooth, seeded field generates occasional connected dirt pockets, including some road-adjacent terrain. Beyond these neighborhoods, the same field chooses grass or dirt rather than independent random choices per tile.

Instance controls:
- RiverGrassRadius: river grass band radius in tile-center spacings; default 1.55.
- RoadStoneRadius: stone neighborhood radius around roads; default 1.05.
- TerrainPatchScale: spatial frequency of terrain variation; default 0.32.
- DirtThreshold: larger values produce more dirt; default -0.1.
- GrassMesh and DirtMesh: editable matching full-hex assets.

SurfaceReplacementTileIDs collects river, grass and dirt replacements. The existing original-transform cache restores hidden base hexes before rebuilding or clearing. Separate component groups keep rendering instanced.

## Validation

Tools/validate_terrain_river.py checks route continuity, boundary endpoints, bend/component counts, mutually exclusive terrain ownership, grass adjacency to rivers, uniform XYZ scale, unchanged surface height, prop exclusion, repeatability, base-tile restoration and river-disabled behavior.

This supersedes the straight-only assumptions in the earlier river milestone. Backups of both Blueprint assets before this change are in Saved/ScatterBackup with the suffix _before_terrain_curves.

Validation results: seeds 4, 7, 8, 11, 16, 22, 29, 50, 65, 78, 1111 and 12345 all generated a complete curved route. Each had grass and dirt regions. Tests passed for deterministic regeneration, clearing, mesh proportions, river-adjacent grass, terrain exclusion, and river-disabled behavior.

Reconstruction fix: editable-property changes can discard the actor's transient replacement cache. RestoreRiverTiles and RestoreRiverRoad now restore zero-scale instances directly from the board components, preserving their existing locations and rotations and using the board's mesh scale. This generator owns those zero-scale hides. The cache remains available for inspection but is no longer required for restoration.
