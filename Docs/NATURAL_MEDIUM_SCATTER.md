# Medium natural scatter

Implemented in BP_BoardNaturalScatter, owned by Andrei-Constantin (PCG / technical art). Environment owns terrain, trees and buildings; natural scatter places medium props first and grass afterward. No additional actor or runtime Python dependency.

Palette: rock_smallA, rock_smallC, rock_largeA, log, stump_old, plant_bushSmall and plant_bush from Kenney Scatter. Rocks and bushes use small groups; logs, boulders and stumps are singles. All use instanced meshes, with collision and navigation contribution disabled like the existing decorative environment.

Select Board Natural Scatter and use Rebuild Natural Scatter / Clear Natural Scatter. Existing Rebuild Grass / Clear Grass buttons now operate on the complete natural scatter so cleanup and automatic environment hooks stay consistent. Controls are in Natural Scatter | Medium Props: enabled, density, groups per tile (0–3), seed offset, spacing, cluster radius, separate rock/log/plant scale multipliers and maximum instances (0–150).

Placement is independently seeded. Changing the grass seed preserves medium transforms. Medium props respect existing buildings, tree trunks, previous medium footprints, roads, rivers and exterior edges. Scaled bounds and pivot offsets determine ground placement. Logs register five overlapping discs along their length, allowing grass close to their sides. Grass filters the obstacle cache by tile to avoid scanning distant objects on every candidate.

Current seed 72: 24 rocks/boulders, 2 logs, 2 stumps, 12 bushes and 851 grass instances. Seed checks 4, 12, 18 and 72 passed exact automatic/manual repeatability, supported bases, road/water/exterior clearance, grass-obstacle clearance, clear/rebuild, disabled medium pass and independent grass seed checks. Play-mode regeneration, repeatability and environment clear/rebuild passed. Packaged build remains unverified. Ground remains the current flat board with GroundHeightOffset=20; arbitrary slope projection is outside this milestone.

Validation script and report: Saved/medium_verify.py and Saved/medium_validation.json. Pre-change assets backed up in Saved/MediumScatterBackup. Fences remain separate work.
