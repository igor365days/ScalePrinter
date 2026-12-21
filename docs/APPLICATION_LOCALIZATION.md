# ScalePrinter — APPLICATION localization implementation guide

Status: implementation instructions. This document adopts the CT-wide standard; it does not itself migrate application code or change the pinned CT dependency.

Normative contract: [CT APPLICATION localization standard](https://github.com/igor365days/CT/blob/docs/application-localization-standard/docs/APPLICATION_LOCALIZATION.md). Read it before implementation. CT owns the active locale and runtime; ScalePrinter owns only its catalog and application UI messages.

## 1. Current project-specific facts

- Repository: igor365days/ScalePrinter.
- Application namespace: **scaleprinter**.
- Catalog path to create: **localization/scaleprinter.json**.
- Required language set for the normal firmware profile: **en, uk, ru**. English is mandatory, default and fallback.
- CT owns language selection, locale persistence and the localization runtime. Do not add a ScalePrinter language selector, locale NVS key, translation dictionary, or independent fallback logic.
- ScalePrinter remains the owner of scale profiles/protocol behavior, product catalog/import, templates, printing and its own UI. Localization must not change those behaviors.
- Existing integration workflow: **.github/workflows/application-integration.yml**. It currently stages CT and ScalePrinter headers and build metadata, but does not yet invoke the localization catalog generator.
- Current integration CT pin is **d761928fcf34a5f73fd15de9539a8760915d07f1**. Keep it unchanged until an approved CT revision containing the localization API and generator is selected and the updated combined build passes.
- CT localization code candidate: **ef6a211db682dfa9d0b61961cea861279f370471**, represented by [CT PR #43](https://github.com/igor365days/CT/pull/43). Exact-candidate CI evidence is in validation-only [CT PR #44](https://github.com/igor365days/CT/pull/44). These PRs are not merged. Recheck their live status and the exact candidate before selecting a dependency. Do not use the later session-timeout candidate as a reason to pull unrelated behavior into ScalePrinter.

## 2. Scope and exclusions

The localization task covers every human-facing ScalePrinter message:

- HTML page titles, section headings, labels, buttons, links, hints and empty states;
- form validation and save outcomes;
- profile create/edit/delete/select messages;
- scale connection/read status and user-facing errors;
- product catalog and import feedback;
- template selection/editing feedback;
- print progress, success and failure messages;
- browser prompts, confirmations, dynamic status and asynchronous feedback;
- server-rendered error/result pages and plain-text responses intended for users.

Do not translate or change:

- protocol bytes, scale model identifiers, enum values or parser tokens;
- JSON property names and machine-readable response values;
- URLs, route paths, form field names, storage keys or persisted values;
- diagnostic log tokens intended for engineering diagnostics;
- user-provided product names, labels, SSIDs or other data.

Preserve all routes, HTTP status codes, JSON contracts, storage formats, scale protocol behavior, UART ownership and HPRT printing behavior. Localization is a presentation-only migration.

## 3. Catalog creation

Create **localization/scaleprinter.json** using schema version 1 and namespace scaleprinter.

Start with:

~~~json
{
  "schema_version": 1,
  "namespace": "scaleprinter",
  "locales": ["en", "uk", "ru"],
  "messages": {}
}
~~~

Every added key must start with **scaleprinter.** and describe meaning, not current wording. Suggested domains:

- scaleprinter.page.*
- scaleprinter.navigation.*
- scaleprinter.profile.*
- scaleprinter.weight.*
- scaleprinter.product.*
- scaleprinter.template.*
- scaleprinter.print.*
- scaleprinter.error.*

Add English, Ukrainian and Russian values for every message. English must never be missing. Do not add source aliases to the APPLICATION catalog. Do not reuse CT keys for application-owned messages.

For dynamic text use named placeholders, for example **{count}** or **{name}**. Every locale must preserve the exact placeholder set. The CT generator validates placeholder parity but the current lookup API does not perform substitution; see the CT standard for bounded formatting and safe output rules.

## 4. Required implementation sequence

### Phase A — inventory and catalog

1. Verify live CT and ScalePrinter main heads, open PRs, CI and the selected CT localization candidate.
2. Create a dedicated feature branch from current ScalePrinter main.
3. Inventory user-visible strings across the complete application source: C++, server HTML, browser JavaScript, validation, API feedback and dynamic outcomes.
4. Group messages by semantic UI area and create stable keys.
5. Add the full catalog with en/uk/ru values before migrating call sites.
6. Record coverage by file/page/handler so no route or asynchronous result path is missed.

Do not perform a blind global string replacement. Inspect the meaning and output context of each string.

### Phase B — migrate application C++

Include **ct_localization.h** from the selected CT revision and replace application-owned hardcoded UI text with calls such as:

~~~cpp
commonLocalizationTranslate("scaleprinter.page.title");
~~~

Use the one-argument API so the current CT locale is used. Do not create a second application locale state.

For HTML output, escape translated text and dynamic values for the correct output context. The CT lookup function does not escape HTML and does not substitute placeholders. Do not use an unbounded String-building pattern or add allocations without justification.

### Phase C — migrate browser JavaScript

Ensure the CT-generated **/common-localization.js** resource executes before ScalePrinter browser scripts. Use:

~~~javascript
commonTranslateKey("scaleprinter.action.save")
~~~

Use **textContent**, form values, or DOM text nodes. Avoid innerHTML for translated strings and interpolated data. For structured markup, create fixed DOM elements separately and set their text safely.

The locale is already selected by CT. Do not overwrite **window.CT_UI_LANGUAGE**, introduce a local selector, or persist a language preference in ScalePrinter.

### Phase D — migrate server feedback

Migrate all user-visible server-rendered messages and plain-text responses, including errors and successful outcomes. Preserve response status, content type, route, redirect, authentication and machine-readable values.

For HTML responses, escape translated text and dynamic values. A translation lookup is not an HTML-sanitization function. Keep machine-readable JSON codes stable; only localize text that is actually presented to a person.

### Phase E — build integration

Update **.github/workflows/application-integration.yml** only after confirming the chosen CT ref contains:

- **ct_localization.h** and the matching linked runtime implementation;
- **tools/localization/build_catalogs.py**;
- the generated browser API and CT route serving **/common-localization.js**;
- the combined CT + APPLICATION staging contract.

The workflow must run the generator into **build-src/** after checking out both repositories and before compilation. It must pass exactly the CT catalog and ScalePrinter catalog, for example:

~~~bash
python3 external/CT/tools/localization/build_catalogs.py \
  --catalog external/CT/localization/ct.json \
  --catalog external/ScalePrinter/localization/scaleprinter.json \
  --locales en,uk,ru \
  --output-cpp build-src/ct_transition_v0_1/ct_localization_generated.h \
  --output-js build-src/ct_transition_v0_1/ct_localization_generated.js
~~~

Generated resources belong only in the temporary staged sketch. Do not commit generated combined headers or JS to either source repository.

Record the exact CT SHA, ScalePrinter SHA, selected locale set, board/toolchain/partition, build result and artifact checksums in the existing manifest. Continue building ESP32-C3 and Classic ESP32. Do not change the default CT pin until the exact candidate succeeds on both targets and its artifacts/manifests are inspected.

Standalone CT remains a separate product and must never include ScalePrinter's catalog.

## 5. Automated regression coverage

Add native tests and source-level checks for:

- catalog schema, namespace, stable key syntax and unique keys;
- English completeness and en/uk/ru declarations;
- placeholder parity and bounded formatting behavior;
- missing/unknown keys and locale fallback;
- representative C++ call sites and browser key lookups;
- coverage of every application page, server result and browser feedback path;
- no new hardcoded human-facing strings in migrated areas;
- generated browser resource loaded before application JavaScript;
- deterministic generator output and exact staged catalog composition.

Run the full native test suite and the combined CT + ScalePrinter integration build for both targets on the exact same candidate. Inspect the manifest and independently verify artifact checksums.

Measure Flash and Static RAM against a matching baseline if the change is material. Do not report compile-time figures as runtime heap, stack or CPU measurements.

## 6. Acceptance and physical checks

The migration is complete only when:

- all user-visible ScalePrinter strings are represented by stable application-owned keys;
- English, Ukrainian and Russian are complete or explicitly use the documented English fallback;
- no application-owned language selector or locale persistence exists;
- dynamic placeholders are consistent and safely rendered;
- server and browser paths use the same selected CT locale;
- native validation and both target integration builds pass on the exact candidate;
- generated resources and build provenance are verified;
- STATUS and DEVELOPMENT_HANDOFF record exact revisions and evidence.

When the localization-enabled CT/Application candidate is first introduced, perform a focused physical check on both ESP32-C3 and Classic ESP32:

1. Open the ScalePrinter interface in English, Ukrainian and Russian using the CT language selector.
2. Confirm all application pages, forms, prompts, success/error results and dynamic messages change language.
3. Change the locale, reload/reopen pages and verify CT's persisted selection is reflected in ScalePrinter.
4. Verify no untranslated keys, raw placeholders, malformed HTML or layout-breaking strings appear.
5. Confirm the normal ScalePrinter operations remain unchanged.

The user's existing functional hardware acceptance remains closed. Do not repeat scale protocol, UART or printer acceptance tests unless localization changes affect those paths or a reproducible regression is found. CI compilation alone is not physical validation.

## 7. Instructions for the ScalePrinter development chat

The next development chat must:

1. Read this file and the CT APPLICATION localization standard before changing code.
2. Recheck current GitHub main heads, PR #43/#44, exact CT candidate and CI; do not rely on the recorded SHA if the PR has moved.
3. First perform a complete read-only string inventory and propose a migration map. Do not change firmware behavior during the inventory.
4. Add the catalog and migrate the application in coherent UI groups with tests.
5. Keep the production CT pin unchanged until the approved localization-enabled CT dependency is selected. Use an explicit immutable CT SHA for candidate integration tests.
6. Implement catalog generation in the existing integration staging workflow, not as a runtime download or a separate application localization engine.
7. Run native tests and both target integration builds; update STATUS and DEVELOPMENT_HANDOFF.
8. Keep changes in a feature branch and PR. Do not merge or publish a stable release without explicit user approval.

Do not ask the user to repeat already accepted ScalePrinter functional/hardware tests. Ask only if a genuinely unresolved product-language or translation decision cannot be resolved from the current UI and catalog context.
