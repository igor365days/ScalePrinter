# ScalePrinter — current project status

Updated: 2026-12-16. GitHub is authoritative. This file describes the current state; historical investigation notes belong in commit history, not in the active status.

## Current phase

**Stage 4 of 5 — application UI evolution and deferred validation follow-up.**

Stage 3 (integration stabilization and the current round of physical hardware checks) is closed by the user for planning purposes. This does not mean every known issue was fixed or every physical check passed. Unresolved items are explicitly deferred to the next iteration and must remain visible in the backlog. ScalePrinter is not a stable release.

## Repository and integration baseline

- ScalePrinter main: 2a73c89b85b8c5675a0852997a923ee7f5547a96.
- Active development branch: fix/request-mode-selection.
- Latest tested application code/test HEAD: 3add75dd4db0d9110558fec657350ce5cde432aa. Documentation-only synchronization commits follow the tested code HEAD; query GitHub for the live branch/PR HEAD before starting work.
- PR #11: https://github.com/igor365days/ScalePrinter/pull/11, open, not merged, base main.
- CT main: 2e17a4e43e149bdbd663978d5d93ca68a837fd1b.
- Integrated CT release: v1.0.0, exact source SHA a3d1a04750645f57495f899e94c1abcf6bb525f2.
- PR #11 exact-HEAD native tests: PASS, run https://github.com/igor365days/ScalePrinter/actions/runs/49545609606.
- PR #11 exact-HEAD integration compile: PASS for Classic ESP32 and ESP32-C3, run https://github.com/igor365days/ScalePrinter/actions/runs/49545609591.
- No merge or stable ScalePrinter release has been made.

## Architecture boundary

ScalePrinter is the APPLICATION in Hardware → CT (COMMON) → APPLICATION.

- CT owns lifecycle, configuration/storage services, networking, HTTP/authentication, physical UART/GPIO, generic TCP, OTA and system diagnostics through public APIs.
- ScalePrinter owns scale profiles/protocol interpretation, product catalog/import, label templates, print commands/ZPL, HPRT application behavior and application UI/routes.
- Current runtime selects one APPLICATION. Do not add a multi-application dispatcher.
- Do not duplicate CT facilities in ScalePrinter. Preserve bounded buffers and avoid extra tasks, timers, polling, dependencies or dynamic allocation without evidence.

## Implemented state

### Profiles and REQUEST mode

- Supported application modes are STABLE and CAS PR-II REQUEST. CONTINUOUS is reserved for compatibility and rejected.
- Selecting «По запросу» configures PR-II parser and fixed 15-byte PR-II framing internally; parser/framing are not user-facing choices.
- Backend normalizes REQUEST settings independently of browser values.
- REQUEST profile persistence round-trip is implemented. The user confirmed the selected mode persists after reboot on both Classic ESP32 and ESP32-C3.
- After a successful supported profile save, APPLICATION attempts UART reacquisition even if UART was not ready before the edit. Failure is reported as FAULTED / ERROR_UART_ACQUIRE and the action fails.
- The /scale-profiles REQUEST button has its own handler; it waits for the asynchronous request result rather than immediately reloading the page.
- Bounded REQUEST trace diagnostics are available through the existing /application/weight-status endpoint and profile UI. No extra task, timer or endpoint was added.

### PR-II protocol contract

- REQUEST exchange: send 0x05; wait for ACK 0x06; only then send 0x11; receive exactly 15 bytes: 01 02 [S/U] [7 ASCII weight chars] 6B 67 [XX] 03 04.
- The XX byte is uninterpreted. A valid frame may contain a real zero or a negative value (including -0.001).
- No response, timeout or malformed frame must not synthesize zero or a new reading.
- Retry is supported after COMPLETE/TIMEOUT/ERROR.
- Automatic printing remains limited to stable nonzero readings.
- STABLE implementation and confirmed UART/protocol settings must not be changed without reproducible evidence and controlled validation.

