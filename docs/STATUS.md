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

### Still outstanding

- Implemented a read-only startup pass over `/templates.json`: each registered record's ZPL, PNG and JSON files are checked for existence, size bounds, JSON schema/package version, record identity and dimensions, ZPL form/FN rules, PNG chunk CRC/dimensions, and all three SHA-256 digests. Invalid records do not trigger repair, registry writes or deletion. Missing/unreadable registry causes the pass to fail closed.
- Selection and TAR export now revalidate the selected record's stored assets; corrupted assets are rejected rather than printed/exported.
- Implemented explicit selective cleanup of unreferenced files under `/templates/` using CT's bounded `commonAppFileFindDirectoryEntry()` API. It refuses to run unless `/templates.json` exists and passes full catalog validation, retains any file whose reference lookup fails, and removes one candidate at a time with a fresh CT directory iterator. It is never run automatically at boot. Native regression coverage verifies orphan removal, registered-asset retention and fail-closed behavior for an invalid catalog. CT API was merged in CT PR #52 as `424992997021c469abf6f277c0cf611f86375e79`.
- Complete fault-injection/power-loss coverage for add, replacement, deletion and registry writes.
- Re-run native tests and CT integration builds for Classic ESP32 and ESP32-C3 on the latest PR head; current runs are #52504079032 and #52504079017.
- Physical HPRT HD600 output verification remains outstanding.

### Active branches and validation

- ScalePrinter PR #28: `feature/tar-v1-contract`, current source SHA `a7214629bfbcbc84fc0e61824b6f624283ce7901`, based on main `83eb2032fd63274cd1ca3a8b15fc820482ea9a68`.
- LabelEditor PR #1: `feature/tar-v1-contract`, current head `4ae4906654334a179bfcd8692494b0b4609f776e`, based on LabelEditor main `e9022774b6dacd7e5fdd6d7fa787be1a82d15c55`.
- CT PR #52 added the bounded directory-entry lookup API and was merged to CT main as `424992997021c469abf6f277c0cf611f86375e79`. The ScalePrinter integration workflow pins this exact CT commit.
- ScalePrinter native tests PASS on TAR implementation SHA `dc762ba003f1a7214f8933c47a45306fff11f7cb`, run #52497210938; current startup-validation native regression is being rerun on the latest PR head. Includes a boot-order regression proving install-journal and catalog-backup recovery execute before profile loading. Includes prior TAR V1 coverage plus regression assertions that unsafe full-storage cleanup is not exposed.
- LabelEditor tests PASS on exact SHA `4ae4906654334a179bfcd8692494b0b4609f776e`, run #52485552731. Includes exact ZPL reference comparison, TAR creation/reopen, JSON integrity, unknown-property preservation and Chromium canvas PNG validation.
- LabelEditor CI produced sample artifact #18130716086: `58x60_standard.tar`, 41,472 bytes. Compact passport JSON is 2,608 bytes, below the controller's 4 KiB limit. Independent inspection confirmed exactly three root members, 58×60 mm, 203 DPI, 464×480 dots, eight editor objects, FN1–FN6 and all three SHA-256 values. TAR SHA-256: `f83550ab2bdf029d680a5c7814514045ec448d3c7e7d7ec72730b11eb834c5e5`.
- CT + APPLICATION integration run #52486610945 PASS on exact application commit `557dc51967d74d4cedb2674ace28255a571fd863` with CT `8d0995d7108277168d22055625404622bf6c6536`: Classic ESP32 PASS, ESP32-C3 PASS, verified two-target delivery packaging PASS. Complete delivery artifact #18130680832; this commit includes the tested parser/SHA code from source SHA `b8a15bf39c9245a08c4d9b3a0b639f8ae6ffe88c` plus documentation updates. No physical printer acceptance is implied.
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

The final shared contract is normative and synchronized byte-for-byte in both repositories. It includes separate package/project versions, SHA-256 for all three members, JSON self-digest masking, fatal package incompatibility versus forward-compatible project-schema handling, preservation of original member bytes, and safe storage/recovery requirements.

The implementation has now completed package/schema/hash validation and native install/export tests. The remaining items are listed in the active TAR V1 section above. Do not describe the format as fully accepted until the remaining native fault-injection tests, both CT target builds and physical HPRT HD600 verification are complete.
