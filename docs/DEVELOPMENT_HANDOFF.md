# ScalePrinter — development handoff

Updated: 2026-12-17. GitHub is authoritative. This is the operational starting point for the next development iteration. Read this file and `docs/STATUS.md`; STATUS contains the full project record.

## 1. Exact starting point

- Repository: `igor365days/ScalePrinter`.
- PR #12 application merge commit / post-merge CI baseline: `1265ee37ce2484663b6a39b1738cd4165aefdfdf`. Later `main` commits in this documentation sync are documentation-only; query GitHub for the live tip.
- CT repository: `igor365days/CT`.
- Current CT main HEAD: `12d2b48de9e5bb0f5a0dbc01ea1cea5c0e0f90dc`; stable CT v1.1.0 is published. The earlier CT APPLICATION metadata/status fix is at `d761928fcf34a5f73fd15de9539a8760915d07f1`.
- The integration workflow default CT pin remains `d761928fcf34a5f73fd15de9539a8760915d07f1` pending validation against current CT main. Do not change it before the new two-board integration package passes.
- ScalePrinter PR #12: merged at `1265ee37ce2484663b6a39b1738cd4165aefdfdf`.
- CT PR #19: merged at `d761928fcf34a5f73fd15de9539a8760915d07f1`.
- ScalePrinter PR #10: CLOSED without merge on 2026-12-17 — https://github.com/igor365days/ScalePrinter/pull/10. Its older delivery-workflow implementation was superseded by the implementation already present on `main`; the PR was closed with an explanatory comment. No PR #10 code was merged. The standardized delivery requirement remains active in `docs/BUILD_ARTIFACT_DELIVERY.md` and is implemented by the current integration workflow plus `tools/package_application_delivery.py`.
- Application version: `0.1.0-dev`; no stable ScalePrinter release/tag exists.

## 2. Latest validation and physical acceptance

CI evidence below is for exact ScalePrinter code SHA `1265ee37ce2484663b6a39b1738cd4165aefdfdf`. Current ScalePrinter main is `0dddb223e6b51a5d1b1f02991de5ef115bb50bec`; commits after the tested code baseline are documentation-only. Current CT main is `12d2b48de9e5bb0f5a0dbc01ea1cea5c0e0f90dc`.

- Native tests PASS: run #225 — https://github.com/igor365days/ScalePrinter/actions/runs/49809835427.
- Integration PASS: run #200 — https://github.com/igor365days/ScalePrinter/actions/runs/49809835483.
- Integration jobs: Classic ESP32 PASS, ESP32-C3 PASS, complete delivery package PASS.
- Complete main delivery artifact ID `17007130282`; expires 2026-12-30. Verify manifest/checksums before use; do not use after expiry.
- Physical /status verification PASS on both boards for CT `d761928fcf34a5f73fd15de9539a8760915d07f1` and APPLICATION `5c8daeb4ec037fabc609b9b52794208ba0417bce`, CI build #199. Both screenshots show correct identities, COMMON `WEB_READY`, APPLICATION `RUNNING`, last error 0 and queue overflows 0.
- On 2026-12-17 the user explicitly confirmed that all previously listed ScalePrinter functional and hardware checks have been physically performed and passed: both operating modes and persistence on both boards, scale exchange/retries/error handling, weight reading/display/live refresh, manual read action, automatic printing, catalog/import/templates, HPRT HD600 physical printing, and application operation on both boards. Settings/profile UI and template typography are also accepted. Treat these as closed; do not repeat them as backlog.
- This is user-reported physical acceptance. A per-test exact firmware/source SHA matrix and numeric runtime resource measurements are not recorded. Do not invent those details.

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

## 7. Physical verification status and remaining evidence gaps

The functional hardware backlog listed in earlier handoffs is closed by the user's explicit confirmation dated 2026-12-17. No further routine physical regression is currently queued. Reopen hardware testing only when a code/CT change affects the relevant path or a reproducible defect appears.