## Stabilization and physical validation — iteration closed

The user has closed the current stabilization/physical-validation iteration so development can proceed. This is a project-planning decision, not a blanket assertion that every test passed.

Confirmed by the user:
- CAS PR-II STABLE and REQUEST modes work on Classic ESP32.
- REQUEST profile selection persists after reboot on both Classic ESP32 and ESP32-C3.

Known follow-up items, intentionally deferred to the next iteration:
1. Recheck Classic ESP32 STABLE ↔ REQUEST switching without reboot after UART reacquisition changes.
2. Explicitly verify the complete physical REQUEST exchange on ESP32-C3.
3. Verify the profile-page «Считать вес» result and expected print behavior.
4. Verify browser live-weight refresh on hardware.
5. Complete full scale/profile/catalog/import/template/recovery regression.
6. Physically test HPRT HD600 printing.
7. Measure integrated runtime free/minimum heap, largest free block, APPLICATION stack high-water and CPU on both boards.

Keep automated tests, firmware compilation, runtime measurements and physical observations distinct. Deferred does not mean passed or fixed.

## Runtime resources and release readiness

- Current exact-head CI confirms native tests and firmware compilation only.
- Integrated runtime free/minimum heap, largest free block, APPLICATION stack high-water and CPU utilization have not yet been measured on both boards.
- Compile-time Flash/Static RAM figures from earlier commits are not current-head runtime measurements; do not present them as such.
- CT v1.0.0 is a separately released and user-validated standalone platform. This does not make ScalePrinter a stable release.
- No stable ScalePrinter version/tag or complete current-head delivery package is recorded.

## Firmware delivery contract

A complete user-facing ScalePrinter firmware delivery must include:
1. OTA application .bin for Classic ESP32.
2. OTA application .bin for ESP32-C3.
3. Complete _SOURCE_<BUILD_ID>.zip containing the exact CT + ScalePrinter sources used for both binaries.
4. Manifest with exact versions/SHAs, board/build configurations, toolchain, CI run, reproducible build instructions, filenames, sizes and SHA-256.
5. Independently verified SHA-256 checksums.

Use canonical names:
CT-v<CT_VERSION>_ScalePrinter-v<APP_VERSION>_<BOARD>_<BUILD_ID>.bin
CT-v<CT_VERSION>_ScalePrinter-v<APP_VERSION>_SOURCE_<BUILD_ID>.zip

A BIN must be the OTA application image, not a merged/full-flash image. Never call a PR artifact a stable release. Never present stale, expired, incomplete or source-mismatched artifacts as current. If any required component is missing, state that the delivery is incomplete.

## Next iteration roadmap

### UI redesign (implemented; automated validation in progress)

Implemented on the active branch in `applications/scaleprinter/ct_application_binding.h`:

**Main APPLICATION page** — retain only four sections, in this order:
1. Selected scales and operating mode (current «Профиль весов» content).
2. Template (current «Шаблон этикетки» content).
3. Product (current «Товар» content).
4. Weight input parameters and printing (current «Текущий вес» content).

The main page now contains exactly these four sections, in this order; the «Профили весов» entry is available from «Настройки» and is absent from the main page.

**Scale profiles page**:
- The selected scale/profile summary is at the top, with manufacturer/model on one row and operating mode below.
- UART/port settings are no longer visible/editable in the application page. Existing profile serial values are retained as hidden update payload fields to avoid changing stored data; CT remains the physical UART owner.
- The profile list omits ID and baud-rate details, places selection at the left and delete at the right, and highlights the selected profile.
- Remaining profile-management controls follow the selected-profile summary and list.
- Added `tests/native/test_application_ui_structure.js` and wired it into the native CI workflow.
- Native UI and application test suite PASS on commit `308f2b3b41cdef7087aedada634127326275f117` (run `49756162473`).
- Integrated firmware compile PASS for Classic ESP32 and ESP32-C3 on exact code/test HEAD `308f2b3b41cdef7087aedada634127326275f117` (run `49756162463`). Native tests PASS (run `49756162473`).

