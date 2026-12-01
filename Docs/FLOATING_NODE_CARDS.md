# Floating labels on the next nodes

The detailed card now describes only its immediate destination. The inline
`Next:` / `Next routes:` list has been removed.

The following two gameplay stops have separate small labels anchored to their own
board positions. They show **only node type**: Farm Fields, Hills, Forest,
Marshland, Mountain Path, Rest stop, Villager interaction, Encounter or Finish.
They do not reveal costs, rewards, folklore, weather, paid information or debug IDs.

- Immediate selectable destination: existing nearly opaque detailed card/arrow.
- One stop beyond it: type-only floater with 72% background opacity.
- Two stops beyond it: type-only floater with 36% background opacity and dimmer text.

For Farm Fields followed by Hills and Hills, the player sees one detailed Farm
Fields card and two separate Hills labels over their actual stops. Identical types
are never collapsed across distinct nodes. Forks show each reachable branch.
Merged routes get one label per node, at its nearest layer. Immediate destinations
retain their detailed cards instead of receiving duplicate preview labels.

Only direct Gameplay NodeID links are followed, up to three moves from the pawn
(one immediate destination plus two later stops). No intermediate stops are
skipped. Finish stops the preview. Labels are presentation only and cannot commit
travel or open encounters. Existing destination arrows remain the sole selection.

The labels follow camera pan/orbit/zoom. Their connector/pin identifies the actual
node when a small placement adjustment avoids another card. The renderer avoids
detailed cards, immediate arrow hit areas, resource panels, backpack and viewport
edges. Off-screen or very crowded labels can require panning/zooming; they are not
falsely pinned to the viewport edge. Future labels hide under the existing modal,
travel, transition and terminal-state visibility rules.

The background is genuinely translucent: its border draws only edges, rather than
an opaque rectangle beneath the fill. Near/far text remains readable at 96%/67%
opacity. The detailed card retains its existing styling and own-node consequences.

## Scope

Inspected HEAD `c048bcc38e51b2cd24942a0f18f5d6601a4fb4e7`, branch
`playtest02/hotfix`. All prior uncommitted gameplay, paid/free villager reports,
inventory, card and camera work was preserved. Source, Tools, Docs, status and
working-tree patch were backed up to the chat workspace at
`artifacts/node-floaters-backup` before this change.

Changed implementation/verification files:

- `RomanianPCG/Source/RomanianPCG/BoardNavigationTypes.h`: read-only floater data.
- `RomanianPCG/Source/RomanianPCG/BoardRunPresentation.h`
- `RomanianPCG/Source/RomanianPCG/BoardNodeDebugPresentation.cpp`: nearest-layer
  node plan, type-only labels and fade values; removes old route-list formatter.
- `RomanianPCG/Source/RomanianPCG/BoardNavigationController.h` / `.cpp`: own-node
  description only, read-only floater getter and HUD integration.
- `RomanianPCG/Source/RomanianPCG/BoardNodeFloaters.cpp` (new): isolated rendering.
- `RomanianPCG/Source/RomanianPCG/BoardRoutePreviewTests.cpp`: replaces former
  inline-route assertions with node/anchor/layer/merge/role/opacity assertions.
- `Tools/validate_node_camera.py`: actual generated graph/anchor/type/fade checks,
  rejected future selection, travel visibility and unchanged run/pawn/quote/camera.
- This document, superseding notes in the previous card/route handoffs, and
  `Docs/Evidence/NodeFloaters/*`.

No game rules, economics, PCG geometry, weather/presence assignment, equipment,
paid reports, free lessons, Graveyard puzzle, map, Blueprint, Config or texture
changes. No staging, commit or push; approval remains pending.

## Verification

- Narrow pre-edit route-card baseline passed.
- UE 5.8 Development Editor build passed.
- All 29 native run tests passed, including the revised floater test and existing
  folklore/travel/paid-report tests.
- 44 focused PIE checks passed, including four distinct future labels across the
  two actual graph layers in the fixture, correct world anchors, single-line type
  names, 72%/36% fades, no skipping by selecting a later label, travel hiding,
  camera bounds/reset and unchanged authoritative run/graph/quote/pawn state.

Manual check: Play `Lvl_TopDown`; read the immediate detailed card and look farther
along the road for the two faded type labels. Pan/zoom to expose both fork paths.
Confirm only type names appear on later nodes and only immediate arrows can be
selected. Move once and confirm the labels advance with the pawn's route position.

Rendered checks covered a crossroads with two Hills/Villager branches and both
fade layers. A final renderer-only adjustment suppresses future connector/pin
segments over the immediate detailed card, so its own text stays unobstructed.
Both builds passed; gameplay/floater-data test logic is unchanged by that adjustment.


Final rendered check passed with a detailed Mountain Path card followed by separate
Mountain Path and Hills labels on their own stops. Both fade levels were visible
and the detailed card stayed clean. PIE was stopped without saving assets.