Evidence gaps are documentary, not claims of failed operation:

- The repository does not contain a per-test firmware/source SHA matrix for every physical check.
- Numeric integrated free/minimum heap, largest free block, APPLICATION stack high-water and CPU readings are not recorded here. If a future resource comparison is needed, obtain and record actual values; do not infer them from compile-time Flash/Static RAM or general hardware acceptance.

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

The canonical detailed policy is `docs/BUILD_ARTIFACT_DELIVERY.md`. The current `main` integration workflow and `tools/package_application_delivery.py` implement this contract. PR #10 was closed without merge on 2026-12-17 because its older implementation was superseded; the delivery requirement itself remains mandatory for every user handoff.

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
- Next task: rebuild current ScalePrinter main against current CT main `12d2b48de9e5bb0f5a0dbc01ea1cea5c0e0f90dc` (CT v1.1.0).
- Before dispatch, compare current CT source/build contract with the pinned revision `d761928fcf34a5f73fd15de9539a8760915d07f1`. Current CT main is 52 commits ahead; the change set includes CI/release workflows, delivery tooling/tests/docs, STATUS and a one-line main-sketch change. Read current `docs/APPLICATION_BUILD_INTEGRATION.md` and verify staged-source compatibility.
- Dispatch the existing integration workflow with the exact CT SHA above. Do not silently change the workflow default pin. Verify both board builds, OTA binaries, common exact-source ZIP, manifest and SHA-256 checksums. If successful, then update the default pin and synchronize STATUS/handoff.
- The existing ScalePrinter physical functional baseline is user-confirmed complete. Repeat physical tests only if the new CT revision changes relevant runtime behavior or a defect is found.


## APPLICATION localization — adopted CT ecosystem standard

- Normative ecosystem contract: https://github.com/igor365days/CT/blob/main/docs/APPLICATION_LOCALIZATION.md
- ScalePrinter-specific implementation instructions: [APPLICATION_LOCALIZATION.md](APPLICATION_LOCALIZATION.md).
- Application namespace: `scaleprinter`; catalog path: `localization/scaleprinter.json`; normal locale set: `en,uk,ru`.
- CT owns active locale selection, persistence and localization runtime. ScalePrinter owns only its catalog and application-specific messages. Do not add a parallel language selector, locale setting, NVS key, or translation engine.
- Current integration workflow does not yet run the CT catalog generator. The required staging change is described in the application localization guide.
- Dependency gate: the current ScalePrinter integration pin `d761928fcf34a5f73fd15de9539a8760915d07f1` does not provide the localization API/generator. The validated CT localization candidate is `ef6a211db682dfa9d0b61961cea861279f370471`, implementation PR #43 and validation-only PR #44. Both remain open/unmerged; exact API header and generator were inspected at the candidate SHA. Recheck live PR state and CI before integration. Do not change the existing default CT pin yet.
- Localization implementation branch: `feat/application-localization`, created from ScalePrinter main `da5bb5d2966cf7fe8513b4cfe8d916f20f46b6ff`. Read-only inventory is recorded in `docs/LOCALIZATION_INVENTORY.md`. Next: create the en/uk/ru catalog, add validation tests, and migrate UI groups. Do not change scale protocols, storage, printing behavior, or other business logic as part of localization.
- This documentation-only checkpoint does not claim that ScalePrinter localization has been implemented or validated.


Documentation PR #15 was merged into ScalePrinter main as `da5bb5d2966cf7fe8513b4cfe8d916f20f46b6ff`. The CT-wide standard PR #47 was merged into CT main as `3aa42f5c2bd458ff2005b03a567119c84bda846f`.


## Localization continuation — 2026-12-22