Preserve profile storage, selection semantics, CT ownership of UART configuration, supported scale protocols and resource constraints. Inspect current routes/components before implementation; do not infer unspecified visual details.

### Deferred stabilization follow-up

Carry forward the unresolved hardware/regression/resource items from the previous section. Do not block the UI iteration on them unless a concrete dependency or safety/correctness risk is discovered.

### Later release readiness

After follow-up validation, prepare a versioned stable release and complete firmware package under the delivery contract below.

## Continuation rules

- At the start of each development iteration, recheck current GitHub HEADs, PR state, relevant CI on exact SHAs, and this file.
- Read only files relevant to the next task. Do not repeat completed architecture/protocol investigations.
- Implement the next unfinished item directly; avoid unnecessary clarification and progress reports.
- Preserve verified scale/printer protocols, UART settings, CT public API boundary and resource constraints.
- Run native tests and CT integration builds for both targets for code changes. Distinguish tests, compile, runtime measurements and physical checks.
- Do not merge PRs or publish a stable release without explicit user approval.


UI verification result (2026-12-16): CI integration build PASS for both targets. Resource profile: Classic ESP32 flash 1,261,068 B (64%), static RAM 66,360 B (20%); ESP32-C3 flash 1,360,869 B (69%), static RAM 56,760 B (17%). Development bundle assembled from exact CI artifacts; it is not a stable release.

## UI follow-up correction — 2026-12-16

- Restored the previously approved four-section main application page from PR #11. PR #12 had incorrectly been based on main and omitted that work.
- Consolidated selected scale summary and editor into one «Выбранные весы» form with one editable row each for manufacturer, model and mode; hidden parser/UART/framing values remain preserved in the update payload.
- Removed the separate «Проверка связи с весами» REQUEST diagnostics panel from `/scale-profiles`. The main page «Считать вес» control remains.
- Corrected combined branch contains the approved UI baseline and these follow-up changes. Native tests and integrated Classic ESP32 + ESP32-C3 builds PASS on the exact documented branch HEAD below.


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


## Final template UI CI verification — 2026-12-16

This record supersedes the earlier note above that the Classic ESP32 integration retry was pending.

