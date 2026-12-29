# ScalePrinter — current project status

Updated: 2026-12-29. GitHub is authoritative. This document describes the current operational state; historical development notes belong in Git history or explicitly labeled historical sections.

## Current state

**ScalePrinter 0.1.0 firmware is built, packaged, and physically verified by the user on Classic ESP32 and ESP32-C3.** The completed application changes are integrated into `main`. **`main` is the authoritative current development state and the starting point for all new work.**

- Application repository: `igor365days/ScalePrinter`.
- Platform repository: `igor365days/CT`.
- Application version: `0.1.0`.
- CT version used by the accepted firmware: `1.1.0`.
- CT SHA used by the accepted firmware: `8d0995d7108277168d22055625404622bf6c6536`.
- Branch policy: `main` is authoritative and is the starting point for all new work. Create `feature/*` and `fix/*` branches from the live `main` HEAD. `develop` is secondary and currently has no file differences from `main`; it is not the default starting point.
- PR #16 delivered application localization and mode/read behavior. PR #17 prepared v0.1.0; PR #18 integrated the release preparation into `main`. These changes are merged; verify live PR state rather than relying on this note for current PR status.
- The accepted v0.1.0 firmware was built from branch `release/v0.1.0`, not from a Git tag. Firmware acceptance and public GitHub Release publication are separate facts. Before reporting tag/release publication, inspect live GitHub tags and releases.

## Accepted firmware: ScalePrinter 0.1.0 / CT 1.1.0

- ScalePrinter source SHA: `e78d0ec3a0d635e09b8b5c39ab50faeb62b34aef` (branch `release/v0.1.0`).
- CT source SHA: `8d0995d7108277168d22055625404622bf6c6536`.
- Release CI run #52293580142: Classic ESP32 PASS, ESP32-C3 PASS, complete package PASS.
- Native tests run #52293586660: PASS.
- Manifest: `build_type=release`, ScalePrinter `0.1.0`, CT `1.1.0`.
- Complete artifact #18050106175: `ScalePrinter-v0.1.0-stable-delivery.zip`; includes both OTA images, SOURCE ZIP, `manifest.json`, and `SHA256SUMS`.
- Classic ESP32 OTA: 1,468,288 bytes; SHA-256 `6c9273788b4c03968318fa8523a4df542dc65dc1dbc2232ee484c94b98f0a374`.
- ESP32-C3 OTA: 1,574,256 bytes; SHA-256 `9f15e9f3ec01f0d982a8ea86483a7021602700c9c194b90f48903c983cae0cba`.
- SOURCE ZIP SHA-256: `2285059d588f31ec6dba4a282e06883e911769645e567363aa3a96b8207e75a8`.
- User explicitly confirmed physical verification of both release images on both supported boards. Physical acceptance for this firmware is complete; no retest is pending for v0.1.0.

## Implemented application behavior

### Localization
- Complete APPLICATION UI localization: English, Ukrainian, Russian.
- English is the default/fallback.
- CT owns locale selection, persistence, runtime, API and generated resource composition.
- ScalePrinter owns only `localization/scaleprinter.json` and application-specific strings.
- Physical locale checks on both boards were confirmed by the user.
- Do not translate product data, template names, equipment model names, protocol values, enum values, route paths, API fields, error codes or stored configuration values.

### Scale profiles and operating modes
- The editor exposes only STABLE and REQUEST mode selection.
- APPLICATION derives dependent parser/framing settings automatically; the user does not select hidden protocol parameters.
- Mode and dependent settings are validated and persisted as one operation.
- REQUEST ↔ STABLE transitions were corrected, including UART reacquisition and session-state reset.
- User confirmed physical operation on Classic ESP32 and ESP32-C3.

### REQUEST read button
- In REQUEST mode the main-page «Read weight» button remains continuously enabled.
- It is disabled only in STABLE mode.
- Each click sends a one-shot request; the browser does not wait for a scale response and has no debounce/lockout timeout.
- Worker-side protocol deadlines remain bounded and diagnostic; they do not block the button.
- User confirmed physical operation on both boards.

## Label template TAR V1 transition — active implementation

The normative shared contract is identical in both repositories:
- `docs/TEMPLATE_FORMAT.md` in ScalePrinter and LabelEditor.
- Contract identifier: `label-template-tar`, package format V1.
- ScalePrinter owns import, validation for use, installation, storage, catalog, print and reverse TAR export. LabelEditor owns project authoring and package generation.