- Work branch: `feat/application-localization`; current tip `2cf96d9dac23ff9942a553b190b9ba69a7b4e012`.
- CT localization is merged in CT main at `c641039f4c81f65dc463746ce0cf2486802a7b9e`. ScalePrinter integration workflow pins this exact SHA and generates the combined catalog to `ct_localization_generated.h`.
- Catalog: `localization/scaleprinter.json`, namespace `scaleprinter`, locales en/uk/ru, 73 keys at this checkpoint.
- Settings page and static scale-profile page strings have been migrated to `commonLocalizationTranslate()`; HTML output uses `writeEscaped()`. No locale selector, NVS key, or application translation runtime was added.
- The 28 C++ translation calls currently present in `ct_application_binding.h` all resolve to catalog keys. This is a static consistency check, not a firmware build.
- Next: migrate main page, products/templates pages, template builder and browser-side asynchronous messages/print diagnostics. Add meaningful source coverage, then run native tests and CT integration builds for Classic ESP32 and ESP32-C3 on exact HEAD. Verify runtime locale switching in the APPLICATION UI physically.
- No CI run was returned for exact HEAD `2cf96d9dac23ff9942a553b190b9ba69a7b4e012`; do not claim validation passed. No PR merge or stable release without explicit approval.


## Localization continuation — 2026-12-22 (second checkpoint)

- Feature branch `feat/application-localization`; latest implementation commit `dfa4cbdf189b67c98a8c54dba7babe4c89072972`.
- Static UI migration now includes settings, scale profiles, main ScalePrinter page and product/template catalog page shells.
- Catalog has 76 en/uk/ru keys. Static scan: 60 C++ translation calls in `ct_application_binding.h`, zero missing catalog keys.
- Browser-side dynamic text in catalog upload/list logic, template storage actions, main weight polling and print-result handling remains untranslated. Template builder and print diagnostic transport messages also remain.
- No CI run was returned for the exact source commit. Run native tests and both CT integration targets after the next coherent migration batch; do not infer build success from static key matching.

## Localization continuation — 2026-12-22 (template builder shell)

- Feature branch `feat/application-localization`, checkpoint HEAD `3e92bde424b37ffced855a9c810837f8e640a7ca`.
- Template-builder server-rendered shell labels and explanatory text now use CT `commonLocalizationTranslate()`; HTML output is escaped. Five catalog entries were added, reusing existing action/output keys where available.
- Catalog has 81 en/uk/ru keys. Native test adds coverage for direct literal-key C++ translation calls in `ct_application_binding.h`; execution is pending.
- Remaining work is predominantly browser-side dynamic UI: builder validation/progress, catalog upload/list/clear-storage statuses, main-page weight/read/print messages, plus print diagnostics.
- No native test, integration build or physical APPLICATION locale verification has yet been confirmed for this branch checkpoint. Do not merge or publish a release without explicit approval.

## Localization continuation — 2026-12-22 (browser catalog and builder feedback)

- Work branch: `feat/application-localization`. Code/test checkpoint `00dab766e70221f8b53507ec1f06bfadfe9a1aea`; docs may advance branch HEAD.
- Browser-side template-builder validation/preview/JSON/upload feedback and catalog upload/list/selection/clear-storage UI now use CT `commonTranslateKey()`.
- Catalog: 136 en/uk/ru keys. Static scan found 70 C++ literal-key calls and 51 distinct browser translation keys, with no missing keys and no placeholder parity mismatches.
- Native catalog test now verifies both C++ and browser source coverage; it has not yet been run. No integration CI run or physical locale verification is confirmed.
- Remaining major group: main-page weight polling, request/read feedback, manual print progress/results and print diagnostics. Residual catalog upload-stage reasons and metadata labels also need review. Preserve dynamic user data and all protocol/API identifiers.


## Localization continuation — 2026-12-22 (main weight and print feedback)

