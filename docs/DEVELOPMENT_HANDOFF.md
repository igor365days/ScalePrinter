# ScalePrinter — development handoff

Updated: 2026-12-16. GitHub is authoritative.

This is the operational handoff for the next development chat. Read this file and docs/STATUS.md first. Do not restart completed investigations or treat historical notes as current state.

## 1. Exact starting point

- Repository: igor365days/ScalePrinter.
- Active branch: fix/request-mode-selection.
- Latest UI implementation code/test HEAD: 308f2b3b41cdef7087aedada634127326275f117. Documentation-only synchronization commits follow the tested code HEAD; query GitHub for the live branch/PR HEAD before starting work.
- PR #11: https://github.com/igor365days/ScalePrinter/pull/11 — open, not merged, base main.
- ScalePrinter main: 2a73c89b85b8c5675a0852997a923ee7f5547a96.
- CT main: 2e17a4e43e149bdbd663978d5d93ca68a837fd1b.
- CT dependency: v1.0.0, SHA a3d1a04750645f57495f899e94c1abcf6bb525f2.
- UI implementation native CI: PASS, run 49756162473 on `308f2b3b41cdef7087aedada634127326275f117`.
- UI implementation integrated build: PASS for Classic ESP32 and ESP32-C3, run `49756162463` on code/test HEAD `308f2b3b41cdef7087aedada634127326275f117`.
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

## 5. UI redesign — implementation

The previous stabilization/physical-validation iteration is closed by the user for planning purposes. This does not mean every known issue was fixed or every physical test passed.

### Main APPLICATION page

Implemented: the main page now renders exactly four content sections, in order: selected scales/operating mode, template, product, and weight-input/printing. The profile-management link was removed from the main page and added to Settings.

### Scale profiles page

- Implemented: selected profile summary first, manufacturer/model on one row, operating mode shown separately.
- UART/port settings are no longer visible/editable in the ScalePrinter profile editor. Current serial values remain hidden in the update payload so editing profile identity/mode does not rewrite or discard existing profile fields; CT owns physical UART configuration.
- Profile list omits ID and baud-rate lines, selection is marked on the left, deletion is on the right, and the selected row is highlighted.
- Added native UI structure regression coverage and enabled it in `.github/workflows/native-tests.yml`.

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

UI redesign implementation and CI verification are complete. Native tests PASS (`49756162473`); integrated firmware compile PASS for Classic ESP32 and ESP32-C3 (`49756162463`). Development bundle was assembled from the exact CI artifacts. Physical UI verification remains pending. Do not block follow-on UI work on the deferred hardware backlog unless a concrete dependency or correctness risk requires it.


UI CI resource profile (2026-12-16): Classic ESP32 flash 1,261,068 B (64%), static RAM 66,360 B (20%); ESP32-C3 flash 1,360,869 B (69%), static RAM 56,760 B (17%).

## UI follow-up correction — 2026-12-16

- Root cause: PR #12 was based on `main`, while the approved four-section main page existed only on open PR #11 branch `fix/request-mode-selection`. The earlier PR #12 firmware therefore reverted the main-page layout.
- Combined branch now retains the approved four-section page and adds the requested profile-page changes.
- The selected profile editor is merged into «Выбранные весы»; manufacturer, model and mode each appear once as editable controls. Hidden parser/UART/framing payload values are preserved.
- Removed the «Проверка связи с весами» REQUEST diagnostics panel from `/scale-profiles`; the main page weight/read/print controls remain.
- Fresh native tests and integrated Classic ESP32 + ESP32-C3 builds PASS at the exact branch HEAD recorded in the final UI verification section.


## UI verification — 2026-12-16

