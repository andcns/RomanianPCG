# Romanian Countryside PCG — board locked, biome handoff

**Milestone date:** 2 November 2026  
**Decision:** the generated board and its current presentation are accepted and locked. Production moves to the first playable biome.  
**Baseline:** branch `feature/scatter-contract`, commit `16a03906479ea9fbeb62c7b70113b6ec2c1ceb5b` (`16a0390`, “pre commit”). This includes the preceding `4ff3d1e` “river scatter” revision and the latest saved level/actor adjustments. The repository was clean before this report was added.

This report records the accepted state. Earlier board, tree, building, terrain and river milestone documents remain useful history, but their superseded presentation rules and example settings should not override this baseline.

## 1. What is complete

The project now has a generated countryside board with seeded branching routes, mixed terrain, stone and dirt paths, river crossings, varied tree clusters, buildings and tents, natural dressing, scattered fence clusters, vegetation along riverbanks, and sparse partially submerged river props.

The system supports editor previews, BeginPlay generation and runtime regeneration. Generation is saved Blueprint logic using instanced meshes; the editor authoring scripts are not a runtime Python dependency. PCG is enabled in the project, but the board generator itself is a Blueprint system.

This is a completed board-generation and presentation milestone. It does not certify a completed encounter system, board-pawn travel, resources/inventory, folklore puzzle loop, biome transitions, progression or packaged game. Those require their own gameplay and integration acceptance.

## 2. Stable system responsibilities

| Asset | Responsibility |
| --- | --- |
| `/Game/RomanianPCG/Board/BPs/BP_BoardGenerator` | Hex records, seeded route topology, explicit connections, endpoints, validation and consumer API. |
| `/Game/RomanianPCG/Board/PCG/BP_BoardEnvironmentGenerator` | Terrain, path presentation, river and bridge geometry, tree clusters, houses, mansions and tents. |
| `/Game/RomanianPCG/Board/PCG/BP_BoardNaturalScatter` | Ground vegetation, rocks, plants, crops, logs, verges, vegetation-only riverbanks and sparse water props. |
| `/Game/RomanianPCG/Board/PCG/BP_BoardFences` | Scattered path/river fences, corner treatment, minimum cluster size and posts. |
| `/Game/TopDown/Lvl_TopDown` | Current board preview and integration map. |

Keep these responsibilities separate when introducing biome content. Biome or encounter logic should consume board data rather than infer gameplay from mesh names, instance indices or decorative props.

## 3. Accepted visual and scatter rules

**Board and routes.** The intended board is 8 × 8. Topology version 3 uses seeded endpoints on opposite axial edges, a bending Start–Finish backbone and branches that split and rejoin. Legal connectivity comes from explicit undirected edges. `GeneratedBranchCount` is the compatibility value `GeneratedLoopCount + 1`; it is not the count of every possible journey.

**Terrain.** Land targets approximately 55% dirt, 40% grass and 5% stone, excluding river cells and rounding to whole hexes. Grass retains a coherent patch distribution. Stone terrain excludes vegetation, including foliage footprints crossing in from neighbouring cells. These stone-terrain exclusions do not prohibit the intentionally submerged rocks in the river.

**Paths.** Stone paths retain their corrected spacing and placement checks. The former wooden main-path boards are removed. Dirt paths use actual Kenney modular path meshes for turns and joints; the accepted solution does not use the discarded baked path treatment. Paths and their junction presentation are frozen for biome production.

**Fences.** Preserve the scattered appearance. An accepted contiguous cluster contains at least three panel pieces; fragments of one or two are discarded. Corner/bank continuity, rail-crossing fixes, post treatment and repaired post geometry remain part of the baseline. No new fence redesign is required for this milestone.

**Trees.** The old unit-tree has been replaced by a 52-mesh palette across 11 families. All palms and the three tree_blocks variants are excluded. Each cluster uses one family with variation within that family; multiple families can occur across the board. Density, scale, spacing, terrain eligibility and cluster radius remain artist controls. Density above 1 increases attempts, with an effective multiplier cap of 4 and a maximum of 16 attempts per cluster; counts remain constrained by available space.

Tree centres remain in their source hex. Canopies may extend onto eligible neighbouring ground, with paths, reserved terrain and board edges protected. Natural ground scatter checks trunk-sized obstacles rather than canopy bounds: general scatter uses a reference radius of 2.5 × tree scale, while logs use 2 × scale. Vegetation and rocks can therefore occupy space under trees. This does not remove tree-to-tree placement constraints.

**Structures.** Houses and mansions remain. Visible towers are removed and their former slots use the four Kenney tents: small/detailed, open/closed. Tent scale and pivot correction keep them grounded within the existing reserved footprint. A legacy non-rendering tower component retains reservation transforms for dependent clearance checks; it is not a visible tower.

