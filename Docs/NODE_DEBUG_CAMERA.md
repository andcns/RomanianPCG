# Node debug cards and board camera

Implemented on 16 November 2026 on the existing `playtest02/hotfix` branch.
Inspected HEAD was `c048bcc38e51b2cd24942a0f18f5d6601a4fb4e7`
(`implemented lore mechanics`); the working tree was clean. The source and Config
were backed up in the chat workspace at `artifacts/node-card-camera-backup-c048bcc`.

Available destination arrows use a dark, bordered card with the destination name,
journey cost, arrival reward/advice price and actual folklore presence. Travel uses
its terrain as the title; distinct Villager/Graveyard roles stay explicit. Relevant
Burial ground/Crossroads features appear only when true. Lore shows its current
effect/protection or the missing activation condition. Resolved lore cannot repeat.
Redundant type/terrain tags, false flags, empty status rows and internal cost units
are omitted. Nonzero hunger/Muma delays are explained in hours within the total.

See [CONCISE_NODE_CARDS.md](CONCISE_NODE_CARDS.md) for the current presentation,
examples and fresh validation. The validation history below records earlier passes.

Presence comes from the stored run assignment. Formatting does not roll, activate,
resolve or consume folklore. Previously resolved nodes show no repeat effect.
Terrain is always visible in this requested debug card, including when the older
optional terrain-label setting is disabled. No environment/terrain mismatch is hidden.

Cards are measured to their content, kept within the viewport, separated where space
permits, and connected to their original arrow. Left-click the arrow to travel as
before. Crowded small viewports can still require camera movement or zooming out.

## Camera controls

| Control | Behavior |
|---|---|
| WASD or arrow keys | Pan across the board relative to the camera's viewing direction |
| Hold right mouse and drag | Orbit around the player; vertical drag adjusts viewing angle |
| Mouse wheel | Smooth zoom in/out |
| Home | Restore the initial framing, pan, angle and zoom |

The camera follows the pawn with a bounded offset; it never moves/rotates the pawn,
spends resources, advances the clock, changes routes or commits travel. Default pan
radius is 900 cm, yaw orbit is limited to ±70°, pitch to ±15° around the initial
angle (also constrained to -80°..-25°), and zoom to 0.65–1.6 times initial arm length.

Pan radius/speed and zoom limits are exposed under **Board Navigation → Board Camera**.
Input is blocked during turn resolution, map transitions and modal decisions. Mouse
input over the backpack/slots is left to the inventory. The Graveyard controller and
puzzle are unchanged. A new possession/map return restores the board's normal framing.

## Validation and review scope

- Baseline: 23 native run tests passed before changes.
- UE 5.8 Development Editor build passed.
- Final native suite: 24 passed, including the new debug-card test.
- Disposable PIE: 28 checks passed. These exercised camera pan/orbit/zoom bounds,
  actual arm-length changes, reset, turn-resolution blocking, and unchanged entire
  run state, pawn transform, graph and quote after camera inspection. Existing arrow
  selection still completed exactly one movement at its original quote.
- Manual rendered checks are recorded in the adjacent evidence directory.
- No map, Blueprint, texture or Config was edited/saved. Existing economics,
  folklore resolution, inventory layout and Graveyard puzzle remain intact.

The first rebuild after the prior lore commit exposed existing duplicate anonymous
test helper names when Unreal combined clean files into a unity build. Two test-only
files now use distinct helper names; their test behavior/assertions are unchanged.

Changed source files:

- `BoardNavigationController.cpp` / `.h`: measured cards, input bindings, camera setup.
- `BoardNavigationCamera.cpp`: isolated camera controls and input gating.
- `BoardNavigationSettings.h`: camera tuning.
- `BoardRunPresentation.h`, `BoardNodeDebugPresentation.cpp`: read-only card formatter.
- `BoardNodeCardTests.cpp`: card facts, presence/activation and cost breakdown test.
- `BoardFinalPassTests.cpp`, `BoardFolkloreTests.cpp`: test-only helper renames.
- `Tools/validate_node_camera.py`: disposable camera/card PIE validation.
- `Docs/NODE_DEBUG_CAMERA.md`, `Docs/Evidence/NodeDebugCamera/*`: handoff/evidence.

Manual check: open `Lvl_TopDown` and Play. Read the destination card, pan with WASD,
zoom with the wheel, orbit with right-drag, then press Home. Confirm the player,
Food and clock remain unchanged. Select the same destination arrow and verify its
original travel cost. Open the backpack and scroll it to check the camera stays put
over its controls. Stop PIE without saving assets.

No commit or push performed; review remains pending.

Current crossroads placement/role correction and repeat-card validation: [IELE_CROSSROADS_FIX.md](IELE_CROSSROADS_FIX.md).
