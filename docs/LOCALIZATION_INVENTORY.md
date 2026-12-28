# ScalePrinter localization inventory

Status: COMPLETED. This is a source/catalog reference inventory, not an active migration backlog. Dated checkpoints below are historical snapshots; their pending statements, old CT pins, old PR states and old branch SHAs are superseded by the completion record at the end of this file and by `docs/STATUS.md`. The full application UI migration is integrated; English, Ukrainian and Russian were physically verified on Classic ESP32 and ESP32-C3. The application catalog is `localization/scaleprinter.json`; namespace `scaleprinter.*`; locales `en`, `uk`, `ru`.

## Ownership and exclusions

CT owns locale selection, persistence, runtime, API and generated resource composition. ScalePrinter owns only its catalog and application-specific user-facing strings. Use `commonLocalizationTranslate("scaleprinter.…")` in C++ and `commonTranslateKey("scaleprinter.…")` in browser code. Never add an APPLICATION language selector, NVS key, locale cache or translation runtime.

Do not translate product data, profile/user-entered manufacturer and model names, template names, filenames, protocol values, enum values, route paths, JSON/API keys, error codes, serial tokens, ZPL identifiers or stored configuration values. CT-owned pages and generic system messages remain CT's responsibility.

Browser text must use `textContent`, form values or text nodes; never inject translated or user data through `innerHTML`. Server-rendered HTML must escape translated text and dynamic values. Catalog lookup does not perform HTML escaping or placeholder substitution. Use bounded named-placeholder substitution; never pass catalog text as a printf format string.

## Source inventory (reference; migration completed)

| Source | User-facing content to migrate | Exclusions / notes |
|---|---|---|
| `applications/scaleprinter/ct_application_binding.h` | Generated page headings, descriptions, labels, buttons, helper text, empty states, upload progress/errors, profile editor/list actions, weight status, request diagnostics, print status, browser alert/confirm, asynchronous action results, server-side HTTP messages | Preserve routes, action names, JSON fields, status/error codes, filenames/extensions, profile IDs, product/template data and machine values |
| `applications/scaleprinter/scaleprinter_printer_transport.h` | `printDiagnosticText()` messages displayed by print-result UI | Preserve `PrintDiagnostic` enum ordering/values, ZPL form identifiers and diagnostic codes |
| `applications/scaleprinter/scaleprinter_application.h` | Only messages explicitly surfaced to users | Serial trace tokens, protocol state names and structured log prefixes are not UI strings |
| `applications/scaleprinter/scaleprinter_print_command.h` | Human-facing print-label literals only if they are fixed application labels | Do not translate stored template contents or product data |
| Other `applications/scaleprinter/*.h` | Inspect for HTTP response text or diagnostics surfaced in UI | Internal comments, identifiers and protocol constants are excluded |
| CT-owned pages/resources | None | CT owns locale selector, authentication, generic status and common UI |

## Migration groups in ct_application_binding.h

1. Startup/storage and catalog persistence diagnostics.
2. Print preconditions, command-build and connection-setting errors.
3. Product/template catalog pages, upload forms, progress and validation errors.
4. Template storage clear confirmation and asynchronous completion/error states.
5. Application settings landing page and links.
6. Template builder: explanatory text, field labels, limits, JSON generation and upload status.
7. Scale profile page: editor labels, operating modes, save/select/delete/add actions, empty/error states and operation feedback.
8. Main ScalePrinter page: selected scale/template/product summaries, weight display, manual entry, read action and print result.
9. Browser-side weight polling and request-mode diagnostics, authentication/session errors and network/JSON failures.
10. Browser-side action polling, command rejection, timeout and completion messages.

Dynamic messages must use named placeholders in the catalog and bounded substitution at the call site. Preserve existing HTML escaping and response schemas.

## Completion criteria

- Every user-visible APPLICATION string in the inventory maps to a stable `scaleprinter.*` key.
- All three locales have non-empty values for every key.
- CT generator validates CT + APPLICATION catalogs together for `en,uk,ru`.
- Native tests validate duplicate JSON properties, schema, namespace, locale set, placeholder parity and source coverage.
- C++ and browser UI use CT APIs and CT-selected locale only.
- Both Classic ESP32 and ESP32-C3 integration builds passed against the accepted CT 1.1.0 pin `8d0995d7108277168d22055625404622bf6c6536`.
- Physical UI check covers all three locales on both boards; this criterion is COMPLETED and user-confirmed. CI compilation is not physical acceptance.


## Historical migration log — completed

> All dated checkpoints below are retained as development history. Their pending/remaining statements describe only the state at each historical checkpoint; they are not current tasks or defects. Current localization status is COMPLETED as stated at the top of this document. The final user-confirmed physical matrix covers `en`, `uk`, `ru` on Classic ESP32 and ESP32-C3.

