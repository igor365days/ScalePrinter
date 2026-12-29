# ScalePrinter template package contract — TAR V1

Status: agreed cross-repository contract. Implementation is tracked separately and is not implied by this document.
Canonical contract identifier: `label-template-tar`, version `1`.
Editor: `igor365days/LabelEditor`. Consumer: `igor365days/ScalePrinter`.

## Package

One TAR archive installs one template and contains exactly three root-level regular files in this order:

- `<name>.zpl`
- `<name>.png`
- `<name>.json`

No directories, nested paths, extra entries, duplicate entries, links, PAX/GNU extensions or path traversal are allowed. The three basenames and archive basename must match `metadata.name`. The archive is POSIX ustar with valid checksums, octal sizes, 512-byte data padding and two zero end blocks.

`templates.json` is not included. The existing catalog path `/templates.json` remains unchanged and is owned by ScalePrinter.

## JSON V1

UTF-8 JSON with this structure:

- `format: "label-template"`
- `version: 1`
- `metadata.name`, `metadata.display_name`, `metadata.description`
- `size.width_mm`, `size.height_mm`, `size.dpi`, `size.width_dots`, `size.height_dots`
- `fields`: the FN1–FN6 field definitions
- `editor.version`, `editor.encoding`, `editor.objects`: complete editable object model

The full schema, field semantics, object requirements, examples, validation rules and TAR layout are normative in the matching LabelEditor contract document. Keep the two documents synchronized in the same logical change.

`metadata.name` is the immutable technical ID and must match the TAR basename and all three member basenames. V1 character set: 1–47 ASCII characters matching `[A-Za-z0-9_-]{1,47}`. A repeated ID is a controlled replacement.

ScalePrinter parses only the fields needed for validation/catalog display and preserves the original JSON bytes unchanged. It must not reinterpret, discard, reorder or rewrite editor-owned properties. PNG is catalogue preview only; never use it for printing or layout recovery. ZPL is the print source.

## ZPL and print invariants

One ZPL file contains two form definitions:
- `PRODUCT_NAME.ZPL`: FN1.
- `WORKING.ZPL`: FN2–FN6 and graphics.

Preserve HPRT HD600, TCP 9100, the existing three TCP sessions, the existing form-transfer order (PRODUCT_NAME, WORKING, print command), and FN1–FN6 meanings. Do not modify the established print mechanism as part of TAR support.

## Installation and legacy compatibility

- New complete templates are installed through TAR only.
- Keep existing installed legacy ZPL templates operational. Do not migrate, rewrite or delete them.
- Keep the existing `/templates.json` path and catalog model; extend its existing record only when needed. Do not introduce a second competing template model.
- Store the three assets under the existing `/templates/` storage area, retaining the original JSON passport.
- Reinstalling the same `metadata.name` replaces the existing template through a staged, validated, recoverable transaction. Do not overwrite active files before all package validation and staging succeeds.
- Recovery after worker restart/reboot must either finish/restore a coherent old state or leave a coherent committed new state; never expose a mixed ZPL/PNG/JSON set.
- Provide export of an installed template as the original three-file TAR, so it can be opened and edited again in LabelEditor.

## Resource and parser constraints

Import and export must be bounded-memory. Do not load the full TAR or PNG into heap. Parse ustar headers sequentially, enforce explicit archive/member size limits, validate every declared byte and padding block, and stream assets to staged files using existing CT file APIs. Use the actual CT file API contracts; do not add a storage implementation or dependency in ScalePrinter. Keep temporary paths fixed and APPLICATION-owned, and extend the existing interrupted-upload recovery transaction rather than introducing parallel recovery logic.

## Validation requirements

Tests must cover valid LabelEditor-produced TAR, wrong/missing/duplicate/extra/nested entries, invalid checksums/sizes/terminators, truncated data/padding, unsafe/mismatched names, invalid JSON/format/version/fields/dimensions, invalid PNG signature/dimensions, missing or malformed ZPL forms/FN assignment, replacement rollback, interrupted installation recovery, and export/import round-trip. Existing legacy-template selection and print-command tests must continue to pass.

Documentation does not constitute implementation. TAR V1 is complete only when LabelEditor generation/opening, ScalePrinter streaming import/install/export, native tests, both target integration builds, and (where applicable) physical printer verification are complete.


## Bounded V1 limits

- Complete archive: at most 262,144 bytes.
- ZPL member: at most 4,096 bytes.
- PNG member: at most 196,608 bytes.
- JSON passport: at most 4,096 bytes.