**Natural ground scatter.** Grass, plants, bushes, flowers, mushrooms, rocks, stones, stumps and crop fields provide variation. Vegetation favours grass; rocks favour dirt. Vegetation is forbidden on stone hexes. Land logs use all four non-campfire log variants, including stacks, with forgiving trunk clearance and no large vegetation-free discs. Campfire log meshes are excluded.

**Riverbanks.** The dedicated dry-bank layer is vegetation-only: bamboo, corn and leaf crops at stages A/B. It spawns no bank rocks, stones or logs. Sampling follows the authored shoreline of straight, corner and sharp river pieces. Complete mesh footprints stay on dry ground and clear of the bridge and its approaches.

**Water props.** When the water layer is enabled and a river exists, it receives 1–2 single logs and 0–3 mostly submerged rocks across the entire river, not per tile. Only the upper portion of each rock is intended to show. Water props remain inside the water footprint, clear of banks and bridge bounds, and at least 250 cm apart. The first log has a bounded compact-mesh fallback. The caps concern water props; they do not restrict ordinary land scatter elsewhere on the map.

## 4. Most recent observed board

The following is a read-only capture of the live editor state at report preparation. These are the current artist settings and one generated example, not fixed counts for every seed.

| Setting or result | Observed value |
| --- | --- |
| Generation seed / topology version | 1 / 3 |
| Grid / hex radius | 8 × 8 / 346.410162 cm; approximately 600 cm between neighbouring centres |
| Readiness / topology validation | `BoardReady = true`, `TopologyValid = true` |
| Tile and edge counts | 64 tiles, 19 edges, 2 independent loops |
| Start / Finish IDs for this seed | 16 / 7; consumers must query these, not hardcode them |
| Terrain counts | 31 dirt, 22 grass, 3 stone, 8 river |
| Tree density / scale range | 4 / 5.5–8.0 |
| Tree cluster radius / minimum spacing | 300 cm / 100 cm |
| Tree road clearance / dirt-cluster eligibility | 20 cm / 70% before other constraints; grass remains fully eligible before density/clearance checks |
| Generated trees / structures | 85 trees, 13 structures including 3 tents; no visible towers |
| Land-log extra clearance | 2 cm |
| Bank spacing / spawn chance / bridge clearance | 70 cm / 0.72 / 70 cm |
| Generated bank dressing | 96 vegetation instances, 0 stones, 0 logs |
| Water dressing | 2 logs and 2 rocks |
| Water immersion | Logs 35%, rocks 70% of mesh height below the water surface |
| Unsupported dirt joins | 0 |
| Dirty content/map packages | None at capture |

The immersion and tree settings above include later artist tuning. Earlier task reports mention implementation defaults such as 55%/78% immersion, 250 cm cluster radius and 60% dirt-tree eligibility; those are not the latest observed instance settings.

The running editor reports **Unreal 5.8.4**. The project association is `5.8`, while the repository setup README still names `5.8.3`. Align the team's documented patch version with the agreed working editor before biome production; no engine configuration was changed for this report.

## 5. Runtime and integration contract

Bind a consumer to the placed/spawned board actor's `OnBoardGenerated`, then immediately query `GetBoardData`. Initialise only when `IsReady` is true. Query again on subsequent notifications. This supports consumers that start before or after board generation.

The stable API is `GetBoardData`, `GetTileData`, `GetConnectedTileIDs`, `GetScatterTileIDs` and `GetAxialCoordinates`. Tile IDs are local to the generated board. `WorldPosition` is already in world space. Edges are undirected; forward-only travel is a gameplay policy, not a consequence of tile numbering or screen direction. Regeneration replaces the board snapshot and invalidates dependent per-generation references.

**Readiness distinction:** topology generation and its getter contract are synchronous. Some decorative passes are deferred: the extra land-log pass, bank layer and water layer finish in staged runtime work. `OnBoardGenerated` is not a promise that all dressing has finished. A biome transition should not depend on a fixed timer delay or decorative mesh readiness. If gameplay needs full environment completion, introduce an explicit completion contract as a scoped integration task.

Keep run state, encounter assignments, visited/resolved state and outcomes outside the geometry structs. Use independent seed streams for topology, dressing, encounters and biomes. Reproducibility means the same seed, settings, assets and generator revision; future algorithm changes need not preserve historical layouts.

## 6. Validation record and limits

The recent implementation work recorded:

- Repeated editor rebuild equality, PIE startup checks and runtime regeneration comparisons.
- Water scatter on seeds **1, 7, 22, 34, 42, 1111, 0 and 99**: every tested river had 1–2 water logs and 0–3 water rocks, with complete footprint containment, spacing, bridge clearance and measured immersion checks.
- Vegetation-only banks on seeds **1 and 34**, including PIE/runtime checks, with zero bank stones or logs and unchanged water-prop transforms.
- Straight, corner and sharp river pieces, bridge/no-bridge cases, disabled-layer cleanup and removal of water props when the river is disabled.
- Earlier scoped checks for tree families, excluded assets, cluster radius/density, terrain ownership, stone vegetation exclusion, tent ground contact, fence minimum clusters, corner continuity and post geometry.
- Visual inspection of paths, fences, tents, bank vegetation, a partly submerged log and an exposed rock peak.

The final scoped checks passed without generation-limit, accessed-none or divide-by-zero messages. Repeated route-connection lookups were cached where needed rather than increasing Unreal's loop limit. Historic navigation empty-bounds/alignment messages are separate from these generation fixes.

These results belong to their recorded test settings and revisions. The current-state capture for this report did not rerun the seed sweeps after all later artist tuning. A packaged build, full biome transition loop and complete playable run are not verified by this report. Older repository validation tools also contain historical assumptions about terrain and dressing; do not treat every old test as a current art specification.

## 7. Board freeze

Keep the accepted topology contract, path/fence treatment, terrain balance, palettes and current presentation stable while biome work starts. Reopen the board for a reproducible blocking defect or a specific gameplay integration requirement, with its seed and reproduction steps recorded. Further cosmetic scatter tuning is deferred unless it blocks the biome slice.

Do not use board dressing as encounter logic. A tent, tree cluster or river rock is scenery unless gameplay explicitly assigns meaning through separate encounter data.

## 8. Next milestone: one playable biome slice

The next production target is **one complete, repeatable biome encounter**, connected to the board. Select its Romanian setting and researched folklore rule before expanding its asset set. The first biome's identity and puzzle rule remain a design decision; this report does not invent or certify a folklore claim.

| Priority | Deliverable |
| --- | --- |
| **Must Have** | One board encounter enters one bounded playable biome, applies a reproducible seed and the relevant run conditions, and returns an outcome to the same run/node. |
| **Must Have** | One authored non-combat challenge using knowledge, preparation, an item/offering, route choice or a weather/time condition. Required information and items must be obtainable. |
| **Must Have** | Validated entry, exits, interaction points and critical-item reachability, plus a reliable success/failure consequence and return path. |
| **Must Have** | Clearable regeneration, deterministic reproduction and a packaged-build smoke test of the board → biome → board loop. |
| **Should Have** | A few authored layout/rule variations, readable environmental clues, atmosphere/audio and seed/debug capture suitable for review. |
| **Could Have** | Extra dressing profiles or a second challenge variation after the complete slice works. |
| **Post-Jam** | Multiple production biomes, broad seasonal/ecosystem systems, deep progression and a generic large-scale biome framework. |

Keep the first transition contract small: biome/encounter definition, source tile ID, biome seed, relevant run conditions, and a returned result containing completion state and consequences. This is a proposed handoff, not an already implemented API. Gameplay owns persistent state; the biome generator owns its temporary generated environment. Validate authored combinations rather than randomising puzzle requirements without a solvability rule.

## 9. Ownership and handoff

| Owner | Next responsibility |
| --- | --- |
| **Andrei-Constantin** | Biome art direction, modular kit, PCG/Blueprint generation, artist controls, authored variation, environmental readability and portfolio evidence. |
| **Abi** | Run/encounter state, entry/return flow, interactions, resources and consequences within core gameplay ownership. |
| **Robert** | Procedural/gameplay integration, lifecycle/reset support, validation and supporting tools; coordinate the programming split with Abi. |
| **Vlad** | Biome ambience, sound cues, music and audio feedback supporting the authored challenge. |

Continue crediting Kenney for the imported HexKit/Scatter assets and Epic for the template content. The repository's imported-assets credits table is still empty and needs a separate attribution/licence-evidence update before public release. This report does not establish redistribution permissions or describe imported assets as original team art.

The project target remains **GitHub Game Off, 1 December 2026**, with no combat. Protect time for one finished board-to-biome loop rather than reopening the accepted board or starting several unfinished biomes.

## References

- Repository `Docs/BOARD_DATA_HANDOFF.md`: public topology contract and consumer lifecycle.
- Repository `Docs/BOARD_README.md`: version-3 board topology and historical topology validation.
- Repository `Docs/WORKFLOW.md` and `Docs/ASSET_CREDITS.md`: team workflow and attribution records.
- Report capture: local `milestone_report/current_state.json`; read-only editor inspection, 2 November 2026.
- Scoped local evidence: `tree_radius`, `scatter_rules`, `stone_exclusion`, `log_scatter`, `tent_scatter`, `bank_scatter`, `water_scatter`, `bank_vegetation`, `fence_corners` and `fence_clusters` task reports/results. These local authoring artifacts are not runtime dependencies or a newly shipped repository test suite.
