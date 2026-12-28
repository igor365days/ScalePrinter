# ScalePrinter — current project status

Updated: 2026-12-17. GitHub is authoritative. This file describes the current state of `main`; completed iteration details are retained in Git history.

## Current state

**CT metadata integration and the consolidated application UI are merged, CI-verified and physically accepted on both supported boards.** ScalePrinter remains a development application (`0.1.0-dev`), not a stable release.

- Repository: https://github.com/igor365days/ScalePrinter
- PR #12 application merge commit and post-merge CI validation baseline: `1265ee37ce2484663b6a39b1738cd4165aefdfdf`. Subsequent commits on `main` in this documentation update change documentation only; query GitHub for the live branch tip.
- CT repository: https://github.com/igor365days/CT
- CT current main HEAD at this handoff: `12d2b48de9e5bb0f5a0dbc01ea1cea5c0e0f90dc` (CT v1.1.0; stable release published 2026-12-17).
- ScalePrinter integration workflow still defaults to the older immutable CT pin `d761928fcf34a5f73fd15de9539a8760915d07f1`. This is intentional for reproducibility until the next integration build validates current CT main; do not silently change the pin.
- ScalePrinter PR #12: MERGED — https://github.com/igor365days/ScalePrinter/pull/12
- CT PR #19: MERGED — https://github.com/igor365days/CT/pull/19
- ScalePrinter PR #10: CLOSED without merge on 2026-12-17 — https://github.com/igor365days/ScalePrinter/pull/10. Its separate delivery-automation branch was superseded by the implementation already present on `main`; the PR was closed with an explanatory comment. No PR #10 code was merged. The delivery requirement remains active and is implemented by the current integration workflow and `tools/package_application_delivery.py`, with the canonical contract in `docs/BUILD_ARTIFACT_DELIVERY.md`.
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

## Physical verification — user-confirmed completion

On 2026-12-17 the user explicitly confirmed that the previously listed ScalePrinter hardware checks have all been physically performed and passed. Treat the following functional areas as verified; do not carry them forward as open backlog or ask the user to repeat them:

- STABLE and REQUEST operation, mode switching and persistence on Classic ESP32 and ESP32-C3.
- CAS PR-II communication, request sequence, retries and error handling.
- Weight acquisition and display, including the «Считать вес» action and live updates.
- Automatic printing behavior.
- Product catalog, import and label templates.
- Physical printing on HPRT HD600.
- ScalePrinter application operation on both supported boards.
- Settings/profile UI and template typography.
- CT-owned `/status` metadata integration on both boards.

This is user-reported physical acceptance. The repository does not contain a per-test firmware/source SHA matrix or numeric runtime resource readings. Do not invent either. If a future resource comparison requires free/minimum heap, largest free block, APPLICATION stack high-water or CPU values, record actual numeric measurements; their absence here is not an outstanding functional hardware test.

## Runtime resources and release readiness

- Native tests and firmware compilation are green on application code SHA `1265ee37ce2484663b6a39b1738cd4165aefdfdf`; later ScalePrinter main commits through `0dddb223e6b51a5d1b1f02991de5ef115bb50bec` are documentation-only.
- The user confirms completion of the previously listed physical/runtime checks. However, no numeric integrated runtime heap, largest free block, APPLICATION stack high-water or CPU results are recorded in this repository snapshot. Do not claim numeric margins or compare against a baseline without those values.
- Compile-time Flash/Static RAM figures are not runtime measurements.
- ScalePrinter is not a stable release. No stable ScalePrinter version/tag is published.
- Do not publish a stable version/tag without explicit user approval and completed release-readiness checks.

## Firmware delivery contract

The canonical policy is `docs/BUILD_ARTIFACT_DELIVERY.md`. The current `main` integration workflow and `tools/package_application_delivery.py` implement the standardized two-target delivery package. PR #10 was closed without merge on 2026-12-17 because its older workflow implementation was superseded; its delivery requirements remain in force. For every user handoff, verify the actual generated files against this policy.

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

## Next iteration — rebuild against current CT

