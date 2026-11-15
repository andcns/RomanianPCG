# Batch A — environmental metadata and travel equipment

Starting repository: `D:/RomanianPCG/Repo`, branch `dev/lore&travelSystem`,
`ad74f92d8c5b7caa46495aa69e7572bec3110bd4` (also verified on the remote branch and main).
This batch adds no inventory, folklore resolver, item rewards or additional-day equipment effects.
No commit is authorized by this task.

## Implemented contract

`UBoardRunSubsystem` remains the run owner. Preview and commitment call the existing
`FBoardRunRules::QuoteMove`; certification and route assessment use that same function.
The authored destination terrain × departure weather × departure phase lookup remains unchanged.

1. Read the authored base cost.
2. Subtract eligible equipment reductions and clamp the adjusted base to at least 1.
3. Required Food is three times the adjusted base.
4. Enough Food: adjusted base time and the full required Food.
5. Insufficient Food, including a positive balance below the requirement: twice the adjusted base time and zero Food spent.
6. Rest always costs one time unit and zero Food, with no equipment reduction.

There is no extra general weather penalty. One time unit is two hours.

| Equipment | Condition | Requested base-time reduction |
|---|---|---:|
| Boots | Rain and Forest/Marshland | 1 |
| Staff | Farm Fields/Hills/Marshland | 1 |
| Staff with Boots | Rain and Marshland | Staff reduction becomes 2; Boots still contributes 1 |
| Lantern | Heavy Fog, every non-Rest terrain | 1 |

The quote exposes `AuthoredBaseTimeCost`, `EquipmentReduction` (requested, before
clamping), adjusted `BaseTimeCost`, `TimeCost`, `FoodCost`, `EquipmentSnapshot` and
literal `EquipmentExplanation`. History captures this breakdown at commitment.
The existing pending-arrival snapshot applies it exactly once. Changing flags during
a committed move is refused. A cancelled movement retains the current debug flags.

## Environmental metadata

Native gameplay tags are `Environment.Rest`, `Environment.Farm`, `Environment.Hills`,
`Environment.MountainPath`, `Environment.Marshland`, `Environment.Forest` and
`Environment.BurialGround`. The final assigned terrain contributes its tag; the
current Graveyard Encounter contributes BurialGround as an additional tag.
Assignment happens after all existing terrain fallbacks. It consumes no random stream.

`bBeforeCrossroads` is true only for the current playable Encounter type (Graveyard)
with exactly one outgoing gameplay link whose direct destination has two or three
distinct valid outgoing Gameplay NodeIDs. The junction itself does not qualify merely
because it branches. The rule does not skip intermediate navigation stops, infer tile
neighbours or use `AnchorTileID`. Rumour and Travel nodes are not treated as Encounters.
Invalid junction destinations fail closed.

Primary terrain still determines travel prices. Tags and crossroads metadata have no
folklore consequences in Batch A. The board and environment generators are unchanged.

## Debugging

In an active idle PIE run, use the console command:

```text
Board.TravelEquipment 1 0 0
```

Arguments are Boots, Staff, Lantern; each must be `0` or `1`.

```text
Board.TravelEquipment 0 1 0   // Staff only
Board.TravelEquipment 1 1 0   // Boots + Staff
Board.TravelEquipment 0 0 1   // Lantern only
Board.TravelEquipment 0 0 0   // No equipment
Log LogBoardRun Verbose      // Commitment price breakdown in Output Log
```

Enter only the command before each `//` explanation. Blueprint/Python can call
`DebugSetTravelEquipment(Boots, Staff, Lantern)` on the game-instance BoardRunSubsystem.
It returns false without changes during committed movement, pending paid rumour or
recovery decisions, an uninitialized run or a finished/expired run. Development flags
persist across board/Graveyard transitions and reset on a new run/replay. The console
command is excluded from Shipping and the setter returns false in Shipping.

Inspect `GetNavigationNodes()` for `EnvironmentalTags` and `bBeforeCrossroads`.
Use `GetMoveQuote(Terrain)` or `GetDestinationMoveQuote(GameplayNodeID)` for prices.
Boots have no effect in Clear or Heavy Fog; Staff has no effect on Forest/Mountain Path;
Lantern has no effect outside Heavy Fog. A matched rule may produce a smaller effective
reduction when the adjusted base reaches the minimum of one.

## Certification and limits

Generation certification starts with no debug equipment, preserving the existing
no-equipment certificate, deadline and assignment. Active route assessments include
the current flags through the shared quote function. Equipment can change arrival
phase/day, which can change later authored prices: the no-equipment certificate is
not a proof that every equipment setting or route choice wins. No separate simplified
cost model or weather penalty was added.

Gameplay terrain metadata can still differ from decorative board visuals. This batch
does not repair that existing mismatch. No packaged build, performance, audio or
full visual art review is implied by headless PIE tests.

## Verification

See the task report for exact results and evidence paths. The new native tests cover
every terrain × weather × phase × equipment mask × Food threshold combination, the
clamp, midnight, metadata adjacency/fallbacks, shared certification pricing and
commit-time history. `Tools/validate_travel_equipment.py` runs a disposable fresh PIE
fixture with constant test forecasts, normal authored cost rows and extended test
deadlines; it restores its transient settings and saves no assets.

The older full-run validator needed test-only recovery-decline and iris-wait handling.
The older turn-resolution validator's real-time duration assertion needs a paced
headless run (`-ExecCmds="t.MaxFPS 60"`) and a three-second initial PIE warm-up so the
map-loading frame delta is excluded from the measured presentation. These are validation limitations, not changes
to the game's travel or Graveyard systems.

Andrei retains PCG/technical-art ownership; Abi and Robert retain gameplay/programming
ownership. This integration changes no ownership or team credits.
