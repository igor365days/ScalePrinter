# ScalePrinter — development handoff

Updated: 2026-12-29. This is the operational starting point for the next iteration. GitHub is authoritative; query live branch tips and CI before changing code.

## 1. Starting point

- Repository: `igor365days/ScalePrinter`.
- **Authoritative current state and starting branch: `main`.** Create every new `feature/*` or `fix/*` branch from the live `main` HEAD.
- `develop` is secondary. Its current tree matches `main`, but its additional commit history does not change the source-of-truth rule.
- Use PRs for substantial changes; do not reset or force-push canonical branches.
- CT repository: `igor365days/CT`.
- CT SHA used by the accepted v0.1.0 firmware: `8d0995d7108277168d22055625404622bf6c6536` (CT 1.1.0).
- ScalePrinter application version: `0.1.0`.
- Before work, query live `main` and `develop` HEADs, open PRs, workflow runs, and read `docs/STATUS.md`. Historical SHAs below identify completed artifacts, not current branch tips.

## 2. Accepted v0.1.0 firmware

- Source branch: `release/v0.1.0`.
- ScalePrinter SHA: `e78d0ec3a0d635e09b8b5c39ab50faeb62b34aef`.
- CT SHA: `8d0995d7108277168d22055625404622bf6c6536`.
- Release CI run #52293580142: Classic ESP32 PASS, ESP32-C3 PASS, package PASS.
- Native tests run #52293586660: PASS.
- Manifest: `build_type=release`, ScalePrinter 0.1.0, CT 1.1.0.
- Artifact #18050106175 contains both OTA images, SOURCE ZIP, `manifest.json`, and `SHA256SUMS`.
- Classic ESP32 OTA: 1,468,288 bytes; SHA-256 `6c9273788b4c03968318fa8523a4df542dc65dc1dbc2232ee484c94b98f0a374`.
- ESP32-C3 OTA: 1,574,256 bytes; SHA-256 `9f15e9f3ec01f0d982a8ea86483a7021602700c9c194b90f48903c983cae0cba`.
- SOURCE ZIP SHA-256: `2285059d588f31ec6dba4a282e06883e911769645e567363aa3a96b8207e75a8`.
- User physically verified both OTA images on both boards and confirmed operation. No physical retest remains open for v0.1.0.
- Important provenance: the accepted build came from branch `release/v0.1.0`, not from a Git tag. Do not infer public tag or GitHub Release publication from this artifact. Check live GitHub tags/releases whenever publication status matters.

## 3. Completed application work — do not reopen without a new defect

- Full APPLICATION UI localization: English/Ukrainian/Russian; CT owns locale runtime and persistence.
- Scale profile editor exposes only STABLE and REQUEST mode. APPLICATION derives parser/framing dependencies and persists the complete mode transition atomically.
- REQUEST ↔ STABLE transitions corrected and physically verified.
- Main-page «Read weight» stays enabled in REQUEST and is disabled only in STABLE. No browser debounce, lockout timeout or wait for scale response.
- Both supported targets physically verified by the user.

## 3A. Active task — LabelEditor ↔ ScalePrinter TAR V1

The normative shared contract is in docs/TEMPLATE_FORMAT.md in both repositories. The contract was agreed before implementation.

- LabelEditor repository: igor365days/LabelEditor, branch feature/tar-v1-contract, implementation SHA 6d6b3fa52f2dd95f013bdaa8f78e92a0f4750858, PR #1.
- ScalePrinter repository: igor365days/ScalePrinter, branch feature/tar-v1-contract, implementation SHA 21e296e6b4ee427d814ed4fa2822f31d32fc7c9a, PR #28. This branch is based on ScalePrinter main SHA 83eb2032fd63274cd1ca3a8b15fc820482ea9a68.
- CT was not modified. Integration uses CT main SHA 8d0995d7108277168d22055625404622bf6c6536.

### Implemented

- LabelEditor TAR V1 generation and opening: exactly three root files; full metadata/fields/editor layout passport; explicit mm, DPI and dot dimensions; PNG preview; one ZPL member containing PRODUCT_NAME and WORKING forms.
- ScalePrinter TAR parser with bounded buffers and streaming file reads; strict archive member/order/path/checksum/padding/size validation; JSON/UTF-8 passport validation; PNG chunk CRC/dimension checks; ZPL form and FN ownership checks.
- Streamed extraction to staged files, installation journal, catalog backup/rollback and startup recovery.
- Stable-ID catalog upsert with optional manifest path in the existing TemplateRecord; old records without manifest remain compatible and are not migrated.
- TAR export by stable ID, streamed over the application route, and a catalog UI export link. Export recreates the three root member names and preserves the stored JSON passport bytes.
- Legacy standalone-ZPL builder is retained only as a compatibility path. New full templates use TAR V1.
- Existing print transport, TCP 9100, three TCP sessions, ZPL form order and print command were not changed.

