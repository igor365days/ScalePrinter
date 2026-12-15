# ScalePrinter — DEVELOPMENT HANDOFF

Updated: 2026-12-14. GitHub is authoritative; this document is a continuation aid, not a substitute for checking GitHub.

## A. Project context

ScalePrinter is an APPLICATION in the ecosystem:

`ESP32 hardware → CT (COMMON) → ScalePrinter APPLICATION`

CT owns controller lifecycle, networking/Wi-Fi, HTTP/auth, physical UART/GPIO, generic TCP, storage, OTA and system diagnostics. ScalePrinter owns scale profiles/protocol interpretation, product catalog/import, label templates, print commands/ZPL, HPRT application behavior and application UI/routes. The current composition supports one selected APPLICATION; do not build a multi-app dispatcher.

Key references:
- [ScalePrinter README](../README.md)
- [Current project STATUS](STATUS.md)
- [RS operating contract](SCALE_RS_OPERATING_MODES.md)
- [CT README](https://github.com/igor365days/CT/blob/main/README.md)
- [CT STATUS](https://github.com/igor365days/CT/blob/main/docs/STATUS.md)
- [CT release policy](https://github.com/igor365days/CT/blob/main/docs/RELEASING.md)

## B. Current GitHub state (checked 2026-12-14)

Repositories:
- ScalePrinter `main`: `168acd2f640ce86c2edde604a679861f81f68158`.
- CT `main`: `2e17a4e43e149bdbd663978d5d93ca68a837fd1b`.
- Integration CT dependency: release `v1.0.0`, exact SHA `a3d1a04750645f57495f899e94c1abcf6bb525f2`.

ScalePrinter stacked PR chain (all open, none merged):
1. [PR #4](https://github.com/igor365days/ScalePrinter/pull/4), branch `chore/align-scalepinter-with-ct-platform`, base `main`, head `d2813ea...`.
2. [PR #5](https://github.com/igor365days/ScalePrinter/pull/5), branch `fix/weight-ui-refresh`, base PR #4, head `a7830e4...`, Draft.
3. [PR #6](https://github.com/igor365days/ScalePrinter/pull/6), branch `docs/scale-rs-operating-modes`, base PR #5, head `473f982...`.
4. [PR #7](https://github.com/igor365days/ScalePrinter/pull/7), branch `fix/prii-request-zero-reading`, base PR #6, Draft.

PR #7 code/test head: `ac9a7739a11e26b2e8657fdac38cda0ec0436487`. Documentation commits on the same branch: STATUS refresh `44f2c3eb21dac279bbe332c11fbab1c0e866802a`, handoff addition `e594af77c50cbf7b22a34c7c80aa08bcbc0f061d`, CI/artifact STATUS refresh `eb603f88eeb1e03a3ac9fcf0c14428157f9c7850`, PR-head clarification `e94c5cfc7dc06db16734dd4b0a4110d0ec0dda6b`, and live-PR-state clarification `fae5382b1795c38766226315f579652ce29e4842`. These are documentation-only commits after the code/test head. Always query the live branch HEAD before continuing. ScalePrinter Issue #3 is open. CT Issues #5 (release follow-up record) and #8 (standalone APPLICATION lifecycle follow-up) are open; they are not blockers for ScalePrinter integration with CT v1.0.0.

## C. Completed work and verification

Implemented on the PR chain:
- CT v1.0.0 immutable SHA pin and APPLICATION-owned integration workflow for ESP32-C3 and Classic ESP32.
- Browser weight page no-store behavior and 5-second AbortController deadline while preserving the existing 1-second retry cycle.
- Two allowed scale modes only: `STABLE` and PR-II `REQUEST`; legacy `CONTINUOUS` enum value remains reserved but is rejected.
- Existing PR-II request sequence preserved: `0x05` → wait ACK `0x06` → `0x11` → receive/parse 15-byte response.
- A valid 15-byte response may contain a real zero reading. No packet, malformed frame or timeout must not synthesize a new reading.
- Automatic printing remains limited to stable nonzero measurements.
- Native tests now include request progression, zero/nonzero response, timeout and millis wraparound, malformed frame, and retry re-arm after TIMEOUT/ERROR.

Verification:
- Native tests on code/test head `ac9a7739...`: PASS, [run 49276726984](https://github.com/igor365days/ScalePrinter/actions/runs/49276726984).
- Integration run for that head: **PASS** on ESP32-C3 and Classic ESP32, [run 49276727016](https://github.com/igor365days/ScalePrinter/actions/runs/49276727016).
- Previous code head `2987121c...` had native PASS [49271328516](https://github.com/igor365days/ScalePrinter/actions/runs/49271328516) and integration PASS for both targets [49271328422](https://github.com/igor365days/ScalePrinter/actions/runs/49271328422).

Firmware files were extracted from exact-head artifacts of run 49276727016 for code head `ac9a7739a11e26b2e8657fdac38cda0ec0436487`. These are development/PR artifacts, not stable releases. The package contains app-only and merged 4 MiB images, bootloader and partition components for both targets, resource profiles and SHA-256 checksums. Artifact IDs: C3 `16744939368`; Classic `16745351504`; expiration 2026-12-28.

## D. Unfinished work, defects and limits

- Physical CAS PR-II REQUEST-mode validation: not yet performed/confirmed. Required cases: nonzero response, actual zero response if the scale sends it, no response/timeout, and second manual request after TIMEOUT/ERROR.
- Physical browser live-weight refresh check: pending.
- Physical HPRT HD600 test: pending.
- Full scale profiles/catalog/import/template/backup/rollback/reboot recovery checklist: pending.
- Integrated runtime heap, minimum free heap, largest free block, stack high-water and CPU: not measured.
- CI compile/native tests do not establish physical hardware behavior.
- Existing compiler warnings: deprecated volatile increments (four in CT, two in ScalePrinter); not fixed in this scope.
- ScalePrinter main STATUS was stale. Updated STATUS and this handoff are currently on the PR #7 branch, not yet on main. CT STATUS also needs a small main-SHA refresh to reflect CT main `2e17a4e...`.

Hardware/protocol facts not to change without reproducible evidence:
- CAS PR-II + ESP32-C3 SuperMini + MAX3232: MAX3232 TXD→GPIO4 (UART RX), RXD→GPIO3 (UART TX), 9600 baud, 8N1, no flow control.
- In PR-II STABLE mode, zero→stable nonzero sends; nonzero→nonzero and nonzero→zero may send nothing; subsequent zero→nonzero sends again. No packet is not zero/removal.
- HPRT HD600 uses TCP port 9100/ZPL-II and three separate sessions: PRODUCT_NAME.ZPL, close; WORKING.ZPL, close; call forms FN1–FN6, close. Preserve UTF-8→CP1251, geometry and FN mapping.

## E. Next actions

1. Recheck current PR #7 head and finish CI run 49276727016. If both integration jobs succeed, download artifacts for the exact current code head, extract firmware images, verify file sizes and SHA-256, and update STATUS/HANDOFF with artifact IDs and expiry.
2. Update PR #7 description to include retry tests and final CI results.
3. Review request UI action lifecycle and verify reissue after TIMEOUT/ERROR at application level; extend native tests only if a real gap is found.
4. Physically test PR-II REQUEST mode and browser refresh; record exact setup and observed outcomes.
5. Execute catalog/template/import/recovery tests and physical HPRT test.
6. Measure integrated runtime resources on both targets.
7. After the stacked PR chain is reviewed and merged with explicit user approval, define/publish a versioned ScalePrinter firmware release with exact CT/Application SHAs, metadata and checksums. Do not tag an unmerged stacked branch.

## F. Rules for continuation

New chat procedure:
1. Read this file first.
2. Read ScalePrinter `docs/STATUS.md` and CT `docs/STATUS.md`.
3. Query GitHub for current main/branch SHAs, PRs, Issues, CI and artifacts.
4. Compare GitHub state with this handoff; GitHub wins. Update docs if they diverge.
5. Continue from the first unfinished item above; do not repeat completed research.

Do not:
- merge any PR without explicit user approval;
- rewrite main history;
- duplicate CT mechanisms in ScalePrinter;
- change verified scale/printer command sequences, UART settings, parsers, print rules, ZPL geometry or storage formats without evidence;
- add unnecessary tasks, timers, polling, dynamic buffers or dependencies;
- conflate native tests, firmware compile, integration CI, runtime measurement and physical validation.

Before ending a substantial iteration, save code/docs/tests to GitHub, refresh STATUS and this handoff, record exact commits and CI runs, state limitations, and leave a concrete next action.



## Continuation update — REQUEST protocol trace (2026-12-15)

- Added a fixed 384-byte ring log to the ScalePrinter APPLICATION REQUEST state machine. It records actual UART TX write counts (0x05, 0x11), each actually read RX byte, recognized ACK, state transitions, valid/invalid frame result, parsed weight, UART operation errors and timeout phase.
- Trace is exposed as a field in the existing /application/weight-status response and rendered in a scrollable preformatted field beside the «Считать вес» button on /scale-profiles.
- The trace is REQUEST-only. The STABLE receive/parser path, CT source/API, UART configuration and confirmed PR-II command sequence are unchanged. No extra endpoint, controller task, timer or dependency.
- The bounded ring and snapshot each reserve 384 bytes. Snapshot publication writes directly into the shared snapshot to avoid a large local object on the 4 KB APPLICATION worker stack. No heap allocation.
- Native test coverage was extended for the trace UI and source instrumentation. Recheck exact live branch HEAD and CI before firmware packaging; do not treat compile success as physical CAS PR-II validation.

## Continuation update — manual PR-II request UI (2026-12-14)

- User identified that the main `/application` page had no visible request control although the PR-II REQUEST state machine and `scale-read` APPLICATION action already existed.
- Added a button on the current-weight card only when the selected profile mode is REQUEST. It submits the existing `scale-read` action, then reads `/application/weight-status` until COMPLETE/TIMEOUT/ERROR; terminal UI messages are explicit and the button is re-enabled for retry.
- Weight-status JSON now exposes request mode and state. State values follow `ScaleRequestState`: IDLE=0, WAIT_ACK=1, SEND_REQUEST=2, WAIT_FRAME=3, COMPLETE=4, TIMEOUT=5, ERROR=6.
- Polling is browser-side and bounded to 12 seconds for the explicit user request; no controller task/timer, protocol change, CT change, or additional dependency.
- Changed `applications/scaleprinter/ct_application_binding.h` and `tests/native/test_weight_ui_refresh.js` on PR #7 branch. UI regression assertions cover button presence, action wiring, TIMEOUT and ERROR handling.
- Latest code commit: see live PR #7 head. CI and hardware tests must be rechecked; physical CAS PR-II REQUEST test remains pending.


## Continuation update — CI and firmware after request button (2026-12-14)

- Live PR #7 head is `97c063cd2287a2a072de76f57a2fd911017b487c`, branch `fix/prii-request-zero-reading`, base PR #6 branch `docs/scale-rs-operating-modes`. PR remains open/Draft/unmerged.
- Native tests PASS: run `49285882701`.
- CT v1.0.0 + ScalePrinter integration PASS on ESP32-C3 and Classic ESP32: run `49285882695`.
- Exact-head artifacts: C3 `16749988425`, Classic ESP32 `16751251906`, expire 2026-12-28. Source pair: APPLICATION `97c063cd2287a2a072de76f57a2fd911017b487c`, CT `a3d1a04750645f57495f899e94c1abcf6bb525f2`.
- Compile-time resource profile: C3 Flash 1,355,737 B (68%), Static RAM 54,608 B (16%); Classic Flash 1,256,000 B (63%), Static RAM 64,216 B (19%). Runtime heap/largest block/stack/CPU remain unmeasured.
- Local firmware package `/mnt/data/ScalePrinter-firmware-PR7-97c063cd.zip`, SHA-256 `3ae77493e90f978b34099e906974fcc527cfe2c1114dbb264535f98162e5e99b`; includes app-only and merged 4 MiB images, bootloader, partition tables, compile logs, resource profiles and SHA256SUMS. Development build only, not a stable release.
- Current next work: inspect and improve the application-level request UI test coverage if warranted; physical PR-II REQUEST validation remains required. Then physical live-weight refresh, HPRT HD600, full application recovery checklist and runtime resource measurements.


## Continuation update — profile editor usability follow-up (2026-12-14)

The user tested PR-II REQUEST configuration and correctly identified the previous editor as non-user-friendly: it exposed an internal framing selector and allowed an invalid mode/framing combination. The previous «Операция не выполнена» message did not explain the cause.

Changes on `fix/profile-editor-auto-framing` (stacked on `fix/prii-request-zero-reading`, PR #7):
- Mode labels are now «По стабилизации веса» and «По запросу».
- Frame format is no longer a user-facing selector; it is submitted as a hidden field.
- Changing mode selects compatible framing automatically: PR-II REQUEST → PR-II 15-byte; PR-II STABLE → CRLF three lines; non-PR-II stable → CRLF line.
- REQUEST option is disabled for non-PR-II parsers; switching parser away from PR-II falls back to STABLE.
- Native UI regression assertions added. Workflow PR base filters include PR #7 branch so native and both-target integration CI can run on the follow-up PR.
- CI has not yet been observed for this new branch. Do not claim the change validated until native and integration runs pass.
- No CT code, public API, UART sequence, parser behavior, storage format, task, timer, polling or dependency changed.

Next: open/review PR #8 against PR #7 branch, verify native and ESP32-C3/Classic ESP32 integration CI, then continue with physical PR-II REQUEST tests. Do not merge without explicit approval.


## Profile editor UX follow-up — CI completed (2026-12-14)

Final source HEAD: `e9162446a78dc5468a30314138b9e50955a9f2ef`, branch `fix/profile-editor-auto-framing`, stacked PR #8 on PR #7.

CI:
- Native tests PASS: run `49291242181` (#50).
- Integrated CT v1.0.0 firmware compile PASS for ESP32-C3 and Classic ESP32: run `49291242318` (#26).
- Initial integration run #25 failed at C++ compilation due to a quote in an inline JS selector; changed selector to unquoted attribute value and reran. Final run #26 passes both targets.

Resource profiles:
- ESP32-C3 Flash 1,356,379 B (68%); Static RAM 54,608 B (16%).
- Classic ESP32 Flash 1,256,640 B (63%); Static RAM 64,216 B (19%).
- Artifacts: ESP32-C3 `16752499559`, Classic ESP32 `16753803078`, expire 2026-12-28.
- CT SHA: `a3d1a04750645f57495f899e94c1abcf6bb525f2`.

Next:
1. If needed, retrieve the matching firmware artifacts from run #26; they are development artifacts, not a stable release.
2. User should validate the profile page: PR-II REQUEST selection, automatic 15-byte framing, save and reload persistence, STABLE selection, and mode change behavior. Confirm visible format selector is absent.
3. Perform physical CAS PR-II REQUEST tests (valid nonzero, actual zero if transmitted, no response/timeout, retry after timeout/error).
4. Measure runtime heap/minimum/largest free block/stack high-water/CPU on both targets.
5. Physical HPRT HD600 testing remains outstanding.

Do not merge PR #8 or any stacked PR without explicit user approval. Firmware compilation is not hardware validation.


## REQUEST mode UX/persistence follow-up — 2026-12-15

- Requirement: user selects only «По запросу»; the APPLICATION must resolve required protocol settings itself.
- Branch `fix/request-mode-selection` starts from current `main`.
- UI no longer disables REQUEST based on the visible Parser field. Selecting REQUEST automatically selects PR-II parser and PR-II 15-byte framing; initial page state is normalized too.
- Backend `profileEditorUpdate()` independently forces PR-II parser and PR-II 15-byte framing whenever REQUEST is submitted. This prevents a stale/inconsistent form payload from causing a silent fallback to STABLE.
- Native regression test covers REQUEST submitted with parser=1 and framing=1; it asserts persisted profile model becomes REQUEST + PR-II + PR-II 15-byte framing.
- Pending: run native tests and CT integration builds for ESP32-C3 + Classic ESP32; inspect CI; then physical Classic ESP32 save/reload verification. Do not claim hardware persistence is fixed until that physical check passes.


## REQUEST profile persistence round-trip regression — 2026-12-15

- Added a native repository-cycle test to `tests/native/scaleprinter_config_test.cpp`. It starts from a default profile set, submits REQUEST with stale/non-PR-II parser and stable framing values, then exercises `saveScaleProfileSet()` against a fake implementation of the CT Storage API.
- The test verifies inactive-bank write, readback/CRC validation, active-bank marker, simulated reboot, reload, and all three persisted fields: REQUEST, PR-II parser, PR-II 15-byte framing.
- It also forces the active-marker write to fail on a subsequent save and confirms the old committed bank remains authoritative after reload.
- Test commit: `3926ba44ce8cc24fb2f26b6cbef0365f2508003d`. CI for this exact commit is pending/not yet observed. Previous PASS runs 49502040579 and 49502040508 apply to the earlier head `44e6dd96952756f4e8bf3d489914226ed1ac21d3` only.
- Scope limit: fake CT Storage proves APPLICATION serialization and transactional repository logic, not the concrete Preferences/NVS implementation or physical persistence.
- Next: obtain exact-head native/integration CI; inspect `/status` APPLICATION stack high-water on Classic ESP32 before and after profile save; physically select REQUEST, save, power-cycle, and verify REQUEST + PRII + 15-byte framing after reload. Do not close the defect before physical confirmation.
- Resource point for investigation: CT APPLICATION worker stack is 4096 bytes; `saveProfiles()` allocates a 1376-byte scratch buffer on that stack. This is a measurement target, not an established failure cause.


## Confirmed platform-specific REQUEST persistence failure — 2026-12-15

- Physical/user-reported result: ESP32-C3 changes and retains the selected REQUEST mode; Classic ESP32 does not retain the selected REQUEST mode.
- This narrows the open defect to a Classic ESP32-specific execution/storage path or target-specific firmware/runtime difference. It is not evidence that the shared profile editor/repository logic is fully correct on hardware.
- The native persistence round-trip test uses a fake CT Storage backend. It cannot validate the concrete Preferences/NVS implementation, flash partition state, or Classic ESP32 runtime behavior.
- Previous CI PASS evidence is for earlier branch HEAD 44e6dd96952756f4e8bf3d489914226ed1ac21d3; exact current HEAD CI is still pending.
- Next diagnostic must identify the failing boundary on Classic ESP32: whether the update action reaches the APPLICATION worker; whether profileEditorUpdate() produces REQUEST + PRII + 15-byte framing; whether saveProfiles() is entered and returns success; which CT storage operation fails (inactive-bank write, readback, or active marker); and what loadProfiles() returns after reboot.
- Do not change protocol, NVS key names, storage format, or CT API speculatively. Add bounded stage/error diagnostics and a Classic-target regression only after the failure point is isolated.
- ESP32-C3 remains the positive hardware control; run the same diagnostic sequence on both targets and compare stage results.


## REQUEST mode UX and persistence diagnostics — 2026-12-15

- Enforced the product-facing rule: the user selects only the operating mode; parser and framing remain internal implementation details.
- In the profile editor, the parser selector was replaced with an internal hidden value. It is not displayed as a control. The profile list no longer prints parser/framing numeric IDs or numeric mode values.
- Selecting «По запросу» sets the internal PR-II parser and 15-byte request framing. Stable mode retains the profile's internally selected parser and derives its framing automatically. Backend normalization remains authoritative.
- Updated tests/native/test_weight_ui_refresh.js to reject visible parser/framing controls and assert automatic mode-to-protocol resolution.
- Added a bounded save-failure stage result to scale_profile_repository.h; saveProfiles() logs the precise stage to serial output. Possible reported stages: serialization, inactive-bank write, readback, CRC verification, active marker.
- This is diagnostic instrumentation, not proof of the Classic ESP32 root cause. Do not declare persistence fixed until exact-head native/integration CI and physical Classic ESP32 selection + power-cycle + reload validation pass.
- No CT API/storage implementation, NVS keys/format, UART sequence, or scale protocol was changed.


## Firmware delivery contract

This is the mandatory user-facing delivery format for every completed firmware build. Do not substitute GitHub links, build logs, merged flash images, or loose source files for this package.

### Required files

1. OTA application firmware for Classic ESP32:
   `CT-v<CT_VERSION>_ScalePrinter-v<APP_VERSION>_CLASSIC_ESP32_<BUILD_ID>.bin`
2. OTA application firmware for ESP32-C3:
   `CT-v<CT_VERSION>_ScalePrinter-v<APP_VERSION>_ESP32_C3_<BUILD_ID>.bin`
3. Complete source archive:
   `CT-v<CT_VERSION>_ScalePrinter-v<APP_VERSION>_SOURCE_<BUILD_ID>.zip`

The source archive must contain the exact CT and ScalePrinter APPLICATION source revisions used for both binaries. Include required build configuration and project build files so the package can be rebuilt.

### Required manifest and verification

Include a manifest (for example, `manifest.json`) with:
- CT version and full Git SHA;
- ScalePrinter APPLICATION version and full Git SHA;
- target board and build configuration for each firmware image;
- toolchain version;
- successful CI workflow/run URL and run identifier;
- reproducible build instructions;
- filename, size and SHA-256 for every delivered artifact.

Generate SHA-256 checksums for all files and independently verify them before delivery. Confirm that both binaries and the source ZIP refer to the same CT/APPLICATION source pair and build identity.

### Artifact rules

- Deliver OTA application images only as the two firmware `.bin` files. A merged/full-flash image is not an OTA application image and must not be presented as one.
- Keep one explicitly named binary per target.
- Do not use expired CI artifacts or artifacts from a different commit as current output.
- Do not claim a complete delivery if either board image, the source archive, manifest, or checksum verification is missing. Report the missing item and why it is unavailable.
- Mark PR/development builds as development artifacts. A stable release additionally requires the project's release/versioning process and must not be implied by a successful compile alone.
- Firmware compilation does not prove physical hardware operation; report physical validation separately.

### Final response checklist

Provide direct links to both `.bin` files and the source ZIP, plus the manifest/checksum file. State the exact CT and APPLICATION SHAs, CI run, target boards, and whether the package is development or stable release. Report any unperformed runtime or physical tests.

## REQUEST mode implementation CI and test firmware — 2026-12-15

- Tested APPLICATION source: `5d911cf0e606fdb9bd67bd2a228700a4881064c4`.
- CT source: `a3d1a04750645f57495f899e94c1abcf6bb525f2` (v1.0.0).
- Native regression suite: PASS, run `49523063759`.
- Integrated CT + APPLICATION firmware compile: PASS on Classic ESP32 and ESP32-C3, run `49523063643`.
- Resource report: Classic ESP32 Flash 1,256,352 B / static RAM 64,216 B; ESP32-C3 Flash 1,356,123 B / static RAM 54,608 B. Runtime heap/stack/CPU remain unmeasured.
- Exact-head OTA images: Classic artifact `16869702365`; ESP32-C3 artifact `16871140138`; expiration 2026-12-29. Delivered filenames, sizes and SHA-256 are in `manifest.json` and `SHA256SUMS.txt`.
- Important delivery limitation: the integration workflow did not publish a complete source archive. The current binaries are partial development artifacts and must not be described as a complete firmware delivery or stable release.
- Physical Classic ESP32 validation is the remaining blocker for closing the persistence defect. Install the Classic image, select «По запросу», save, power-cycle and confirm that the selected mode remains. If it does not, capture the bounded serial diagnostic `PROFILE_SAVE_FAILED stage=...`; this identifies the failed repository stage.

- Final stack-pressure mitigation: `loadProfiles()` and `saveProfiles()` now reuse one bounded static scratch buffer instead of placing 1,376 B on the 4 KB APPLICATION worker stack. These operations are sequential in the APPLICATION lifecycle. This adds 1,376 B static RAM; final exact-head CI passed: Classic ESP32 static RAM 65,592 B and ESP32-C3 static RAM 55,984 B; see the final CI section below. `clearProfileStorage()` keeps its separate local scratch buffer because it is invoked through the reset path.



## Final REQUEST mode CI and complete development package — 2026-12-15

- Final tested APPLICATION SHA: `b5d293425838972eef2966f02aa38098ff767473`; CT SHA: `a3d1a04750645f57495f899e94c1abcf6bb525f2`.
- Native tests PASS: run `49524160043`. Integrated firmware compile PASS for Classic ESP32 and ESP32-C3: run `49524160159`.
- Exact CI artifacts: Classic firmware `16870731456`; ESP32-C3 firmware `16871181093`; complete CT + ScalePrinter source archive `16869703244`. Expire 2026-12-29.
- Compile-time resources after moving the 1,376-byte scratch buffer to static storage: Classic ESP32 Flash 1,256,196 B (63%), static RAM 65,592 B (20%); ESP32-C3 Flash 1,355,979 B (68%), static RAM 55,984 B (17%). Runtime heap, stack high-water and CPU are not measured by this CI.
- The complete source archive contains both repositories and a manifest with exact SHAs, toolchain, partition scheme and target FQBNs. The delivery package includes both OTA binaries, source ZIP, manifest, resource profiles and independently verified SHA-256 checksums.
- Physical Classic ESP32 REQUEST save/power-cycle/reload remains the only required user validation for the reported persistence defect. If the mode still fails to persist, capture the serial diagnostic `PROFILE_SAVE_FAILED stage=...`.

## REQUEST read UI defect — 2026-12-15

User confirmed that REQUEST mode now persists after reboot on both Classic ESP32 and ESP32-C3. Subsequent physical testing exposed a separate UI defect: the «Считать вес» button on `/scale-profiles` used the generic profile-action handler. That handler reloads the page immediately when `scale-read` is accepted, so the page never waits for or displays the asynchronous scale response. The main `/application` page has a separate request-polling handler.

Fix on `fix/request-mode-selection`: the profile page now has a dedicated `scale-read` handler that submits the action, polls `/application/weight-status` for up to 12 seconds, and displays the resulting weight and request state without reloading. Added `tests/native/test_profile_request_button.js` and wired it into native CI. Do not claim this fix validated until exact-head native tests and both-target integration builds pass. Physical confirmation that the profile-page button now returns a reading and prints it remains required. No UART sequence, protocol parser, frame format, CT API or storage format changed.

## REQUEST read button follow-up — current validation status (2026-12-15)

- Current APPLICATION branch head: `e0f64d37c81f4e9c2fadcbae1b667c7fffd1fa98`.
- Native tests, including `tests/native/test_profile_request_button.js`, PASS: run `49528665620`.
- Integrated firmware build run `49528665670` is still in progress at Espressif Arduino core installation; no compile result has been observed. Recheck this exact run before delivery.
- Physical test still required: on `/scale-profiles`, press «Считать вес», confirm live result and expected print. Do not claim physical operation verified from native tests or compile alone.

## REQUEST mode: physical failure confirmed on both targets — 2026-12-15

- User tested the main `/application` page on Classic ESP32 and ESP32-C3: pressing «Считать вес» enters wait state, no weight is received, then the UI returns to its idle message. Stable-weight mode continues to work on both targets.
- This is distinct from the now-confirmed REQUEST profile persistence issue and distinct from the `/scale-profiles` button binding. The main-page button already has a dedicated `scale-read` action and polls the request-state endpoint.
- Repository protocol notes explicitly state that the physical CAS PR-II REQUEST command/response exchange has not yet been validated on hardware. Existing native tests simulate ACK `0x06` and a synthetic 15-byte response; integration CI only compiles firmware. Do not treat those as physical protocol proof.
- Added phase-specific timeout diagnostics: distinguish no ACK after the initial request from ACK received but no response frame after the follow-up command. The UI retains the terminal result instead of overwriting it with the generic idle text, and shows RX byte count and last received byte.
- Added native coverage for both timeout phases. Native CI PASS on exact application commit `b95b2830daf6875f95a289cdc62dbe2c4e2e6fae`; integrated Classic ESP32 + ESP32-C3 build is running (`49531987417`).
- The next physical observation on this diagnostic build will identify whether the scale does not acknowledge the request or acknowledges but sends a frame that is not being accepted. Also verify that the physical scale itself is configured for request transmission; the application setting alone does not switch the scale's own operating mode.
- No UART pins, baud rate, parity, stop bits, command bytes, parser, frame format, or CT API were changed in this diagnostic iteration.

## REQUEST diagnostics build — CI and package (2026-12-15)

- Diagnostic code SHA: `b95b2830daf6875f95a289cdc62dbe2c4e2e6fae`; CT SHA: `a3d1a04750645f57495f899e94c1abcf6bb525f2`.
- Native tests including both REQUEST timeout-phase assertions and UI diagnostics: PASS, run `49531987408`.
- Integrated firmware compile: PASS for Classic ESP32 and ESP32-C3, run `49531987417`.
- Compile-time resource profiles: Classic ESP32 Flash 1,259,920 B (64%), static RAM 65,600 B (20%); ESP32-C3 Flash 1,359,773 B (69%), static RAM 56,000 B (17%).
- Diagnostic package: `ScalePrinter-REQUEST-DIAGNOSTIC-49531987417.zip`; includes both OTA application binaries, exact CT + ScalePrinter source archive, manifest, README and SHA256SUMS. SHA-256 of complete bundle: `3ddb95fe4f1da13b28f03af9abcdc7a575ee2d7f7bc28856713622b5926fd4ee`.
- The physical REQUEST exchange is not yet fixed or verified. The package retains failure phase and RX diagnostics so the next hardware run identifies whether the initial ACK is missing or the response frame is missing after ACK. Physical scale mode must also be set to request; application profile selection does not reconfigure the scale itself.

## CAS PR-II REQUEST protocol conformance review — 2026-12-15

Scope explicitly limited to REQUEST. The stable-weight mode is a known-good path and must not be changed; continuous transmission is out of scope.

Source review against the user's experimentally confirmed exchange:
- Controller sends one byte `0x05`; state machine waits for the exact `0x06` ACK.
- Only after ACK, APPLICATION sends one byte `0x11`; the request state machine then accepts a fixed 15-byte response.
- Frame validation checks `01 02`, status `S/U`, seven-byte ASCII weight, `kg`, one uninterpreted byte at offset 12, and `03 04`. The unknown byte is deliberately not assigned meaning.
- REQUEST UART access uses CT's logical UART API; no direct Arduino Serial access or changes to CT were made.
- Retry after COMPLETE/TIMEOUT/ERROR is supported; a new transaction drains stale RX bytes before sending the next `0x05`.
- The exact command bytes are now named protocol constants and asserted in native tests.

Conformance defect found and corrected:
- The 15-byte frame parser rejected a leading minus sign and values below zero, despite the documented REQUEST capture containing `-0.001` with status `S`.
- Parser now accepts a single leading minus in the seven-character field, retains decimal point/comma handling and padding validation, and bounds the value symmetrically to ±9999.999 kg.
- Added parser-level and full REQUEST state-machine regression tests for `-0.001`; malformed sign placement remains rejected.

CI:
- Native suite passed on intermediate source HEAD `a971a915d8adb4591e2d1244fb962a6a457e9885` (run `49534282595`).
- Integrated Classic ESP32 + ESP32-C3 build for that intermediate HEAD was still running at the time of this note; final command-constant commits require their own exact-HEAD CI confirmation.
- This is source-level protocol conformance, not physical confirmation of the scale's response. No stable-mode implementation or continuous mode was changed.


## Continuation update — REQUEST trace firmware build (2026-12-15)

- Exact source pair: ScalePrinter `e4c54bbb2e90063d51c7405be3fa87aa21269b22`; CT `a3d1a04750645f57495f899e94c1abcf6bb525f2`.
- Native tests PASS: run `49538003382`. Integrated compile PASS for Classic ESP32 and ESP32-C3: run `49538003435`.
- Exact-head CI artifacts: Classic `16878767074`, ESP32-C3 `16879211285`, source archive `16878046894`; expire 2026-12-29.
- User package `ScalePrinter-REQUEST-TRACE-e4c54bbb.zip`, SHA-256 `887fc49276ac87e478c7330d1d1c515f9010531cd91c299bd013512ffb8ae6f4`.
- Compile-time resource profile: Classic Flash 1,261,868 B / Static RAM 66,376 B; C3 Flash 1,361,741 B / Static RAM 56,776 B.
- Physical REQUEST protocol test is still required. Ask the user to install the matching OTA image, open /scale-profiles, press «Считать вес», and provide the visible bounded TX/RX trace. Do not claim physical success based on CI.


## Continuation update — profile mode runtime reacquisition (2026-12-15)

- User observation: both modes work on Classic ESP32, but changing the selected profile mode appeared to require a controller reboot.
- CT source review confirms the HTTP handler only submits a mailbox command; the persistent APPLICATION worker consumes it and calls appHandleWebAction(). UART operations are therefore already in worker context. No CT modification is warranted.
- ScalePrinter profile handling previously reacquired UART only when the UART had been ready before editing. It now attempts startUart() after every successful save of a supported profile, including recovery from a pre-existing unavailable/stale UART. Failure is reported as FAULTED / ERROR_UART_ACQUIRE and the web action fails rather than reporting success.
- Changed applications/scaleprinter/ct_application_binding.h and added a regression source assertion in tests/native/test_profile_request_button.js.
- Exact code/test HEAD: d9a0c6420db71db224e65cf9d8a0fd88423bc227. Native PASS run 49545123789; integrated Classic ESP32 + ESP32-C3 compile PASS run 49545123230.
- STATUS records the same change and CI evidence. PR #11 remains open/unmerged.
- Physical validation is still required. Test STABLE → REQUEST and REQUEST → STABLE without reboot on Classic ESP32; confirm actual weight behavior after each transition. If it still requires reboot, capture /scale-profiles REQUEST trace and /application/weight-status immediately after saving to isolate whether the new runtime config or the physical scale mode is the remaining cause.