### Implemented

- One POSIX ustar archive with exactly three root members in canonical order: `<name>.zpl`, `<name>.png`, `<name>.json`.
- JSON uses independent `package_format_version` and `project_schema_version`, metadata, mm/DPI/dot geometry, FN1–FN6, full ordered editor objects, and integrity SHA-256 values for ZPL, PNG and JSON (including the 64-zero JSON self-digest rule).
- ScalePrinter validates package version 1 as mandatory. It accepts positive project schema versions independently and records the value; a newer editor schema is not a reason to reject a valid controller-printable package.
- TAR parsing, PNG CRC/dimension checks, JSON/UTF-8/field/object validation, ZPL form/FN ownership and all three SHA-256 digests use bounded reads and fixed buffers.
- Original ZPL, PNG and JSON member bytes are stored unchanged. Unknown JSON properties are skipped for validation and preserved in the original JSON file.
- Installation stages the three assets, records a recovery journal, updates the existing `/templates.json` catalog, supports same-ID replacement and recovers interrupted installs/catalog backups during `appLoadConfig()` before web services start. TAR export streams the three stored member files and rebuilds the archive.
- `TemplateRecord` remains the single catalog model; the existing catalog path and old record compatibility remain.
- Existing HPRT HD600 print transport, TCP 9100 and three-session print sequence are unchanged.

### Implemented and verified

- Read-only startup validation checks every registered record's ZPL, PNG and JSON assets for presence, size bounds, JSON/package schema, identity, dimensions, ZPL form/FN rules, PNG chunk CRC/dimensions and all three SHA-256 digests. Invalid assets are not repaired, rewritten or deleted; an unreadable/invalid registry fails closed.
- Template selection, catalog listing, print dispatch and TAR export validate stored assets before use; damaged templates are unavailable and do not block other valid entries.
- Explicit selective cleanup removes unreferenced files and can prune invalid registered records. Each invalid record is removed from the committed catalog before its no-longer-referenced assets are deleted; the catalog is re-scanned after each record. On catalog commit failure, the record and its assets remain intact. Cleanup is explicit only, never boot-time.
- CT directory-entry API was merged through CT PR #52 as `424992997021c469abf6f277c0cf611f86375e79`.

### Fault-injection coverage added

- Delete catalog-commit failure: old catalog and all old assets remain; temporary/backup files are rolled back.
- Delete after catalog commit with asset-removal failure: committed catalog remains authoritative; residual orphan is removable by explicit cleanup.
- Interrupted install/replacement before catalog commit: journal recovery removes unreferenced new assets and preserves the old catalog/set.
- Interrupted install after catalog commit: recovery retains the newly referenced set; superseded assets remain until explicit cleanup.
- Invalid registered-template cleanup commit failure: catalog and all damaged assets remain; retry succeeds and preserves valid template assets.
- Existing TAR install, validation, export and interrupted-install recovery tests remain enabled.

### Latest exact-SHA validation

- ScalePrinter PR #28 head: `e3cf7f7fa8985c974a786c75ee8d744b3be8d51d`.
- Native tests run #52510282923: PASS.
- CT + APPLICATION integration run #52510282801: Classic ESP32 PASS, ESP32-C3 PASS, complete two-target delivery package PASS.
- CT source pinned to `424992997021c469abf6f277c0cf611f86375e79`.
- Complete artifact #18139093327: 2,129,192 bytes; artifact ZIP digest `21f99b3448f389a6f7869eee66389b6cc5f1fb3e5f28692cb6a5e37c2cd5d215`.
- OTA Classic ESP32: 1,476,576 bytes; SHA-256 `234334b2303d43e0cd3e235a13ed48f8c0c1e6530f30ed881ed864ed48ad2a12`.
- OTA ESP32-C3: 1,585,856 bytes; SHA-256 `80c5f2e337e738d8b5eda0aae6c46be90a5f1c9661a69a9ab24f92299a5b5fee`.
- SOURCE ZIP: 432,510 bytes; SHA-256 `8532b1c3313abfff5c854bedb2e3de95a709abb7a4354ae56c1e16cbc67964ca`.
- `SHA256SUMS` independently verified for both OTA images, SOURCE ZIP and manifest. Manifest identifies this as `build_type=pull_request`, exact application SHA above, CT SHA above, Arduino CLI 1.6.1, ESP32 core 3.3.12, `min_spiffs` partition. This is a physical-test development build, not a release build.
- Physical HPRT HD600 workflow remains unverified. CI establishes native tests, firmware compilation and package integrity only.

