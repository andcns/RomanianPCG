# RomanianPCG

Romanian countryside procedural puzzle adventure, built with Unreal Engine 5.8.
Jam target: GitHub Game Off 2026, 1 December 2026.

No combat. Challenges use folklore knowledge, preparation, weather, time,
resources and route choices. PCG recombines authored rules and validates results.

## Open the project

1. Install Unreal Engine **5.8.4** and Git with Git LFS. Use the same engine patch across the team.
2. Clone the repository. From the repository root, run `git lfs install --local` and `git lfs pull`.
3. Open `RomanianPCG/RomanianPCG.uproject`.
4. The startup map is `Content/TopDown/Lvl_TopDown.umap`. Press Play and click the floating arrows to travel the board.

The project uses Unreal's **Top Down Blueprint template**. Its movement and
characters are placeholders for biome exploration. `BP_BoardGenerator` now builds
an 8 x 8 stone hex board with seeded edge endpoints, a bending main route,
branches that split and rejoin, matching road meshes and validated data for gameplay and scatter. Board navigation uses the generated roads to place gameplay stops and advance travel turns. See [board navigation](Docs/BOARD_NAVIGATION.md) for controls, settings and Blueprint events.

See the [board system README](Docs/BOARD_README.md) for controls, generation flow,
tile/edge data usage and repeatable validation. The [data handoff guide](Docs/BOARD_DATA_HANDOFF.md)
describes the public Blueprint accessors and generation-complete event.

The board and environment generators run in Blueprints. Building the native navigation module requires the Visual Studio C++ tools and a Windows SDK.

The packaged game starts at the main menu with **New Run** and **Quit**. See
[main menu and Windows builds](Docs/MAIN_MENU_AND_BUILDS.md) for packaging instructions.

## Repository layout

```text
Repo/
  .gitattributes              Git LFS and text rules
  .gitignore                  Generated-file exclusions
  README.md
  Docs/                       Workflow, ownership and asset credits
  Tools/                      Optional editor validation scripts
  RomanianPCG/
    RomanianPCG.uproject
    Config/                   Shared Unreal settings
    Content/
      TopDown/                Template gameplay, input and startup map
      Characters/             Template mannequin assets
      LevelPrototyping/       Template blockout meshes and materials
      Cursor/                 Existing cursor assets
      __ExternalActors__/     Unreal map actors; keep tracked
      __ExternalObjects__/    Unreal map objects; keep tracked
      RomanianPCG/            Our Board, Encounters, Biomes, PCG, Art, Audio, UI, Data and Maps
    SourceArt/                Authored art/audio source files
```

Keep Unreal asset paths stable: move or rename assets through the editor so
references can be repaired. Keep template content in its existing folders and
put new game-specific assets under `Content/RomanianPCG/`.

`Saved/`, `Intermediate/`, `DerivedDataCache/`, generated `Binaries/` and local
developer scratch content are ignored. Authored `Build/` settings, map data,
plugin source and external map actors/objects remain tracked. Lower-case binary
extensions are covered by LFS. Packaged builds go outside the source repository.

## Provisional responsibility plan

These are planning roles, not verified contribution credits. Confirm actual contributors before publishing the jam submission.

| Person | Responsibility |
| --- | --- |
| Andrei-Constantin | Art direction, environment art, PCG, modular kits, materials, technical-art Blueprints, portfolio |
| Abi | Core gameplay, board/run logic, interactions, game state, saving/progression |
| Robert | Gameplay systems, procedural integration and supporting tools |
| Vlad | Music, sound design, atmosphere and audio implementation |

## First milestone — Must Have

One complete short run: generated board, branching routes, dialogue and modifier
encounters, basic resources/inventory, and one playable biome with a folklore
puzzle affected by weather. Validate solvability and reproducible seeds.
Extra biomes and deeper progression are Post-Jam until that loop works.

## GitHub Desktop

Add the existing repository at **`D:\RomanianPCG\Repo`**, not the nested Unreal
project folder. Review Changes on the intended feature branch, commit the
related assets and documentation together, then Push origin.
Generated caches should not appear in Changes. Normal art, map and Blueprint
files are stored through LFS. See [team workflow](Docs/WORKFLOW.md).

## Visibility and credits

Private during development. Review the published jam rules, team agreement and
asset redistribution permissions before making source public. This repository
does not grant an open-source licence. See [asset credits](Docs/ASSET_CREDITS.md).
