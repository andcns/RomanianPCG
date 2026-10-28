# River hex milestone — 27 October 2026

BP_BoardEnvironmentGenerator now replaces stone hex instances with Kenney river-straight hex geometry. The river is recessed into the full tile, using the pack's original materials and the same XY scale / Z scale as the board. No blue road overlay remains.

## Routing

A deterministic single straight channel follows one of the three hex axes. Only complete boundary-to-boundary routes are accepted. The previous partial routes ending inland are rejected. Long routes are preferred, but when roads obstruct them a two-hex route across a board corner is allowed. The current planner does not meander or branch. Route selection remains separate from rendering for later extension.

RiverCrossingChance (default 0.5) permits at most one crossing when a suitable straight road tile exists. Road corners, junctions, start and finish are excluded. Some seeds have bridges and others do not. No suitable complete route means no river, rather than an inland dead end. The tested 33 seed/chance cases all produced complete routes.

River hexes are reserved from tree and building scattering. Board tile IDs, world anchors, path topology and encounter APIs are unchanged.

## Mesh controls

- RiverEnabled: toggle river and restore base tiles / original road.
- RiverMesh: editable complete river hex, default SM_RiverStraight, a copy of Kenney river-straight with collision configured.
- RiverSeedOffset: independent river seed offset, default 733.
- RiverCrossingChance: probability of permitting a suitable bridge crossing.
- BridgeMesh / BridgeMeshLength: bridge surface and source X length, default SM_BridgeDeck and 100.
- BridgeRise: default 80, clamped 50–150.

Full river hexes match the Kenney 100-unit flat-to-flat dimensions and local X channel direction. Scaling follows the board size. The obsolete overlay width, height, material and length controls are no longer instance editable and do not position or scale river hexes.

## Replacement and collision

HideRiverTiles caches original base instance transforms, then hides those instances. RestoreRiverTiles restores only matching hidden instances before route data is cleared, avoiding accidental restoration over a regenerated board. Clear/rebuild/disable restore both base tiles and the replaced road instance.

The bridge still uses a raised road-shaped deck plus two ramps. Its mesh copy and the river mesh copy use complex-as-simple collision, with component profile BlockAll. Third-party source meshes are unchanged. Character landing on the deck was verified in Play mode: capsule feet settled at Z 105.65 above deck origin Z 101, with falling false. Simple collision traces hit both ramps and deck.

This is collision support, not a rewrite of click-to-move navigation or future node-following movement. Navigation settings were not changed.

## Validation

Tools/validate_river.py covers 33 seed/chance cases, including previous incomplete-route seeds: boundary entry/exit, contiguous IDs, river/bridge counts, no prop overlaps, exactly the correct hidden base tiles, deterministic rebuild, exact original base/road transform restoration, and absent mesh handling.

Tree-cluster and building-scatter regression tests passed. The Blueprint compiles without graph errors. SceneCapture inspection confirmed recessed channels, matching hex placement and bridge clearance. Seed 8 is a default-probability bridge example.

Previous version backup: ignored Saved/ScatterBackup/BP_BoardEnvironmentGenerator_river_v1.uasset. No commit or push performed.
