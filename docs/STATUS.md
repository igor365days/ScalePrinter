# ScalePrinter — current project status

Updated: 2026-12-16. GitHub is authoritative. This file describes the current state of `main`; completed iteration details are retained in Git history.

## Current state

**CT metadata integration and the consolidated application UI are merged, CI-verified and physically accepted on both supported boards.** ScalePrinter remains a development application (`0.1.0-dev`), not a stable release.

- Repository: https://github.com/igor365days/ScalePrinter
- PR #12 application merge commit and post-merge CI validation baseline: `1265ee37ce2484663b6a39b1738cd4165aefdfdf`. Subsequent commits on `main` in this documentation update change documentation only; query GitHub for the live branch tip.
- CT repository: https://github.com/igor365days/CT
- CT PR #19 code merge commit: `d761928fcf34a5f73fd15de9539a8760915d07f1`. CT main also contains subsequent STATUS-only documentation updates; query GitHub for its live branch tip.
- ScalePrinter PR #12: MERGED — https://github.com/igor365days/ScalePrinter/pull/12
- CT PR #19: MERGED — https://github.com/igor365days/CT/pull/19
- Open ScalePrinter PR #10: `feat/reproducible-build-delivery`, head `316b86d8e0f70750a2143a8d699cd4fcb01bb6dc`. Purpose: automate the standard integration-build delivery contract (separate OTA BINs for both boards, exact CT + APPLICATION source ZIP, manifest, SHA256SUMS, diagnostics and one complete CI artifact). It is a build/delivery workflow task, **not** the STABLE ↔ REQUEST switching test. PR #10 is stacked on the former PR #8 branch and GitHub reports `mergeable=false` against its recorded base snapshot. It is not part of main; review/rebase against current main before deciding whether to continue or close. Do not merge without explicit approval.
- Current application version: `0.1.0-dev`. No stable ScalePrinter tag/release is published.

## Latest main validation

All results below are for exact ScalePrinter main SHA `1265ee37ce2484663b6a39b1738cd4165aefdfdf`.

- Native tests: PASS — run #225, https://github.com/igor365days/ScalePrinter/actions/runs/49809835427.
- CT + APPLICATION integration: PASS — run #200, https://github.com/igor365days/ScalePrinter/actions/runs/49809835483.
- Integration matrix: Classic ESP32 PASS; ESP32-C3 PASS; complete two-target delivery package PASS.
- Main delivery artifact: ID `17007130282`, `scaleprinter-complete-delivery-1265ee37ce2484663b6a39b1738cd4165aefdfdf`, 1,881,874 bytes, expires 2026-12-30. Digest: `sha256:4e11ccafef486e325c0e791e4fe7b4a9bb686ee7283bc672801de9b0666d7653`. Verify manifest and checksums before use; do not use after expiry.
- Per-target CI artifacts: ESP32-C3 ID `17006022270`; Classic ESP32 ID `17004692759`. Prefer the complete package.
- Physical /status verification: PASS on Classic ESP32 and ESP32-C3 using CT `d761928fcf34a5f73fd15de9539a8760915d07f1` + ScalePrinter `5c8daeb4ec037fabc609b9b52794208ba0417bce`, CI build #199. Both screenshots show correct CT/APPLICATION identities, COMMON `WEB_READY`, APPLICATION `RUNNING`, last error 0 and queue overflows 0.
- The tested APPLICATION source commit is the exact PR code merged by main commit `1265ee37ce2484663b6a39b1738cd4165aefdfdf`; the merge commit adds merge ancestry, not different application source.

## Architecture boundary

Hardware → CT (COMMON) → APPLICATION.

- CT/COMMON owns generic lifecycle, configuration/storage, networking, HTTP/authentication, physical UART/GPIO, generic TCP, OTA, system diagnostics and public application APIs.
- ScalePrinter owns scale profiles and protocol interpretation, product catalog/import, label templates, print commands/ZPL, HPRT application behavior and application UI/routes.
- Current runtime selects one APPLICATION. Do not add a multi-application dispatcher.
- Do not duplicate CT facilities in ScalePrinter. Prefer existing CT APIs and bounded buffers. Avoid extra tasks, timers, polling, dependencies, dynamic allocation and storage writes without measured justification.

## Implemented behavior

### Profiles and operating modes

- Supported modes: STABLE and CAS PR-II REQUEST. CONTINUOUS is reserved for compatibility and rejected.
- REQUEST selects the PR-II parser and fixed 15-byte framing internally; parser/framing are not user-facing settings.
- Backend normalizes REQUEST settings independently of browser values.
- REQUEST profile persistence round-trip is implemented. User confirmed selection persists after reboot on Classic ESP32 and ESP32-C3.
- Supported profile save attempts UART reacquisition even if UART was previously unavailable. Failure is reported as FAULTED / ERROR_UART_ACQUIRE and the action fails.
- Profile-page «Считать вес» has a dedicated asynchronous handler and waits for the result.
- Bounded REQUEST trace diagnostics use the existing `/application/weight-status` endpoint/UI; no additional task, timer or endpoint was introduced.

### CAS PR-II REQUEST protocol — preserve

1. Send `0x05`.
2. Wait for ACK `0x06`.
3. Only after ACK, send `0x11`.
4. Receive exactly 15 bytes: `01 02 [S/U] [7 ASCII weight chars] 6B 67 [XX] 03 04`.
5. Treat `XX` as uninterpreted.

Valid zero and negative readings (including `-0.001`) are accepted. No response, timeout or malformed frame must not synthesize zero or a new reading. Retry after COMPLETE/TIMEOUT/ERROR is supported. Automatic printing remains limited to stable nonzero readings.

