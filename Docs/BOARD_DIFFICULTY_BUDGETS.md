# Generated difficulty, extendable deadlines and remaining-route assessment

11 November 2026, rules version **4**. Current baseline: `483449e44aa0b1518560cfac6e60378c78e09696` on `dev/gameLoop`. [Food economy](FOOD_ECONOMY.md) defines movement and rumour transactions. Evidence for older versions under `Evidence/DifficultyBudgets/` and `Evidence/FoodEconomy/` is historical; version 4 initial results are under `Evidence/PrePlaytest/`, and current results under `Evidence/FinalGameplayPass/`. See [final gameplay pass](FINAL_PRE_PLAYTEST_GAMEPLAY_PASS.md).

## Initial certification

Before navigation is ready, solve for the cheapest complete forward journey using actual generated terrain, departure phase/weather, starting Food, insufficient-Food penalties, unclaimed Food rewards and explicit paid-rumour alternatives. Use the best valid route, rather than the worst route or worst hypothetical weather.

```text
C = cheapest valid complete journey time
M = moves on that journey
InitialDeadline = C + BudgetLeewayMoves × ceil(C / M)
BudgetLeewayMoves = 2 by default
```

Costs are integer time units; each day contains twelve units. There is no whole-day rounding or padding to force a minimum duration. A starting certificate requires no optional recovery. It records its node sequence and paid-rumour decisions as developer proof data, never as a player solution overlay.

| Automatic class | Initial allowance |
|---|---|
| Easy | 3–5 days |
| Medium | Over 5, up to 8 days |
| Hard | Over 8, up to 12 days |

Exactly five days is Easy; exactly eight is Medium. Efficient play can finish sooner. There is no difficulty selector or pre-run difficulty label; the existing in-run HUD describes the active journey.

Generation keeps the existing bounded terrain-assignment retries and two authored fallbacks. Roads, geometry, node types, weather and explicit overrides stay fixed during terrain retries. Assignments too expensive or too trivial for the bands are re-authored and certified again; an impossible board is rejected. No new layout or Graveyard generation rules are introduced.

## Initial versus earned time

The authoritative GameInstance state stores:

```text
InitialDeadline        // generated once, never changed during the run
EarnedTimeExtension    // cumulative earned units, initially zero
CurrentDeadline = InitialDeadline + EarnedTimeExtension
RemainingTime = max(0, CurrentDeadline - ElapsedTimeUnits)
```

`TryGrantAdditionalDays(Days, SourceEventID)` is an atomic active-run transaction. It rejects non-positive amounts, empty/overlong IDs, duplicate grant IDs and arithmetic/allocation overflow. A day adds exactly **12 units**. A technical maximum calendar length of 36,500 days bounds forecast allocation; it does not alter the 3–12-day initial generation limits. A terminal run cannot be revived.

The event is recorded with source ID, node, amount, elapsed time and Food snapshot. Its source ID must identify the authored event instance, not a fresh ID generated on map re-entry. Duplicate attempts leave all state unchanged. Difficulty, original certificate, initial cost and initial leeway remain unchanged. Win/loss, movement budget checks and HUD time use CurrentDeadline. The extended run is permitted to exceed twelve days without becoming a different initial class.

Development console command **`BoardGrantDay`** grants one day with a deterministic debug source ID based on recorded transaction count. It has no effect in Shipping and has no player-facing button. The traveller recovery offer now uses this same authoritative grant API for one additional day, paid with Food; debug grants remain separate.

## Frozen and extended weather

The existing authored five-day clusters remain: early Clear/Rain, middle clusters introducing Heavy Fog, later clusters with stronger fog pressure. Weather is seeded before initial certification and never depends on the generated deadline. It stays fixed while inside the Graveyard.

`EnsureForecast` appends deterministic complete blocks only when a grant or a private planning projection needs later days. It never replaces existing days, changes weather probabilities or rerolls departure conditions. Additional time changes the deadline, not any already committed board fact.

## Remaining-run viability

`UBoardRunSubsystem::AssessRemaining()` reuses `FBoardRunRules::FindCheapestRoute` from the **current node**, with current Food, elapsed time, pending rumour decision, unclaimed rewards and forward navigation. Both initial and remaining planning call the same `QuoteMove`, `Arrive` and `ResolveRumor` rules as play.

The solver simulates resource/time state along each candidate route, including alternative rumour decisions. Sorted outgoing IDs, pay-before-decline ordering, then lowest final elapsed time and fewer moves define deterministic ties. Visited nodes cannot be revisited or pay out again. No simple hop-count or geometric shortest-path estimate substitutes for the simulation.

To measure a deficit, the assessment uses a **private copy** with a sufficient bounded search horizon. It can project a route whose cost exceeds the real current deadline. This neither awards time nor changes the real forecast/state. Results:

- `bEvaluationSucceeded`: the exact bounded evaluation found a complete route.
- `CheapestRemainingTime`: minimum additional time from the current state, including a pending decision.
- `RemainingTime`: current authoritative allowance left.
- `TimeSlack = RemainingTime - CheapestRemainingTime`.
- `CanFinishWithoutRecovery = TimeSlack >= 0`.
- `TimeDeficit = max(0, -TimeSlack)`.

Search is bounded to 512 nodes and 100,000 visited states. Invalid/oversized/bound-exceeded graphs and expired runs report an unknown assessment (`bEvaluationSucceeded == false`, cost -1); callers must not interpret unknown as proof of impossibility. A succeeded run reports zero remaining cost. Default generated boards remain within the verified bounds.

## Minimal adaptive-event input

`AssessRecovery()` returns Healthy, LowSlack, NeedsRecovery or Unknown plus a reproducible DecisionSeed. LowSlack means at most one typical certified move of margin; a positive deficit means NeedsRecovery. The seed incorporates run seed/version, assignment, current resources/time/deadlines, pending decision, visited and learned IDs, and recorded transaction data. It uses fixed integer hashing, never process hashes, timestamps or random GUIDs.

The final pass uses this assessment at completed board decision points for one optional traveller offer: Healthy 0%, LowSlack 20%, NeedsRecovery 60%, Unknown 0%. Offered/resolved state and checked decision nodes persist, so neither map return nor popup removal can reroll an offer. The separate event stream never rerolls established weather. Acceptance atomically exchanges the full authored Food price (default 6) for one day; decline is free. At most one offer is allowed, including declined offers. This never guarantees recovery or victory and is not required by initial certification. Poor decisions can still make the journey impossible within its current deadline. Board roads/terrain, visited outcomes and learned information remain frozen; no committed fact is silently rewritten. No exact solvability or hidden route cost appears in the player HUD.

## Validation and scope

See [final gameplay pass](FINAL_PRE_PLAYTEST_GAMEPLAY_PASS.md) and its evidence for actual build/test results, changed files, editor status, limitations and the manual checklist. Historical version 2/3 balance counts are not evidence for the current economy.

Persistence is across in-session map transitions, not a disk save format. Replay requires the same geometry/navigation revision, frozen tuning and recorded player/event inputs; a seed alone does not replay arbitrary external choices or day grants. Encounter puzzle costs/results are still excluded. Future mandatory interactions must be added to the shared transitions and certificate before claiming those runs are solvable.
