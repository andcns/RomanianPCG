# Graveyard footprint rework — 11 November 2026

## Starting state

- Repository: `D:\RomanianPCG\Repo`.
- Branch: `hotfix/graveyardFootprint`, initially clean, HEAD `fac25efeed6f6d8996a8517e26b6292f4bc58f75`.
- Live engine: Unreal Engine **5.8.4**; project association remains **5.8**.
- The Graveyard map was already open. No dirty content or map packages existed before work.
- Inspected the current generator's 18 graphs, nine active road mesh slots, component profiles, landmark tags, generated data, and all eight authored layout implementations. The original authoring pipeline's complete SiteIntegers/SiteReals arrays matched the live asset before changes. Older reports were treated as references, not current test results.
- Remote Desktop Commander reported its device offline. The work used the running editor's local Python interface. Original Blueprint, map, and all 24 affected meshes were backed up outside the repository.

## Implemented scope

The original map envelopes, layout rotations, terrace tier families and eight variant identities remain. The internal boundary moves toward the forest to make the cemetery approximately 60% of each envelope. The ratio measures the authored cemetery polygon against the original map rectangle; it is not tree canopy coverage or the percentage of walkable trail surface.

| Layout | Family | Cemetery share | Forest spurs | Outdoor bypass | Yard circuit |
|---|---|---:|---:|---|---|
| 0 | Square | 58.92% | 1 | No | No |
| 1 | L | 58.16% | 2 | No | No |
| 2 | Rectangle | 61.45% | 1 | Yes | Yes |
| 3 | T | 60.76% | 2 | No | No |
| 4 | Rectangle | 61.91% | 1 | No | No |
| 5 | Square | 60.36% | 2 | No | Yes |
| 6 | T | 60.80% | 1 | Yes | No |
| 7 | L | 59.84% | 2 | No | Yes |

- Reauthored the approach, ramp connection, cemetery routes, branches, court and fence data within those existing bounds. Local +X runs from forest to cemetery; each layout retains its prior site yaw. The entrance landmark and preview start follow the new forest approach.
- The original crypt model sits beside a forest spur. Its existing clue-facing offset, tags, scale and rotation remain. The approach allows walking around its collision footprint to the clue face.
- The existing church and bell placeholder parts retain their original meshes, relative part shapes, scales and rotations. Their positions move into the enlarged cemetery. Church reservation clearance is **28 × 20 m**; bell reservation clearance is **5.2 × 5.2 m**.
- Three deterministic dressing choices remain per layout. Cemetery grave groups now contain roughly **290–430 graves** following the scatter revision below, with small seeded differences between choices. The original shrub/flower/plant/mushroom palette provides pockets between graves and paved areas. Paths and landmark clearances exclude grave placement.
- Rebuilt continuous terrain, cemetery banks and draped hill-route meshes for all eight layouts. Retained the existing seed selection, regeneration sequence, shared renderers and landmark lookup interfaces. Generator function graph wiring is unchanged.

## Collision

- Walkable ground uses simple collision compounds rather than complex triangle collision. Flat yard spans merge into a small number of boxes, with convex prisms supporting the ramp and irregular forest walking areas. Shapes are restricted to playable corridors, pockets and the fenced yard, with a small seam/support margin.
- A sub-centimetre overlap closes query cracks where adjacent ground hulls meet. Actual CharacterMovement traversal is tested separately from diagnostic sweeps because internal hull sides can report a horizontal contact normal on a walkable slope.
- Fence, forest boundary and landmark proxies remain simple blockers. Original church, bell and crypt visual parts retain their dedicated landmark collision proxies.
- Accessible headstones, markers and direction signs now block using simple boxes. Four scoped mesh copies under `Graveyard/Collision` avoid changing shared imported art collision.
- Forest dressing remains behind the playable boundary and has no collision. Grass, leaves, shrubs, flowers, mushrooms, soil plots and boundary dressing have no collision.
- Overlap generation is disabled on the generator's geometry and reservation components. Native gameplay exit triggers continue to own their overlap events.

## Changed files