- Combined approved UI baseline and follow-up changes verified at APPLICATION SHA `5ad53dc0567de4c3be1118f00cd71e16c04601b6`.
- Native tests PASS: workflow run `49768713081`.
- Integrated CT + APPLICATION firmware compile PASS for Classic ESP32 and ESP32-C3: workflow run `49768713058`.
- Exact source revisions: APPLICATION `5ad53dc0567de4c3be1118f00cd71e16c04601b6`; CT `a3d1a04750645f57495f899e94c1abcf6bb525f2`.
- CI artifacts: Classic ESP32 `16984168246`; ESP32-C3 `16984178246`; exact CT + APPLICATION source archive `16985280350` (expires 2026-12-30).
- Resource profile: Classic ESP32 Flash 1,256,828 B (63%), global RAM 66,360 B (20%); ESP32-C3 Flash 1,356,627 B (69%), global RAM 56,760 B (17%).
- PR #12 remains open and unmerged. Physical UI/device validation remains outstanding; CI compile is not hardware validation.


## Profile page compact layout — 2026-12-16

- On `/scale-profiles`, manufacturer and model fields now share a two-column row; operating mode remains on its own row.
- «Список профилей» uses the same compact `profile-title` typography as «Выбранные весы» instead of the larger H2 heading.
- Profile list cards use reduced padding (7px 9px) and a smaller horizontal gap to reduce vertical height.
- Kept the APPLICATION worker / A/B Storage explanatory note: it describes asynchronous command execution in the application worker and the existing redundant A/B profile-storage mechanism; it is informational, not an additional action or setting.
- Native UI regression assertions updated; native tests and integrated Classic ESP32 + ESP32-C3 builds required for this change.


## Settings typography alignment — 2026-12-16

- ScalePrinter settings cards («Товары», «Шаблоны этикеток», «Профили весов») now use COMMON's established compact `.profile-title` typography rather than browser-default `h2` sizing.
- This follows the shared CT stylesheet `COMMON_UI_CSS`: `.profile-title` is 0.96em / 1.25 line-height; the larger page-level `h1` is 1.35em. CT also defines compact section headings for maintenance cards. No CT stylesheet or global styles were changed.
- Native UI structure test guards all three settings headings against regression to default oversized `h2`.
- Native tests and integrated Classic ESP32 + ESP32-C3 builds required for this change.


## Settings typography verification — 2026-12-16

