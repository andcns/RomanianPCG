# Free folklore lessons and paid local route reports

Free Villager interactions retain the six authored folklore/preparation tutorials.
Paid interactions now sell factual information from the current seeded board,
remaining route graph, run clock, forecast, resources and equipped items.
Buying a report does not advance the free tutorial sequence.

Example exercised by a native fixture: after buying advice, four Farm Fields moves
lead into a Rain/Marshland journey on Day 2, five moves ahead. The report names the
route, departure day/phase/weather, and its shared travel quote: 16 hours / 24 Food.
At earlier progress on the same board the selected warning changes because the
Marshland leg is still Clear and a later Farm leg is affected by Rain instead.

The report says **one possible route**, rather than claiming every branch is
unavoidable. It looks up to six direct gameplay moves ahead, without skipping
stops. `PaidVillagerLookahead` is exposed under Board Navigation / Villager Advice,
clamped to 1..6. The immediate card still shows the two-stop preview; buying local
information reveals a more distant route/weather/cost relationship.

## Projection and persistence

- Generate once, only after a successful real payment. The Food price is already
  deducted when projecting, so a purchase that causes hunger is priced correctly.
- Search actual forward routes in sorted Gameplay NodeID order, bounded to six
  moves and 4096 explored states. Prefer a weather-affected journey, then the
  greatest shared movement time, weather premium, Food cost and shortest path.
  Equal remaining ties keep the first sorted route. No new RNG is consumed.
- Use shared `QuoteMove`, `Arrive`, and `ResolveFolklore` on copies. Equipment,
  rewards, hunger, Muma delay, terminal status, and Iele's zero-cost retreat plus
  paid re-entry follow existing rules. A route including retreat says so.
- Project departing immediately, keeping the purchased equipment snapshot,
  declining later paid advice (including its existing two-hour delay), and taking
  no optional waits/recovery offers. These assumptions appear in the popup.
  Different equipment/choices can change future timing; this is a conditional
  warning, not a reservation of future weather or cost.
- Use the run's deterministic calendar on state copies and stop when no forecast
  day exists, rather than silently substituting Clear. Simulated deadline
  extensions use the same shared seeded calendar rules. If no ordinary journey
  can be verified, provide a literal fallback instead of inventing rain or danger.
  If the search limit is reached, describe the selected route as a checked subset.
- Store reflected `FBoardVillagerAdvice` records in the authoritative run state:
  source node/seed/purchase progress/after-payment Food, target/path, departure
  conditions, quote, completion/retreat flags and immutable report text.
- UI and journey history read the stored report. Later progress, equipment swaps,
  board metadata restore and map transitions do not regenerate it. Replay clears
  reports and reconstructs identical facts for identical seed/purchase state.
- Existing paid-node knowledge IDs and transactions remain authoritative. Failed
  payments, preview, cancellation and decline create no report. Duplicate payment
  is rejected. Reports are not exposed before buying or after declining.
- Free lesson selection uses learned-node order excluding paid interaction events.
  The first free lesson remains Garlic, then Pelin, even after buying reports.

## Scope and files

Inspected HEAD `c048bcc38e51b2cd24942a0f18f5d6601a4fb4e7`, branch
`playtest02/hotfix`; existing uncommitted lore/cards/camera/tutorial work preserved.
Pre-edit Source, Tools, Docs, working-tree patch and status are backed up in the
chat workspace at `artifacts/paid-villagers-backup`. No commit or push.

Changed source (under `RomanianPCG/Source/RomanianPCG/`):

- `BoardNavigationTypes.h`: stored purchased report data.
- `BoardNavigationSettings.h`: bounded lookahead tuning.
- `BoardRunRules.h`, `BoardVillagerAdvice.cpp` (new): pure bounded projection.
- `BoardRunSubsystem.cpp`: generate/store after successful payment only.
- `BoardRunPresentation.h`, `BoardVillagerTutorial.cpp`: free lesson order and
  stored report lookup.