- `RomanianPCG/Content/RomanianPCG/Biomes/Graveyard/BP_GraveyardBiomeGenerator.uasset`: authored defaults, reservation extents and component collision/overlap settings.
- `RomanianPCG/Content/RomanianPCG/Biomes/Graveyard/HeightfieldPrototype/SM_HeightfieldTerrain_00…07.uasset`: rebuilt terrain and scoped simple ground collision.
- The corresponding eight `SM_HeightfieldYard_00…07.uasset` and eight `SM_HeightfieldRoad_00…07.uasset` files: cemetery surfaces and conformed hill roads.
- `RomanianPCG/Content/RomanianPCG/Maps/LVL_Biome_Graveyard.umap`: updated saved preview, generated geometry and formerly serialized collision overrides.
- Four new `RomanianPCG/Content/RomanianPCG/Biomes/Graveyard/Collision/SM_*_Simple.uasset` files.
- `Tools/GraveyardFootprint`: reproducible editor-only authoring and validation sources, original layout reference data and validation evidence.
- This report.

Environment/PCG files remain in Andrei's ownership. Abi/Robert gameplay code, shared biome Blueprints, character/game-mode Blueprints, board assets, weather and audio files are unchanged. No commits or pushes were made.

## Validation

Final evidence is archived under `Tools/GraveyardFootprint/Evidence`:

The movement and round-trip evidence below belongs to the original footprint pass, before the density revision. Updated scatter checks are archived separately under `Evidence/ScatterRevision`.

- `validation.json`: **passed**, with **7,328 ground queries and 3,664 capsule sweeps**, and deterministic rebuilds for seeds **2, 5, 1, 4, 0, 3, 6, 124, 42, 1111, 2147483647, -2147483648**. Covers every layout, route and landmark approach, simple collision settings, disabled decorative collision and samples beyond the boundary.
- `play_walk.json`: **passed**, with **49 real CharacterMovement route walks across all eight layouts and zero falling frames**, including every authored route, crypt clue approach, church apron and bell apron. The harness teleports only to the beginning of each independent test route; it walks the tested segments. Character Blueprint movement settings remain unchanged. These wall-clock automation times are not player completion-time estimates.
- `transition_validation.json`: **passed**, using the current repository's two board → Graveyard → board round-trip checks, including grounded spawn, encounter-seeded regeneration, retained board graph, return node, resources and turn state.
- `final_audit.json`: **passed**; all **18 generator function graphs** match the pre-edit graph wiring, and **408 placeholder part transforms** preserve their scales and rotations. Records compile diagnostics, landmark tags, final controls and exact simple-shape counts.
- Rendered layout overview images for variants **0, 1, 3 and 7**: visual checks of proportions, paths, cemetery dressing and landmark placement.

The editor is restored to the original preview controls: **Seed 23123, TerraceRise 230, ShowReservations enabled, large scatter enabled, grass enabled**. Tests use those retained settings; other artist-control combinations were not exhaustively swept.

## Remaining risks and boundaries

- A four-direction bell-sequence gameplay implementation was **not located in this checkout**. The current generator has bell/crypt visual landmarks; the preview character contains input/movement logic, and the native travel game mode currently permits exit unconditionally. No new puzzle mechanics were added. Bell sequence completion remains unverified and needs the appropriate gameplay implementation/branch.
- No packaged build, hardware frame-time comparison, memory benchmark or extended playtest was performed. Collision settings and actual traversal are verified; a measured frame-rate gain is not claimed.
- The church and bell are deliberately the existing placeholders. Their final art, tower climbing, animation, folklore changes and unrelated gameplay remain outside this work.
- The original grid envelopes are fairly large. Updated routes reduce unnecessary forest traversal, but human readability, atmosphere and encounter duration still need a player review at the normal camera and movement speed.

## Rebuilding or checking

Open `LVL_Biome_Graveyard` and save any unrelated work first. The authoring entry point refuses to start with dirty packages or on a branch other than `hotfix/graveyardFootprint`.

Run `Tools/GraveyardFootprint/start.py` as an editor Python script to rebake. Python is used for authoring only; packaged/runtime generation continues to use the existing native Blueprint data and components.

After adding this tools directory to the editor Python path, run `validate.py` for the batched seed checks or `play_walk.py` for the in-game traversal sweep. These checks restore the original preview seed. Existing artist controls remain Seed, TerraceRise, ShowReservations, EnableLargeScatter and EnableGrassScatter; ShowReservations reveals the enlarged landmark clearances.

## Scatter correction and density revision — 11 November 2026

