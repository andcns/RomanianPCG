# Graveyard footprint authoring

Editor-only source for the 40/60 Graveyard rework. Runtime generation remains in `BP_GraveyardBiomeGenerator` and its existing shared components. See `Docs/GRAVEYARD_FOOTPRINT_REWORK.md` for modifications, tests and limitations.

Open `LVL_Biome_Graveyard` in Unreal 5.8 and save other work. Add this directory to the editor's Python path before importing its modules.

- Run `start.py` as a Python **file** to rebake the eight layouts. It checks the current branch and refuses dirty packages.
- Run `validate.py` as a Python file for the deterministic seed, route and collision checks.
- Run `play_walk.py` as a Python file for the real character traversal sweep. It starts and ends Play In Editor. Do not run it during an existing Play session.
- Run `capture.py` as a Python file to render an overview of the current preview.

The scripts restore the preview seed after testing. A fresh validation session reads the saved Blueprint data and reconstructs the authoring fields; it does not rebake assets. Archived final evidence from this task is under `Evidence`; subsequent runs write new evidence beside the scripts.

`layout.py` controls the eight authored families, zoning boundary, protected church area, routes, spurs, circuits and fence geometry. `baseline_layouts.json` records the original layout envelopes and family parameters checked against the live asset before editing. The terrain, route, grass and court helpers derive from the project's existing biome authoring pipeline; they are not runtime dependencies.

Authoring currently checks for `hotfix/graveyardFootprint` in the existing `D:/RomanianPCG/Repo` checkout. Change that explicit guard deliberately if maintaining these sources on a later branch. Do not disable the dirty-package guard.