- `BoardRumorWidget.cpp`: distinct paid offer/reveal/decline; free tutorial retained.
- `BoardRunPresentation.cpp`: journey history preserves actual purchased reports.
- `BoardNodeDebugPresentation.cpp`, `BoardNodeCardTests.cpp`: paid card identifies
  the Food purchase as a route report.
- `BoardVillagerAdviceTests.cpp` (new): actual forecasting and transaction tests.

Other changed files: `Tools/validate_villager_tutorials.py`,
`Tools/validate_folklore_transition.py` (purchased-report round-trip coverage),
`Docs/VILLAGER_TUTORIALS.md`, this document, `Docs/Evidence/PaidVillagerReports/*`.

No travel economics, carrying/swap restrictions, foliage/geometry, folklore
eligibility/priority, puzzle, imported textures, Blueprint, map or Config changes.
The added state stores information; rule version and RNG domains are unchanged.

## Manual check and limits

1. Play `Lvl_TopDown` on a fresh run. Free villagers still immediately teach
   folklore lessons, without exchanging Food or adding conversation time.
2. At a paid villager read the local-report offer. Pay the authored Food price;
   confirm no extra time and a route/forecast report rather than a generic lesson.
3. Compare the named future terrain, route and departure forecast with the seeded
   board. Following its stated assumptions should reproduce the projected quote.
   Buying later advice or changing equipment can shift the forecast.
4. Continue travelling and open the journey report; the purchased facts should
   remain identical. On a fresh repeat of the same seed and purchase state they
   should be the same. Declining still costs two hours with no exchanged Food and
   reveals no report.

A report can select an ordinary dry journey when no weather premium is reachable,
or report that no ordinary journey is available near Finish. It does not fabricate
a special hazard merely to justify the authored price. The optional recovery
decision/puzzle choices are not predicted; no carrying/strategy optimizer is added.
The current game has no independent clock cost for walking around a biome; any
future authored puzzle consequence would require revisiting these assumptions.

Commit remains pending user approval.

## Validation

- Narrow pre-edit card baseline passed.
- UE 5.8 Development Editor build passed; existing engine Character.h deprecation
  warnings remain.
- All **29 native run tests passed**. New tests cover Rain/Marshland five moves
  ahead across midnight, progress-dependent selection, the six-move horizon,
  intermediate paid-interaction delay, hunger after payment, real equipment
  reductions, separate pending folklore time, Iele retreat/re-entry, real fork
  paths, fallback without a made-up hazard, replay, failed/duplicate payment,
  cancelled movement, untouched simulation state, and mixed paid/free lesson order.
- **355 focused PIE checks passed**: nine purchased reports, all six free lessons,
  hidden offer/decline details, actual seed/progress/path/calendar, exact unchanged
  Food/time transactions, saved journey facts, and identical report replay.
- **27 Graveyard PIE checks passed**: a report was purchased before an actual Muma
  encounter; its text and history survived entry/return unchanged, while the
  pending Muma delay also survived and was consumed once by the next real move.
- The full six-stop paid popup was rendered and checked for readability/no clipping.
- No Content/Config edits, no staging, no commit/push. All seven imported texture
  hashes match the preserved originals.

Fresh evidence: `Docs/Evidence/PaidVillagerReports/`.

Visual-preview cleanup: the editor saved its board actor on exit. Binary comparison
found only 36 metadata/identifier bytes changed; board data was identical. The
modified actor was backed up and the exact clean starting LFS object restored.
See Evidence/PaidVillagerReports/editor-actor-restoration.json. No final Content
delta remains.


Current wording: free lessons and paid advice are short preparation tips. Paid popups omit itineraries, exact departure dates and cost tables. The deterministic saved lookahead remains internal. See [SHORT_VILLAGER_TIPS.md](SHORT_VILLAGER_TIPS.md); earlier verbose examples are historical.
