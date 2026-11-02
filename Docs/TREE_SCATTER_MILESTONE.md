# Path-aware tree clusters: milestone 2

BP_BoardEnvironmentGenerator owns ISM_Trees using Kenney_HexKit/unit-tree. Runtime logic is saved Blueprints; Python is only used for authoring and editor validation.

## Controls

- Density: probability that a hex receives a cluster (clamped 0-1).
- Min / Max Trees Per Tile: candidate attempts per occupied hex, clamped 1-4. Defaults 1 / 4. Rejections can produce fewer trees.
- Min Tree Spacing: minimum XY trunk separation in cm, including across neighbouring hexes. Default 110.
- Min / Max Tree Scale: defaults 5 / 8, reduced from the single-tree pass to fit clusters.
- Offset Fraction: square XY candidate extent relative to tile inradius, clamped 0-0.5. Default 0.5.
- Road Clearance: extra crown-to-tile-boundary margin, default 35 cm.
- Height Offset: 20 cm for current flat stone tile surface.
- Scatter Seed Offset: independent variation, default 179.
- Enabled; Rebuild Scatter; Clear Scatter.

The placed actor retains the user's board seed and density. The Board Generator reference must identify the placed board actor.

## Rules and lifecycle

Each eligible hex receives one occupancy roll and a bounded random candidate count. Each candidate has cached random scale, yaw and XY offsets. Candidates on road/start/finish tiles are excluded. Every accepted tree's full XY crown radius plus actual XY offset plus clearance must fit inside its non-road hex's inscribed circle. A final check rejects candidates closer than Min Tree Spacing to any accepted trunk. Crown overlap between neighbouring trees is allowed. No retries until success.

Tree bounds are specific to Kenney unit-tree: XY +/-10 cm, circumscribed radius sqrt(200) times uniform scale, ground-level pivot. Do not swap the mesh without changing this bound. Tile inradius uses half the XY spacing between cached tiles 0 and 1 in the current regular axial grid. No terrain tracing yet.

A separate RandomStream is initialized from Board Seed XOR Scatter Seed Offset. Algorithm v2 changes scatter layouts from v1; topology and road meshes are untouched. Fixed candidate order and cached random values make repeats deterministic. Density/count/spacing changes may alter later scatter placements.

Construction and BeginPlay rebuild; OnBoardGenerated refreshes after board regeneration. Switching sources unbinds only this consumer's old callback. Clear removes only this consumer's instances and cached snapshot. No Tick logic. Trees use NoCollision and do not affect navigation. If the board becomes unready without a notification, its controller must explicitly clear scatter.

## Validation

Run Tools/validate_tree_scatter.py in Unreal Editor. It restores the original board seed and scatter settings. Tests cover seeds 4, 7, 1111, 12345 and current seed; automatic notifications, identical repeat transforms, full footprints, road exclusion, global trunk spacing, maximum four trees per hex, zero/full density, high spacing, cleanup and unchanged topology.

At the user's density 0.424214 and seed 65, v2 produced 34 trees across 22 hexes: 13 singles, six pairs, three triples. Four trees are permitted when candidates fit. The previous milestone's board regression passed unchanged. Packaged build not tested.

Authored on installed UE 5.8.4; README specifies 5.8.3. Engine version unchanged. Python remote execution is an editor setup aid, not a runtime requirement.