Corrected markers that faced away from the grave beds. The gravestone mesh's ornate face is local +Y; markers now use approximately 180 degrees of local yaw and sit 82 cm from their shared soil-strip centre, close to its head edge. The face points toward the soil/body side. A close rendered view verifies the skull face above the correct side of the bed.

Increased the deterministic grave target to about one marker per 650,000 cm² of yard area, capped at 480, and adjusted candidate spacing to 720 × 440 cm with groups of three or four. Added inward-facing planting clusters along cemetery fence panels, retaining gateway, court, grave and landmark exclusions. Expanded wild planting to 120 pockets with 6–10 instances, weighted toward the three existing flower types. Regenerated grass masks for the revised beds.

| Per layout/choice | Before | After |
|---|---:|---:|
| Grave markers | 134–201 | 290–430 |
| Flower instances | 59–88 | 665–730 |
| Shrub/bush instances | 24 | 242–377 |

All 24 layout/dressing combinations were generated and checked for increased counts and marker direction. Re-ran the 12-seed route/collision sweep: **7,328 ground queries and 3,664 capsule sweeps passed**, covering all eight layouts, deterministic rebuilds, landmark access and the decorative collision policy. All 18 generator function graphs and 408 placeholder part scales/rotations still match their preserved state. This scatter revision did not repeat the earlier real character walks or board round-trip tests; terrain, routes and travel logic are unchanged.

This revision changes only the generator's five dressing/grass data buffers, `Tools/GraveyardFootprint/author.py`, this report and its new evidence. The buffers are YardDressingRanges, YardDressingTransforms, YardDressingWeights, GrassPackedBatches and YardCoveredGrassBatches. No terrain meshes, layouts, landmark models or gameplay files were edited in this revision.

The current preview remains at **seed 6**, TerraceRise 230, with both scatter layers and reservation guides enabled. The pre-existing unsaved map edits were preserved; the map was not saved by this revision. The generator Blueprint was saved. No commits or pushes were made.

## Landmark pacing revision — 11 November 2026

Moved the bell to the far cemetery corner, opposite the deeper forest crypt, to make the start → hint → bell → exit journey cross more of the biome. This is placement and path authoring; no new puzzle mechanics or visit-order gating were added.

- Bell centre is **5 m inside both the rear and side fence** in every layout. The exit remains on the centre of the rear fence, keeping a meaningful journey from the bell to the gate. The bell's reserved apron and connecting paving stay clear of graves and planting.
- The crypt is selected on a deeper northward forest spur. Its centre must be at least **60 m from spawn** and at least **45 m north of the central approach axis in local layout coordinates**. Existing model, clue offset, tags and interactions are preserved.
- Extended the affected forest paths and regenerated terrain, simple collision, draped road meshes, forest boundaries, planting and grass so the new crypt remains physically accessible. Rebuilt the bell's court connection and scatter exclusions.
- Original map envelopes, roughly 40/60 zoning, all eight layout families, spur/circuit identities, church position, exit position, denser scatter and corrected grave orientation remain.

| Layout | Start → hint | Hint → bell | Bell → exit |
|---|---:|---:|---:|
| 0 | 58.99 m | 185.03 m | 69.78 m |
| 1 | 62.07 m | 229.59 m | 133.69 m |
| 2 | 61.65 m | 211.05 m | 124.10 m |
| 3 | 58.70 m | 244.56 m | 76.16 m |
| 4 | 58.70 m | 209.39 m | 108.12 m |
| 5 | 62.07 m | 233.40 m | 140.09 m |
| 6 | 67.78 m | 238.63 m | 133.69 m |
| 7 | 58.70 m | 233.95 m | 76.16 m |

These are **2D straight-line lower bounds**, using the actual hint location rather than the crypt centre. Walking routes are longer. The summed lower bounds for visiting the three destinations range from **313.8 to 440.1 m**; they are not encounter-duration estimates.

Validation:

- All eight layouts satisfy the bell/fence and crypt-distance constraints.
- Re-ran the 12-seed sweep: **7,328 ground queries and 3,664 capsule sweeps passed**, including every layout, deterministic rebuilds, landmark approaches and collision policy.
- Real CharacterMovement tests followed **start → hint → bell → exit**, including the forest spur return and paved bell connection. Seed **6** used a 571.22 m authored guide route; seed **124** used 506.59 m. Both passed with **zero falling frames or stuck movement**. Those are guide-polyline lengths; players can choose shorter lines through open parts of the yard.
- All **18 generator function graphs** remain unchanged; **408 placeholder part transforms** preserve their scales and rotations. The bell and crypt models are unchanged.
- Rendered the new bell/fence corner, crypt clearing and full layout. Evidence is archived under `Tools/GraveyardFootprint/Evidence/LandmarkRevision`.

Changed the generator data, the eight terrain/yard/road bake sets, `layout.py`, `author.py` and the walking validation helper. Shared/gameplay Blueprints, C++, board logic, weather and audio remain unchanged. The current artist controls are preserved at **seed 6**, TerraceRise 230, with both scatter layers and reservation guides enabled. The generator and meshes were saved; the user's already-unsaved map was **not saved**. No commits or pushes were made.

The placement controls are `CRYPT_MIN_START_DISTANCE`, `CRYPT_MIN_FOREST_DEPTH` and `BELL_FENCE_SETBACK` in `layout.py`, measured in centimetres. The walking helper can check just the intended solution journey with `SEEDS` and `SOLUTION_ONLY` inputs, without changing gameplay assets.


## Grass visibility and courtyard scale revision — 11 November 2026

Removed the short distance cutoff from the two Graveyard grass HISM components. Their previous start/end cull distances were 3,400/5,400 cm, making grass disappear beyond 54 m. Both meshes have one authored LOD; their shared opaque material has no distance-fade expression. No shared mesh, material or global foliage console setting was changed.

The generator's GrassTufts and GrassLeaves templates now use start/end cull distances 0/0, NeverDistanceCull enabled, AllowCullDistanceVolume disabled, LDMaxDrawDistance 0 and InstanceLODDistanceScale 100. The latter moves the HISM screen-size cutoff beyond this biome. The authoring helper reacquires live components after editor property changes, because those changes can reconstruct the actor and invalidate previous component references. These settings survive regeneration and Play mode.

Scaled cemetery dressing to **1.5×**: headstones/crosses, soil beds, shrubs/bushes, flowers, leaf/low plants, mushrooms and courtyard grass. Grave beds are now 330 cm deep, with marker offsets scaled from 82 to 123 cm; marker fronts retain their corrected orientation toward the beds. Enlarged grave-group spacing and recomputed planting/grass exclusions around beds, paving and landmark reservations. Grave numbers remain close to the denser revision; fence bushes occupy more total footprint even where their instance count is lower. Forest grass retains its existing size. Paving, fence and church/bell/crypt placeholder models were not scaled.

Validation and evidence are archived in `Tools/GraveyardFootprint/Evidence/VisibilityScaleRevision`:

- Generated all **24 layout/dressing combinations** and checked marker direction, 1.5× dimensions, 330 cm beds, retained grave density and increased total bush footprint.
- The **12-seed static route/collision sweep passed**, with **9,174 ground queries and 4,587 capsule sweeps**, covering all eight layouts, ground support, capsule clearances, deterministic rebuilds, landmark accessibility and the existing decorative collision policy. Terrain and gameplay logic were unchanged in this revision; the earlier complete character walks and travel round trips were not repeated.
- Grass-only perspective renders verify visibility at **25, 60, 150 and 300 m**, with lens adjustment holding the patch at comparable screen size. The previous 54 m cutoff renders the same patch empty at 80 m.
- **30 Play-mode samples passed**, retaining 3,182 tuft and 981 leaf instances with unchanged first transforms and the new visibility settings.
- All **18 generator graphs** are unchanged and **408 placeholder part scales/rotations** are preserved. No Blueprint node errors were found.

This revision changes the generator Blueprint's five dressing/grass buffers and grass component defaults, `author.py`, `grass_layout.py`, this report and evidence. It does not edit shared/gameplay assets or terrain meshes. A larger visible grass range increases rendering work; no hardware frame-time benchmark or packaged-build comparison was performed. Normal occlusion and viewport frustum culling still apply.

Preserved the user's current **seed 74567**, TerraceRise 230, reservation guides and both scatter layers enabled. The generator Blueprint was saved. The already-unsaved preview map was **not saved**. Branch remains `hotfix/graveyardFootprint`; no commits or pushes were made.

