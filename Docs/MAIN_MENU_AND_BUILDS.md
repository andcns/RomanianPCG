# Main menu and Windows playtest builds

The packaged game starts in `/Game/RomanianPCG/Maps/LVL_MainMenu`. The editor
continues to open `Lvl_TopDown` for board authoring.

- **New Run** starts the existing board flow with a fresh random seed. It resets
  run progress and resources through the existing `RunSeed` level option.
- **Quit** exits the game. In Play In Editor, it ends the play session.
- Mouse, Tab/arrow navigation and Enter work with the buttons. Escape quits from
  the menu. Starting a run disables both buttons to prevent duplicate travel.
- The menu level contains no board generator or gameplay pawn.

## Art and implementation

The first-pass title is **Romanian PCG**. The menu reuses the project's existing
`dayPattern` texture with a dark green and parchment palette. No new external art
or fonts were added.

`MainMenu.h/.cpp` contain the menu widget, controller and menu-only game mode.
The menu level assigns that game mode. Its widget is built in native Slate;
layout, labels and colours currently live in `MainMenu.cpp`.

## Build a Windows playtest

Close Unreal Editor first. From the repository root in PowerShell:

```powershell
.\Tools\BuildPlaytest.ps1
```

This builds a **Development** Windows package, cooks the menu, board and graveyard
maps, includes prerequisites, and archives into a new timestamped folder under
`../Builds/`. Existing output directories are rejected rather than overwritten.
Logs are written to `RomanianPCG/Saved/BuildLogs/`.
Compilation uses the standard local compiler with two parallel actions to limit
memory use and avoid the build-accelerator stall seen during this playtest build.

Optional parameters:

```powershell
.\Tools\BuildPlaytest.ps1 -Configuration Shipping
.\Tools\BuildPlaytest.ps1 -OutputDirectory 'D:\Playtests\RomanianPCG-NewMenu'
```

Unreal Engine 5.8, Visual Studio C++ tools and a Windows SDK must be installed.
Use `-EngineRoot` if the engine is installed outside the script's default path.
Share the entire packaged **Windows** directory, not the executable alone.

## Menu verification

Load `LVL_MainMenu` in Unreal Editor and execute
`Tools/validate_main_menu.py` through the Python console/editor scripting tools.
The test runs two New Run cycles and writes
`Saved/BoardValidation/main-menu.json`. It checks idle menu state, no menu pawn
or board generation, duplicate-start protection, fresh seeds, reset progress,
starting Food/Bani, a navigable board, and menu removal after level travel.

The Windows package also needs a visual check of the menu, a New Run click and
a Quit click. Packaging success alone does not verify those controls.

## Verified 12 November 2026

Editor and Windows Development game compilation passed. Full Windows cook, stage
and archive passed with ExitCode 0. Menu integration checks passed two fresh
runs (seeds 259711399 and 1373313391), zero moves/time and Food 30/Bani 10.
Packaged mouse tests confirmed New Run opens a playable board and Quit exits.
The final package starts at the menu with no startup warnings or errors.

Latest build: `D:\RomanianPCG\Builds\RomanianPCG-2026-11-12-124734\Windows`.
After manual dismissal of the Windows firewall prompt, packaged keyboard checks
passed: Escape exited cleanly, and Enter started a fresh playable board (seed
487770048, Food 30/Bani 10). Existing Blueprint comment NodeGuid and preferred
MSVC version warnings remain; unrelated assets were not resaved.

No commit or push was performed.