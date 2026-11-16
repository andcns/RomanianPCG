# Next two stops on destination cards

Each available destination card now shows the types of the following two gameplay
stops. For example, a **Farm Fields** card ending in `Next: Hills -> Hills` means
the player will travel through Farm Fields, then Hills, then another Hills stop.
Consecutive stops of the same type are preserved.

At a fork the card lists valid alternatives separately:

```text
Next routes:
  Hills -> Forest
  or: Marshland -> Rest stop
```

Each row follows actual direct Gameplay NodeID links, preserving which second stop
belongs to which first stop. It does not skip intermediate road stops, invent
cross-branch combinations, choose a route, or reveal a third following stop.
Identical type sequences are shown once. Near Finish the preview naturally has
only one remaining stop; Finish itself has no further preview.

Travel/Rest show their terrain names. Distinct roles remain explicit as
`Villager (Hills)` and `Encounter (Forest)`. Cost, reward and folklore information
still describe the card's immediate destination. Future stops reveal only type,
without predicting changing weather, future costs or folklore activation.

Implemented on `playtest02/hotfix`; inspected HEAD remains
`c048bcc38e51b2cd24942a0f18f5d6601a4fb4e7`. Earlier uncommitted work is preserved,
with Source, Tools, status and patch backed up to the chat workspace at
`artifacts/route-preview-backup`. No commit/push.

Files changed in this addition:

- `RomanianPCG/Source/RomanianPCG/BoardRunPresentation.h`: read-only preview API.
- `RomanianPCG/Source/RomanianPCG/BoardNodeDebugPresentation.cpp`: shared node names
  and two-link route formatting.
- `RomanianPCG/Source/RomanianPCG/BoardNavigationController.cpp`: append preview to
  destination cards.
- `RomanianPCG/Source/RomanianPCG/BoardRoutePreviewTests.cpp`: horizon, consecutive
  types, forks, roles, duplicate/invalid links, and Finish cases.
- `Tools/validate_node_camera.py`: compare visible previews to actual generated
  graph routes and verify reading them leaves the entire run unchanged.
- This handoff, `Docs/CONCISE_NODE_CARDS.md`, `Docs/Evidence/RoutePreview/*`.

Manual check: Play `Lvl_TopDown`, read a destination card, then compare its preview
with the choices offered after arriving. At forks follow each listed option and
confirm its own second stop matches. The existing camera controls can help inspect
the road ahead. No map/Blueprint/texture/Config or gameplay rules were changed.

The preview lists possible forward routes rather than choosing one for the player.
Effects that interrupt a journey (such as Iele retreat) still apply normally.
Complex forks may need several short route rows, using the existing card layout.
Commit remains pending user approval.

Validation: narrow pre-edit card baseline passed; UE 5.8 Development Editor build
passed; all 27 native run tests passed; 51 focused PIE checks passed, including
exact two-stop previews across all 27 nodes in the generated fixture, fork
alternatives, and unchanged run/graph/quote/pawn state while reading previews.
Fresh evidence is in Docs/Evidence/RoutePreview/.


Rendered PIE check passed on a Villager/Forest crossroads with two distinct
Villager/Encounter route sequences; no clipping. PIE was stopped without saving.


Current presentation: inline route lists are replaced by type-only floating cards on the actual upcoming nodes, with a distance fade. See [FLOATING_NODE_CARDS.md](FLOATING_NODE_CARDS.md). Earlier route-list evidence is historical.
