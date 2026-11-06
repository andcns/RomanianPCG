# Board navigation

Open **Lvl_TopDown** and press **Play**. Each floating arrow shows its destination type. Click an arrow to take one turn. The pawn follows the road to that stop, then the next choices appear. The finish has no outgoing choices.

The board navigation GameMode reuses the top-down pawn and camera. It reads the existing `GetBoardData` snapshot and listens for `OnBoardGenerated`. Start, finish and junctions become mandatory gameplay stops. The navigation graph then places intermediate stops by distance along connected road paths. Node IDs are scoped to the generated board and depend on the board seed, dimensions and navigation settings.

The board pawn plays the mannequin forward-walk animation while it follows a road. At a stop it blends back to the idle in **ABP_Unarmed**. The board controller starts and stops the walk through the Animation Blueprint's **DefaultSlot**.

## Tuning and debugging

Find **Board Navigation** in **Project Settings**. The defaults target 16 moves within a typical 12–20 range, with four turns per travel day. Minimum and maximum node spacing are in centimetres. The board camera pulls back to frame a full hop using the maximum spacing. Junctions and distinct routes take priority when spacing and pacing conflict. The editor log gives the shortest, longest and mean route lengths for each generated board. Run `BoardNavDebug` in the Play console to show node IDs, directed connections and move counts.

The project now has a small native gameplay module. To rebuild on Windows, install the Visual Studio C++ tools and a Windows 11 SDK, then build the **RomanianPCGEditor** target. The existing board and environment generators run as Blueprints.

## Time budget

**Project Settings → Board Navigation → Time Budget** controls **Starting Days** (5) and **Turns Per Day** (4). The board HUD shows the days left, including the current day, and turns left in that day. Arrival at a node spends one turn. Finishing the current day's turns consumes a day and refills the next day's turns. A Rumor dismissal and time spent in the Graveyard leave the budget at its arrival value.

At zero days and zero turns, the board shows **Time is up** and restarts from Start with a fresh budget and a new board seed. Reaching Finish on the final available turn completes the run.

**Project Settings → Board Navigation → Board Generation → Randomize Seed On New Run** is on by default for Play and automatic restarts. Turn it off to play the placed generator's **Generation Seed** for repeatable debugging. Graveyard returns always restore the current run's seed.

## Bani and Food

The board panel shows **Bani** and **Food** below the time budget. **Project Settings → Board Navigation → Resources** sets the starting values (10 Bani and 5 Food). New runs reset to those values. Graveyard visits preserve the current amounts. Bani and Food change through explicit Blueprint adjustments.

In a board Blueprint, call **Get Board Resources** to read the amounts and **Adjust Board Resources** to apply signed changes. For example, pass Bani Delta **3** and Food Delta **−1** to grant 3 Bani and spend 1 Food. Values stop at zero. Bind **On Board Resources Changed** to refresh custom UI after an adjustment, and read the initial values from **Get Board Resources** on navigation readiness.

## Blueprint integration

In the board map, get the player controller and cast to **Board Navigation Controller**. Bind to the following events. If you bind after initial generation, query **Is Navigation Ready** and **Get Current Node ID** for the current state.

| Event | Data |
| --- | --- |
| On Navigation Ready | Current node (start or restored) and board seed |
| On Node Selected | Accepted destination |
| On Pawn Arrived | Destination after travel |
| On Turn Consumed | Destination, completed moves, day and turn of day, days and turns remaining |
| On Run Time Expired | Last destination and zero budget, before the restart |
| On Finish Reached | Finish node |

Each node carries a world position and ID. Junctions and endpoints also carry their original tile ID. Keep encounter data in the gameplay layer and key it to the generated node IDs. The controller exposes the current turn, the legal destinations and the graph's outgoing node IDs.

For repeatable PIE validation, start Play on the board and execute `Tools/validate_board_navigation.py` in Unreal's Python console. It writes `Saved/BoardValidation/navigation.json`.

The project uses a four-million-iteration Blueprint budget to allow the existing scatter Blueprints to complete when the board is rebuilt on return.

## Graveyard transition prototype

An **Encounter** stop opens the graveyard after the pawn arrives and spends the travel turn. The graveyard generator rebuilds from a fresh encounter seed and the walking pawn starts at its authored entrance. **Rumor** stops spend a turn and open a debug message. Click **Continue** to restore the route choices. Board selection stays locked while the message is open.

For a custom dialogue UI, create a Widget Blueprint with **Board Rumor Widget** as its parent and assign it in **Project Settings → Board Navigation → UI → Rumor Widget Class**. The widget receives **Rumor Node** before construction. Call **Close Rumor** from a response button when the conversation is complete.

Walk up to the authored exit gate to return. **Can Exit Graveyard** currently always returns true. The board rebuilds from its saved seed and restores the encounter node, turn count and pawn facing, so the next board action continues the run. Opening the graveyard map directly still uses its preview GameMode.

### Set generated node chances

Open **Edit → Project Settings → Board Navigation → Node Generation**. The UI branch sets **Travel 34**, **Rumor 33** and **Encounter 33** in project config for debugging. The native defaults are **Travel 70**, **Rumor 20** and **Encounter 10**. Each stop is rolled independently using the board seed. The weights are relative, so 2/1/1 gives chances of 50%/25%/25%. Zero excludes a type from generation. When all enabled weights are zero, generated stops use Travel. **Enable Graveyard Encounter** controls whether Encounter can be generated or assigned.

Play the board and run `BoardNavDebug` in the Unreal console to see the seed, each node's ID and type, and the road connections. To pin one stop, stop Play and add a row under **Encounters → Node Type Overrides** with its **Board Seed**, **Node ID** and desired **Node Type**. Start Play again to see the change. Other stops use the generated mix.

Start and Finish have fixed roles. Node IDs are tied to the seed, board dimensions and navigation spacing, so check them again after changing those settings.

For the round-trip smoke test, open the board map and run `Tools/validate_graveyard_transition.py` from the Unreal Python console. It starts and stops its own PIE session and writes `Saved/BoardValidation/graveyard-transition.json`.
