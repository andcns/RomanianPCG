# Natural grass scatter

BP_BoardNaturalScatter is placed in Lvl_TopDown and references BP_BoardEnvironmentGenerator. RebuildGrass and ClearGrass are editor buttons. Environment rebuild refreshes grass after the final terrain, trees and buildings; environment clear clears grass too. Runtime generation uses Blueprint graphs and two ISM components, without Python or Tick.

Grass uses grass_large and grass_leafsLarge from Kenney Scatter. The independent seeded stream controls position, scale, yaw and variant. A continuous layered spatial field varies density across tile boundaries. Internal land edges have no inset; road, river and outer edges retain a conservative footprint margin. Existing tree trunks and building footprints are cached for clearance. Grass has no collision or navigation effect.

Artist controls: AttemptsPerTile (bounded to 100), BaseCoverage, ClusterStrength, PatchSize, MinScale, MaxScale, BoundaryClearance, BuildingClearance, GroundHeightOffset, SeedOffset, Enabled. Select Board Natural Scatter, change settings, then Rebuild Grass. GroundHeightOffset=20 matches the current flat board surfaces. This milestone does not project onto arbitrary sloped terrain. Road and river exclusion uses full logical tile footprints.

Validation: seeds 4, 12, 18 and 42; exact automatic/manual repeatability; zero road/water placements; supported mesh bases; obstacle and exterior clearance; internal-edge coverage; clear/rebuild and disabled-state checks. Counts: 1017, 821, 1192 and 835 respectively. The candidate cap avoids the Blueprint loop limit encountered at 240 attempts. Packaged-build verification remains outstanding.

Ownership: Andrei-Constantin, PCG / technical art. Kenney assets are development placeholders. Fences, rocks and logs are separate future work.
