# Main menu and Windows playtest builds

The packaged game starts in `/Game/RomanianPCG/Maps/LVL_MainMenu`. The editor
continues to open `Lvl_TopDown` for board authoring.

- **New Journey** starts a fresh procedural run, including the first launch. It avoids the tutorial and current run seeds.
- **Tutorial** always starts the locked seed **175** and its three authored weather tracks. It is available on every menu visit and resets through the same production `RunSeed` path.
- **Settings** opens Display (Fullscreen/Borderless/Windowed), Quality (Low/Medium/High/Epic/Cinematic) and Frame limit (30/60/120/Unlimited). **Apply** uses Unreal's existing user settings and saves them; **Back/Escape** discards the draft. Custom quality settings are preserved unless the quality control is changed.
- **Quit** exits the game; in Play In Editor it ends the play session.
- Mouse, Tab/arrow navigation and Enter select buttons. Escape returns from Settings or quits from the main panel. Starting either journey disables the menu to prevent duplicate travel.
- The menu level contains no board generator or gameplay pawn. No tutorial popup or in-game tutorial UI is added.

The previous automatic-first-run selector and `StartedPresetV1` preference are removed. An existing value in an old user INI is ignored; no preference migration is required. The menu uses the same existing pattern texture and visual style.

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
The current test runs **New Journey → Tutorial → Tutorial → New Journey**, plus Settings draft/cancel/apply. It writes `Saved/BoardValidation/main-menu.json` and checks that first-run journeys are procedural, repeated tutorials have identical starting state/forecast, resources and equipment reset normally, and duplicate starts cannot override the selected choice. Launch this validator only in a disposable editor, with saved user settings backed up/restored when testing Apply.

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
## Verified 17 November 2026

The permanent menu passed **53 integration checks** across four journeys. Explicit tutorial start, complete routes through one and two Graveyards, replay and subsequent procedural New Journey passed **312 live progression checks**. Both panels were rendered and visually inspected at 1280×720. Editor and Shipping targets compiled; no new packaged cook or physical-input submission test is claimed.

See [menu/performance cleanup report](MENU_PERFORMANCE_CLEANUP.md) for exact changes, measurements, known historical validator failures and remaining release checks.

![Permanent menu](Evidence/MenuPerformance/menu-four-options.png)