- Verified code commit: APPLICATION `50cacf138c1941bb24a9f259e6c820a3e1d7a2da`; CT `a3d1a04750645f57495f899e94c1abcf6bb525f2`.
- Native tests PASS: workflow run [49774691956](https://github.com/igor365days/ScalePrinter/actions/runs/49774691956).
- Integrated CT + ScalePrinter firmware compile PASS for Classic ESP32 and ESP32-C3: workflow run [49774692007](https://github.com/igor365days/ScalePrinter/actions/runs/49774692007); both target jobs and upload steps succeeded.
- Resource profile: Classic ESP32 Flash 1,257,156 B (63%), global RAM 66,360 B (20%); ESP32-C3 Flash 1,356,943 B (69%), global RAM 56,760 B (17%).
- CI artifacts: Classic ESP32 `16987307772`; ESP32-C3 `16986712732`; exact CT + APPLICATION source archive `16986599517`.
- The UI change reuses CT `.profile-title` (0.96em, line-height 1.25); no CT code or global stylesheet was modified. The source/test/docs diff was inspected and the native assertions cover all three settings headings.
- PR #12 remains open and unmerged. Firmware compilation is not physical UI/device validation.


## Physical UI confirmation and template typography — 2026-12-16

- User physically checked the previously delivered settings/profile UI on the controller and confirmed it looks correct. This confirms that tested UI only; it does not validate unrelated scale/printer runtime behavior.
- Template page typography corrected: the «Загрузка шаблонов этикеток» and «Керування сховищем» section headings now use the shared CT `.profile-title` class. The page-level `h1` is unchanged; no CT stylesheet or global style was modified.
- Implementation: `57566381271afac5243be16b5dffcf9733d6447a`; native UI regression test: `0f0defe2c8fb14dfce3c4e1d46405ccf959293b4` (PASS, run `49779198890`).
- Integrated firmware CI on code/test HEAD `0f0defe2c8fb14dfce3c4e1d46405ccf959293b4`: ESP32-C3 build is running; Classic ESP32 package installation had a transient network reset while downloading Espressif toolchain packages and requires retry. Do not mark integrated verification complete until both targets pass.
- PR #12 remains open and unmerged. Physical verification of the template page typography is still pending.


## Continuation verification — PR #12 final template UI state (2026-12-16)

- Live PR #12: `ui/merge-selected-profile-editor`, open/unmerged, base `main`; exact head `400d8fa8f95fc72227a13f788ae8b8d452e37edb`.
- Exact code/test HEAD: `400d8fa8f95fc72227a13f788ae8b8d452e37edb`. Subsequent branch commits only synchronize STATUS and DEVELOPMENT_HANDOFF; no application source or tests changed after this tested code HEAD. Query the live PR head before the next iteration. The branch contains the approved PR #11 code line plus the agreed four-section main-page UI and selected-profile editor changes. Do not merge without explicit user approval.
- Native tests PASS: run `49779619691`.
- Integrated CT v1.0.0 firmware compile PASS on both Classic ESP32 and ESP32-C3: run `49779619787`; both matrix jobs and uploads succeeded.
- Exact source pair: CT `a3d1a04750645f57495f899e94c1abcf6bb525f2`; APPLICATION `400d8fa8f95fc72227a13f788ae8b8d452e37edb`.
- CI artifacts: Classic ESP32 `16988877982`; ESP32-C3 `16990905164`; exact source archive `16988887399`. All were unexpired and expire 2026-12-30.
- Compile-time resource profile: Classic ESP32 Flash 1,257,204 B / global RAM 66,360 B; ESP32-C3 Flash 1,356,991 B / global RAM 56,760 B.
- Development firmware package generated from the exact CI artifacts with two OTA application images, exact CT + APPLICATION source ZIP, manifest, and verified SHA-256 checksums. It is not a stable release.
- The previous pending Classic ESP32 toolchain-download failure was transient; the final exact-head integration run passed both targets.
- Physical verification of the template page typography remains pending. Runtime heap/largest free block/stack/CPU, PR-II deferred physical cases, browser refresh and HPRT checks remain separate and are not established by this CI.
- Existing compiler warnings for deprecated volatile increments remain; no warning cleanup was included in this UI change.


## Continuation — universal APPLICATION build metadata (2026-12-16)

- Work is being implemented on the current PR #12 branch `ui/merge-selected-profile-editor` to preserve the approved UI baseline.
- CT's generic compile-time contract is described in https://github.com/igor365days/CT/blob/feature/application-build-identification/docs/BUILD_METADATA.md. CT PR #18 merged as `1405cfc1d135c4bfc281f1be7341e66b5e9f4db3`; integration now pins that full merge SHA (or another explicitly compatible immutable ref), not CT v1.0.0.
- Application version is sourced from `scaleprinter::APPLICATION_VERSION` in `applications/scaleprinter/scaleprinter_application.h`; do not duplicate it.
- The integration workflow resolves and verifies exact CT and APPLICATION refs, generates the metadata header and per-target manifest only in build staging, includes all seven `CT_APP_BUILD_*` fields, and uploads the manifest with each target artifact. CT source and APPLICATION runtime behavior are unchanged.
- Local compilation uses the unmodified CT defaults and does not require GitHub Actions, credentials, network, or the metadata generator.
- Metadata generator tests cover all field limits, 40-character SHA format, C escaping (quote, slash, controls), empty PR, manifest-to-header field values, and standalone defaults. Tests are wired into native CI.
- Continue by validating generated header composition against the CT source include contract, run the helper tests locally/native CI, inspect both-target integration results on the exact PR head, verify artifacts contain the per-target manifests, and update this handoff with final run IDs/SHAs. Physical display on `/status` remains a separate device verification.


## CT → ScalePrinter build metadata integration — PR #12

Scope: this work is limited to adopting CT's generic compile-time APPLICATION identity contract. It does not reopen unrelated application/UI work or change scale protocols.

- The generic CT metadata contract was introduced by CT PR #18 at 1405cfc1d135c4bfc281f1be7341e66b5e9f4db3.
- Integration now pins CT fix commit b942f2505df76ecc499591857d2c7bb0a5cd2851 from CT PR #19. That commit corrects six CT /status empty-string comparisons and adds a regression check. CT PR #19 remains open/unmerged; after it merges, update the ScalePrinter pin to its merge commit and rerun integration before merging PR #12.
- Application version comes from APPLICATION_VERSION in applications/scaleprinter/scaleprinter_application.h. The generator enforces all seven CT field limits in UTF-8 bytes, validates full 40-character SHAs, preserves empty optional values, and safely escapes C string literals. Native tests compile the generated header against CT-style defaults.
- CT identity remains in CT_BUILD_*; APPLICATION identity remains in the seven CT_APP_BUILD_* macros. The staged CT build header is generated outside the source trees.
- Integration installs Arduino CLI and Espressif Arduino core 3.3.12, runs the CT empty-field regression script, compiles both ESP32-C3 and Classic ESP32, rejects CT renderer warnings, and passes both target artifacts to a dependent package job.
- The package job checks both target manifests against the same CT/Application SHAs, CI run, metadata and toolchain; rejects mixed-source builds and colliding BIN names; creates both OTA BINs, the exact CT + ScalePrinter source ZIP, manifest.json, and SHA256SUMS. Native tests independently recompute checksums, inspect ZIP contents and verify mismatch rejection.
- Exact ScalePrinter code/test SHA: dc49f398ec33b8f58892b03538fe9362e6c33605.
- ScalePrinter native tests PASS: run https://github.com/igor365days/ScalePrinter/actions/runs/49795283665.
- ScalePrinter integration and complete package PASS for Classic ESP32 and ESP32-C3: run https://github.com/igor365days/ScalePrinter/actions/runs/49795283629, using CT b942f2505df76ecc499591857d2c7bb0a5cd2851 and APPLICATION dc49f398ec33b8f58892b03538fe9362e6c33605.
- CT PR #19 validation: native tests and standalone firmware for both boards PASS in run https://github.com/igor365days/CT/actions/runs/49795083848; CT + ScalePrinter integration for both boards PASS in run https://github.com/igor365days/CT/actions/runs/49795083807. Neither CT run contains the previous -Wmultichar or -Wtype-limits warnings.
- Complete delivery artifact: scaleprinter-complete-delivery-dc49f398ec33b8f58892b03538fe9362e6c33605, artifact ID 16998720784, size 1,879,082 bytes. It contains:
  - CT-v1.0.0_ScalePrinter-v0.1.0-dev_ESP32-C3_dc49f398.bin
  - CT-v1.0.0_ScalePrinter-v0.1.0-dev_ESP32_dc49f398.bin
  - CT-v1.0.0_ScalePrinter-v0.1.0-dev_SOURCE_dc49f398.zip
  - manifest.json and SHA256SUMS
- Compile-time resource profile: Classic ESP32 Flash 1,257,824 B (63%), global RAM 66,360 B (20%); ESP32-C3 Flash 1,357,623 B (69%), global RAM 56,760 B (17%). These are compile-time figures, not runtime heap measurements.
- Remaining limitation: physical verification of the corrected CT /status display has not been performed. CI compile is not hardware validation.
- PR #13 and PR #14 are closed/unmerged. Their diffs touched only the metadata workflow, generator, and native tests; those changes have been reviewed and incorporated/refined in PR #12. The three fix/application-build-delivery-* branches remain untouched. No additional ScalePrinter PR was created.
- PR #12 remains open and unmerged. Do not merge until CT PR #19 is merged, the ScalePrinter CT pin is updated to the resulting merge SHA, exact-head CI passes again, and physical /status behavior is validated.


## Physical metadata renderer verification — 2026-12-16

The user supplied physical `/status` screenshots from both ESP32-C3 and Classic ESP32. Both show the expected CT v1.0.0 and ScalePrinter v0.1.0-dev metadata for CT commit `b942f2505df76ecc499591857d2c7bb0a5cd2851`, APPLICATION commit `dc49f398ec33b8f58892b03538fe9362e6c33605`, branch `ui/merge-selected-profile-editor`, PR 12, CI build 194, build type `pull_request`. Both report COMMON `WEB_READY`, APPLICATION `RUNNING`, last error 0, and queue overflows 0. Physical validation of the CT PR #19 renderer fix is therefore PASS on both supported boards for this exact build.

Remaining sequence: merge CT PR #19 only with explicit user authorization; update the ScalePrinter CT pin to the exact resulting merge SHA; rerun native tests, both-target integration builds and complete package/checksum validation on the new exact head; then physically verify the resulting build. ScalePrinter PR #12 remains open/unmerged.


## CT PR #19 merge and dependency update — 2026-12-16

CT PR #19 is merged into CT main at exact merge SHA `d761928fcf34a5f73fd15de9539a8760915d07f1`. The ScalePrinter integration workflow was updated in commit `b97621fe05c3c0734f1baaa3eb5d89c1613a4c8c` to use that exact SHA as the workflow-dispatch default and PR fallback. The previously tested CT fix commit `b942f2505df76ecc499591857d2c7bb0a5cd2851` remains the provenance of the user's physical screenshots, not the new integration pin.

Next: verify current PR head CI for native tests, both target integration builds and package job; inspect manifest/source archive/checksums. Then deliver the newly built firmware and obtain a final physical `/status` confirmation on both boards. PR #12 must remain open until those gates pass and separate approval to merge is given.


## Exact-head CI and delivery after CT PR #19 merge — 2026-12-16

Validation completed on ScalePrinter head `5c8daeb4ec037fabc609b9b52794208ba0417bce`, pinned to CT merge SHA `d761928fcf34a5f73fd15de9539a8760915d07f1`.

- Native tests PASS: run 49806746643 (#224).
- Integration PASS: run 49806746554 (#199); Classic ESP32 and ESP32-C3 jobs both PASS, including CT APPLICATION metadata native regression, exact source revision verification, generated metadata, warning gates, firmware compile and target artifact upload.
- Package job PASS: exact source checkouts, both target artifacts, manifest/source ZIP/SHA256SUMS assembly and upload all PASS.
- Complete delivery artifact: 17004575458. Manifest resolves exactly to CT `d761928fcf34a5f73fd15de9539a8760915d07f1` and ScalePrinter `5c8daeb4ec037fabc609b9b52794208ba0417bce`.
- Independently verified all entries in SHA256SUMS; source archive ZIP test passed (123 entries); complete artifact archive test passed.
- Firmware SHA256: ESP32-C3 `f9e5acc9aad2dfedc005102655b03fd79bd1fa5e47dde7ddc3e18ee32123e6f4`; Classic ESP32 `f8511b8fb09686a32e741a5aac05738a62d8ec8c2e39db43880442bfa2ee3858`. SOURCE ZIP SHA256 `a26b9d5c5b4ae1a73f06412fa18e1830d4e5d81e69b64be77725c34f9f7854b0`.
- Final hardware check against this exact merged-CT firmware is still required on both boards. Earlier physical screenshots are valid for the same CT fix code before merge, but not this exact source provenance.
- PR #12 remains open and unmerged; no ScalePrinter merge performed.


## Final hardware acceptance — merged CT metadata integration — 2026-12-16

User supplied post-installation `/status` screenshots for both ESP32-C3 and Classic ESP32 using the exact delivery from run #199. Both show CT commit `d761928fcf34a5f73fd15de9539a8760915d07f1`, APPLICATION commit `5c8daeb4ec037fabc609b9b52794208ba0417bce`, ScalePrinter v0.1.0-dev, branch `ui/merge-selected-profile-editor`, PR 12, CI build 199, build type `pull_request`. Both show COMMON `WEB_READY`, APPLICATION `RUNNING`, last error 0, queue overflows 0. Final physical validation PASS on both boards. CT metadata integration acceptance is complete. ScalePrinter PR #12 remains open and unmerged until separately authorized.