### Remaining

- Physical HPRT HD600 end-to-end TAR workflow acceptance: import, persistence after reboot, manual-weight printing for two products, scale-driven printing and controller-to-TAR export with member-byte comparison.
- Do not merge ScalePrinter PR #28 or LabelEditor PR #1 until physical acceptance and final review are complete.

### Active branches and validation

- ScalePrinter PR #28: `feature/tar-v1-contract`, current source SHA `9d535dddf5760a7e3aca12ec345895904b963f05`, based on main `83eb2032fd63274cd1ca3a8b15fc820482ea9a68`.
- LabelEditor PR #1: `feature/tar-v1-contract`, current head `4ae4906654334a179bfcd8692494b0b4609f776e`, based on LabelEditor main `e9022774b6dacd7e5fdd6d7fa787be1a82d15c55`.
- CT PR #52 added the bounded directory-entry lookup API and was merged to CT main as `424992997021c469abf6f277c0cf611f86375e79`. The ScalePrinter integration workflow pins this exact CT commit.
- ScalePrinter native tests PASS on exact PR head `9d535dddf5760a7e3aca12ec345895904b963f05`, run #52505363576. Includes a boot-order regression proving install-journal and catalog-backup recovery execute before profile loading. Includes prior TAR V1 coverage plus regression assertions that unsafe full-storage cleanup is not exposed.
- LabelEditor tests PASS on exact SHA `4ae4906654334a179bfcd8692494b0b4609f776e`, run #52485552731. Includes exact ZPL reference comparison, TAR creation/reopen, JSON integrity, unknown-property preservation and Chromium canvas PNG validation.
- LabelEditor CI produced sample artifact #18130716086: `58x60_standard.tar`, 41,472 bytes. Compact passport JSON is 2,608 bytes, below the controller's 4 KiB limit. Independent inspection confirmed exactly three root members, 58×60 mm, 203 DPI, 464×480 dots, eight editor objects, FN1–FN6 and all three SHA-256 values. TAR SHA-256: `f83550ab2bdf029d680a5c7814514045ec448d3c7e7d7ec72730b11eb834c5e5`.
- CT + APPLICATION integration run #52505363555 PASS on exact application commit `9d535dddf5760a7e3aca12ec345895904b963f05` with CT `424992997021c469abf6f277c0cf611f86375e79`: Classic ESP32 PASS, ESP32-C3 PASS, complete two-target delivery packaging PASS. Complete delivery artifact #18138920439; archive SHA-256 `b57b5d08ccdbd7bf4c7e9426ddb0260f2973dced776af8f3d768a76201fcabf7`. No physical printer acceptance is implied.
- The unsafe full-storage clear button and action endpoint were removed in commit `48f74e510d699946f947acd8d1836d6ccc1185c7`; native regression coverage passed on `56b16c1540f13c5ccb8297c5a7a1b2da79e46eeb`. No firmware delivery package or physical printer acceptance has been issued for this feature.

## Architecture boundary

Hardware → CT (COMMON) → APPLICATION.

- CT/COMMON owns generic lifecycle, configuration/storage, networking, HTTP/authentication, physical UART/GPIO, generic TCP, OTA, system diagnostics and public application APIs.
- ScalePrinter owns scale profiles and protocol interpretation, product catalog/import, label templates, print commands/ZPL, HPRT application behavior and application UI/routes.
- Current runtime selects one APPLICATION. Do not add a multi-application dispatcher.
- Do not duplicate CT facilities in ScalePrinter. Prefer existing CT APIs and bounded buffers. Avoid extra tasks, timers, polling, dependencies, dynamic allocation and storage writes without measured justification.

## Hardware/protocol invariants

Preserve known-good scale protocols, printer exchanges, UART settings and wiring. For CAS PR-II REQUEST preserve the documented exchange: send ENQ 0x05, wait for ACK 0x06, then send 0x11, receive the exact 15-byte frame, and treat the trailing XX field as uninterpreted. No response, timeout or malformed frame must not synthesize zero or a new reading. Do not change these behaviors without reproducible evidence and controlled validation.

## Required validation for future changes

