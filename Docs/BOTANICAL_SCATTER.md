# Flowers, mushrooms and crop fields

Implemented in BP_BoardNaturalScatter. Andrei-Constantin owns the PCG / technical-art system; Kenney Scatter provides development-placeholder meshes.

Wild plants: purple, red and yellow flowers plus red and tan mushrooms. Each land tile has independent flower and mushroom patch chances. They may mix with grass or occupy open ground, but are excluded from roads, rivers, reserved fields and physical prop footprints. They do not force a patch onto every tile. WildPlant settings and seed are independent of grass and medium props.

Crop fields: corn, carrots, turnips, pumpkins and wheat. Crop hexes form one connected cluster of 1–3 edge-adjacent land hexes per board. Each hex receives exactly one species, regular lightly jittered rows and an inset soil patch. Species may differ between neighbouring fields. Planning runs after terrain/river generation and before trees/buildings. Reserved IDs prevent trees, houses, medium props, grass and wild plants from occupying the field. Nearby natural scatter respects the field boundary. Plants use mesh bounds and pivot compensation; crop bases sit on the soil surface, 0.6 units above the current ground.

Use Rebuild Natural Scatter after changing settings. It requests a complete environment rebuild so crop reservations and large props remain coordinated. This preserves the board route graph. Old Rebuild Grass / Clear Grass editor buttons are hidden; the functions remain for existing automatic hooks. Clear Natural Scatter removes all natural instances. Existing board regeneration and environment clearing continue to update the natural scatter automatically.

Controls in Natural Scatter | Crop Fields: CropsEnabled, CropHexChance, MaxCropHexes (bounded 0â€“8), CropSeedOffset, CropRowSpacing, CropEdgeInset and CropSizeMultiplier. Controls in Natural Scatter | Flowers and Mushrooms: WildPlantsEnabled, FlowerPatchChance, MushroomPatchChance, WildSeedOffset and WildPatchRadius. Crop planning starts from a seeded eligible anchor and only adds tiles sharing an edge with the existing cluster. A seeded target chooses 1–3 fields, with three bounded passes allowing neighbours earlier in the tile order to join. CropHexChance is retired and hidden. Random streams are separate for crop planning/rows, wild plants, grass and medium props.

Validation: seeds 4, 12, 18 and 206 passed repeatability, one-species-per-field, soil/plant counts, supported bases, road/water/field boundaries, prop clearance, independent wild seed, disabled categories and complete clear/rebuild. Play-mode regeneration and clear/rebuild passed. Seed 206 has four fields (two turnip, one carrot and one corn), 189 crops, 105 flowers and 37 mushrooms. Packaged-build testing is still outstanding; ground support assumes the current flat board.

Saved/botanical_validation.json contains counts. Saved/botanical_validate.py and botanical_play_check.py contain verification scripts. Pre-change assets are backed up in Saved/BotanicalBackup. Runtime placement uses only Blueprint graphs and instanced meshes; Python is an editor-authoring tool.

Cluster update: twenty board generations passed 1–3 count, edge connectivity and repeatability checks. Report: Saved/crop_cluster_validation.json. Historical counts above describe the earlier unclustered planner.

