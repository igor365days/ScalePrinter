# ScalePrinter — current project status

Updated: 2026-12-16. GitHub is authoritative. This document describes the live state of `main`; historical investigation details remain in Git history.

## Current state

**CT metadata integration and UI consolidation are merged and accepted.** ScalePrinter remains a development application (`0.1.0-dev`), not a stable release.

- ScalePrinter repository: https://github.com/igor365days/ScalePrinter
- ScalePrinter `main`: `1265ee37ce2484663b6a39b1738cd4165aefdfdf` (PR #12 merge commit).
- CT repository: https://github.com/igor365days/CT
- CT `main`: `d761928fcf34a5f73fd15de9539a8760915d07f1` (PR #19 merge commit).
- ScalePrinter PR #12: MERGED — https://github.com/igor365days/ScalePrinter/pull/12
- CT PR #19: MERGED — https://github.com/igor365days/CT/pull/19
- Only currently open ScalePrinter PR found: PR #10, `feat/reproducible-build-delivery`, head `316b86d8e0f70750a2143a8d699cd4fcb01bb6dc`, base `main`. GitHub reports it is not mergeable against its recorded base snapshot; reassess its diff and refresh it against current main before any merge. https://github.com/igor365days/ScalePrinter/pull/10
- No stable ScalePrinter release is published. Current application version source reports `0.1.0-dev`.

## Latest main validation

All checks below are for exact ScalePrinter main merge SHA `1265ee37ce2484663b6a39b1738cd4165aefdfdf`.

- Native tests: PASS — run #225, https://github.com/igor365days/ScalePrinter/actions/runs/49809835427
- CT + APPLICATION integration: PASS — run #200, https://github.com/igor365days/ScalePrinter/actions/runs/49809835483
- Integration jobs: Classic ESP32 PASS; ESP32-C3 PASS; complete two-target package PASS.
- Package artifact: ID `17007130282`, `scaleprinter-complete-delivery-1265ee37ce2484663b6a39b1738cd4165aefdfdf`, 1,881,874 bytes, expires 2026-12-30. Artifact digest: `sha256:4e11ccafef486e325c0e791e4fe7b4a9bb686ee7283bc672801de9b0666d7653`.
- Per-target CI artifacts: ESP32-C3 ID `17006022270`; Classic ESP32 ID `17004692759`. The complete package is the preferred delivery artifact.
- Earlier exact-head PR validation and packaging were independently checked; the latest main run confirms the package job also succeeds after merge.
- Physical /status verification: PASS on both Classic ESP32 and ESP32-C3 using the exact source pair CT `d761928fcf34a5f73fd15de9539a8760915d07f1` + ScalePrinter `5c8daeb4ec037fabc609b9b52794208ba0417bce`, CI build #199. Both devices displayed the expected CT and APPLICATION identities, COMMON `WEB_READY`, APPLICATION `RUNNING`, last error 0 and queue overflows 0.
- The main merge commit differs from the physically tested APPLICATION commit only by the documented merge ancestry; firmware source tested on hardware is the exact PR code now merged into main.

## Architecture boundary

Hardware → CT (COMMON) → APPLICATION.

- CT/COMMON owns generic lifecycle, configuration/storage, networking, HTTP/authentication, physical UART/GPIO, generic TCP, OTA, system diagnostics and public application APIs.
- ScalePrinter owns scale profiles and protocol interpretation, product catalog/import, label templates, print commands/ZPL, HPRT application behavior and application UI/routes.
- Current runtime selects one APPLICATION. Do not add a multi-application dispatcher.
- Do not duplicate CT facilities in ScalePrinter. Prefer existing CT APIs and bounded buffers. Avoid extra tasks, timers, polling, dependencies, dynamic allocation and storage writes without measured justification.

## Implemented application behavior

### Profiles and operating modes

- Supported modes are STABLE and CAS PR-II REQUEST. CONTINUOUS remains a reserved compatibility enum and is rejected.
- REQUEST selects the PR-II parser and fixed 15-byte framing internally; parser/framing are not user-facing settings.
- Backend normalizes REQUEST settings independently of browser values.
- REQUEST profile persistence round-trip is implemented. User confirmed selection persists after reboot on Classic ESP32 and ESP32-C3.
- After a supported profile save, APPLICATION attempts UART reacquisition even if UART was previously unavailable. Failure is reported as FAULTED / ERROR_UART_ACQUIRE and the action fails.
- Profile-page «Считать вес» has a dedicated asynchronous handler and waits for the result.
- Bounded REQUEST trace diagnostics use the existing `/application/weight-status` endpoint/UI; no additional task, timer or endpoint was introduced.

### PR-II REQUEST protocol — preserve

1. Send `0x05`.
2. Wait for ACK `0x06`.
3. Only after ACK, send `0x11`.
4. Receive exactly 15 bytes: `01 02 [S/U] [7 ASCII weight chars] 6B 67 [XX] 03 04`.
5. Treat `XX` as uninterpreted.

Valid zero and negative readings (including `-0.001`) are accepted. No response, timeout or malformed frame must not synthesize zero or a new reading. Retry after COMPLETE/TIMEOUT/ERROR is supported. Automatic printing remains limited to stable nonzero readings.

Confirmed ESP32-C3 SuperMini + MAX3232 wiring: MAX3232 TXD → GPIO4 (UART RX), RXD → GPIO3 (UART TX), 9600 baud, 8N1, no flow control. Preserve unless controlled evidence proves otherwise. STABLE behavior and confirmed UART/protocol settings must not be changed without reproducible evidence and controlled validation.

### UI

- Main APPLICATION page contains four sections in order: selected scales/mode, template, product, weight input/printing. Profile management is under Settings.
- Selected-profile summary/editor is consolidated. Manufacturer, model and operating mode are editable; hidden parser/UART/framing payload values are retained.
- UART/port settings are not exposed in the ScalePrinter editor; CT remains physical UART owner.
- Profile list omits ID/baud details, highlights selected profile, and keeps selection/deletion controls in their agreed positions.
- Settings and template section headings use CT's compact `.profile-title` typography.
- The separate REQUEST diagnostics panel was removed from `/scale-profiles`; the main-page «Считать вес» action remains.
- User physically confirmed the tested settings/profile UI and template typography look correct.

## Remaining validation backlog

These items remain unverified or only partially verified. CI compilation is not physical validation.

1. Classic ESP32: test STABLE ↔ REQUEST switching without reboot after UART reacquisition changes.
2. ESP32-C3: explicitly verify the complete physical REQUEST exchange, including ACK, command, response and retry after timeout/error.
3. Verify profile-page «Считать вес» result and expected print behavior on hardware.
4. Verify browser live-weight refresh on hardware.
5. Complete scale/profile/catalog/import/template/recovery regression.
6. Physically test HPRT HD600 printing.
7. Measure integrated runtime free/minimum heap, largest free block, APPLICATION stack high-water and CPU on both boards.
8. After reviewing PR #10 against current main, decide whether to refresh/continue or close the redundant delivery-automation branch. Do not merge it without explicit approval.

Confirmed by user: CAS PR-II STABLE and REQUEST work on Classic ESP32; REQUEST profile selection persists after reboot on both boards; CT-owned `/status` metadata renders correctly on both boards for the exact CT merge source pair. Do not extend these confirmations to unrelated runtime cases.

## Runtime resources and release readiness

- Native tests and firmware compilation are green on the current main SHA.
- Integrated runtime heap, largest free block, APPLICATION stack high-water and CPU have not yet been measured on both boards.
- Compile-time Flash/Static RAM figures are not runtime measurements.
- ScalePrinter is not a stable release. No stable ScalePrinter tag/release is published.
- Do not publish a stable version/tag without explicit user approval and completed release-readiness checks.

## Firmware delivery contract

Every complete user-facing delivery must contain:
1. OTA application BIN for Classic ESP32.
2. OTA application BIN for ESP32-C3.
3. Exact CT + ScalePrinter SOURCE ZIP used for both binaries.
4. Manifest with exact versions/SHAs, board/build configuration, toolchain, CI run, reproducible build instructions, filenames, sizes and SHA-256.
5. Independently verified SHA-256 checksums.

Canonical filenames:
`CT-v<CT_VERSION>_ScalePrinter-v<APP_VERSION>_<BOARD>_<BUILD_ID>.bin`
`CT-v<CT_VERSION>_ScalePrinter-v<APP_VERSION>_SOURCE_<BUILD_ID>.zip`

BIN must be the OTA application image, not merged/full-flash. Never label a PR/development artifact as a stable release. Never present expired, incomplete, stale or source-mismatched artifacts as current. The merged-main delivery artifact is recorded above; it expires 2026-12-30.

## Next iteration

Recommended first task: resolve the highest-priority physical REQUEST validation on ESP32-C3, then verify Classic ESP32 mode switching without reboot. Keep hardware checks separate from code changes; implement only confirmed defects.

## Continuation rules

- At each iteration start, query live ScalePrinter and CT HEADs, open PRs, exact-SHA CI and this STATUS.
- Read only implementation, tests and CT contracts relevant to the selected task.
- Preserve verified protocols, UART settings, HPRT session sequence, label geometry, CT API boundary and resource constraints.
- For code changes, run native tests and CT integration builds for Classic ESP32 and ESP32-C3 on the exact tested SHA.
- Distinguish native tests, firmware compile, runtime measurements and physical observations.
- Update STATUS and DEVELOPMENT_HANDOFF when project state changes.
- Do not merge PRs or publish a stable release without explicit approval.