- Work branch: `feat/application-localization`. Main-page browser feedback now uses CT translation API for authentication/session, HTTP/JSON/network errors, scale status, REQUEST diagnostics, manual read action, print progress/results and print diagnostic labels.
- Added 45 en/uk/ru messages; catalog is now 180 keys. Dynamic values use named placeholders; REQUEST state/code ordering and existing action/polling behavior were preserved.
- Static source coverage at `5b9497c4e3ebdf59492d23f06040fb130da72686`: 57 distinct C++ keys and 96 distinct browser keys, no missing catalog entries. This is not a native test or firmware build.
- Native test execution, CT integration builds for Classic ESP32 and ESP32-C3, and physical UI locale verification remain unconfirmed. Next: run validation, audit remaining catalog upload-stage explanations/fixed metadata labels and other APPLICATION headers, then update all records.


## Localization continuation — 2026-12-22 (upload diagnostics and remaining fixed UI labels)

- Branch: `feat/application-localization`; checkpoint `a7c073771aad058d2d174f856f556233023c43b8`.
- Catalog upload progress and stage/detail failure reasons are localized, including the builder upload path. Stage/detail codes and HTTP/action contracts were preserved.
- Fixed catalog metadata, template-builder table headings, profile list actions and profile asynchronous feedback are localized. Main page mode labels are also localized.
- Catalog now contains 230 en/uk/ru messages. Static scan: 70 distinct C++ translation keys and 136 distinct browser keys; no missing entries. Placeholder parity is clean across all catalog messages.
- Audited `scaleprinter_application.h`, product import, catalog repository, profile editor and print-command builder: no additional Russian user-facing UI literals found. Russian print-command labels remain unchanged because they are generated label content; transport diagnostic strings remain developer/serial diagnostics, while browser print diagnostics are localized.
- Validation is still static only. Native tests, exact-SHA CT integration builds for Classic ESP32 and ESP32-C3, and physical UI locale verification remain unconfirmed.


## Next handoff — source coverage and validation

- Latest localization test change broadens coverage from the main binding header to every ScalePrinter application source file (`.h/.hpp/.c/.cpp/.ino/.js`).
- Validate the updated native test and full native suite on the exact branch HEAD.
- Then trigger CT integration CI for Classic ESP32 and ESP32-C3 using the pinned CT revision, and record exact SHA/results.
- Do not claim physical locale acceptance until the user checks en/uk/ru on both boards.
- Feature branch remains unmerged; do not merge or publish without explicit approval.


## Firmware build / CI checkpoint — 2026-12-22

- PR #16 is open against main to run native tests and CT + APPLICATION integration for ESP32-C3 and Classic ESP32; it is not merged.
- Native CI revealed outdated tests that assumed Russian literals were embedded in the HTML. Tests now verify stable translation keys and locale-independent structure. The UI-related tests then passed on the next run.
- The build metadata contract test also expected the former CT pin `d761928...`; it now expects the approved localization CT pin `c641039f4c81f65dc463746ce0cf2486802a7b9e`.
- Re-run native suite on latest HEAD; wait for integration matrix and package job. Only deliver binaries after both board images, manifest, source archive and SHA256 checks pass.
- No firmware has yet been delivered from the localization branch. Do not merge PR #16 without explicit approval.


## Firmware build handoff update

- Native suite PASS: ScalePrinter workflow run #237 on `3d3963bf17be4aa676125483285237fc166940c2`.
- Integration workflow fixes: corrected shell continuations and generate both required localization outputs (`ct_localization_generated.h` and `ct_localization_generated.js`) before staging.
- Latest code/workflow SHA: `67351971f81a881470428a36bdbaa96e1e17fae6`. Wait for current integration run to finish both ESP32-C3 and Classic ESP32 builds plus the package job. Only then download and verify the complete delivery ZIP, source archive, manifests and SHA256 sums.


## Current firmware build state

- Native suite PASS on `a51c871fffb316de7ead9d41bf1aa4c42d88211d`, workflow run #239.
- Fixed combined localization generation/staging in integration workflow: generator requires both C++ and JS output files, and the correct target is the workspace-root staged sketch directory.
- Two-board integration run #213 is active at Arduino core installation for both targets. Continue monitoring; verify both OTA binaries, manifest, common source archive and checksums before handoff.
- No firmware artifacts have yet been delivered. PR #16 remains unmerged.


