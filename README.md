# RomanianPCG

Romanian countryside procedural puzzle adventure for GitHub Game Off 2026.
Target deadline: 1 December 2026. No combat: challenges use folklore knowledge,
preparation, weather, time, resources and route choices.

## Open the project

1. Install Unreal Engine **5.8.3** and Git with Git LFS. All teammates should use the same engine patch.
2. Clone this repository, run `git lfs install --local`, then `git lfs pull`.
3. Open `RomanianPCG.uproject`. PCG, Modeling Tools and editor Python are enabled.

This is a Blueprint project with a simple prototype map, floor, lighting and player start.
No board generation or gameplay has been implemented yet. It needs no C++ compiler
until the programmers add a C++ module. Rendering starts with DX11, no Lumen,
no virtual shadow maps and no motion blur; this is a modest baseline for the retro art direction.
Art materials and visual treatment still need authoring.

## Structure

- `Content/RomanianPCG/`: Maps, Board, Encounters, Biomes, PCG, Art, Audio, UI and Data.
- `Config/`: shared project settings.
- `SourceArt/`: authored source files; binary art/audio files use LFS.
- `Docs/`: team workflow, ownership and asset credits.
- `Tools/`: editor setup scripts. Do not re-run the map bootstrap over authored work.

Generated caches, local editor settings and build output are ignored. Authored
Build settings, source plugin files and map build data remain tracked.
Use lower-case file extensions for the LFS patterns in this repository.

## First milestone — Must Have

Build one complete short run: generated board with branching routes, dialogue and
modifier encounters, basic inventory/resources, and one playable biome whose
folklore puzzle reacts to weather. Validate that every generated run is solvable.
Extra biomes and progression are Post-Jam until that loop works.

## Ownership

| Person | Responsibility |
| --- | --- |
| Andrei-Constantin | Art direction, environment, PCG, modular kits, materials, technical-art Blueprints, portfolio |
| Abi | Core gameplay, board/run logic, interactions, game state, saves/progression |
| Robert | Gameplay systems, procedural integration and supporting tools |
| Vlad | Music, sound design, atmosphere and audio implementation |

## Visibility

Private during development. Review third-party asset redistribution permissions
and team agreement before making source public. Check the published jam rules
before submission. No open-source licence is granted by this starter repository.

See [team workflow](Docs/WORKFLOW.md) and [asset credits](Docs/ASSET_CREDITS.md).