1. Inspect current CT main `12d2b48de9e5bb0f5a0dbc01ea1cea5c0e0f90dc`, CT v1.1.0, against the currently pinned integration revision `d761928fcf34a5f73fd15de9539a8760915d07f1`.
2. Review the current CT APPLICATION integration contract and relevant changed CT source/build files. The compare from the pinned revision to current CT main reports 52 commits ahead and changes to CT platform/release workflows, delivery tooling/tests, release documentation/status, and one line in the main CT sketch. Verify actual staged-build compatibility; do not assume compatibility solely because the metadata contract exists.
3. Dispatch `.github/workflows/application-integration.yml` with `ct_ref=12d2b48de9e5bb0f5a0dbc01ea1cea5c0e0f90dc` and current ScalePrinter main. The workflow default pin remains unchanged until this explicit build succeeds and its artifacts/manifests are verified.
4. Verify native tests, both target builds, OTA image identities, common source ZIP, manifest, SHA-256 checksums and exact CT/APPLICATION source SHAs. This is a development integration build, not a stable release.
5. Only after successful validation decide whether to update the workflow default CT pin and documentation. Physical regression is required only if CT changes affect relevant runtime behavior; the existing ScalePrinter functional hardware baseline is user-confirmed.
6. Implement only reproducible defects; preserve the established CT ↔ APPLICATION boundary and hardware protocols.

## Continuation rules

- At each iteration start, query live ScalePrinter and CT HEADs, open PRs, exact-SHA CI and this STATUS. Recorded tips at 2026-12-17: ScalePrinter `0dddb223e6b51a5d1b1f02991de5ef115bb50bec`; CT `12d2b48de9e5bb0f5a0dbc01ea1cea5c0e0f90dc`.
- Read only implementation, tests and CT contracts relevant to the selected task.
- Preserve verified protocols, UART settings, HPRT session sequence, label geometry, CT API boundary and resource constraints.
- For code changes, run native tests and CT integration builds for Classic ESP32 and ESP32-C3 on the exact tested SHA.
- Distinguish native tests, firmware compile, runtime measurements and physical observations.
- Update STATUS and DEVELOPMENT_HANDOFF when project state changes.
- Do not merge PRs or publish a stable release without explicit approval.


## APPLICATION localization — standard adopted, implementation pending

- Added `docs/APPLICATION_LOCALIZATION.md` with the ScalePrinter implementation sequence and acceptance criteria.
- Adopted the CT-wide normative contract: https://github.com/igor365days/CT/blob/main/docs/APPLICATION_LOCALIZATION.md.
- Planned catalog: `localization/scaleprinter.json`, namespace `scaleprinter`, locales `en,uk,ru`. CT remains the sole owner of active locale selection and persistence.
- The existing ScalePrinter integration workflow does not yet invoke the CT catalog generator; workflow staging must be extended when the compatible CT dependency is selected.
- Dependency gate: CT localization candidate `ef6a211db682dfa9d0b61961cea861279f370471` is tracked by PR #43 and validation-only PR #44. Both remain open/unmerged. The current integration CT pin remains unchanged; the public header and generator have been inspected at the exact candidate SHA.
- The documentation PRs are merged: CT #47 at `3aa42f5c2bd458ff2005b03a567119c84bda846f`; ScalePrinter #15 at `da5bb5d2966cf7fe8513b4cfe8d916f20f46b6ff`. Localization implementation branch `feat/application-localization` is active from ScalePrinter main `da5bb5d2966cf7fe8513b4cfe8d916f20f46b6ff`. A read-only source inventory is recorded in `docs/LOCALIZATION_INVENTORY.md`. No application runtime or workflow changes have been made yet; catalog creation, grouped migration and physical locale verification remain pending.


Localization implementation is proceeding in feature branch `feat/application-localization`; no merge or stable release has been performed.


## APPLICATION localization progress — 2026-12-22

- CT localization runtime/generator is merged in CT main at `c641039f4c81f65dc463746ce0cf2486802a7b9e`; ScalePrinter feature branch pins this exact revision in its integration workflow.
- Feature branch `feat/application-localization` now stages the generated combined CT + ScalePrinter catalog as `ct_localization_generated.h`.
- Application catalog `localization/scaleprinter.json` declares en/uk/ru and currently contains 73 keys. Catalog validation checks duplicate JSON properties, schema, namespace, locales, non-empty values and placeholder parity.
- `appSettingsPage()` and the static/server-rendered text in `appScaleProfilesPage()` now use CT's `commonLocalizationTranslate()`; translated HTML text is emitted through `HtmlStreamWriter::writeEscaped()`. Existing product/model names and stored values are not translated.
- Exact feature HEAD: `2cf96d9dac23ff9942a553b190b9ba69a7b4e012`. No CI run was returned for this push SHA. Firmware/native validation remains pending; main page, catalog/template pages, builder, browser-side dynamic strings and print diagnostics remain to migrate.
- No PR merge or stable release has occurred.