## Migration checkpoint — 2026-12-22

- Completed: settings page and static/server-rendered scale profile page strings in `ct_application_binding.h`.
- C++ translation API: `commonLocalizationTranslate()`; translated HTML strings use `HtmlStreamWriter::writeEscaped()`.
- Catalog contains 73 en/uk/ru keys; all 28 translation calls in the current binding source resolve to declared keys.
- Remaining source groups: main page, product/template catalog pages, template builder, browser-side asynchronous statuses/errors, and print diagnostics. Exclude user product/template/profile names, model names, protocol values, API fields and internal diagnostics.
- CT localization JS is injected by CT's standard page renderer; do not add a second loader to APPLICATION pages.


## Migration checkpoint — 2026-12-22 (continued)

- Static/server-rendered pages migrated: settings, scale profiles, main ScalePrinter page, and product/template catalog page shells.
- Catalog now has 76 en/uk/ru keys. Static scan of `ct_application_binding.h`: 60 `commonLocalizationTranslate()` calls, all keys declared.
- Dynamic data (product/template names, profile manufacturer/model, product code and price) is not translated. HTML translations are escaped through `writeEscaped()`.
- Remaining: browser-side catalog/upload/list statuses, template-clear asynchronous flow, main-page weight polling/read/print feedback, template builder, print diagnostics and remaining surfaced messages.
- Exact source commit `dfa4cbdf189b67c98a8c54dba7babe4c89072972` has no returned CI run; validation remains pending.

## Migration checkpoint — 2026-12-22 (template builder shell)

- Added five catalog keys for template-builder title, introduction, ZPL file selection, template limit and back navigation; reused existing Generate JSON / Upload catalog / output placeholder keys.
- Server-rendered template-builder shell now uses CT localization APIs and escaped output.
- Catalog: 81 en/uk/ru keys. Binding source: 70 direct C++ translation calls; current static key scan reports zero missing keys.
- Native catalog test now verifies that every direct literal-key `commonLocalizationTranslate()` call in `ct_application_binding.h` exists in the catalog.
- Browser-side builder validation/status text remains untranslated, as do dynamic messages on catalog pages and main weight/print UI. Print diagnostic messages remain outstanding.
- Exact checkpoint HEAD: `3e92bde424b37ffced855a9c810837f8e640a7ca`; no CI run or test execution is claimed.

## Migration checkpoint — 2026-12-22 (browser catalog and builder feedback)

- Template-builder browser feedback now uses CT translation API for file validation, duplicate detection, preview preparation/limits, field validation, JSON generation and upload progress/errors.
- Product/template catalog browser UI now translates upload validation/progress, selection feedback, empty states, product detail toggles, catalog loading errors and template-storage clear flow.
- Catalog has 136 en/uk/ru entries. Static source scan: 70 C++ literal-key translation calls and 51 distinct browser translation keys, zero missing keys; placeholder parity across all locales passes a static scan.
- Native catalog test now checks both C++ and browser translation-key source coverage. Test execution remains unconfirmed.
- Remaining: main-page weight polling/read/print feedback, printer diagnostic strings, plus residual catalog upload failure-stage explanations and fixed metadata labels. Preserve filenames, user-entered names, product/template values, protocol tokens and API fields.
- Exact code/test checkpoint before docs: `00dab766e70221f8b53507ec1f06bfadfe9a1aea`. CI and physical locale verification remain pending.


## Migration checkpoint — 2026-12-22 (main weight and print feedback)

- Main APPLICATION page browser feedback now uses CT `commonTranslateKey()` for session/authentication failures, HTTP/JSON/network errors, scale UART/read states, REQUEST ACK/frame/exchange diagnostics, manual read progress/results/timeouts and print command progress/results/errors.
- The browser print-diagnostic code-to-message ordering is unchanged; only display text is localized. Dynamic RX counts, last-byte values, HTTP status, error details and template filenames remain runtime values.
- Added 45 en/uk/ru catalog entries under `scaleprinter.weight.*`, including the print diagnostic labels. Catalog now contains 180 entries.
- Main-page translation helper uses bounded named-placeholder replacement and the CT API. No application locale state, loader, timer or task was added; existing polling and request sequences were not changed.
- Static source scan at code checkpoint `5b9497c4e3ebdf59492d23f06040fb130da72686`: 57 distinct C++ keys and 96 distinct browser keys; zero missing catalog keys. Native test execution, integration builds and physical locale verification remain pending.
- Remaining: residual catalog upload-stage reason strings and fixed metadata labels; audit other application headers for user-visible messages. Preserve machine/protocol values and user data.


## Migration checkpoint — 2026-12-22 (catalog upload, metadata and profile feedback)