1. Native tests on the exact application SHA.
2. CT + APPLICATION integration build for Classic ESP32.
3. CT + APPLICATION integration build for ESP32-C3.
4. Verify complete delivery package, manifest, source archive and SHA256SUMS.
5. Distinguish compilation/CI from runtime and physical acceptance.
6. Update this file, `docs/DEVELOPMENT_HANDOFF.md`, and any affected contract/inventory document in the same logical change.

## Release publication bookkeeping

The accepted v0.1.0 firmware was built from branch `release/v0.1.0`, not from a Git tag. This does not invalidate the tested firmware or block application development. The public tag/release state is deliberately not inferred from the firmware artifact. If publication is requested, inspect live GitHub tags/releases and use only a verified operation; then update this section with the confirmed tag, release URL and exact target commit.

## Historical records

Older dated checkpoints in supporting documents describe the state at the time they were written. They are retained as historical evidence, not as current backlog. Current open defects and required actions must be stated only in the sections above.


## Branch synchronization and cleanup

Verified against GitHub on 2026-12-28:
- The post-documentation synchronization was merged through PRs #19 and #20. A fresh live compare after those merges confirms `main` is the merge base of `develop`, with 0 commits behind and no file differences. The ahead count is intentionally not treated as a durable project fact; always query live refs.
- **`main` is the authoritative current development state and the starting point for all further development.** Create new feature/fix branches from `main`, or work directly on `main` only when the task explicitly calls for it. `develop` currently mirrors the same file tree, but is not the source-of-truth branch and must not be treated as the default starting point. Do not reset or force-push either branch.
- Earlier fixed ahead counts, old branch-tip SHAs, and the isolated `21f570a...` note are historical only. Use the live GitHub compare, not copied counts, to establish the current relationship.

Live GitHub check on 2026-12-29: main HEAD is 83eb2032fd63274cd1ca3a8b15fc820482ea9a68. feature/tar-v1-contract is based directly on this main and is under PR #28; do not merge it until both target builds and review are complete. develop is 35 commits ahead, 0 behind, and remains content-synchronized with main; it is not the authoritative starting branch. The branch inventory records the active TAR V1 branch and PR. Branch cleanup is not complete: no remote branch deletions have been performed.


## Remaining TAR V1 work

The final shared contract is normative and synchronized in ScalePrinter and LabelEditor. It specifies the three-member TAR V1 package, version compatibility, SHA-256 member integrity and JSON self-digest masking, byte-preserving storage/export, safe installation/recovery and explicit cleanup.

ScalePrinter PR #28 now implements:
- TAR V1-only upload and installation; staged ZPL/PNG/JSON writes with install journal and registry transaction.
- Read-only startup validation and validation before listing, selection, printing and export.
- Explicit selective cleanup of orphan assets and invalid registered entries. Each invalid record is removed from the committed registry before its now-unreferenced assets are deleted; the operation is repeatable after interruption.
- LittleFS capacity display on the template page: selected TAR size, current free bytes and a conservative peak-space estimate, localized EN/UK/RU.
- Capacity checks before accepting the TAR upload and again after upload, before extracting members. The install check reserves the archive size plus 4 KiB metadata headroom; because total extracted member bytes cannot exceed the TAR size, this is a conservative bound.

Validation:
- Earlier exact SHA `1c6ff99fbc8f25a67881c867b06db931fc75ab79`: native tests PASS; Classic ESP32, ESP32-C3 and complete package PASS (run #52508716518).
- Capacity UI native tests: run #52514219063 PASS on SHA `f24b7ef5c17f1a253a55c78dae3f9e51d5b454be`.
- Final two-target integration and delivery package: run #52514344414 PASS on application SHA `8733337251fab68594a6a90063f8eaa092d2c30b`; Classic ESP32, ESP32-C3 and package jobs all PASS. Native tests: run #52514344603 PASS on the same SHA.
- Complete artifact #18140344950 independently downloaded and inspected. It contains both OTA application images, exact CT+APPLICATION SOURCE ZIP, `manifest.json` and `SHA256SUMS`; all listed SHA-256 checksums verified locally. CT SHA `424992997021c469abf6f277c0cf611f86375e79`; APPLICATION SHA `8733337251fab68594a6a90063f8eaa092d2c30b`. Build type is `pull_request` (development test build, not release).
- Physical HPRT HD600 workflow remains pending: import TAR, reboot/persistence, two manual-weight prints with different products, scale-driven print, and export/member-byte comparison. CI does not establish printer output correctness.

Do not merge PR #28 or LabelEditor PR #1 until physical acceptance is complete and the user authorizes merging.
