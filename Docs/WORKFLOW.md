# Team workflow

`main` should always open in the agreed engine version. Use short branches such as
`art/village-kit`, `pcg/board-layout` and `gameplay/run-state`, then merge through a
pull request after another teammate reviews the change.

## Every session

1. Close Unreal before switching branches or pulling asset changes.
2. Pull current changes and run `git lfs pull`.
3. Agree who edits each shared map, Blueprint or PCG graph. Unreal assets cannot
   be safely line-merged. Use separate assets/maps where practical.
4. Make a small change, save, inspect the changed files, then commit and push.
5. Open the project and check the affected map/behavior before merging.

LFS storage is not an asset merge system. Manual locks are available when needed:
`git lfs lock RomanianPCG/Content/TopDown/Lvl_TopDown.umap`, `git lfs locks`,
then `git lfs unlock RomanianPCG/Content/TopDown/Lvl_TopDown.umap` after pushing.
The initial attributes deliberately omit `lockable` to avoid read-only checkout
surprises; the team must coordinate edits and check locks. Do not force-unlock
another person's work without agreeing with them.

Track `.uproject`, Config, Content, Source and authored plugin files. Do not commit
the engine, downloaded asset packs wholesale, packaged builds or caches. Binary-only
plugins need a deliberate exception for their required binaries and licence review.
Do not commit tokens, passwords or machine-specific paths. Add imported assets and
their licence evidence to ASSET_CREDITS.md before use. Watch GitHub LFS usage as art
and audio accumulate; do not enable paid billing without agreement.

## PCG work

For each generator record: what the artist authors; what is generated; exposed
parameters; gameplay inputs; invalid-state prevention; reproducible seed and debug
view. Andrei owns the art-facing PCG authoring; coordinate runtime data contracts
with Abi and Robert. Keep the jam implementation small.

Use GitHub Desktop with the repository root D:\RomanianPCG\Repo. The Unreal project lives one folder below it. Keep template asset paths unchanged; organise new work under Content/RomanianPCG. Content/Developers is ignored local scratch space.