- Completed browser-side localization of product/template upload progress and failure-stage explanations, including COMMON/APPLICATION handoff failures and LittleFS write-stage details. Existing stage/detail numeric values and response contract are unchanged.
- Localized fixed catalog metadata labels (selection badge, ID, dimensions, ZPL/preview labels), template-builder table headings and remove action, profile list select/delete/add labels, profile action progress/rejection/failure/timeout feedback, and main-page operating-mode labels.
- Added 50 en/uk/ru catalog entries; catalog now contains 230 messages.
- Print-command/ZPL label values (`Вага`, `Склад`, `Ціна`, `Сума`, units), profile manufacturer/model names, filenames, IDs, protocol/API values and serial diagnostics remain untouched because they are data, print-template content or internal diagnostics rather than APPLICATION UI labels.
- Static source scan at checkpoint `a7c073771aad058d2d174f856f556233023c43b8`: 70 unique C++ keys and 136 unique browser keys; zero missing catalog keys. All 230 entries have non-empty en/uk/ru values and matching named placeholders.
- Other inspected application headers (`scaleprinter_application.h`, product import, catalog repository, profile editor and print-command builder) contain no additional Russian user-facing UI literals. `printDiagnosticText()` retains Russian developer/serial log text; browser-visible print diagnostics use localized catalog labels.
- Native test execution, integration builds and physical locale checks remain pending.


## Source-coverage test expansion — 2026-12-22

- Native catalog coverage now recursively scans all application source files with suffixes `.h`, `.hpp`, `.c`, `.cpp`, `.ino`, and `.js` under `applications/scaleprinter`.
- Both C++ direct translation calls and browser `tr('...')` calls are checked against the application catalog. This prevents a newly added translation call in another header/source file from escaping coverage.
- The test code was updated; it has not yet been executed in a native test run.


## CI test compatibility checkpoint — 2026-12-22

- PR #16 triggered native suite and two-target CT integration.
- Updated legacy UI tests to assert localization keys/DOM structure instead of source-language literal text; runtime behavior is unchanged.
- Updated the build metadata contract test to expect the CT localization integration pin `c641039f4c81f65dc463746ce0cf2486802a7b9e` on this feature branch.
- Native test rerun after the latest fixes and integration firmware build are pending. No artifacts have been approved for installation.


## Firmware build validation checkpoint