## APPLICATION localization progress — 2026-12-22 (continued)

- Migrated static/server-rendered strings on the main ScalePrinter page and product/template catalog page shells, in addition to the previously migrated settings and scale-profile pages.
- Catalog now contains 76 en/uk/ru keys. A source consistency scan found 60 `commonLocalizationTranslate()` calls in `ct_application_binding.h`; all resolve to declared catalog keys.
- Main-page profile manufacturer/model names, selected product/template names, product code and price remain dynamic data; only fixed UI labels are translated. Translated HTML is emitted with escaping.
- Catalog page upload form headings/help/actions and template-storage clear text are translated. Browser-side upload/catalog status strings and asynchronous messages remain to migrate.
- Exact source commit: `dfa4cbdf189b67c98a8c54dba7babe4c89072972`. No workflow run was returned for this push SHA; tests/builds are not yet validated.

## APPLICATION localization progress — 2026-12-22 (template builder shell)

- Added five template-builder catalog entries and migrated its server-rendered title, introduction, file selector label, template limit, action buttons, output placeholder and back link to CT localization.
- Catalog contains 81 en/uk/ru keys. `ct_application_binding.h` has 70 direct C++ translation calls; a static consistency scan found no missing keys.
- Native catalog test now checks source coverage for direct `commonLocalizationTranslate("...")` calls. The test has not yet been executed in this environment.
- Remaining untranslated UI includes template-builder browser validation/progress, catalog upload/list and clear-storage browser messages, main-page weight/read/print asynchronous messages, and print diagnostics. These are the next migration groups.
- Feature branch HEAD at this checkpoint: `3e92bde424b37ffced855a9c810837f8e640a7ca`. No push-triggered CI run was returned; native tests, both target builds and physical APPLICATION locale checks remain unverified.

## APPLICATION localization progress — 2026-12-22 (browser catalog and builder feedback)

- Migrated the template-builder browser validation, preview preparation, JSON generation and upload progress/error messages to CT `commonTranslateKey()`.
- Migrated browser-side catalog upload validation/progress, catalog loading/selection/empty states, product detail toggles and template-storage clear confirmation/status messages.
- Added 55 catalog entries for the new browser UI states; catalog now contains 136 en/uk/ru keys.
- Added native source coverage for browser `tr('group.key')` calls in addition to C++ literal-key calls. Static validation currently finds 70 C++ translation calls and 51 distinct browser translation keys; no missing catalog keys or locale placeholder mismatches.
- Exact source checkpoint: `00dab766e70221f8b53507ec1f06bfadfe9a1aea` (test regex correction); subsequent docs commits may advance HEAD. No native test execution or integration CI run is confirmed. Main-page async weight/print feedback and printer diagnostic strings remain untranslated.
- The browser catalog page still contains some hardcoded explanatory/error reason text in upload failure-stage mapping and metadata labels; continue the remaining migration without changing API/protocol values or dynamic product/template data.


## Localization feature branch checkpoint — 2026-12-22

The following is feature-branch work and is not part of `main` until an explicitly approved merge. Branch: `feat/application-localization`; code checkpoint: `5b9497c4e3ebdf59492d23f06040fb130da72686`.

- Main-page browser messages migrated to CT localization API: authentication/session, HTTP/JSON/network failures, scale status, REQUEST ACK/frame/exchange diagnostics, manual read progress/results/timeouts, print progress/results/errors and print diagnostic display labels.
- Application catalog: 180 en/uk/ru keys. Static scan: 57 distinct C++ translation keys and 96 distinct browser translation keys; no missing keys detected.
- Dynamic values (HTTP status, error details, RX byte counts/last byte, filenames and product/template data) remain dynamic. Existing REQUEST protocol, action sequencing, polling intervals and diagnostic code ordering were not intentionally changed.
- Validation status for this feature checkpoint: native test not yet executed; no integration CI result confirmed for this SHA; no physical locale check performed. Do not describe these as passed.
- Remaining localization audit: catalog upload-stage explanations, fixed metadata labels, and any user-visible messages in other APPLICATION headers. Keep CT as sole owner of locale selection/runtime.