- PR #12 branch `ui/merge-selected-profile-editor`; exact APPLICATION HEAD: `400d8fa8f95fc72227a13f788ae8b8d452e37edb`.
- PR #12 remains open, unmerged, and targets `main` at `2a73c89b85b8c5675a0852997a923ee7f5547a96`.
- Exact code/test HEAD: `400d8fa8f95fc72227a13f788ae8b8d452e37edb`. Subsequent branch commits only synchronize STATUS and DEVELOPMENT_HANDOFF; no application source or tests changed after this tested code HEAD. Query the live PR head before the next iteration. The branch includes the previously approved PR #11 functionality and the four-section main-page UI baseline.
- Native tests PASS: [run 49779619691](https://github.com/igor365days/ScalePrinter/actions/runs/49779619691).
- CT v1.0.0 integration firmware compile PASS for Classic ESP32 and ESP32-C3: [run 49779619787](https://github.com/igor365days/ScalePrinter/actions/runs/49779619787). Both target jobs, compilation steps and artifact uploads succeeded.
- Exact source pair: CT `a3d1a04750645f57495f899e94c1abcf6bb525f2`; ScalePrinter APPLICATION `400d8fa8f95fc72227a13f788ae8b8d452e37edb`.
- Compile-time resource profile: Classic ESP32 Flash 1,257,204 B (63%), global RAM 66,360 B (20%); ESP32-C3 Flash 1,356,991 B (69%), global RAM 56,760 B (17%).
- Exact-head artifacts, all unexpired at verification: Classic ESP32 `16988877982`; ESP32-C3 `16990905164`; CT + APPLICATION source archive `16988887399`. Expiry: 2026-12-30.
- User-facing development package was assembled from the exact-head OTA application images and source archive; manifest and SHA-256 checksums are included. This is a development/PR build, not a stable release.
- Template page physical/browser verification remains pending. CI compilation and native UI assertions do not establish device rendering. Runtime heap/largest block/stack/CPU and deferred hardware checks remain unmeasured or pending as listed above.
- Compile logs contain deprecated `volatile` increment warnings in CT and ScalePrinter; no warning-related code changes were made in this UI iteration.


## Universal APPLICATION build metadata — 2026-12-16

- ScalePrinter supplies the CT-owned `CT_APP_BUILD_*` contract from its integration staging workflow only; no CT source is modified and no APPLICATION-specific status page or runtime identification mechanism is added.
- CT contract documentation: https://github.com/igor365days/CT/blob/feature/application-build-identification/docs/BUILD_METADATA.md. CT PR #18 merged as `1405cfc1d135c4bfc281f1be7341e66b5e9f4db3`; integration pins that full SHA until a compatible CT release is selected.
- APPLICATION version source: `scaleprinter::APPLICATION_VERSION` in `applications/scaleprinter/scaleprinter_application.h` (`0.1.0-dev`). Exact CT and APPLICATION SHAs are resolved and verified in the integration job.
- The generator `tools/application_build_metadata.py` emits all seven macros and per-target `application-build-manifest.json` in build staging. It validates CT field lengths and full 40-character APPLICATION SHA and safely escapes C string literals. CI Step Summary records both full SHAs, refs, version, PR, run and target.
- PR is empty outside PR events. Local compilation remains offline and uses CT's untouched defaults; no CI variables/API/network are required.
- New native tests: `tests/native/application_build_metadata_test.js` and `tests/native/test_application_build_metadata_contract.js`, wired into the native workflow. CI/build verification is pending on the resulting exact head.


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


## Physical CT APPLICATION metadata verification — 2026-12-16

User physically verified the CT-owned `/status` page on both supported controllers using the development build from the exact source pair below.

- CT source: `b942f2505df76ecc499591857d2c7bb0a5cd2851` (CT PR #19 validated fix commit; PR #19 is still open/unmerged).
- ScalePrinter APPLICATION source: `dc49f398ec33b8f58892b03538fe9362e6c33605`.
- CI build: #194; APPLICATION PR #12; build type `pull_request`.
- Both devices display CT v1.0.0, APPLICATION ScalePrinter v0.1.0-dev, the expected APPLICATION commit and branch, PR number and CI build.
- Both devices report COMMON lifecycle `WEB_READY`, APPLICATION lifecycle `RUNNING`, APPLICATION last error `0`, and APPLICATION queue overflows `0`.
- ESP32-C3 and Classic ESP32 screenshots were supplied by the user on 2026-12-16. This closes the physical verification item for the corrected CT /status metadata renderer on this exact build.
- This result does not change the source pin: ScalePrinter remains pinned to the immutable CT fix commit until CT PR #19 is merged.
- After CT PR #19 merges, update the pin to the exact CT merge SHA, rerun exact-head native/integration/package validation, and perform a final physical check on the resulting build before considering PR #12 merge.
- PR #12 remains open and unmerged. No stable ScalePrinter release is implied.


## CT PR #19 merged — dependency advanced — 2026-12-16

- CT PR #19 was merged into CT main with a merge commit: `d761928fcf34a5f73fd15de9539a8760915d07f1`.
- CT main HEAD at verification is the same merge commit.
- ScalePrinter integration workflow now pins this exact immutable CT merge SHA in its `workflow_dispatch` default and pull-request fallback.
- The prior pin `b942f2505df76ecc499591857d2c7bb0a5cd2851` is retained only as historical provenance for the already physically tested development firmware; it is no longer the workflow dependency.
- The workflow edit commit is `b97621fe05c3c0734f1baaa3eb5d89c1613a4c8c`.
- Exact-head native tests, both-target integration compilation, complete package validation, and independent checksum verification are required on the resulting PR head before the PR is considered technically complete.
- The user physically verified the previous CT PR #19 renderer fix on both ESP32-C3 and Classic ESP32. A final physical check against the newly pinned CT merge SHA remains pending.
- ScalePrinter PR #12 remains open and unmerged.


## Exact-head validation after CT PR #19 merge — 2026-12-16

- CT PR #19 merged to CT main: `d761928fcf34a5f73fd15de9539a8760915d07f1`.
- ScalePrinter dependency pin: exact CT merge SHA above.
- ScalePrinter validation head: `5c8daeb4ec037fabc609b9b52794208ba0417bce`.
- Native tests: PASS, workflow run `49806746643` (#224).
- CT + APPLICATION integration: PASS, workflow run `49806746554` (#199), both Classic ESP32 and ESP32-C3.
- CT metadata empty-field regression: PASS on the pinned CT source for both targets.
- Both firmware compile warning gates passed; no `-Wmultichar` / `-Wtype-limits` findings.
- Package job: PASS; complete artifact ID `17004575458`, name `scaleprinter-complete-delivery-5c8daeb4ec037fabc609b9b52794208ba0417bce`.
- Manifest confirms CT resolved commit `d761928fcf34a5f73fd15de9539a8760915d07f1` and APPLICATION resolved commit `5c8daeb4ec037fabc609b9b52794208ba0417bce`; both are exact immutable revisions.
- Delivery includes Classic ESP32 and ESP32-C3 OTA application images, full exact-source ZIP, manifest and SHA256SUMS. Independent checksum verification and SOURCE ZIP integrity check passed.
- Complete artifact ZIP SHA-256: `753511148afd58f4364376cf53dbcb1102ff15c98f23c116ca70984de6fb0739`.
- Firmware SHA-256: ESP32-C3 `f9e5acc9aad2dfedc005102655b03fd79bd1fa5e47dde7ddc3e18ee32123e6f4`; Classic ESP32 `f8511b8fb09686a32e741a5aac05738a62d8ec8c2e39db43880442bfa2ee3858`.
- SOURCE ZIP SHA-256: `a26b9d5c5b4ae1a73f06412fa18e1830d4e5d81e69b64be77725c34f9f7854b0`.
- Compile-time resource profile: Classic ESP32 Flash 1,257,824 B (63%), global RAM 66,360 B (20%); ESP32-C3 Flash 1,357,623 B (69%), global RAM 56,760 B (17%).
- Previous physical screenshots validated the renderer fix against CT fix commit `b942f250...`; final physical validation against the new CT merge SHA and APPLICATION head remains pending.
- ScalePrinter PR #12 remains open and unmerged.


## Final physical verification on merged CT build — 2026-12-16

The user supplied fresh `/status` screenshots from ESP32-C3 and Classic ESP32 after installing the delivery built by ScalePrinter integration run #199.

Both devices display:
- CT v1.0.0 and exact CT commit `d761928fcf34a5f73fd15de9539a8760915d07f1`;
- APPLICATION ScalePrinter v0.1.0-dev and exact APPLICATION commit `5c8daeb4ec037fabc609b9b52794208ba0417bce`;
- branch `ui/merge-selected-profile-editor`, PR 12, CI build 199, build type `pull_request`;
- COMMON lifecycle `WEB_READY`, APPLICATION lifecycle `RUNNING`, last error 0 and queue overflows 0.

Physical verification of the final merged-CT delivery is PASS on both supported boards. This closes the CT metadata integration acceptance gate. ScalePrinter PR #12 remains open/unmerged pending explicit user authorization to merge.
