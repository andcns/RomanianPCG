# Board navigation

Open **Lvl_TopDown** and press **Play**. Click a floating arrow to take one turn. The pawn follows the road to that stop, then the next choices appear. The finish has no outgoing choices.

The board navigation GameMode reuses the top-down pawn and camera. It reads the existing `GetBoardData` snapshot and listens for `OnBoardGenerated`. Start, finish and junctions become mandatory gameplay stops. The navigation graph then places intermediate stops by distance along connected road paths. Node IDs are scoped to the generated board and depend on the board seed, dimensions and navigation settings.

## Tuning and debugging

Find **Board Navigation** in **Project Settings**. The defaults target 16 moves within a typical 12–20 range, with four turns per travel day. Minimum and maximum node spacing are in centimetres. The board camera pulls back to frame a full hop using the maximum spacing. Junctions and distinct routes take priority when spacing and pacing conflict. The editor log gives the shortest, longest and mean route lengths for each generated board. Run `BoardNavDebug` in the Play console to show node IDs, directed connections and move counts.

The project now has a small native gameplay module. To rebuild on Windows, install the Visual Studio C++ tools and a Windows 11 SDK, then build the **RomanianPCGEditor** target. The existing board and environment generators run as Blueprints.

## Blueprint integration

In the board map, get the player controller and cast to **Board Navigation Controller**. Bind to the following events. If you bind after initial generation, query **Is Navigation Ready** and **Get Current Node ID** for the current state.

| Event | Data |
| --- | --- |
| On Navigation Ready | Current node (start or restored) and board seed |
| On Node Selected | Accepted destination |
| On Pawn Arrived | Destination after travel |
| On Turn Consumed | Destination, completed moves, day and turn of day |
| On Finish Reached | Finish node |

Each node carries a world position and ID. Junctions and endpoints also carry their original tile ID. Keep encounter data in the gameplay layer and key it to the generated node IDs. The controller exposes the current turn, the legal destinations and the graph's outgoing node IDs.

For repeatable PIE validation, start Play on the board and execute `Tools/validate_board_navigation.py` in Unreal's Python console. It writes `Saved/BoardValidation/navigation.json`.

The project uses a four-million-iteration Blueprint budget to allow the existing scatter Blueprints to complete when the board is rebuilt on return.

## Graveyard transition prototype

The first stop after Start has Blueprint **Node Type = Graveyard** when **Enable Graveyard Encounter** is on in Project Settings → Board Navigation. Arrival spends the travel turn, then opens the graveyard. The existing graveyard generator rebuilds from a fresh encounter seed and the walking pawn starts at its authored entrance.

Walk up to the authored exit gate to return. **Can Exit Graveyard** currently always returns true. The board rebuilds from its saved seed and restores the encounter node, turn count and pawn facing, so the next board action continues the run. Opening the graveyard map directly still uses its preview GameMode.

For the round-trip smoke test, open the board map and run `Tools/validate_graveyard_transition.py` from the Unreal Python console. It starts and stops its own PIE session and writes `Saved/BoardValidation/graveyard-transition.json`.
