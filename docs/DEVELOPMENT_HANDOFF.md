# ScalePrinter — development handoff

Updated: 2026-12-16. GitHub is authoritative.

This is the operational handoff for the next development chat. Read this file and docs/STATUS.md first. Do not restart completed investigations or treat historical notes as current state.

## 1. Exact starting point

- Repository: igor365days/ScalePrinter.
- Active branch: fix/request-mode-selection.
- Latest tested application code/test HEAD: 3add75dd4db0d9110558fec657350ce5cde432aa. Latest documentation branch/PR HEAD after this synchronization: f408ea1796c0092a948a05d315175e21ea3f4959. Changes after the tested code HEAD are documentation-only.
- PR #11: https://github.com/igor365days/ScalePrinter/pull/11 — open, not merged, base main.
- ScalePrinter main: 2a73c89b85b8c5675a0852997a923ee7f5547a96.
- CT main: 2e17a4e43e149bdbd663978d5d93ca68a837fd1b.
- CT dependency: v1.0.0, SHA a3d1a04750645f57495f899e94c1abcf6bb525f2.
- Exact ScalePrinter HEAD native CI: PASS, run 49545609606.
- Exact ScalePrinter HEAD integrated build: PASS for Classic ESP32 and ESP32-C3, run 49545609591.
- Current phase: UI evolution iteration. The user has closed the current stabilization/physical-validation iteration for planning purposes; unresolved checks are deferred, not presumed passed. Not a stable release.

Always recheck these values against GitHub before acting; this handoff is a snapshot, not a substitute for live verification.

## 2. Architecture — mandatory boundary

Hardware → CT (COMMON) → APPLICATION.

CT/COMMON is one platform layer. CT owns generic controller lifecycle, configuration/storage, networking, HTTP/authentication, UART/GPIO, generic TCP, OTA, diagnostics and public application APIs.

ScalePrinter owns scale profiles/protocols, catalog/import, label templates, print commands/ZPL, HPRT application behavior and application UI.

Use existing CT public APIs. Do not copy CT implementation into ScalePrinter. One selected APPLICATION is supported in the current runtime; do not add a dispatcher.

## 3. Implemented behavior — do not rebuild

- Profile editor exposes operating mode, not internal parser/framing configuration.
- REQUEST selects PR-II parser and PR-II 15-byte framing automatically; backend enforces the same normalization.
- REQUEST profile persistence is implemented; user confirmed persistence after reboot on Classic ESP32 and ESP32-C3.
- After supported profile save, UART reacquisition is attempted even if UART was previously unavailable. Failure returns FAULTED / ERROR_UART_ACQUIRE and fails the action.
- Profile-page «Считать вес» has a dedicated asynchronous handler and waits for the result instead of immediately reloading.
- REQUEST trace is bounded and uses existing diagnostics endpoint/UI; no extra task/timer/endpoint.
- Native and two-target integration CI pass on current branch HEAD.

Do not reopen the earlier persistence investigation unless new physical evidence contradicts the above.

## 4. CAS PR-II protocol — preserve exactly

REQUEST:
1. Send 0x05.
2. Wait for ACK 0x06.
3. Only after ACK, send 0x11.
4. Receive exactly 15 bytes: 01 02 [S/U] [7 ASCII weight chars] 6B 67 [XX] 03 04.
5. Treat XX as uninterpreted.

Parser accepts valid zero and negative values, including -0.001. No response, timeout or malformed frame must not create a new reading or synthetic zero. Retry after COMPLETE/TIMEOUT/ERROR is supported. Auto-print only stable nonzero readings.

Modes are STABLE and REQUEST only. CONTINUOUS remains a reserved compatibility enum and is rejected.

Confirmed wiring for ESP32-C3 SuperMini + MAX3232: MAX3232 TXD → GPIO4 (UART RX); RXD → GPIO3 (UART TX); 9600 baud, 8N1, no flow control. Preserve unless controlled evidence proves otherwise.

STABLE is known-good and must not be changed as part of REQUEST-only work.

## 5. Current iteration — UI redesign

The previous stabilization/physical-validation iteration is closed by the user for planning purposes. This does not mean every known issue was fixed or every physical test passed.

### Main APPLICATION page