### Validation state at implementation SHA

- ScalePrinter native suite PASS, exact SHA 21e296e6b4ee427d814ed4fa2822f31d32fc7c9a, run #52463250051. Coverage includes malformed TAR cases, JSON passport, catalog upsert, install/export round-trip, replacement, commit rollback and interrupted-install recovery.
- LabelEditor automated tests PASS, exact SHA 6d6b3fa52f2dd95f013bdaa8f78e92a0f4750858, run #52463877864. Coverage includes generated TAR, passport validation, ZPL semantics, TAR reopening/restoration, and actual Chromium canvas PNG generation with CRC checks and IDAT decompression.
- CT integration build PASS on exact application source SHA 21e296e6b4ee427d814ed4fa2822f31d32fc7c9a, run #52463250058: Classic ESP32 PASS, ESP32-C3 PASS, verified two-target package step PASS. Later PR commits are documentation-only; the current PR-head documentation rerun is not a new firmware-source change.
- No physical TAR V1 label test has been done on HPRT HD600. Build success is not hardware acceptance.
- No firmware delivery artifact or release has been generated for this feature.

## 4. Architecture — mandatory boundary

Hardware → CT (COMMON) → APPLICATION. CT and COMMON are the same platform layer.

CT owns lifecycle, configuration/storage, network, HTTP/authentication, physical UART/GPIO, generic TCP, OTA, diagnostics and public APIs.

ScalePrinter owns scale profiles/protocol interpretation, product catalog/import, label templates, print commands/ZPL, HPRT application behavior and application UI/routes.

Current runtime selects one APPLICATION. Do not add a dispatcher. Do not copy CT implementation into ScalePrinter. Inspect current CT code/docs before using or changing a platform contract.

## 5. Protocol and hardware invariants

Preserve known-good scale/printer protocols and tested hardware settings. CAS PR-II REQUEST sequence:
1. Send ENQ `0x05`.
2. Wait for ACK `0x06`.
3. Only then send `0x11`.
4. Receive exactly 15 bytes: `01 02 [S/U] [7 ASCII weight chars] 6B 67 [XX] 03 04`.
5. Treat `XX` as uninterpreted.

No response, timeout or malformed frame must not synthesize zero or a new reading. Preserve bounded worker behavior. Do not change wiring/UART parameters without controlled evidence.

## 6. Development and resource rules

- Make the largest logically coherent change with regression tests.
- Minimize Flash, static RAM, Heap/largest free block, stack, buffers, CPU, polling, background work, timers, dependencies and storage writes.
- Prefer bounded buffers and existing CT APIs.
- Do not add a task, timer, library or dynamic allocation without justification.
- Keep working protocol sequences and verified hardware settings unchanged.

## 7. Validation and firmware delivery

For every relevant code change:
- Native tests on exact SHA.
- CT integration build for Classic ESP32.
- CT integration build for ESP32-C3.
- Verify manifest, complete source package and SHA256SUMS.
- Separate compile/CI evidence from runtime and physical testing.

Before handing over firmware, read `docs/BUILD_ARTIFACT_DELIVERY.md` and the firmware delivery contract in `docs/STATUS.md`. Required package: both OTA images, SOURCE ZIP, `manifest.json`, `SHA256SUMS`, and complete archive. Verify exact CT and APPLICATION SHAs, build type, sizes and checksums. Never invent or reuse unverified sandbox paths.

## 8. Documentation maintenance

Update `docs/STATUS.md`, this handoff, and affected contract/inventory documents with each completed logical change. Record actual commit, branch, tests, both target builds, physical status and remaining limitations.

Historical checkpoints must be visibly labeled as historical and must not appear as active backlog. Keep one authoritative current-state section per operational document; remove duplicated or superseded instructions rather than appending another contradictory summary.

## 9. First action in a new task

