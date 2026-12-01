# A Random Road Home

*A short procedural journey through the Romanian countryside.*

**GitHub Game Off 2026 — SHIFT | Windows | Unreal Engine 5.8**

🎮 **[Play / download on itch.io](https://andcns.itch.io/a-random-road-home)**

You are a traveller stranded in rural Romania in the 1990s. With no GPS and little time to spare, you need to find your way back to your hosts. Your route is uncertain, supplies are limited, and the locals know stories worth listening to.

**A Random Road Home** is a non-combat board-game adventure about planning a journey, preparing for bad conditions, and discovering fragments of Romanian folklore along the way.

## Why I made it

I started this project for GitHub Game Off 2026, whose theme is **SHIFT**. I wanted the shift to be more than a visual gimmick: to change how a player understands and experiences the same journey.

On the board, you see the countryside from above and make strategic decisions about roads, time, food, weather, and equipment. At an encounter, the perspective shifts into a third-person location that you explore yourself. The board is about **planning**; the biome is about **being there**.

It is also a technical-art experiment. I wanted to use procedural generation to assemble readable, varied environments from authored rules, without letting random placement decide the game's mechanics. The roads, terrain and points of interest are generated around a deterministic game state; the environment visualises decisions that the underlying systems already made.

I chose rural Romania because it is part of my background and offers a setting rarely explored in games. The light folklore elements are intended as local stories and things to learn about, not as combat encounters or a Dracula-themed horror game. The simple story — getting home before time runs out — gives those systems a human reason to exist.

## What you do

- **Choose your route.** Travel across a seeded, branching hex-board road network. Each move costs time, and conditions affect the price of a journey.
- **Manage your supplies.** Balance Food, Bani, limited equipment slots, and the deadline. Preparation matters more than upgrades.
- **Watch the weather.** Clear skies, rain and heavy fog change the conditions of travel and the atmosphere of the world.
- **Listen to local knowledge.** Villager conversations and folklore clues can help you decide how to travel and what to carry.
- **Explore an encounter.** Shift from the isometric board to a third-person Graveyard biome. Find the clue, reproduce a four-note bell melody, open the gates, and return to the board.
- **Reach home.** Your route, resources and decisions determine whether you make it back in time.

There is **no combat**. The challenge is navigation, observation, preparation and a small authored puzzle.

## Procedural approach

The project uses a seeded 8 × 8 hex board with a branching, road-connected route. Gameplay nodes, travel costs and outcomes belong to the board's authoritative data; PCG places the corresponding terrain, paths, vegetation, fences and landmarks around those facts. This keeps the rules reproducible while letting each route look different.

The Graveyard encounter has eight layout variants and shares the board's weather and time-of-day conditions. The intended contrast is between a distant, strategic view and an immediate, atmospheric one.

## Project status

**Game Off 2026 jam build / playable prototype (December 2026).**

The current Windows build contains the board-to-Graveyard loop, travel economy, weather, equipment, villagers, the bell puzzle, and win/loss outcomes. This is a jam-scale prototype, **not a finished commercial release**. Art direction, lighting, audio, visual clarity, encounter variety and balancing are areas for future iteration.

I plan to evaluate it through playtesting before deciding how far to develop it beyond the jam. Future features discussed during development are not promises for this release.

## Play the game

The packaged Windows version is available on **[A Random Road Home's itch.io page](https://andcns.itch.io/a-random-road-home)**. Download the ZIP, extract the **entire** folder, and run `A Random Road Home.exe`. Keep the `Engine` and `RomanianPCG` subfolders alongside the launcher. Windows may show an unsigned-app warning for this independent jam build.

Source code is here for the Game Off submission and technical review; most players should use the packaged download.

## Development and authorship

**Andrei-Constantin Purcăreață** — game concept and direction; core mechanics and progression design; item roles and interactions; weather as a gameplay system; procedural-generation goals and rules; art direction, environment assembly, technical art, materials, scene composition; original church and bell-tower models; testing and iteration.

**AI-assisted implementation:** A substantial amount of the Unreal C++, Blueprint integration, tooling and implementation code was developed with AI assistance, under my direction. I designed the gameplay intentions, system constraints and PCG purpose, made the creative/technical decisions, reviewed results in the editor and iterated through playtests. I do not present AI-generated implementation as entirely hand-written code. This project reflects my design and technical-art work as well as AI-assisted engineering.

**Vlad Popescu** — contributed original audio material. Other music and sound effects also use material sourced from Pixabay; see credits below.

## Asset and audio credits

The game combines original work with credited third-party resources:

| Area | Source |
| --- | --- |
| Hex-board and modular environment assets | [Kenney — Hexagon Kit](https://kenney.nl/assets/hexagon-kit) |
| Forest and nature assets | [Kay Lousberg — KayKit Forest](https://kaylousberg.itch.io/kaykit-forest) |
| Graveyard / decorative assets | [Kay Lousberg — Halloween Bits](https://kaylousberg.itch.io/halloween-bits) |
| Additional modular assets | [Kay Lousberg — Block Bits](https://kaylousberg.itch.io/block-bits) |
| Base character | [Quaternius — Universal Base Characters](https://quaternius.com/packs/universalbasecharacters.html) |
| Character animations / motion | [Mixamo](https://www.mixamo.com/) |
| UI imagery | [PNG Wing](https://www.pngwing.com/) and [Parchment GUI on OpenGameArt](https://opengameart.org/content/parchment-gui) |
| Raw audio sources | [Pixabay](https://pixabay.com/) and original contributions by **Vlad Popescu** |
| Original 3D models | Church and bell tower by **Andrei-Constantin Purcăreață** |
| Engine and starter content | [Epic Games — Unreal Engine](https://www.unrealengine.com/) |

Credits identify sources; they do not relicense the original assets. Each asset remains governed by its creator's terms. Source availability in this repository does not imply permission to extract or redistribute third-party assets separately. For additional attribution and licensing notes, see [asset credits](Docs/ASSET_CREDITS.md).

## Open the Unreal project

1. Install **Unreal Engine 5.8.4**, Visual Studio C++ build tools/Windows SDK, and Git LFS.
2. Clone this repository, then run `git lfs install --local` and `git lfs pull` from its root.
3. Open `RomanianPCG/RomanianPCG.uproject`.
4. The project includes the board and Graveyard content under `RomanianPCG/Content/RomanianPCG/`. The board map is `Content/TopDown/Lvl_TopDown.umap`.

Implementation notes: [board navigation](Docs/BOARD_NAVIGATION.md) · [board systems](Docs/BOARD_README.md) · [data handoff](Docs/BOARD_DATA_HANDOFF.md) · [Windows packaging](Docs/MAIN_MENU_AND_BUILDS.md).

## Repository and licence

This repository is public to support the Game Off entry and inspection of the project's implementation. **No general open-source licence is granted** for the original project code or assets. Third-party materials have their own terms and may not be redistributed independently merely because they appear in this repository.

Built with Unreal Engine 5.8 for **GitHub Game Off 2026**.