- Native test suite passed on source SHA `3d3963bf17be4aa676125483285237fc166940c2` (workflow run #237).
- Corrected integration workflow shell line continuations and added the required generated JavaScript catalog resource alongside the C++ header. Both outputs are staged into the CT sketch build directory.
- Latest source SHA with workflow corrections: `67351971f81a881470428a36bdbaa96e1e17fae6`. Re-run of the two-board integration matrix is in progress; no downloadable firmware has been verified yet.


## Firmware integration CI — latest checkpoint

- Native tests PASS on `a51c871fffb316de7ead9d41bf1aa4c42d88211d` (run #239).
- Integration workflow generation and staging corrected: both `ct_localization_generated.h` and `ct_localization_generated.js` are generated; outputs are copied to workspace `build-src/ct_transition_v0_1`, the actual staged sketch directory.
- Integration run #213 is currently installing Espressif Arduino core 3.3.12 for ESP32-C3 and Classic ESP32. Firmware compile/package not yet completed.


## Localization firmware delivery — verified

- Both target integration builds and the delivery packaging job passed in workflow #213.
- Native tests passed in workflow #239.
- Complete package artifact ID: `17556027995`; package contents include ESP32-C3 OTA image, Classic ESP32 OTA image, combined CT + ScalePrinter source archive, manifest and SHA256SUMS.
- All four internal checksums were verified after downloading the package. Application source SHA: `a51c871fffb316de7ead9d41bf1aa4c42d88211d`; CT SHA: `c641039f4c81f65dc463746ce0cf2486802a7b9e`.
- Compile profile: ESP32-C3 80% flash / 56,760 B globals; Classic ESP32 74% flash / 66,360 B globals.
- Physical UI/locale checks on actual boards remain outstanding; build success is not hardware runtime acceptance.


## Corrective physical UI feedback — 2026-12-24

- Product list/card CSS now constrains width and permits flex content to shrink/wrap, preventing long product fields from expanding the page beyond the centered content column.
- Catalog file input now uses the shared CT OTA visual pattern (hidden native input, label styled as button, selected filename display); choose/no-file strings are APPLICATION catalog keys.
- Added two translations: `scaleprinter.file.choose`, `scaleprinter.file.none`.
- Browser locale switching: CT currently handles `data-submit-on-change` with an unguarded form submit. Created CT PR #50 to serialize submissions and prevent rapid locale changes from racing. This candidate is separate and not yet integrated into the ScalePrinter firmware.
- Need rerun native suite/integration and physically check all three reported behaviors.


## Corrective UI validation update — 2026-12-24

- Native suite PASS on application HEAD `9462aa30b58c3ccbb2e66efeb2752c81b7465765`, run #51558132610; new static assertions for the custom file picker and bounded catalog cards are included.
- CT PR #50 locale-submit guard candidate `319610da135e6134d066dfa832a0b52bf8d4f560`: CT localization validation passed. CT + ScalePrinter integration remains in progress.
- ScalePrinter integration for this branch is still compiling both target builds with the currently pinned CT base SHA, without the candidate race guard.


## CT PR #50 integration and test correction

- CT PR #50 merged at `8d0995d7108277168d22055625404622bf6c6536`; CT localization validation and both-board CT integration passed.
- ScalePrinter workflow now pins that exact CT SHA; integration run #221 passed for Classic ESP32 and ESP32-C3 and the delivery package job.
- Native run #247 failed at the build metadata contract assertion because the test still expected the former CT SHA `c641039...`. All earlier tests passed, including UI layout/file picker and catalog checks.
- Updated the expected pin to `8d0995d...`; awaiting rerun of the complete native suite.


## Corrective firmware package — verified

- Native run #224 PASS; integration run #224 PASS for both targets and delivery packaging.
- Package artifact ID `17761011008`, app SHA `648689c17303454b2f3894a8e616ac028a53dd02`, CT SHA `8d0995d7108277168d22055625404622bf6c6536`.
- Extracted all package contents and verified SHA256SUMS successfully. Outer ZIP digest: `e4db916de5d45f5e5b6e3c61816d925f2408baf0c7bad8f50c04e43ee1f522b0`.
- Includes Classic ESP32 and ESP32-C3 OTA images, combined CT + ScalePrinter source archive, manifest and checksums.
- Physical retest of reported UI issues and hardware peripherals remains outstanding.


## Catalog layout regression investigation

- Historical comparison identified malformed HTML, not a board-specific rendering issue: unbraced `if (!products)` emitted template-storage closing markup on the products page and prematurely closed the CT page container.
- Braced the full template-storage conditional in `appCatalogPage()`; kept the catalog list bounded and centered. Added native checks for conditional block structure and CSS.
- Native passed at `0fba39e`; final test-only changes `9dcb427` / `7a88945` and final integration are pending. No firmware issued for this correction yet.


## Final CI/package checkpoint — 2026-12-24

- Final source SHA `b2df920f9ab03833d184da68f8279b46ae7c2a5d`; CT pin `8d0995d7108277168d22055625404622bf6c6536` (CT v1.1.0).
- Native tests #264 PASS; integration #238 PASS on Classic ESP32 and ESP32-C3; delivery packaging PASS.
- Artifact `17764320420` contains both OTA images, common source ZIP, manifest and checksums. All SHA256SUMS entries verified; source ZIP integrity test passed.
- Firmware hashes: C3 `551b271f30723ebe867d6e731e7c94e47fe60791143391dcc763f10fc966d8b8`; Classic `4ef3b797745d8001fb5b5eb6f85f788fd40fd24442583531ff885c13d6f6e5ef`. Source archive hash `1d04b0c1e62c509bef9a35366d5de7c92a10dfd046488515d7a61b48b7316e98`.
- This supersedes earlier notes that final tests/integration were pending. Physical verification of exact localized build remains outstanding.


## UI correction acceptance — 2026-12-24

- User confirmed the pending UI corrections are implemented and supplied a live screenshot of `/products` with Russian selected.
- Visually accepted in the screenshot: centered catalog layout, upload panel, record count, bounded product cards and selected-card highlight. Catalog reports 10 records.
- This closes the reported UI correction task. Scope of direct screenshot evidence is the Russian products page; do not describe it as a full en/uk/ru × both-board validation matrix.
- Native and integration validation on source SHA `936fdc907fd287c41677f92969a54b33844ec330`: native PASS; ESP32-C3 PASS; Classic ESP32 PASS; package PASS. Run #239: https://github.com/igor365days/ScalePrinter/actions/runs/51576223976


## Final physical verification — all locales and boards (user-confirmed, 2026-12-24)

- User confirms physical verification complete for all supported locales: `en`, `uk`, `ru`, on both Classic ESP32 and ESP32-C3 (six locale/board combinations).
- UI localization and reported layout/file-picker/language-switching corrections are accepted. No remaining physical localization checks are pending.
- Latest documentation branch HEAD `f224a9d76efdefd0cdf2d00832f902f4c73573e5`: Native PASS #51577769204; integration PASS #51577769265, both targets and package validation.
- Historical note, superseded: PR #16 was subsequently merged. Localization is integrated and physically verified on both boards. Stable v0.1.0 firmware was later built and physically accepted. See `docs/STATUS.md` for accepted firmware SHA, CI evidence and current publication bookkeeping.