1. Query live ScalePrinter `main` HEAD and create the task branch from it.
2. Query `develop` only to understand synchronization; do not use it as the default base.
3. Query CT `main` HEAD and compare it with the integration workflow's pinned CT SHA.
4. Inspect open PRs and latest exact-SHA CI.
5. Read this file and `docs/STATUS.md`.
6. Read only task-relevant code/docs.
7. Do not restart completed localization or mode-transition work.

## 10. Release publication bookkeeping

The v0.1.0 firmware has passed CI and user physical acceptance. Its build source was branch `release/v0.1.0`, not a Git tag. Public tag/release publication must be verified against live GitHub state; firmware acceptance does not imply publication. This is release bookkeeping, not an application defect.


## Branch state and cleanup — verified 2026-12-29

- ScalePrinter main HEAD: 83eb2032fd63274cd1ca3a8b15fc820482ea9a68. feature/tar-v1-contract is based directly on main, 0 commits behind, and is under PR #28.
- LabelEditor main HEAD: e9022774b6dacd7e5fdd6d7fa787be1a82d15c55. Its feature/tar-v1-contract branch is based directly on main, 0 commits behind, and is under PR #1.
- CT main SHA: 8d0995d7108277168d22055625404622bf6c6536.
- develop is 35 commits ahead of main, 0 behind, and has the same file tree; it remains secondary. Start ordinary work from live main, not develop.
- Read BRANCH_INVENTORY.md before cleanup. Cleanup is still pending; no remote branches were deleted. Do not merge diverged historical branches wholesale. Preserve release provenance and unique source until accounted for.



## Agreed next implementation plan — template storage simplification (not yet implemented)

The agreed target is a single installed template format: TAR V1 only. Current code still has legacy standalone-ZPL compatibility and must not be described as already removed.

1. Remove legacy standalone-ZPL compatibility and require TAR V1 for all installed templates. Do not auto-migrate old records; templates needed after transition must be recreated/exported from LabelEditor as TAR V1.
2. Keep /templates.json as the automatically maintained ScalePrinter registry. Install, same-ID replacement and removal update it without user-maintained metadata.
3. On every ESP32 power-on/restart, check each registered template's complete .zpl + .png + .json set, identity/name agreement, readability and defined integrity/compatibility. Incomplete templates are unavailable; healthy templates are unaffected.
4. Add an explicit full-storage cleanup that retains only complete valid registered TAR V1 sets and removes orphaned, temporary and obsolete files. Startup checking remains non-destructive. Never delete assets if the registry is unreadable or cannot be safely committed.
5. Keep recovery deliberately simple and reuse the current transaction: stage and verify; safely commit registry; then remove obsolete files. For deletion, remove registry entry first and delete files afterward. Ensure /templates.json itself is protected against interrupted writes. Recovery must be idempotent and bounded-memory.
6. Keep the original ZPL, PNG and JSON bytes unchanged. The controller validates but does not repair or regenerate them.
7. In the next contract revision, separate package-format and project-schema versions, define fatal errors versus warnings, and specify SHA-256 member integrity. Preserve unknown JSON properties byte-for-byte.

Treat this as agreed planning only. Before implementation, inspect the actual storage transaction and CT file APIs; add native fault-injection tests for interrupted add, replacement, deletion, registry commit and cleanup, then run both target integration builds. Do not claim physical printer acceptance without an HD600 test.


## 3B. Final shared TAR V1 contract — next coordinated implementation

The normative contract has now been finalized in both repositories on `feature/tar-v1-contract`:
- ScalePrinter `docs/TEMPLATE_FORMAT.md`, commit `bf07ab97045d846239e7655d021d4164d7bda8ca`.
- LabelEditor `docs/TEMPLATE_FORMAT.md`, commit `00416bc63e2240b55fc529bd075494a8145a296a`.

Treat these two files as one shared specification. Current code in PR #28 and PR #1 was written against an earlier draft and is not yet compliant. Before merge or format acceptance, coordinate implementation so both sides use: separate package/project schema versions; SHA-256 for ZPL, PNG and JSON with the specified JSON self-digest masking; fatal-error/warning rules; TAR V1-only support; automatic registry updates; per-template startup completeness checks; explicit safe storage cleanup; and bounded recovery for power loss during add/replace/delete. ScalePrinter must remove standalone-ZPL compatibility. LabelEditor must emit and reopen only the final contract format. Re-run native tests and both CT target builds after code changes; physical HD600 acceptance remains separate.
