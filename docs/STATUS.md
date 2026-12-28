# ScalePrinter — current project status

Updated: 2026-12-28 (documentation reconciliation). GitHub is authoritative. This is the current operational status, not a chronological development log.

## Current state

**ScalePrinter v0.1.0 release firmware is built, packaged, and physically verified by the user on both supported boards.** The application changes are integrated into `main`. Continue ordinary development from `develop`.

- Application repository: https://github.com/igor365days/ScalePrinter
- CT repository: https://github.com/igor365days/CT
- Application version in source: `0.1.0`.
- CT version used for the accepted release firmware: `1.1.0`.
- Current CT integration pin in `.github/workflows/application-integration.yml`: `8d0995d7108277168d22055625404622bf6c6536`.
- ScalePrinter `main` contains the release preparation and all completed application fixes. Query GitHub for the live HEAD before each task; do not treat a historical SHA below as a substitute for the live branch tip.
- Branch policy: `main` is verified/integrated; `develop` is the active development branch; isolated work uses `feature/*`, `fix/*`, or `release/*` branches based on `develop`.
- ScalePrinter PR #16 (application localization and mode/read behavior) was merged through the completed integration sequence. PR #17 prepared v0.1.0; PR #18 integrated that preparation into `main`. Both release-preparation PRs are closed/merged. Verify live PR state if needed.
- The v0.1.0 release firmware was built from branch `release/v0.1.0`, not from a Git tag. The user physically verified the resulting firmware on Classic ESP32 and ESP32-C3. The live tag/release state was not independently confirmed during this documentation reconciliation. Do not claim public publication unless the actual Git tag and GitHub Release are verified on GitHub.

## Stable firmware v0.1.0 — accepted

- ScalePrinter source: `e78d0ec3a0d635e09b8b5c39ab50faeb62b34aef` (branch `release/v0.1.0`).
- CT source: `8d0995d7108277168d22055625404622bf6c6536`.
- CI release workflow: run #52293580142 — Classic ESP32 PASS, ESP32-C3 PASS, complete package PASS.
- Native tests: run #52293586660 — PASS.
- Manifest reports `build_type: release`, ScalePrinter `0.1.0`, CT `1.1.0`.
- Complete artifact: #18050106175, `ScalePrinter-v0.1.0-stable-delivery.zip`; includes both OTA images, SOURCE ZIP, `manifest.json`, and `SHA256SUMS`.
- Classic ESP32 OTA: 1,468,288 bytes; SHA-256 `6c9273788b4c03968318fa8523a4df542dc65dc1dbc2232ee484c94b98f0a374`.
- ESP32-C3 OTA: 1,574,256 bytes; SHA-256 `9f15e9f3ec01f0d982a8ea86483a7021602700c9c194b90f48903c983cae0cba`.
- SOURCE ZIP SHA-256: `2285059d588f31ec6dba4a282e06883e911769645e567363aa3a96b8207e75a8`.
- User explicitly confirmed physical verification of both release firmware images on both supported boards. Physical acceptance for this firmware is complete.

## Implemented application behavior

### Localization
- Full application UI localization: English, Ukrainian, Russian.
- English is the default/fallback.
- CT owns locale selection, persistence, runtime, API and generated resource composition.
- ScalePrinter owns only `localization/scaleprinter.json` and application-specific strings.
- Physical locale checks on both boards were confirmed by the user.
- Do not translate product data, template names, equipment model names, protocol values, enum values, route paths, API fields, error codes or stored configuration values.

### Scale profiles and operating modes
- The editor exposes only STABLE and REQUEST mode selection.
- APPLICATION resolves dependent parser/framing settings automatically; the user does not choose hidden protocol parameters.
- Mode and dependent settings are validated and persisted as one operation.
- REQUEST ↔ STABLE runtime transitions were corrected, including UART reacquisition and session-state reset.
- User confirmed physical operation on Classic ESP32 and ESP32-C3.

### REQUEST read button
- In REQUEST mode the main-page «Read weight» button remains continuously enabled.
- It is disabled only in STABLE mode.
- Each click sends a one-shot request; the browser does not wait for a scale response and has no debounce/lockout timeout.
- Worker-side protocol deadlines remain bounded and diagnostic; they do not block the button.
- User confirmed physical operation on both boards.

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

## Open release-bookkeeping item

The accepted v0.1.0 firmware was produced from the release branch, not a Git tag. The live tag/release state was not independently confirmed during this documentation reconciliation. This does not invalidate the tested firmware or block application development. If release publication is requested, first inspect live tags/releases; then create/publish only through an available, verified GitHub operation.

## Historical record

Older dated entries and their test results are retained in Git history. They describe the state at the time they were written and must not be interpreted as current open issues or current branch/PR state. The current sections above are authoritative.