## Localization feature branch checkpoint — 2026-12-22 (catalog/profile UI completion)

Feature branch only; not merged into `main`. Branch `feat/application-localization`, checkpoint `a7c073771aad058d2d174f856f556233023c43b8`.

- Localized catalog upload progress and stage/detail error explanations, catalog metadata, template-builder table labels/remove action, profile list actions and asynchronous profile feedback, and main-page mode labels.
- Catalog contains 230 en/uk/ru messages. Static source scan: 70 unique C++ keys and 136 unique browser keys, zero missing keys. Placeholder parity and non-empty locale checks passed as static checks.
- Preserved upload stage/detail codes, protocol/API values, routes, action sequencing, filenames and user/product/template/profile data. Printed label content is intentionally not translated.
- Audited application implementation headers for other surfaced Russian strings; no additional user-facing UI literals were found. Remaining Russian transport diagnostic strings are serial/developer diagnostics; browser-facing diagnostics use the catalog.
- Native tests have not been executed; no CI integration run is confirmed for this SHA; physical UI locale verification remains pending. Do not claim firmware or hardware acceptance.


## Localization source-coverage test expansion — 2026-12-22

- Expanded `tests/native/test_scaleprinter_localization_catalog.py` to scan all C/C++/INO/JS source files under `applications/scaleprinter`, rather than only `ct_application_binding.h`.
- The test now checks every literal `commonLocalizationTranslate("...")` key and browser `tr('...')` key found in those sources against `localization/scaleprinter.json`.
- This is a test-coverage improvement only; no runtime or firmware behavior changed.
- Test execution and CT integration builds remain pending. The branch has no PR; no merge/release performed.


## Firmware delivery validation — 2026-12-22

- Opened PR #16 (initially draft, then marked ready) solely to trigger the required CI gates and build artifacts; PR is not merged.
- First native CI run exposed stale UI tests that asserted Russian literals in server-rendered HTML. Tests were changed to assert stable translation keys and locale-independent structure.
- A subsequent native run passed parser/config/stream/ZPL/print transport tests and the weight/profile/application UI tests, then exposed a stale build-contract test expecting the old CT pin `d761928...`. Updated that assertion to the localization integration CT pin `c641039f4c81f65dc463746ce0cf2486802a7b9e`.
- Latest source test changes are in progress for exact HEAD; no final native pass yet.
- CT + APPLICATION integration run #207 is still building both targets; no firmware artifact has been verified or handed off yet. Do not install binaries from an unverified run.


## Localization firmware build — validation checkpoint

