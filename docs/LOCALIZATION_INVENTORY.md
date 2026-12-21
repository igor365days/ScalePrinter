# ScalePrinter localization inventory

Status: read-only source inventory; no application behavior changed.

Inventory basis:
- ScalePrinter `main` at `da5bb5d2966cf7fe8513b4cfe8d916f20f46b6ff`.
- CT localization standard now on CT `main`; implementation candidate remains CT `ef6a211db682dfa9d0b61961cea861279f370471` (PR #43), validated by PR #44 but not merged.
- Application sources inspected: all files under `applications/scaleprinter/`, with detailed user-facing string review in `ct_application_binding.h`, `scaleprinter_application.h`, and `scaleprinter_printer_transport.h`.

## User-facing migration groups

| Group | Primary source | Coverage |
|---|---|---|
| Main page | `ct_application_binding.h` | Selected scale/profile and mode, template/product selection, live weight, manual weight, scale read, print action and results |
| Settings navigation | `ct_application_binding.h` | Settings page, product/template/profile sections and navigation |
| Scale profiles | `ct_application_binding.h` | Selected profile, manufacturer/model labels, operating mode, save, select/delete/add actions, empty/error states and asynchronous operation feedback |
| Product catalog | `ct_application_binding.h` | Page headings, upload instructions, file validation, upload progress/results, product details, selected marker, empty/error states |
| Template catalog | `ct_application_binding.h` | Page headings, upload instructions, template clearing confirmation/results, preview status, empty/error states |
| Template builder | `ct_application_binding.h` | File selection, table headings, validation, preview generation, JSON generation, upload progress/results |
| Print diagnostics | `scaleprinter_printer_transport.h` | User-readable print diagnostic messages, including file, ZPL, TCP and command failures |
| Dynamic browser feedback | `ct_application_binding.h` | Weight polling, request timeout/ACK/frame errors, session/network/HTTP errors, asynchronous print and catalog outcomes |

## Non-localized content — preserve

- Protocol and machine values: action names, route paths, query names, JSON property names, enum values, upload stages, diagnostic codes, HTTP status values and content types.
- Engineering diagnostics: Serial log prefixes/tokens, request-state names, UART/TCP diagnostic tokens and internal save-stage identifiers.
- User data: product names/codes/prices, template names/IDs, manufacturer/model values, file names and preview names.
- Technical identifiers and units remain data; localize only surrounding human-readable labels and messages.

## Implementation constraints

- All current user-facing strings are concentrated in the application binding's server-rendered HTML and embedded browser JavaScript, plus the print diagnostic mapping.
- Browser feedback currently assigns text with `textContent`; preserve that safe DOM behavior when replacing literals with `commonTranslateKey()`.
- Server-rendered HTML must escape translated strings and dynamic values. The CT lookup API does not perform HTML escaping or placeholder substitution.
- The browser script currently contains many dynamic messages and error branches. Migrate these as part of their owning page group; do not translate machine-readable response contracts.
- Product/template metadata fields are not automatically UI labels. Preserve user-provided catalog content and localize only fixed labels such as ID, composition, dimensions and preview status.
- No catalog, source migration, CT pin change, or integration workflow change has been made in this inventory checkpoint.

## Next implementation steps

1. Add `localization/scaleprinter.json` with namespace `scaleprinter`, locales `en,uk,ru`, and stable keys for the groups above.
2. Add catalog schema/placeholder tests and a source-coverage check.
3. Migrate one UI group at a time, starting with settings/profile UI, then main weight/print UI, then catalogs and template builder.
4. Add the CT generator to the existing temporary staging workflow, using the immutable CT candidate SHA. Keep the production default CT pin unchanged until candidate validation and approval.
5. Run native tests and two-board integration builds; inspect generated resources and delivery manifest.