Confirmed ESP32-C3 SuperMini + MAX3232 wiring: MAX3232 TXD → GPIO4 (UART RX), RXD → GPIO3 (UART TX), 9600 baud, 8N1, no flow control. Preserve unless controlled evidence proves otherwise. STABLE behavior and confirmed UART/protocol settings must not be changed without reproducible evidence and controlled validation.

### UI baseline

- Main APPLICATION page contains four sections in order: selected scales/mode, template, product, weight input/printing. Profile management is under Settings.
- Selected-profile summary/editor is consolidated. Manufacturer, model and operating mode are editable; hidden parser/UART/framing payload values are retained.
- UART/port settings are not exposed in the ScalePrinter editor; CT remains physical UART owner.
- Profile list omits ID/baud details, highlights selected profile, and keeps selection/deletion controls in their agreed positions.
- Settings and template section headings use CT's compact `.profile-title` typography.
- Separate REQUEST diagnostics panel was removed from `/scale-profiles`; main-page «Считать вес» remains.
- User physically confirmed tested settings/profile UI and template typography look correct.

### CT → APPLICATION build metadata

- CT owns the system `/status` page and metadata rendering.
- ScalePrinter supplies seven compile-time `CT_APP_BUILD_*` values through integration build staging.
- CT identity uses `CT_BUILD_*`; APPLICATION identity uses `CT_APP_BUILD_*`.
- Generated header is staged outside both source trees. No runtime handshake, polling, duplicate status page or APPLICATION-specific system identification service is used.
- Integration workflow pins exact CT merge SHA `d761928fcf34a5f73fd15de9539a8760915d07f1`.
- CT PR #19 fixed six empty-string comparisons in the CT status renderer and added a regression test. It is merged; the fix is in CT main.
- Physical /status verification on both boards for the merged CT source pair is complete.

## Remaining validation backlog

These items remain unverified or only partially verified. CI compilation is not physical validation.

1. Classic ESP32: test STABLE ↔ REQUEST switching without reboot after UART reacquisition changes.
2. ESP32-C3: explicitly verify the complete physical REQUEST exchange, including ACK, command, response and retry after timeout/error.
3. Verify profile-page «Считать вес» result and expected print behavior on hardware.
4. Verify browser live-weight refresh on hardware.
5. Complete scale/profile/catalog/import/template/recovery regression.
6. Physically test HPRT HD600 printing.
7. Measure integrated runtime free/minimum heap, largest free block, APPLICATION stack high-water and CPU on both boards.
8. Review open PR #10 against current main; decide whether to rebase and retain or close it. Do not merge without explicit approval.

Confirmed by user: CAS PR-II STABLE and REQUEST work on Classic ESP32; REQUEST profile selection persists after reboot on both boards; CT-owned /status metadata renders correctly on both boards for the exact merged CT source pair. Do not extend these confirmations to unrelated runtime cases.

## Runtime resources and release readiness

- Native tests and firmware compilation are green on current main SHA `1265ee37ce2484663b6a39b1738cd4165aefdfdf`.
- Integrated runtime heap, largest free block, APPLICATION stack high-water and CPU have not yet been measured on both boards.
- Compile-time Flash/Static RAM figures are not runtime measurements.
- ScalePrinter is not a stable release. No stable ScalePrinter version/tag is published.
- Do not publish a stable version/tag without explicit user approval and completed release-readiness checks.

## Firmware delivery contract

The canonical policy is `docs/BUILD_ARTIFACT_DELIVERY.md`. PR #10 is intended to automate this policy in the integration workflow; until its changes are merged and verified on `main`, do not assume that every main-branch build already provides the complete standardized package. For every user handoff, follow the policy manually and verify the actual files.

Every complete user-facing delivery must contain:
1. OTA application BIN for Classic ESP32.
2. OTA application BIN for ESP32-C3.
3. Exact CT + ScalePrinter SOURCE ZIP used for both binaries.
4. Manifest with exact versions/SHAs, board/build configuration, toolchain, CI run, reproducible build instructions, filenames, sizes and SHA-256.
5. Independently verified SHA-256 checksums.

Canonical filenames:

`CT-v<CT_VERSION>_ScalePrinter-v<APP_VERSION>_<BOARD>_<BUILD_ID>.bin`

`CT-v<CT_VERSION>_ScalePrinter-v<APP_VERSION>_SOURCE_<BUILD_ID>.zip`

BIN must be the OTA application image, not merged/full-flash. Never label a PR/development artifact as a stable release. Never present expired, incomplete, stale or source-mismatched artifacts as current. The main delivery artifact above expires 2026-12-30.

## Next iteration

1. Review PR #10 against current main and resolve its disposition without merging it.
2. Start physical REQUEST validation on ESP32-C3: verify ACK → command → 15-byte response and retry after timeout/error.
3. Verify Classic ESP32 STABLE ↔ REQUEST switching without reboot.
4. Continue remaining hardware regression and HPRT HD600 checks.
5. Measure integrated runtime resources on both boards.
6. Implement only reproducible defects found during these checks; rerun native tests and exact-head CT integration builds for both targets.

## Continuation rules

- At each iteration start, query live ScalePrinter and CT HEADs, open PRs, exact-SHA CI and this STATUS.
- Read only implementation, tests and CT contracts relevant to the selected task.
- Preserve verified protocols, UART settings, HPRT session sequence, label geometry, CT API boundary and resource constraints.
- For code changes, run native tests and CT integration builds for Classic ESP32 and ESP32-C3 on the exact tested SHA.
- Distinguish native tests, firmware compile, runtime measurements and physical observations.
- Update STATUS and DEVELOPMENT_HANDOFF when project state changes.
- Do not merge PRs or publish a stable release without explicit approval.