- Native suite PASS on ScalePrinter source SHA `3d3963bf17be4aa676125483285237fc166940c2` (workflow run #237, including parser/config/storage/stream/ZPL/print/UI/catalog/metadata/package tests).
- Integration workflow uncovered two build composition issues: the shell continuation had doubled backslashes, and CT's catalog generator requires both `--output-cpp` and `--output-js`. Corrected the workflow to generate and stage both resources.
- Latest workflow source checkpoint: `67351971f81a881470428a36bdbaa96e1e17fae6`. Native tests and two-target integration have been triggered again; integration is currently at Arduino ESP32 core installation. No firmware artifacts are ready yet.


## Firmware integration CI — latest checkpoint

- Native tests PASS on exact ScalePrinter SHA `a51c871fffb316de7ead9d41bf1aa4c42d88211d` (workflow run #239).
- Integration workflow now generates both CT localization outputs and copies them to the actual staged sketch directory at workspace root; prior runs exposed and fixed incorrect output requirements and copy destination.
- Two-target integration run #213 is active on exact SHA `a51c871fffb316de7ead9d41bf1aa4c42d88211d`; both jobs are currently installing Espressif Arduino core 3.3.12. Firmware compilation and delivery packaging have not yet started. No binary is ready for installation.


## Firmware delivery — verified

- Integration workflow #213 completed successfully for ESP32-C3 and Classic ESP32; packaging job succeeded.
- Native test workflow #239 passed on ScalePrinter application SHA `a51c871fffb316de7ead9d41bf1aa4c42d88211d`.
- Delivered complete artifact: `scaleprinter-complete-delivery-a51c871fffb316de7ead9d41bf1aa4c42d88211d`, GitHub artifact ID `17556027995`.
- Downloaded package and verified all four SHA256SUMS entries: both OTA images, source archive and manifest. Outer ZIP SHA-256: `e8928e1318d92bc4094da58a4cfba265428b3196f9b5efa154b82460d6bdcebf`.
- CT pin: `c641039f4c81f65dc463746ce0cf2486802a7b9e`; ESP32 Arduino core 3.3.12; partition `min_spiffs`.
- Compile resource report: ESP32-C3 flash 80%, globals 56,760 B (17%); Classic ESP32 flash 74%, globals 66,360 B (20%).
- Build artifacts are PR/dev builds, not stable releases. No physical runtime test or hardware installation has been performed. PR #16 remains unmerged.


## Physical UI feedback — corrective iteration (2026-12-24)

User-reported issues on the localization firmware:
1. Product list expands outside the centered application content.
2. Native file chooser text/button presentation is inconsistent with the CT OTA picker.
3. Locale switching sometimes appears not to apply until repeated.

ScalePrinter changes committed:
- Added the CT-style custom file picker pattern for catalog uploads, with localized choose/no-file labels and selected filename feedback.
- Constrained catalog list/cards to the content width; flex children can shrink and long product fields wrap.
- Added native UI structure assertions for the picker and list constraints.
- Locale-switch race investigation found the CT delegated change handler submits every change immediately without an in-flight guard. A separate CT PR #50 adds a one-submit guard; it is not merged or yet pinned by this APPLICATION build.
- Native and integration CI for the current corrective ScalePrinter HEAD is pending. The earlier successful binaries do not contain these corrections.


## Corrective UI validation update — 2026-12-24

- ScalePrinter native tests PASS on HEAD `9462aa30b58c3ccbb2e66efeb2752c81b7465765` (run #51558132610). This includes the new catalog layout/file-picker structure assertions.
- CT locale-submit guard candidate is in PR #50 at `319610da135e6134d066dfa832a0b52bf8d4f560`. CT localization validation PASS on this exact candidate; CT + ScalePrinter two-board integration remains in progress.
- ScalePrinter integration for the current application HEAD remains in progress. It still pins CT `c641039...`, so it does not yet include the candidate locale-submit guard.
- Do not deliver these corrective builds until the application integration matrix and the CT candidate integration have passed. Physical retest remains required.


## CT #50 adoption — CI follow-up

- CT PR #50 merged successfully; CT main merge SHA is `8d0995d7108277168d22055625404622bf6c6536`. CT localization validation and CT + ScalePrinter integration for both boards passed.
- ScalePrinter workflow pin updated to that exact CT SHA.
- ScalePrinter integration run #221 passed for both targets and package delivery.
- Native run #247 failed only at `test_application_build_metadata_contract.js`: its expected CT SHA was still the previous `c641039...`. All preceding native tests, including the updated UI structure/file-picker assertions and localization catalog tests, passed.
- Corrected the metadata contract test to expect merged CT SHA `8d0995d...`. A new native run is triggered by this commit; do not treat the full native suite as green until it completes.


## Corrective firmware delivery — verified 2026-12-24

- Latest tested application source SHA: `648689c17303454b2f3894a8e616ac028a53dd02`; CT pin: `8d0995d7108277168d22055625404622bf6c6536`.
- Native tests run #224: PASS. Integration run #224: PASS for ESP32-C3, Classic ESP32 and complete delivery packaging.
- Downloaded artifact `scaleprinter-complete-delivery-648689c17303454b2f3894a8e616ac028a53dd02` (artifact ID `17761011008`).
- Extracted package and verified every SHA256SUMS entry, including both OTA images, source archive and manifest. Outer ZIP SHA-256: `e4db916de5d45f5e5b6e3c61816d925f2408baf0c7bad8f50c04e43ee1f522b0`.
- Firmware SHA-256: ESP32-C3 `f857b98bcbccec35ca2791bb3a733c885e5b9505badcf30da3fcbccc61e7e9bb`; Classic ESP32 `38512143224429be0bf0265dd6dba7ccd4f03a5bcaff4c41b23d8df00be71959`.
- Build profile: C3 80% flash / 56,760 B globals; Classic 74% flash / 66,360 B globals. Build type is `pull_request`, PR #16 remains open/unmerged.
- Physical testing of product-list width, file picker, locale switching, scales and printer remains outstanding.


## Product catalog layout regression — root cause and correction

- Compared current catalog renderer with pre-localization revision `5756638` and traced the regression to malformed HTML in `appCatalogPage()`.
- The unbraced `if (!products)` guarded only the first C++ statement; remaining template-storage markup was emitted on the products page, unbalancing the document and causing the browser to close the central container before `#catalog-list`.
- Fixed by bracing the complete template-storage block (commit `0fba39e`). Retained bounded/centered `#catalog-list` CSS (commit `bc47ff7`) and added native structural assertions (latest test commits `9dcb427`, `7a88945`).
- Native tests passed on source commit `0fba39e`; final updated test commit `7a88945` and both-board integration are pending. Do not issue firmware until both complete.


## Corrected catalog layout — final CI and delivery validation (2026-12-24)

This section supersedes the earlier pending statements above.

- Final application source SHA: `b2df920f9ab03833d184da68f8279b46ae7c2a5d`, branch `feat/application-localization`, PR #16 remains open and unmerged.
- Native tests: PASS, run #264.
- CT + APPLICATION integration: PASS, run #238. Classic ESP32 PASS; ESP32-C3 PASS; complete two-target delivery package PASS.
- CI run: https://github.com/igor365days/ScalePrinter/actions/runs/51574795645
- CT version/SHA: `1.1.0` / `8d0995d7108277168d22055625404622bf6c6536`. APPLICATION version: `0.1.0-dev`.
- Complete package artifact ID `17764320420`, name `scaleprinter-complete-delivery-b2df920f9ab03833d184da68f8279b46ae7c2a5d`, 2,077,113 bytes; expires 2027-01-07.
- Package contents: OTA images for ESP32-C3 and Classic ESP32, common CT + ScalePrinter source ZIP, manifest and SHA256SUMS. Extracted package; all checksum entries PASS; source ZIP integrity test PASS.
- OTA SHA-256: ESP32-C3 `551b271f30723ebe867d6e731e7c94e47fe60791143391dcc763f10fc966d8b8`; Classic ESP32 `4ef3b797745d8001fb5b5eb6f85f788fd40fd24442583531ff885c13d6f6e5ef`.
- Source ZIP SHA-256: `1d04b0c1e62c509bef9a35366d5de7c92a10dfd046488515d7a61b48b7316e98`.
- Compile-time resource profile: C3 80% flash / 56,760 B globals; Classic ESP32 74% flash / 66,360 B globals.
- Physical retest of this exact localized firmware has not yet been performed. CI compile/package success is not physical acceptance. In particular, verify product list centering/width, native file-picker presentation, and locale switching/persistence on both boards, then recheck scale/printer workflows as appropriate.


## User-confirmed UI correction — physical check (2026-12-24)

- User confirmed that the outstanding UI corrections have been applied and provided a screenshot from the running ScalePrinter page `/products` on controller firmware CT v1.1.0 + ScalePrinter v0.1.0-dev.
- Screenshot confirms the Russian locale is active, the product catalog page renders inside the centered CT content area, the upload panel and record-count strip are correctly placed, product cards remain within the catalog column, and the selected product is visibly highlighted. The screenshot shows 10 catalog records.
- Treat the reported UI corrections as implemented and visually accepted by the user. The screenshot directly evidences the Russian `/products` layout only; it does not independently prove every locale/board combination or all scale/printer workflows.
- Latest source before this checkpoint: `936fdc907fd287c41677f92969a54b33844ec330`. Native tests PASS (run #239); integration PASS on ESP32-C3, Classic ESP32 and package validation (run #239): https://github.com/igor365days/ScalePrinter/actions/runs/51576223976
- PR #16 remains open/unmerged. No stable release was created.


## Localization task — physical verification complete (user-confirmed, 2026-12-24)

- User explicitly confirms physical verification is complete for all three UI locales (English, Ukrainian, Russian) on both supported boards (Classic ESP32 and ESP32-C3). This supersedes the earlier limitation that only the Russian products-page screenshot was directly visible in the conversation.
- User confirms the previously reported UI issues are corrected and the localization/UI work is accepted. Record the full locale × board physical verification matrix as USER-VERIFIED; do not leave it listed as pending.
- Latest branch HEAD: `f224a9d76efdefd0cdf2d00832f902f4c73573e5`. Native tests PASS run #51577769204; APPLICATION integration PASS run #51577769265 (both targets and delivery package). CI links: https://github.com/igor365days/ScalePrinter/actions/runs/51577769204 and https://github.com/igor365days/ScalePrinter/actions/runs/51577769265.
- Firmware artifact from validated application source `b2df920f9ab03833d184da68f8279b46ae7c2a5d` remains the delivery package recorded above; documentation-only commits after that do not change firmware contents. PR #16 remains open and unmerged; stable release not created.
- Localization implementation and physical verification are complete. Remaining release-management action is intentionally separate: merge/close PR and publish stable release only with explicit user authorization.


## Scale profile mode-save defect — correction in validation (2026-12-24)

- User reported that selecting REQUEST on the selected CAS PR-II profile and saving returned the generic “Operation not completed” status.
- Root cause confirmed in the old web payload: the form submitted hidden parser/baud/data/parity/stop/flow/framing fields together with mode. The profile model stores `ScaleStopBits::ONE` as enum value `0`, while the legacy full-update parser required stop values `1..2`; therefore the request was rejected before persistence even though the user changed only mode.
- Replaced web editor submission with `profile-mode` payload `ID|mode`. APPLICATION now atomically resolves parser/framing: REQUEST only for PR-II => PR-II parser + `PRII_REQUEST_15_BYTE`; STABLE maps PR-II to `CRLF_THREE_LINES_MIDDLE_WEIGHT`, DB-H/DBII-E to `CRLF_LINE`. Unknown model framing is rejected, not guessed. Serial parameters are preserved from the profile.
- Removed all hidden protocol fields from the web form. Unsupported mode choices are disabled in the UI.
- Native tests now reproduce the old stop-bit payload rejection and verify mode-only selection, automatic dependencies, unsupported combinations, and existing profile storage/reload behavior.
- Documentation: `docs/SCALEPRINTER_PROFILE_EDITOR.md` updated. Code commits: `5ce87d4`, `c68e8e8`, `9eb5fa0`, `08cd40b`, `ef128c6`, `9e8c7a3`, `4f24607`, `d46ab74`, `9e90c1d`, `5879aa3`, `8181b01`, `9946c3f`, `fb59217` (see live branch history for exact sequence).
- Latest source at this note: `fb5921735ae2105794d2d14513cd9d0fe4bd7df6`. Native tests PASS run #51581568451. Integration run #51581568470 is still building both targets; do not issue firmware until Classic ESP32, ESP32-C3 and package job pass on final SHA.
- Physical validation of changing mode, successful save, reload after page refresh/reboot, and actual REQUEST scale exchange remains pending for the new firmware. Previous locale/UI physical acceptance remains complete.


## REQUEST button — no UI lockout (2026-12-24)

- Button is rendered in every mode and disabled only for STABLE.
- Removed browser request-in-progress state and 1-second re-enable timer. Each click submits a new scale-read action immediately.
- Worker admission replaces a previous unanswered/terminal REQUEST exchange and drains stale UART bytes before a fresh protocol start command. Existing asynchronous ACK -> 0x11 -> frame processing and bounded worker-side deadline remain diagnostic-only and do not lock the UI.
- Regression tests, native CI, both-target integration CI and physical retest remain pending.


## REQUEST button CI correction (2026-12-24)

- Native run #296 exposed a stale JavaScript reference: `requestInProgress` had been removed from the UI but remained in `refreshWeight()`. The resulting ReferenceError was caught as a network failure and prevented live weight status updates.
- Removed the obsolete guard. Live weight refresh no longer depends on manual-button lockout state. Correction commit: `c62b79fa0d9d1a54d017d99dcd42a289c144d48b`.
- Previous integration run #270 compiled Classic ESP32 and ESP32-C3 and packaged both target images for parent APPLICATION SHA `ee259988ff40370f6ad61cebb047a34f25a76c44`. That package predates this correction and is not final delivery for corrected source.
- Native and integration CI for the corrected source are pending.


## Stable-mode transition follow-up (2026-12-28)

- Found a session-boundary defect in REQUEST → STABLE: `startUart()` resets the decoder's `decodedWeightCount`, but APPLICATION's `scalePrinterHandledWeightCount` print-deduplication watermark remained from the previous session. Depending on that previous count, the first stable frame could be mistaken for an already handled frame.
- Successful mode-only transition now resets the print watermark and stale print diagnostic, publishes a fresh weight snapshot, and only then reports RUNNING.
- Native source regression assertions added. Firmware CI and physical validation are still required.


## Mode switching and REQUEST operation — final firmware physically verified (2026-12-28)

- User completed physical verification of the final firmware on both Classic ESP32 and ESP32-C3 and confirmed that all tested behavior works. This closes the remaining physical validation for the operating-mode transition and REQUEST-button work.
- Mode selection is the only user-editable mode parameter. The browser sends profile-mode as ID|mode; APPLICATION resolves the required parser/framing automatically, validates the complete candidate, activates UART and commits through A/B storage as one transaction. Existing serial settings are preserved.
- REQUEST → STABLE transition resets the session's handled-weight watermark and stale print diagnostic, publishes a fresh weight snapshot, and reports RUNNING only after the new runtime is ready.
- In REQUEST mode, «Read weight» remains continuously enabled and sends a new one-shot command on each click. It is disabled only in STABLE mode. The browser does not wait for a scale response and has no lockout timeout; worker-side protocol deadlines remain diagnostic/runtime bounded behavior.
- Final application SHA: 1eaca9e4fa52370e27bb1a14d495b707516d8273; CT SHA: 8d0995d7108277168d22055625404622bf6c6536.
- Native tests PASS: run #52268612835. Integration PASS: run #52268612780, including Classic ESP32, ESP32-C3 and complete delivery package. Both target jobs and package job succeeded.
- Complete delivery artifact ID 18037814326; artifact digest sha256:dd7a480127677e3867259c17b57200322d2f00679176be7da4858ac7a955ea8d. Package contains both OTA images, source ZIP, manifest and SHA256SUMS. Local extraction confirmed all five expected files.
- Physical verification: USER-VERIFIED on both boards after installing this exact firmware package. Mode switching and REQUEST behavior accepted.
- This entry supersedes earlier notes in this file that marked the mode transition or REQUEST-button physical validation as pending. PR #16 remains open and unmerged; no stable release was created.


## ScalePrinter v0.1.0 release firmware — physical acceptance (2026-12-28)

- Release build completed successfully on workflow run #52293580142 (run #293): Classic ESP32, ESP32-C3, and complete delivery packaging all PASS. Native tests on release branch PASS (run #52293586660).
- Build type in manifest: release. ScalePrinter 0.1.0; CT 1.1.0.
- Exact ScalePrinter source commit: e78d0ec3a0d635e09b8b5c39ab50faeb62b34aef (branch release/v0.1.0). Exact CT commit: 8d0995d7108277168d22055625404622bf6c6536.
- User confirms physical verification of the release firmware on both Classic ESP32 and ESP32-C3; both boards work. This closes physical acceptance for v0.1.0.
- Release package artifact #18050106175, complete archive `ScalePrinter-v0.1.0-stable-delivery.zip`. Contents: OTA images for both targets, SOURCE ZIP, manifest.json, SHA256SUMS.
- Classic ESP32 OTA: 1,468,288 bytes; SHA-256 `6c9273788b4c03968318fa8523a4df542dc65dc1dbc2232ee484c94b98f0a374`.
- ESP32-C3 OTA: 1,574,256 bytes; SHA-256 `9f15e9f3ec01f0d982a8ea86483a7021602700c9c194b90f48903c983cae0cba`.
- SOURCE ZIP SHA-256 `2285059d588f31ec6dba4a282e06883e911769645e567363aa3a96b8207e75a8`.
- Important release bookkeeping: this verified build was generated from branch `release/v0.1.0`, not a Git tag. Manifest correctly records `build_type: release`. Git tag `v0.1.0` and public GitHub Release are not yet published; do not claim public release publication.