## Verified firmware handoff

- Native suite PASS (run #239); integrated firmware builds PASS for ESP32-C3 and Classic ESP32; delivery package job PASS (run #213).
- Complete delivery artifact ID `17556027995`; contains both OTA images, CT + APPLICATION source ZIP, manifest and SHA256SUMS.
- All internal SHA256SUMS entries were verified against extracted package files. Outer package digest: `e8928e1318d92bc4094da58a4cfba265428b3196f9b5efa154b82460d6bdcebf`.
- App SHA `a51c871fffb316de7ead9d41bf1aa4c42d88211d`; CT SHA `c641039f4c81f65dc463746ce0cf2486802a7b9e`.
- Build resource report: C3 80% flash, 56,760 B globals; Classic ESP32 74% flash, 66,360 B globals.
- These are PR/dev binaries, not stable releases. Hardware flashing, runtime locale switching/persistence and printer/scale scenarios still require physical verification. PR #16 remains open and unmerged.


## User-reported UI corrections — 2026-12-24

- User tested localization firmware and reported product-list width overflow, inconsistent native file input presentation, and intermittent language switching.
- ScalePrinter branch fixes: bounded catalog list/card layout; CT-style catalog file picker and selected filename feedback; native source assertions added.
- CT locale selector race: unguarded delegated change handler submits every change. Candidate fix in CT PR #50 (`2680fedda2959ef3254251138ff414d345f1f113`) adds an in-flight guard; do not update application CT pin until CT PR is validated/merged and an exact approved SHA is available.
- Earlier firmware artifacts are stale for these corrections. Rebuild both boards on the current branch after CI validation; physical retest is required.


## Corrective UI validation handoff — 2026-12-24

- ScalePrinter native tests passed on `9462aa30b58c3ccbb2e66efeb2752c81b7465765` (run #51558132610).
- CT locale submission guard is implemented in CT PR #50, candidate SHA `319610da135e6134d066dfa832a0b52bf8d4f560`; CT localization validation is green. Wait for both CT target integration jobs before adopting it.
- ScalePrinter integration run #51558132555 is compiling Classic ESP32; ESP32-C3 is still preparing the pinned core. Current ScalePrinter run does not yet include CT PR #50.
- Do not use the prior December 22 firmware for retesting these corrections. Produce a new package after both integrations pass, then physically verify product-list width, file-picker name feedback, and repeated en/uk/ru language switching on both boards.


## CT #50 adoption status

- CT #50 merged successfully; exact CT main SHA `8d0995d7108277168d22055625404622bf6c6536`. CT localization validation and CT + ScalePrinter integration passed for both boards.
- ScalePrinter workflow pin updated to the merged CT SHA. Application integration #221 passed both boards and package delivery.
- Native #247 caught one stale test fixture: build metadata contract still asserted old CT SHA `c641039...`. All preceding native tests passed. Fixed expected SHA to `8d0995d...` in commit `b0c0492f5161cb4361ca2ddcb6eedafa1fe25496`.
- Verify new native run before issuing a final complete validation statement. The firmware package from integration #221 was built with merged CT SHA, but physical language-switch testing remains outstanding.


## Corrective firmware delivery handoff — 2026-12-24

- Final tested app SHA `648689c17303454b2f3894a8e616ac028a53dd02`; exact CT SHA `8d0995d7108277168d22055625404622bf6c6536`.
- Native workflow #224 PASS; integration workflow #224 PASS on ESP32-C3 and Classic ESP32; package job PASS.
- Downloaded package artifact ID `17761011008`; extracted and verified every SHA256SUMS entry. Outer ZIP SHA-256 `e4db916de5d45f5e5b6e3c61816d925f2408baf0c7bad8f50c04e43ee1f522b0`.
- PR #16 is open, ready for review, not merged. These are PR/dev binaries, not stable release firmware.
- Physical tests remain: confirm catalog list width, file picker name feedback, locale switching/persistence across en/uk/ru on both boards, and scale/printer workflows.


## Products list width regression — verified source cause

- Compared historical renderer at `5756638` with current code. The root cause was an unbraced `if (!products)` in `appCatalogPage()`: only the first statement was conditional, while subsequent template-storage HTML was emitted on /products. This malformed markup caused the browser to close the CT container before the product list on both boards.
- Fixed the complete conditional with braces (commit `0fba39e`). Added bounded/centered list CSS and native regression assertions.
- Native suite passed on `0fba39e`; final test refinements through `7a88945` and both-target integration must finish before producing replacement firmware.


## Latest validated localization build handoff (2026-12-24)

- Exact application SHA `b2df920f9ab03833d184da68f8279b46ae7c2a5d`; CT SHA `8d0995d7108277168d22055625404622bf6c6536` (CT v1.1.0); ScalePrinter v0.1.0-dev; PR #16 open/unmerged.
- Native tests #264 PASS. Integration #238 PASS for ESP32-C3, Classic ESP32, and complete two-target package. CI: https://github.com/igor365days/ScalePrinter/actions/runs/51574795645
- Complete artifact ID `17764320420`, expires 2027-01-07. Package includes two OTA images, common source ZIP, manifest and checksums. Every SHA256SUMS entry and source archive integrity test verified locally.
- ESP32-C3 OTA SHA-256: `551b271f30723ebe867d6e731e7c94e47fe60791143391dcc763f10fc966d8b8`.
- Classic ESP32 OTA SHA-256: `4ef3b797745d8001fb5b5eb6f85f788fd40fd24442583531ff885c13d6f6e5ef`.
- Source ZIP SHA-256: `1d04b0c1e62c509bef9a35366d5de7c92a10dfd046488515d7a61b48b7316e98`.
- This is a PR/dev build, not a stable release. Physical validation of the corrected catalog layout and locale behavior on both devices remains outstanding; do not mark the UI regression closed until user verifies it.


## User confirmation of UI corrections — 2026-12-24

- User confirmed the outstanding UI corrections are applied and supplied a live `/products` screenshot running CT v1.1.0 + ScalePrinter v0.1.0-dev.
- The screenshot visibly confirms Russian locale, centered/contained catalog column, upload panel, record count, bounded product cards and selected-card styling (10 records).
- Consider the reported UI correction task complete. Evidence is a user-supplied live screenshot of the Russian products page; it is not a full independent matrix test of every locale on both boards or a repeat of all peripheral tests.
- Exact validated source at this checkpoint: `936fdc907fd287c41677f92969a54b33844ec330`. Native run #239 PASS; integration run #239 PASS for both targets and package: https://github.com/igor365days/ScalePrinter/actions/runs/51576223976
- PR #16 remains open and unmerged; no stable release.


## Localization completion — physical verification confirmed (2026-12-24)

- User explicitly confirms physical checks completed for English, Ukrainian and Russian on both Classic ESP32 and ESP32-C3. All six locale/board combinations are user-verified; no physical UI checks remain pending for this task.
- Previously reported products-page layout, file-picker display and locale switching behavior are confirmed corrected. User accepts the completed result.
- Latest branch HEAD `f224a9d76efdefd0cdf2d00832f902f4c73573e5`: native PASS run #51577769204; CT + APPLICATION integration PASS run #51577769265, including Classic ESP32, ESP32-C3 and package validation.
- Firmware payload remains the previously validated artifact built from application SHA `b2df920f9ab03833d184da68f8279b46ae7c2a5d`; later commits in this checkpoint only update documentation. PR #16 is open/unmerged. Do not merge or publish stable without explicit approval.
- Localization work is complete; proceed to the next reported issue as a separate task.


## Scale profile mode-save correction — 2026-12-24

- Root cause: old profile form submitted hidden serial/protocol fields. The browser serialized `ScaleStopBits::ONE` as enum value 0, but the legacy profile-update parser expected 1..2; complete update rejected and save never started.
- Web form now sends only `ID|mode` via `profile-mode`. APPLICATION resolves dependent settings atomically: PR-II REQUEST => PR-II parser + 15-byte request framing; STABLE derives known framing from parser (PR-II three-line middle-weight, DB-H/DBII-E CRLF line). Unsupported/unknown combinations are rejected rather than guessed. Other serial parameters remain profile-owned and unchanged.
- UI no longer includes hidden parser/baud/data/parity/stop/flow/framing fields; unsupported modes are disabled.
- Added native regression coverage for the exact legacy stop-bit payload rejection, mode-only request, auto parser/framing mapping, unsupported combinations, and storage/reload.
- Updated `docs/SCALEPRINTER_PROFILE_EDITOR.md`.
- Native tests PASS on `fb5921735ae2105794d2d14513cd9d0fe4bd7df6` (run #51581568451). Integration run #51581568470 is pending both boards/package. Await final CI before delivering firmware.
- Physical check of the new mode-save behavior is still required after installing the replacement firmware; previous localization/UI acceptance is unaffected.


## Final mode-transition firmware acceptance — 2026-12-28

- Final firmware source: ScalePrinter 1eaca9e4fa52370e27bb1a14d495b707516d8273; CT 8d0995d7108277168d22055625404622bf6c6536.
- Native tests run #52268612835 PASS.
- APPLICATION integration run #52268612780 PASS: Classic ESP32 job #161639712015, ESP32-C3 job #161639712278, package job #161640841851.
- Downloaded complete package artifact #18037814326. Contains OTA images for both boards, source archive, manifest.json, and SHA256SUMS; extracted locally and verified package structure.
- OTA images:
  - Classic ESP32: CT-v1.1.0_ScalePrinter-v0.1.0-dev_ESP32_1eaca9e4.bin, 1,468,416 bytes, SHA-256 ab1a22d2698fa097097b1eddffc78036824f3b8dd7d2898a268668686b1b1445.
  - ESP32-C3: CT-v1.1.0_ScalePrinter-v0.1.0-dev_ESP32-C3_1eaca9e4.bin, 1,574,384 bytes, SHA-256 ecc4809b5034fc439fd34cbe56997f9b40dbc78897f6c8deee10c9f8c30efbf6.
- User confirms physical verification of both boards on this final firmware; mode switching and REQUEST operation work. No physical validation remains pending for this change set.
- PR #16 remains open/unmerged; no stable release. Do not merge or publish without explicit user authorization.


## ScalePrinter v0.1.0 release firmware — physical acceptance (2026-12-28)

- User physically tested the delivered release OTA firmware on both Classic ESP32 and ESP32-C3 and confirmed both work.
- Release workflow #52293580142 / run #293: Classic ESP32 PASS, ESP32-C3 PASS, package job PASS. Native tests #52293586660 PASS.
- ScalePrinter source: e78d0ec3a0d635e09b8b5c39ab50faeb62b34aef, branch release/v0.1.0. CT source: 8d0995d7108277168d22055625404622bf6c6536. Manifest build_type=release, versions ScalePrinter 0.1.0 / CT 1.1.0.
- Complete delivery archive artifact #18050106175 includes both OTA images, SOURCE ZIP, manifest.json and SHA256SUMS. Physical acceptance is complete.
- Firmware SHA-256: Classic ESP32 6c9273788b4c03968318fa8523a4df542dc65dc1dbc2232ee484c94b98f0a374; ESP32-C3 9f15e9f3ec01f0d982a8ea86483a7021602700c9c194b90f48903c983cae0cba.
- The build was produced from release branch release/v0.1.0, not from tag v0.1.0. Public Git tag and GitHub Release remain to be published. Keep this distinction explicit.
