# ScalePrinter — APPLICATION localization

Status: IMPLEMENTED, integrated, and physically accepted. This file is the ScalePrinter-specific implementation record. The normative ecosystem contract is maintained by CT:
[CT APPLICATION localization standard](https://github.com/igor365days/CT/blob/main/docs/APPLICATION_LOCALIZATION.md).

## Ownership and architecture

- CT owns active locale selection, persistence, localization runtime/API, browser resource, catalog generator, and generated-resource composition.
- ScalePrinter owns only its application catalog and application-specific UI messages.
- Namespace: `scaleprinter`.
- Catalog: `localization/scaleprinter.json`.
- Supported locales: `en`, `uk`, `ru`; English is mandatory default/fallback.
- The runtime selects one APPLICATION. Localization does not introduce multi-application dispatch.
- Do not add an application locale selector, NVS locale key, translation runtime, or duplicate CT facilities.

## Integrated dependency

- CT production pin: `8d0995d7108277168d22055625404622bf6c6536` (CT v1.1.0).
- CT provides `ct_localization.h`, `commonLocalizationTranslate()`, `/common-localization.js`, `commonTranslateKey()`, and `tools/localization/build_catalogs.py`.
- The integration workflow stages the CT catalog and this application's catalog and generates resources in the temporary build tree. Generated combined resources are not committed.
- Standalone CT remains APPLICATION-independent and includes only the CT catalog.

## Application implementation

- The catalog contains 230 application messages with `en`, `uk`, and `ru` translations.
- Application C++ and browser UI use CT's active locale and public localization APIs.
- Dynamic values remain application data and are formatted with bounded call-site logic; translated HTML and dynamic values are escaped for their output context.
- Product names, template names, profile/model identifiers, protocol values, API fields, stored values, diagnostic tokens, and user-provided content are not translated.
- Source/catalog coverage checks and catalog validation are part of native tests.
- See `docs/LOCALIZATION_INVENTORY.md` for the completed coverage inventory and explicitly historical migration checkpoints.

## Acceptance

- Native catalog/source-coverage tests passed in the accepted application validation.
- CT + ScalePrinter integration builds passed for Classic ESP32 and ESP32-C3 against the pinned CT SHA.
- The user physically verified all three locales on both boards. The six locale/board combinations are accepted.
- Localization UI corrections (product-list width, file picker, and locale switching) are included and accepted.
- No localization migration or physical acceptance work remains open.

## Rules for future changes

1. Read the current CT localization standard before changing localization interfaces or generator usage.
2. Preserve CT ownership of locale state and generated resources.
3. Add new UI messages only to `localization/scaleprinter.json` with stable `scaleprinter.*` keys and required locale values.
4. Do not translate machine-readable values or user data.
5. Add/update catalog and source-coverage tests; run native tests and both target integration builds on the exact candidate.
6. Repeat physical checks only when a change affects localization behavior or a reproducible regression is found.
7. Update `docs/STATUS.md` and `docs/DEVELOPMENT_HANDOFF.md` with material changes; do not turn historical migration checkpoints into active backlog.