These are implementation/resource limits, not restrictions on the JSON geometry model. The importer streams TAR and assets; only the bounded JSON/ZPL validation window is buffered.

## Bounded V1 field constraints

- `metadata.name` is 1–47 ASCII characters from `A-Z a-z 0-9 _ -`.
- `display_name` and `description` are UTF-8 strings up to 255 bytes each.
- `width_mm`, `height_mm` and `dpi` are positive integers up to 999; dot dimensions are positive integers up to 9,999.
- `editor.objects` contains 6–16 objects. Each object has a unique ID and lies within the declared dot dimensions.
- Dot dimensions must agree with the physical size and DPI after rounding (tolerance: ±1 dot).
- Exactly one object is assigned to each FN1–FN6. FN1 belongs to `PRODUCT_NAME`; FN2–FN6 belong to `WORKING`.
- V1 uses `^CI33`. Text objects include font size and multiline mode; barcode objects include module width; line objects include thickness.

## Implementation status

The shared contract is normative. ScalePrinter implementation is under PR #28. Native tests pass on implementation SHA 21e296e6b4ee427d814ed4fa2822f31d32fc7c9a; CT integration builds pass for Classic ESP32 and ESP32-C3 on implementation SHA 21e296e6b4ee427d814ed4fa2822f31d32fc7c9a (run #52463250058); physical HPRT HD600 validation remains pending. Do not infer firmware behavior solely from this document.

## Firmware PNG validation boundary

The ScalePrinter importer checks PNG signature, IHDR dimensions, chunk bounds/order needed for the preview, IDAT/IEND presence, CRC for each chunk and absence of trailing bytes. It does not inflate IDAT in firmware. LabelEditor CI separately exercises the real browser canvas, validates all PNG CRCs and inflates IDAT to verify the generated image scanlines. PNG remains preview-only and is never part of the print path.


## Planned next simplification — single-format storage and cleanup (agreed plan, not yet implemented)

The intended product policy is to support **TAR V1 as the only installed template format**. The current branch still contains legacy standalone-ZPL compatibility; that code is not yet removed. A follow-up implementation must:

- Remove legacy standalone-ZPL import, storage, selection and print compatibility. Do not silently migrate legacy records. Existing legacy templates will cease to be supported after this transition; any required templates must be recreated/exported as TAR V1 from LabelEditor.
- Keep /templates.json as the single ScalePrinter-owned installed-template registry. It is updated automatically on successful install, replacement and removal; users never maintain it manually.
- At controller startup (power-on or any ESP32 restart), perform one bounded consistency check for each registered TAR V1 template: verify that its .zpl, .png and .json files all exist, are readable, have matching technical names/identity, and pass the applicable integrity checks. A missing or damaged member makes that template incomplete; it must not be offered as a working template. Other complete templates remain available. Do not fabricate or rewrite missing assets.
- Provide an explicit user-invoked full storage cleanup. It compares /templates/ with /templates.json, retains only complete, valid, registered TAR V1 sets, and removes orphaned, obsolete and temporary files. Startup checking is not a destructive full cleanup. If the registry cannot be read or safely updated, cleanup must stop without deleting template files.
- Keep interrupted add/replace/remove handling deliberately small: stage new files, verify them, switch the registry safely, then remove obsolete files. Deletion updates the registry before deleting assets. Use the existing recovery mechanism and CT storage APIs; avoid a large operation-state protocol. After power loss/restart, the old or new complete template set must remain usable; mixed sets must never be exposed.
- Protect /templates.json itself against interrupted writes using a supported safe-write/backup mechanism. Recovery must be idempotent and bounded-memory.
- Keep the original three asset byte streams unchanged. ScalePrinter may validate but must not repair or regenerate ZPL, PNG or JSON.
- In the JSON passport, introduce independent package-format and project-schema version identifiers in the agreed next schema revision. Reject unsupported package versions; handle unknown editor-owned JSON properties by preserving the original JSON bytes unchanged.
- Define validation outcomes as fatal installation errors versus non-fatal compatibility warnings. Warnings never authorize modification of source files.
- Add SHA-256 integrity values for the three members in the next contract revision (or a clearly defined package integrity manifest location) and verify them on import/export where the format contract makes them available.

This section records agreed direction only. It does not claim that legacy removal, full cleanup, startup completeness checking, SHA-256 member integrity or the revised version fields are implemented. Before coding, reconcile this plan with the current parser, catalog model, storage transaction and CT file APIs; update both repository contracts together and add power-cut/restart tests for add, replace, remove, registry-write failure and cleanup failure.
