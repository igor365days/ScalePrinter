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

The final shared contract is `docs/TEMPLATE_FORMAT.md` in both repositories. The two files are byte-identical. It defines exactly three root TAR members, separate package/project versions, complete editor JSON, SHA-256 for ZPL/PNG/JSON with JSON self-digest masking, and safe import/storage/export behavior.

### Current implementation

- LabelEditor PR #1, branch `feature/tar-v1-contract`, head `4ae4906654334a179bfcd8692494b0b4609f776e`.
- ScalePrinter PR #28, branch `feature/tar-v1-contract`, source SHA `9d535dddf5760a7e3aca12ec345895904b963f05`, based on main `83eb2032fd63274cd1ca3a8b15fc820482ea9a68`.
- CT PR #52 was merged to CT main as `424992997021c469abf6f277c0cf611f86375e79`; ScalePrinter's integration workflow pins this exact CT SHA. The API provides bounded directory-entry lookup; LittleFS ownership remains in CT.

LabelEditor now emits and reopens the final package schema:
- exactly `<name>.zpl`, `<name>.png`, `<name>.json` in canonical order;
- independent `package_format_version=1` and `project_schema_version=1`;
- metadata, physical/dot dimensions, FN1–FN6, complete ordered editor objects, sample preview data and selected object ID;
- SHA-256 for ZPL and PNG plus JSON self-digest using the 64-zero masking rule;
- unknown top-level, metadata, field, editor and object properties survive open/edit/export;
- generated ZPL matches `58x60_V1_initial.ZPL` byte-for-byte.

ScalePrinter now:
- validates package format, positive project schema version, exact member hashes and JSON self-digest using bounded streaming SHA-256;
- validates archive structure, member order/names, JSON/UTF-8/fields/geometry/objects, PNG CRC/dimensions and ZPL form/FN ownership;
- accepts a newer project schema for controller use and records it without rewriting JSON;
- stores original ZPL/PNG/JSON bytes unchanged and streams them back into TAR export;
- uses the existing `/templates.json` and `TemplateRecord` model, staged installation, journal, rollback and startup recovery.

### Validation

- LabelEditor GitHub Actions run #52485552731: PASS on SHA `4ae4906654334a179bfcd8692494b0b4609f776e`. Includes exact ZPL comparison, TAR round-trip, SHA/self-digest, unknown property preservation, tamper rejection and real Chromium canvas PNG checks.
- LabelEditor CI artifact #18130716086 contains `58x60_standard.tar` (41,472 bytes; SHA-256 `f83550ab2bdf029d680a5c7814514045ec448d3c7e7d7ec72730b11eb834c5e5`). Its compact JSON passport is 2,608 bytes, below the controller's 4 KiB limit. Independent inspection confirmed exactly three root files and all three SHA-256 values.
- ScalePrinter native tests run #52497210938: PASS on SHA `dc762ba003f1a7214f8933c47a45306fff11f7cb`. Includes TAR V1 coverage, unsafe-cleanup regression and boot-order checks for install-journal/catalog-backup recovery.
- CT + APPLICATION integration run #52486610945 PASS on application commit `557dc51967d74d4cedb2674ace28255a571fd863` and CT `8d0995d7108277168d22055625404622bf6c6536`: Classic ESP32, ESP32-C3 and complete two-target package all PASS. Artifact #18130680832 contains the verified delivery. The application commit includes parser/SHA source SHA `b8a15bf39c9245a08c4d9b3a0b639f8ae6ffe88c` plus documentation-only changes.

### Current verification and remaining work

- TAR V1 startup validation, per-template isolation, selection/list/print/export guards and selective cleanup are implemented.
- Explicit cleanup now prunes invalid registered records safely: it commits each record's removal before deleting assets no longer referenced, then re-scans the registry. It is never run automatically at boot.
- Added native fault-injection coverage for delete commit rollback, post-commit asset cleanup failure, interrupted install/replacement before and after catalog commit, and invalid-record cleanup rollback/retry.
- Exact application SHA `e3cf7f7fa8985c974a786c75ee8d744b3be8d51d`: native run #52510282923 PASS; integration run #52510282801 PASS on Classic ESP32 and ESP32-C3; complete two-target package PASS.
- CT source pinned to `424992997021c469abf6f277c0cf611f86375e79`.
- Complete development-test artifact #18139093327 was downloaded and inspected. It contains both OTA application images, complete CT+APPLICATION SOURCE ZIP, `manifest.json` and `SHA256SUMS`. All listed hashes independently verify. Manifest build type is `pull_request`; this is the physical-test build, not a release build.
- Classic ESP32 OTA: 1,476,576 bytes; SHA-256 `234334b2303d43e0cd3e235a13ed48f8c0c1e6530f30ed881ed864ed48ad2a12`.
- ESP32-C3 OTA: 1,585,856 bytes; SHA-256 `80c5f2e337e738d8b5eda0aae6c46be90a5f1c9661a69a9ab24f92299a5b5fee`.
- SOURCE ZIP SHA-256: `8532b1c3313abfff5c854bedb2e3de95a709abb7a4354ae56c1e16cbc67964ca`.
- Physical HPRT HD600 workflow remains the only acceptance gate for this TAR feature: import, persistence after reboot, manual-weight print for two products, scale-driven print, and export with byte-for-byte comparison of stored ZPL/PNG/JSON members.

CI establishes compile and package integrity, not physical printer output. Do not merge PR #28 or LabelEditor PR #1 until physical acceptance is complete and reviewed.

Do not change the established printer transport, TCP 9100, three-session sequence, form transfer order, encoding or FN mapping while finishing TAR storage work.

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



## TAR V1 current completion boundary — 2026-12-29

ScalePrinter PR #28 contains the synchronized TAR V1 implementation. In addition to transactional install/recovery, read-only startup validation, validation at list/select/print/export, and registry-first cleanup of invalid records, the template page now reports selected TAR size and LittleFS free space, with a conservative capacity estimate localized EN/UK/RU.

The upload path checks available bytes before receiving the archive. After the archive is stored and validated, it checks again that free space can hold an extraction volume no smaller than the TAR size plus 4 KiB metadata headroom. This is conservative because the sum of extracted member payloads cannot exceed the archive size. Failure leaves the registered template catalog unchanged.

Native tests run #52514344603 PASS and exact-SHA integration run #52514344414 PASS on APPLICATION SHA `8733337251fab68594a6a90063f8eaa092d2c30b` with CT SHA `424992997021c469abf6f277c0cf611f86375e79`. Classic ESP32, ESP32-C3 and complete package all PASS. Artifact #18140344950 was downloaded and inspected: both OTA application images, common source ZIP, manifest and SHA256SUMS are present; all manifest/checksum-file digests verified. This is a `pull_request` development build, not a stable release.

Physical HPRT HD600 acceptance remains outstanding:
1. Import TAR and verify template appears.
2. Reboot and verify persistence and selection.
3. Select product A, enter a manual weight and print.
4. Select product B, enter a different weight and print.
5. Print using a reading from the scale.
6. Export the installed template and compare ZPL/PNG/JSON member bytes with the imported TAR.

The full-storage clear action remains unavailable. Do not merge PR #28 or LabelEditor PR #1 or claim physical acceptance without the complete test sequence and explicit user authorization.
