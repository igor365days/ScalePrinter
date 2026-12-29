# ScalePrinter — remote branch inventory

Verified against GitHub on 2026-12-29. `main` HEAD at verification: `83eb2032fd63274cd1ca3a8b15fc820482ea9a68`. Branch-by-branch ahead/behind figures below are historical snapshots from earlier comparisons and are not current measurements. Re-query live refs and compare results before any deletion.

## Canonical branches

**Source of truth: `main`.** It is the real current development state and the starting point for all new work. Create new feature/fix branches from live `main`. `develop` is currently content-synchronized but secondary; do not infer that it is the preferred development branch from its commit graph.

| Branch | Role | Verified state |
|---|---|---|
| `main` | **Authoritative current development state and starting point** | Re-query live HEAD before work; old recorded SHA is historical only |
| `develop` | Secondary synchronized branch | Re-query live compare; current file tree matches main, but it is not the default starting point |

Use `main` as the starting point for ordinary work. Do not reset or force-push either canonical branch.

## Active feature branch — preserve

- feature/tar-v1-contract: 81 commits ahead, 0 behind ScalePrinter main at the 2026-12-29 compare; PR #28 is open. It is the active implementation branch for the agreed LabelEditor ↔ ScalePrinter TAR V1 contract. It contains the normative ScalePrinter contract, bounded TAR parser, streaming install/export, catalog upsert/recovery, UI integration and native tests. Do not delete or merge until both target integration builds, review and physical printer validation are resolved.
- Matching LabelEditor work is in igor365days/LabelEditor branch feature/tar-v1-contract, PR #1. Its current contract and implementation SHA is 6d6b3fa52f2dd95f013bdaa8f78e92a0f4750858.

## Remote branch classification

### Behind-only — deletion candidates

These were classified as behind-only candidates in an earlier comparison snapshot. The figures and zero-unique-commit conclusions are not asserted as current. Re-compare each branch against live `main` and inspect open PR/workflow/release references before considering deletion:

- `chore/align-scalepinter-with-ct-platform` (0 ahead, 332 behind)
- `docs/ecosystem-operating-model` (0 ahead, 364 behind)
- `docs/scale-rs-operating-modes` (0 ahead, 319 behind)
- `fix/prii-request-zero-reading` (0 ahead, 293 behind)
- `fix/profile-editor-auto-framing` (0 ahead, 276 behind)
- `fix/request-mode-selection` (0 ahead, 173 behind)
- `fix/weight-ui-refresh` (0 ahead, 323 behind)
- `refactor/application-web-boundary` (0 ahead, 341 behind)
- `ui/merge-selected-profile-editor` (0 ahead, 47 behind)

PR #28 is the active TAR V1 PR as of 2026-12-29. Historical refs in this list have not been deleted.

### Documentation branches — reconcile, then retire

- `docs/reconcile-main-current-state`: documentation-only branch for PR #24, merged into `main`; no unique content should remain. It is a cleanup candidate after confirming the merged ref and checking for active references.

- `docs/build-artifact-delivery-policy` (1 ahead, 339 behind): unique file `docs/BUILD_ARTIFACT_DELIVERY.md`. The file is present in main and contains the current integration artifact-delivery contract. The branch itself is not needed for that document.
- `docs/localization-adoption-guide` (5 ahead, 32 behind): unique files relative to main include `docs/APPLICATION_LOCALIZATION.md`, `docs/DEVELOPMENT_HANDOFF.md`, and `docs/STATUS.md`. Main contains `docs/APPLICATION_LOCALIZATION.md`, now rewritten as the accepted ScalePrinter implementation record and linked to the normative CT standard. The old branch version is superseded; do not merge it. The branch's remaining historical changes should be reviewed only for provenance before retirement.

### Historical implementation branches — do not merge wholesale

- `feat/application-localization` (164 ahead, 31 behind): historical implementation branch. PR #16 delivered the completed localization work; main contains the shipped implementation. Diff includes old workflow, application, catalog, test and documentation changes. Retain only until its provenance/PR relationship is checked; do not merge the branch.
- `feat/prii-request-button` (1 ahead, 299 behind): one unique commit and a change in `applications/scaleprinter/ct_application_binding.h`. Feature is physically accepted in the current application. Verify the unique commit's relationship to the merged PR before retiring.
- `feat/reproducible-build-delivery` (33 ahead, 275 behind): unique workflow, packaging script, test and documentation history. Delivery behavior is present in main; compare exact implementations before retiring.
- `fix/application-build-delivery-completion` (7 ahead, 115 behind): unique workflow, build metadata/package tools and tests. Compare with current main before retiring.
- `fix/application-build-delivery-final` (6 ahead, 110 behind): historical delivery iteration; unique workflow, metadata and tests. Compare with current main before retiring.
- `fix/application-build-delivery-final-v2` (6 ahead, 107 behind): historical delivery iteration; unique workflow, metadata and tests. Compare with current main before retiring.

### Release provenance — preserve

- `release/v0.1.0` (2 ahead, 29 behind): source branch for the physically accepted v0.1.0 firmware. Exact tested ScalePrinter source SHA: `e78d0ec3a0d635e09b8b5c39ab50faeb62b34aef`. Preserve until release/tag bookkeeping is explicitly resolved.
- `release/0.1.0` (6 ahead, 30 behind): separate historical release-preparation branch with version/changelog/workflow changes. Preserve until its provenance is understood and the v0.1.0 publication decision is resolved.

## Rules for cleanup

1. Re-query all refs, open PRs and compare results immediately before deletion.
2. Delete only branches whose unique commits and useful content are either absent or safely preserved elsewhere.
3. Do not merge a diverged branch wholesale into main/develop to simplify cleanup.
4. Preserve `main`, `develop`, and release provenance until an explicit release decision.
5. After cleanup, update this inventory and the branch-state sections in STATUS and DEVELOPMENT_HANDOFF.
6. A branch deletion is complete only after GitHub confirms the ref no longer exists.

## Open repository tracking item

- GitHub issue #3, “Bring ScalePrinter repository and build lifecycle in line with CT platform”, remains open. It predates the completed CT integration, localization, release delivery and physical acceptance documented in STATUS. It is an issue, not an open PR. Its original checklist includes a per-target Flash/static-RAM report; this inventory does not claim that specific report is complete. Before treating issue #3 as active backlog or closing it, reconcile that remaining measurement criterion against current evidence. Do not restart the completed migration work described in STATUS.

## Current cleanup result

No branch deletions have been performed. The active TAR V1 branch is retained for PR #28 and must not be treated as a cleanup candidate. This inventory is a cleanup worklist, not proof that any branch is currently safe to delete. Revalidate all branch tips, unique commits, active workflow references, PRs and release provenance immediately before cleanup.