Retain only these sections, in order:
1. Selected scales and operating mode (current «Профиль весов» content).
2. Template (current «Шаблон этикетки» content).
3. Product (current «Товар» content).
4. Weight input parameters and printing (current «Текущий вес» content).

Remove other content from the main page. Move «Профили весов» into «Настройки».

### Scale profiles page

- Place selected scales/profile summary at the top.
- Manufacturer and model on one row; operating mode below/alongside as appropriate.
- Remove UART/port configuration fields from ScalePrinter; CT owns these settings.
- In the profile list, remove ID and baud-rate details.
- Selected marker on the left, delete action on the right, and visual highlighting for the selected item.
- Keep the remaining profile-management controls/content below the selected-profile summary.

Preserve existing storage and selection behavior, CT boundary, protocols and resource constraints. Inspect actual implementation before choosing markup/layout details.

### Deferred follow-up backlog

1. Classic ESP32 STABLE ↔ REQUEST switching without reboot after UART reacquisition changes.
2. Explicit physical REQUEST exchange on ESP32-C3.
3. Physical verification of profile-page «Считать вес» result and print behavior.
4. Browser live-weight refresh on hardware.
5. Full scale/profile/catalog/import/template/recovery regression.
6. Physical HPRT HD600 printing.
7. Integrated runtime heap/minimum/largest block/stack high-water/CPU measurements on both targets.

Confirmed by user: STABLE and REQUEST work on Classic ESP32; REQUEST profile selection persists after reboot on both boards. Deferred items are not to be described as passed/fixed.

## 6. Resource and implementation constraints

Minimize Flash, Static RAM, Heap/largest free block, stack, CPU, temporary buffers, background activity, network use and storage writes. Prefer bounded buffers and existing CT services.

Avoid new polling, tasks, timers, libraries, dynamic allocations or storage writes without a measured need. Assess total CT + APPLICATION cost. Earlier stack-pressure mitigation moved the 1,376-byte profile scratch buffer to bounded static storage; do not casually move it back to the 4 KB APPLICATION worker stack.

Do not change NVS keys, storage format, CT API, UART sequence, scale protocol, HPRT session sequence or verified label geometry without evidence and a controlled regression.

## 7. Required engineering loop

For each logically complete iteration:

1. Verify live repository HEAD, PR base/head/state and exact-SHA CI.
2. Read only the relevant implementation, tests and CT contract.
3. Implement the complete bounded change with native regression coverage.
4. Run native tests.
5. Run CT integration compilation for Classic ESP32 and ESP32-C3.
6. Inspect CI results on the exact tested SHA.
7. Update STATUS and this handoff when actual project state changes.
8. Commit logical changes. Keep work on the appropriate branch; do not rewrite main history.

Clearly distinguish native test result, firmware compile/integration result, runtime measurements and physical hardware result. Compilation is not physical validation.

## 8. Firmware delivery contract

Every complete user-facing delivery requires:
- Classic ESP32 OTA application .bin;
- ESP32-C3 OTA application .bin;
- complete source ZIP for the exact CT + ScalePrinter source pair;
- manifest with versions, full SHAs, board configs, toolchain, CI run, reproducible build instructions, filenames, sizes and SHA-256;
- independently verified checksums.

Canonical filenames:
CT-v<CT_VERSION>_ScalePrinter-v<APP_VERSION>_<BOARD>_<BUILD_ID>.bin
CT-v<CT_VERSION>_ScalePrinter-v<APP_VERSION>_SOURCE_<BUILD_ID>.zip

BIN files must be OTA application images, not merged/full-flash images. Do not deliver expired, stale, incomplete or source-mismatched artifacts as current. Clearly label PR builds as development. A successful compile does not make a stable release.

## 9. Approval boundary

Do not merge PR #11 or any other PR without explicit user approval. Do not publish a stable ScalePrinter tag/release without explicit approval. Normal branch commits, tests, documentation synchronization and CI verification do not require repeated permission.

## 10. Immediate next task

Start the UI redesign described in section 5. First inspect the current main-page and profile-page routes/components, plus the Settings navigation, then implement the full logically connected UI change with native regression tests and CT integration builds for both targets. Do not block this work on the deferred hardware backlog unless a concrete dependency or correctness risk requires it.
