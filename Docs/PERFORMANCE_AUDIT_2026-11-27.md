# RomanianPCG pre-jam performance and stability audit — 27 November 2026

Baseline checkpoint: `ad33249`, tag `jam-lkw-2026-11-27`.
Optimisation branch: `perf/prejam-stability-20261127`.
Scope: source/configuration audit, Blueprint graph census, asset and archive size inspection, Editor/Shipping builds, native automation, full Shipping cook/stage/archive, and upload-copy validation. **No representative frame-time or GPU capture has been collected.** Cost rankings below are hypotheses until tested on a playable scene.

## Safe changes in this branch

- Bell feedback: `AGraveyardBellTowerBlockout` no longer ticks every frame just to set the resting light/material. The material is initialised once; a feedback pulse enables tick and disables it after restoring neutral tint. Bell swing remains driven by its existing puzzle controller.
- Disabled `GameplayStateTree` in `RomanianPCG.uproject`: no source or audited project asset refers to it. PCG, PCGExtendedToolkit and editor modelling tools remain enabled.
- Added and verified `Tools/PrepareJamUpload.cmd`: creates a separate copy of a successful BuildPlaytest archive without `.pdb` files. Original symbols and build remain intact for crash analysis. Never use this copy as the only retained build.

## Measured or inspected cost centres

| Area | Evidence | Assessment / next action |
| --- | --- | --- |
| Graveyard terrain generator | `BP_GraveyardBiomeGenerator.uasset` 96.1 MB; ~1,040 graph nodes, 18 graphs | Large load/serialisation target. Diagnose in Unreal Insights before moving authored layout data or splitting the Blueprint. |
| Board procedural scatter | `BP_BoardNaturalScatter`: 3,097 nodes / 69 graphs; `BP_BoardEnvironmentGenerator`: 2,367 / 54 | Rebuild/construction complexity, especially clearing and repopulating ISM instances. Both have normal actor ticking disabled. Time the seeded generation rather than replacing the accepted instances. |
| Graveyard scattering | `BP_GraveyardBiomeGenerator` uses `AddInstance` and `ClearInstances`; no connected Tick logic in the audit | Instancing is already present. Preserve it; measure generation stalls and peak instance counts. |
| Sound assets | Graveyard-day ambience 26.4 MB, inn arrival 22.1 MB, night ambience 17.4 MB (uncooked asset sizes) | Inspect SoundWave cook compression and streaming behaviour before changing audio fidelity or preload policy. |
| Renderer | DX12 SM6; Lumen GI/reflections; VSM; mesh distance fields; Substrate enabled | Likely GPU cost, **not measured**. Quality trade-offs require side-by-side Clear/Rain/Fog visuals; no global render-path change applied. |
| Navmesh | Recast `RuntimeGeneration=Static`, no forced rebuild on load | Already avoids expensive runtime navmesh rebuilding. Do not disable without proving no future actors use it. |
| Native runtime ticking | Biome-travel and lighting-transition subsystems have idle-tick guards; Graveyard game mode runs bell/gate/tutorial logic | Existing subsystem gating is good. The continuous bell-feedback tick was removed; other event-sensitive ticks were preserved. |
| Archive size | Tested optimisation Shipping archive 1,017.1 MB, upload copy 591.8 MB (425.3 MB smaller); upload has 0 PDBs, executable and `.ucas` present | Keep debug PDB internally. Verify the upload copy on another Windows PC before distribution. |
| Plugins and toolchain | PCGExtendedToolkit emits stale editor-domain class warnings; MSVC 14.51 is newer than UE-preferred 14.50 | Neither blocked recent builds, but lock toolchain/plugin versions for release and avoid plugin upgrades this week. |

## Settings examined but deliberately left untouched

- `r.DynamicGlobalIlluminationMethod=1`, `r.ReflectionMethod=1`, `r.Shadow.Virtual.Enable=1`, `r.Substrate=True`: disabling any can change accepted shadows, materials or rainy scenes substantially.
- `r.GenerateMeshDistanceFields=True`: software Lumen depends on distance fields; not a free memory saving.
- Both DX12 SM6 and D3D11 SM5 shader targets: the extra fallback increases shaders/cook size but may help older Windows GPUs; keep until compatibility is decided.
- `DefaultGraphicsPerformance=Maximum`: may overtax lower-tier hardware. Add measured scalability presets after the jam, not an unreviewed global drop.
- `MaximumLoopIterationCount=4000000`: raises the ceiling for expensive Blueprint loops. Consider lowering after PCG worst-case seed testing, as changing it now could stop authored generation.
- `PythonScriptPlugin.bRemoteExecution=True`: editor-only tooling/network setting. Review later if no artist scripts depend on it; not an in-game frame-time fix.
- Intro movie, accepted rain Niagara, board/biome visual contracts and collision components remain unchanged.

## Validation completed

- `RomanianPCGEditor Win64 Development` build succeeded; `RomanianPCG Win64 Shipping` build succeeded.
- Unreal native automation: **47 succeeded / 0 failed / 0 warnings**, with `GameplayStateTree` disabled.
- Full `RunUAT BuildCookRun` Shipping cook, stage, IoStore pak and archive succeeded (exit 0) in 144 seconds to `D:\RomanianPCG\Builds\JamPerf-20261127-Candidate`.
- Cooked AssetRegistry checked for church UV mesh, rain and sky material instances, bell mesh, fonts, hints, audio and UI panels; all inspected entries present.
- Upload helper executed successfully to `D:\RomanianPCG\Builds\JamPerf-20261127-UploadCopy`; contains packaged exe and `.ucas`, with no PDB. Source archive retained. Neither archive has undergone human runtime gameplay validation.

## Reproducible performance verification (still needed)

1. Use a Development or PIE build with the same seed, resolution, graphics quality and weather on every run. Record hardware and map/layout.
2. Measure the board at idle, a first seeded board build, travel with time/weather transition, Graveyard layouts 0 and 2, ladder teleport, bell input, and gate opening.
3. Use `stat unitgraph`, `stat gpu`, `stat game`, `stat rhi`, `stat niagara`, `stat streaming`. Capture Unreal Insights CPU/frame/load traces for any hitch. `stat startfile` / `stat stopfile` can record a development-session stats file.
4. Separate GPU-bound frame time (Lumen/VSM/rain/translucency) from CPU-bound spikes (Blueprint construction, instance rebuild, map opening, asset loads). Compare one setting at a time; record screenshots for visual acceptance.
5. Verify the Windows Shipping archive launches on another PC, exercises a full win/loss, and runs every Graveyard layout without collision escapes.

No removal of speculative unreferenced `.uasset` files, no scatter-density rebalance, and no quality reduction are part of this pass.
