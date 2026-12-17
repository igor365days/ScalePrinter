# ScalePrinter — development handoff

Updated: 2026-12-16. GitHub is authoritative. This is the operational starting point for the next development iteration. Read this file and `docs/STATUS.md`; STATUS contains the full project record.

## 1. Exact starting point

- Repository: `igor365days/ScalePrinter`.
- PR #12 application merge commit / post-merge CI baseline: `1265ee37ce2484663b6a39b1738cd4165aefdfdf`. Later `main` commits in this documentation sync are documentation-only; query GitHub for the live tip.
- CT repository: `igor365days/CT`.
- CT PR #19 code merge commit: `d761928fcf34a5f73fd15de9539a8760915d07f1`. CT main has later STATUS-only documentation updates; query GitHub for the live tip.
- ScalePrinter PR #12: merged at `1265ee37ce2484663b6a39b1738cd4165aefdfdf`.
- CT PR #19: merged at `d761928fcf34a5f73fd15de9539a8760915d07f1`.
- Open ScalePrinter PR #10: `feat/reproducible-build-delivery`, head `316b86d8e0f70750a2143a8d699cd4fcb01bb6dc`. Its purpose is to automate the standard CT + APPLICATION delivery format: OTA BINs for both boards, one exact-source ZIP, manifest, SHA256SUMS, diagnostics and a complete CI artifact. It is **not** the STABLE ↔ REQUEST switching test. PR #10 is stacked on the former PR #8 branch; GitHub reports `mergeable=false` against its recorded base snapshot. It is not in main. Reconcile it against current main before deciding whether to retain or close; do not merge without explicit approval.
- Application version: `0.1.0-dev`; no stable ScalePrinter release/tag exists.

## 2. Latest validation and physical acceptance

All CI results below are for exact ScalePrinter main SHA `1265ee37ce2484663b6a39b1738cd4165aefdfdf`.

- Native tests PASS: run #225 — https://github.com/igor365days/ScalePrinter/actions/runs/49809835427.
- Integration PASS: run #200 — https://github.com/igor365days/ScalePrinter/actions/runs/49809835483.
- Integration jobs: Classic ESP32 PASS, ESP32-C3 PASS, complete delivery package PASS.
- Complete main delivery artifact ID `17007130282`; expires 2026-12-30. Verify manifest/checksums before use; do not use after expiry.
- Physical /status verification PASS on both boards for CT `d761928fcf34a5f73fd15de9539a8760915d07f1` and APPLICATION `5c8daeb4ec037fabc609b9b52794208ba0417bce`, CI build #199. Both screenshots show correct identities, COMMON `WEB_READY`, APPLICATION `RUNNING`, last error 0 and queue overflows 0.
- User confirmed the tested settings/profile UI and template typography. This does not validate scale exchange, live refresh or printer operation.

## 3. Architecture — mandatory boundary

Hardware → CT (COMMON) → APPLICATION.

CT/COMMON is one platform layer. CT owns lifecycle, configuration/storage, networking, HTTP/authentication, physical UART/GPIO, generic TCP, OTA, diagnostics and public application APIs.

ScalePrinter owns scale profiles/protocol interpretation, product catalog/import, label templates, print commands/ZPL, HPRT application behavior and application UI.

Use existing CT public APIs. Do not duplicate CT implementation in ScalePrinter. Current runtime selects one APPLICATION; do not add a dispatcher.

## 4. Implemented behavior — do not rebuild

- Supported modes: STABLE and CAS PR-II REQUEST. CONTINUOUS is reserved for compatibility and rejected.
- REQUEST automatically selects PR-II parser and fixed 15-byte framing; backend normalizes settings independently of browser input.
- REQUEST profile persistence is implemented; user confirmed persistence after reboot on Classic ESP32 and ESP32-C3.
- Supported profile save attempts UART reacquisition. Failure reports FAULTED / ERROR_UART_ACQUIRE and fails the action.
- Profile-page «Считать вес» waits asynchronously for its result.
- REQUEST trace is bounded and uses existing diagnostics; no additional task, timer or endpoint.
- Main page has four sections: selected scales/mode, template, product, weight input/printing.
- Profile editor consolidates selected-profile summary and editing; hidden parser/UART/framing payload values are preserved. UART configuration remains CT-owned and is not exposed in this editor.
- Settings/template section headings use CT `.profile-title` typography.
- CT metadata is compile-time only: ScalePrinter stages seven `CT_APP_BUILD_*` values; CT owns rendering on `/status`. No runtime handshake, polling or duplicate status page exists.

## 5. CAS PR-II REQUEST protocol — preserve exactly

1. Send `0x05`.
2. Wait for ACK `0x06`.
3. Only after ACK, send `0x11`.
4. Receive exactly 15 bytes: `01 02 [S/U] [7 ASCII weight chars] 6B 67 [XX] 03 04`.
5. Treat `XX` as uninterpreted.

