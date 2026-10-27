# Environment scatter consumer specification

## Scope and frozen boundary

Implement an independent Unreal Blueprint consumer, optionally backed by its own
PCG graph, using [BOARD_DATA_HANDOFF.md](BOARD_DATA_HANDOFF.md). No C++ is required.
BP_BoardGenerator topology version 3, its public functions, tile/edge structures,
existing roads, meshes and map placement remain frozen. Never write generator
arrays, consume its random stream or regenerate the board from a listener.

## Lifecycle and cached contract

Proposed actor: `BP_EnvironmentScatter`, with an explicit BoardGenerator reference.
On BeginPlay, bind once to `OnBoardGenerated`, then immediately call the same
refresh function used by that event. This supports consumers starting before or
after the board. Unbind on EndPlay or before changing the board reference.

Each refresh calls `GetBoardData` and `GetScatterTileIDs` once and caches local
copies of tiles, edges, StartID, FinishID, Seed, Version, RoadTileIDs,
NonRoadTileIDs and JunctionTileIDs. Require both readiness results and Version=3;
otherwise clear owned output and remain inactive. Clear the previous snapshot
before adopting a replacement: TileIDs are local to one generation, not persistent
object identities. Do not poll on Tick. Validate candidate IDs against the cached
tile records; HexColumn/HexRow mean axial Q/R.

The run controller owns board regeneration. An artist's Rebuild Scatter action
refreshes the current ready snapshot and rebuilds only scatter. If a board becomes
unready without a completion notification, its controller must explicitly clear
the consumer; the handoff promises a completed-generation event, not an
invalidation event.

## Placement and road exclusion

Visit NonRoadTileIDs in ascending order. Use cached WorldPosition directly as a
world-space anchor; do not add the board actor location again. Generate bounded
within-tile offsets, mesh choice, yaw and scale, then optionally trace for surface
height. Reject candidates whose final transformed footprint or collision bounds
overlap reserved space. Include offsets, maximum scale and any overhanging art.

Reserve every complete road hex, including Start, Finish and junctions, with an
artist-defined clearance margin and additional endpoint/junction padding. A
non-road pivot alone is insufficient. Derive the hex layout from cached axial
coordinates and world positions; supply and verify any additional footprint
geometry in the consumer without adding generator fields or public accessors.
BoardEdges and their endpoint positions may support supplementary segment tests,
but straight segments must not replace full-hex reservations for curved roads.
Reject candidates outside the board footprint as well.

If exclusion geometry cannot be resolved reliably, emit no scatter and report
the reason. The first implementation should use conservative XY bounds against
reserved hexes; more precise tests can follow without reducing road clearance.
Generated props must not obstruct road collision or navigation.

## Randomness and deterministic regeneration

Use a consumer-owned RandomStream initialized on every rebuild from a documented
combination of Board Seed and Scatter Seed Offset (for example, signed 32-bit
bitwise XOR). Never use the generator stream or global random nodes. Version the
scatter algorithm separately from topology; record it with the cached inputs.

For identical board snapshot, scatter settings, ordered mesh palette, algorithm
version and trace environment, rebuilding must produce identical accepted meshes
and transforms. Use a fixed number of candidate attempts per tile, a stable draw
order and deterministic rejection; never retry until success. Density changes may
change scatter but must leave topology and roads identical. Traces must ignore
owned scatter and use a dedicated, stable surface policy.

Before rebuilding, remove only this consumer's generated instances/components or
PCG output. Cancel or invalidate older PCG jobs using a consumer revision counter
so stale results cannot append output after a newer snapshot. Repeated board
notifications must replace output without duplication. No generated result is
saved into the generator or automatically baked into the map.

## Artist-facing parameters

| Parameter | Responsibility / constraints |
| --- | --- |
| Board reference; Enabled | Explicit source actor and consumer activation |
| Scatter Seed Offset | Variation independent of board topology |
| Mesh palette and weights | Stable ordered entries; non-negative weights; skip missing meshes |
| Density; Attempts Per Tile | Acceptance probability and bounded workload; clamp to supported ranges |
| Offset Radius; Yaw Range; Scale Range | Within-tile variation; footprint checks use final transforms |
| Road Clearance; Endpoint/Junction Padding | Non-negative safety margins; cannot disable whole-road reservations |
| Surface Trace; Height Offset; Slope Limit | Optional placement checks with fixed collision policy |
| Collision / Navigation policy | Decorative defaults; validate any blocking props against reserved areas |
| Debug Reservations; Rebuild / Clear Scatter | Visualize exclusion, rejection counts and consumer-only output |

Invalid settings produce a clear diagnostic and no unsafe placements. Expose
generated/rejected counts and the seed/version used for reproducible reports.

## Blueprint implementation plan and responsibilities

1. **Consumer lifecycle — gameplay/integration owner (Abi or Robert):** create
   the separate actor, bind/unbind, cache snapshots, check readiness/version and
   maintain the output revision. The run controller remains responsible for
   generating boards and clearing scatter on explicit invalidation.
2. **Placement rules — Andrei:** define palette, bounds, full-hex reservations,
   clearance defaults and surface rules. Implement candidate generation and
   rejection in consumer functions using its own RandomStream.
3. **Rendering — Andrei, with integration support:** spawn owned ISM/HISM
   components as the initial Blueprint path. Optionally pass accepted transforms
   and deterministic seeds through a separately implemented Blueprint-compatible
   PCG input adapter to a new scatter graph. The current handoff provides no PCG
   point-data bridge; prove this adapter in Editor before choosing that path.
   The consumer owns cleanup and must verify final PCG output still obeys bounds.
4. **Editor validation — integration owner and Andrei:** test early/late
   subscription, repeated notifications, unready/invalid references, Clear and
   Rebuild, stale-job cancellation if asynchronous, and seeds 4, 7, 1111 and 12345.
   Compare repeated mesh/transform results; vary scatter density/seed and verify
   unchanged board tiles, edges, endpoints and road presentation. Inspect maximum
   scale/offset, junctions and endpoint clearance in Play/Simulate. Run the existing
   board validator unchanged as a regression check. Save only new consumer assets
   in a later implementation task; this specification introduces none.

Codex Cloud can develop documentation and standalone exported-snapshot tooling.
Blueprint/PCG authoring, plugin compatibility, collision/navigation behavior and
visual acceptance require Unreal Editor with hydrated LFS assets and the team's
engine/plugins. No scatter runtime implementation or validation is claimed here.
