# Villager interactions — initial tutorial pass

> Current behavior: free villagers retain these lessons; paid villagers now sell seed/progress-specific local route/weather reports. Paid reports do not advance free lessons. See [PAID_VILLAGER_REPORTS.md](PAID_VILLAGER_REPORTS.md). The original paid-tutorial validation below is historical.

The former player-facing Rumour/Rumor labels now read **Villager interaction** in
the popup, node card, node labels, enum display name and journey report. Internal
`Rumor` identifiers, enum values and Blueprint APIs are preserved for compatibility.

Six authored lessons replace the churchyard placeholder text:

1. **Garlic and burial grounds:** equip Garlic before an Evening departure;
   seeded active Strigoi otherwise take up to 1 Food.
2. **Pelin and crossroads:** equip Pelin for active Iele at the actual
   two/three-choice crossroads; ordinary travel is paid and the retreat is free.
   Returning to the same node cannot reactivate Iele.
3. **Iron Cross and foggy forests:** Heavy Fog plus Forest and Afternoon/Evening;
   the Cross prevents Muma's pending four-hour non-Rest delay, which hunger does
   not multiply and Rest does not remove.
4. **Garlic and Pelin together:** both active entities plus both equipped items
   give +1 Food and +1 deadline day once; otherwise Strigoi takes priority.
5. **Prepare before you leave:** only the two equipped slots apply, and departure
   time/weather/equipment are frozen for the journey.
6. **Places and conditions:** environmental/topology eligibility differs from
   fixed presence and activation. Encounter nodes guarantee eligible presence;
   Travel nodes may have folklore. Rest, Villager interaction and Merchant roles
   never have folklore, even at crossroads.

The first lesson learned in a fresh run is always Garlic. The existing ordered
learned-node history selects the next lesson, with no extra RNG or run-state schema.
Leaving does not advance the lesson order. Learned nodes keep their assigned lesson
as more lessons are learned; after six, the sequence repeats. The journey report
uses the same content as the interaction popup.

The existing economics remain: free advice is immediate; paid advice costs the
authored Food amount with no additional conversation time; leaving a paid offer
costs one time unit/two hours and no exchange Food. Declined advice is not revealed
or recorded as learned. Buttons now say **Share N Food**, **Leave (+2 hours)** and
**Continue**. No NPC model, map, puzzle, equipment rule or item effect was added.

Scope of this pass:

- `BoardVillagerTutorial.cpp`: shared authored lesson titles/text and selection.
- `BoardRunPresentation.h` / `.cpp`: shared helpers and learned-advice report.
- `BoardRumorWidget.cpp`: real tutorial content and visible interaction labels.
- `BoardNavigationController.cpp`: visible node/feedback names.
- `BoardNavigationTypes.h`: display name only; serialized enum identity unchanged.
- `BoardNodeDebugPresentation.cpp`, `BoardNodeCardTests.cpp`: card naming and its
  existing assertion updated without changing the card/camera implementation.
- `Tools/validate_villager_tutorials.py`: disposable PIE flow verification.

Previous uncommitted node-card/camera work was preserved and backed up at
`artifacts/villager-tutorials-backup` in the chat workspace. No commit or push.

Validation evidence is under `Docs/Evidence/VillagerTutorials/`. The UI is currently
English and teaches the implemented game rules; it does not claim these mechanics
are universal historical folklore beliefs. Custom Widget Blueprints can keep using
the existing `GetRumorMessage` API to show the new shared text.

Validation completed: UE 5.8 Development Editor build passed, all 24 existing native
run tests passed, and 90 focused PIE checks passed. PIE covered all six lessons,
repeated advice, free/paid/leave decisions, unchanged travel/exchange costs, and
journey-report retention. The controlled all-paid fixture uses a smaller fixed
board to stay within the existing route certifier's bounded search. Its tuning is
transient and restored. A rendered Garlic popup was also checked for readability.

Current Iele location/role correction and fresh validation: [IELE_CROSSROADS_FIX.md](IELE_CROSSROADS_FIX.md). Earlier evidence above records the original tutorial pass.

Current wording: free lessons and paid advice are short preparation tips. Paid popups omit itineraries, exact departure dates and cost tables. The deterministic saved lookahead remains internal. See [SHORT_VILLAGER_TIPS.md](SHORT_VILLAGER_TIPS.md); earlier verbose examples are historical.