Valid zero and negative readings, including `-0.001`, are accepted. No response, timeout or malformed frame must not create a new reading or synthetic zero. Retry after COMPLETE/TIMEOUT/ERROR is supported. Automatic printing remains limited to stable nonzero readings.

Confirmed ESP32-C3 SuperMini + MAX3232 wiring: MAX3232 TXD → GPIO4 (UART RX); RXD → GPIO3 (UART TX); 9600 baud, 8N1, no flow control. Preserve unless controlled evidence proves otherwise. STABLE is known-good and must not be changed as part of REQUEST-only work.

## 6. UI baseline to preserve

- Main page: four sections in order — selected scales/mode, template, product, weight input/printing. Profile management is under Settings.
- Selected profile editor is consolidated; manufacturer, model and mode are editable once each.
- Hidden parser/UART/framing values remain in update payload to preserve existing profile data.
- UART/port settings are not visible/editable in ScalePrinter; CT owns physical UART configuration.
- Profile list omits ID and baud details, marks selection on the left, delete on the right, and highlights the selected profile.
- Settings and template section headings use compact CT `.profile-title` typography.
- Separate REQUEST diagnostics panel was removed from `/scale-profiles`; main-page «Считать вес» remains.
- User confirmed tested settings/profile UI and template typography.

Do not infer new visual requirements. Inspect current implementation and native assertions before changing UI.

## 7. Deferred physical and runtime backlog

Not confirmed complete:

1. Classic ESP32 STABLE ↔ REQUEST switching without reboot after UART reacquisition changes.
2. Full physical REQUEST exchange on ESP32-C3, including ACK/command/response and retry after timeout/error.
3. Profile-page «Считать вес» result and expected print behavior on hardware.
4. Browser live-weight refresh on hardware.
5. Full scale/profile/catalog/import/template/recovery regression.
6. Physical HPRT HD600 printing.
7. Integrated runtime free/minimum heap, largest free block, APPLICATION stack high-water and CPU measurements on both boards.

Recommended first hardware task: ESP32-C3 full REQUEST exchange. Do not change code until a reproducible defect is observed.

## 8. Resource and implementation constraints

Minimize Flash, Static RAM, Heap/largest free block, stack, CPU, temporary buffers, background activity, network use and storage writes. Prefer bounded buffers and existing CT services.

Avoid new polling, tasks, timers, libraries, dynamic allocations or storage writes without measured need. Assess total CT + APPLICATION cost. The 1,376-byte profile scratch buffer was moved to bounded static storage to reduce pressure on the 4 KB APPLICATION worker stack; do not casually move it back.

Do not change NVS keys, storage format, CT API, UART sequence, scale protocol, HPRT session sequence or verified label geometry without evidence and controlled regression.

## 9. Engineering loop

1. Verify live repository HEAD, open PRs and exact-SHA CI.
2. Read only relevant implementation, tests and CT contract.
3. Implement a bounded change with native regression coverage.
4. Run native tests.
5. Run CT integration builds for Classic ESP32 and ESP32-C3.
6. Inspect CI results on the exact tested SHA.
7. Perform physical checks separately where applicable.
8. Update STATUS and this handoff when state changes.
9. Commit logical changes; do not rewrite main history.

Clearly distinguish native tests, firmware compilation, runtime measurements and physical observations. Compilation is not physical validation.

## 10. Firmware delivery contract

The canonical detailed policy is `docs/BUILD_ARTIFACT_DELIVERY.md`. PR #10 is the automation work for this contract, not a scale-mode switching task. Until that automation is merged and verified on `main`, enforce the same package format manually for every user handoff.

Every complete user-facing delivery requires:
- Classic ESP32 OTA application BIN;
- ESP32-C3 OTA application BIN;
- exact CT + ScalePrinter source ZIP;
- manifest with versions, full SHAs, board configurations, toolchain, CI run, reproducible build instructions, filenames, sizes and SHA-256;
- independently verified SHA-256 checksums.

Canonical filenames:

`CT-v<CT_VERSION>_ScalePrinter-v<APP_VERSION>_<BOARD>_<BUILD_ID>.bin`

`CT-v<CT_VERSION>_ScalePrinter-v<APP_VERSION>_SOURCE_<BUILD_ID>.zip`

BIN files must be OTA application images, not merged/full-flash. Do not deliver expired, stale, incomplete or source-mismatched artifacts as current. Clearly label development builds; successful compilation does not make a stable release.

## 11. Approval boundary and next tasks

- Do not merge any PR without explicit user approval.
- Do not publish a stable ScalePrinter tag/release without explicit user approval.
- PR #10 remains open and not mergeable against its recorded base. Review/reconcile it against current main before deciding whether to retain or close it. Do not merge without approval.
- Next: physically validate the complete ESP32-C3 REQUEST exchange, then test Classic ESP32 STABLE ↔ REQUEST switching without reboot. Record observations and fix only confirmed defects.
