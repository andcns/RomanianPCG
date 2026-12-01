# Concise destination cards

16 November 2026; `playtest02/hotfix`, inspected HEAD
`c048bcc38e51b2cd24942a0f18f5d6601a4fb4e7`. Earlier uncommitted work is preserved.
Backup: chat workspace `artifacts/concise-cards-backup` (Source, Tools, status and
working-tree patch). No commit/push.

An ordinary destination now reads:

```text
Farm Fields
Travel: 4 hours | 6 Food
On arrival: +6 Food
Folklore: None
```

Travel uses its terrain as the title. Distinct interaction roles remain explicit:
`Villager interaction - Farm Fields`, `Graveyard encounter - Forest`, `Rest stop`,
or `Finish`. Burial ground and Crossroads appear only when true. A conflicting
authored Forest tag is retained as `Forest folklore rules` when relevant.

Cards list only folklore actually present in this run. Unseeded eligible entities
and Basic/Elite labels are omitted. Named folklore is followed by the current
consequence or protection, or the exact missing time/weather condition. Overlaps
show the selected outcome and explain when another entity is suppressed. Resolved
folklore remains named, with `Already resolved; no repeat effect.`

The card keeps total journey hours/Food, first-arrival Food rewards and villager
advice prices. Hunger and Muma delay explanations appear only when included in the
quote, expressed in hours. NodeID, redundant Travel/terrain/environment labels,
false crossroads flags, duplicate empty effect statuses, repeated HUD conditions,
"supplies sufficient" and internal time-unit arithmetic are removed. Detailed
transaction reasons remain in logs/history. The background and camera are unchanged.

Changed implementation/verification files:

- `RomanianPCG/Source/RomanianPCG/BoardNodeDebugPresentation.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardNodeCardTests.cpp`
- `RomanianPCG/Source/RomanianPCG/BoardCrossroadsTests.cpp` (card assertions only)
- `Tools/validate_node_camera.py` (new visible card contract)
- `Docs/NODE_DEBUG_CAMERA.md`, this document, `Docs/Evidence/ConciseCards/*`

Only presentation and its existing checks changed. Costs, generated presence,
eligibility, equipment effects, priorities, retreat, graph/history and puzzles are
unchanged. The ordinary farm card has four lines instead of eleven. Cards reveal
actual folklore presence for the requested debug view; they do not implement a
hidden-information discovery mechanic.

Validation evidence is in `Docs/Evidence/ConciseCards/`. Narrow pre-edit card test,
Development Editor build, all 26 native run tests and 22 focused camera/card PIE
checks passed. Native coverage includes protection/overlap, missing activation
conditions, resolved return state and safe node roles. A rendered crossroads/Graveyard card was
also checked in PIE.

Manual check: open `Lvl_TopDown`, Play, read the compact destination card, then open
the backpack and compare an active folklore outcome with/without its protection.
Confirm travel cost stays separate from arrival rewards. No assets need saving.

Commit remains pending approval.

Destination cards also show the following two stops and fork alternatives; see [ROUTE_PREVIEW.md](ROUTE_PREVIEW.md).

Current presentation: inline route lists are replaced by type-only floating cards on the actual upcoming nodes, with a distance fade. See [FLOATING_NODE_CARDS.md](FLOATING_NODE_CARDS.md). Earlier route-list evidence is historical.
