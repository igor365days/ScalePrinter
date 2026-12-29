# ScalePrinter template package contract — TAR V1

Status: normative shared contract for LabelEditor and ScalePrinter.
Contract identifier: `label-template-tar`.
Package format version: `1`.
Editor: `igor365days/LabelEditor`. Consumer: `igor365days/ScalePrinter`.

This document defines the only supported installed template format. Both repositories must change this contract in the same logical change. Implementation status is recorded separately and must not be inferred from this specification.

## 1. Responsibilities

- LabelEditor is the sole author of the template project, layout, object properties, data-field bindings, ZPL, PNG preview and TAR package.
- ScalePrinter accepts, validates, installs, stores, catalogs, selects, prints and exports the finished package.
- ScalePrinter must not design layouts, regenerate or repair ZPL, recreate PNG, or parse-and-reserialize the project JSON.
- ScalePrinter preserves the exact original bytes of all three members. Unknown JSON properties are retained without interpretation.
- PNG is catalogue preview only. ZPL is the only print source. JSON is the complete editable project passport used by LabelEditor to restore the project.

## 2. TAR package

One TAR archive represents exactly one template and contains exactly three root-level regular files in this order:

```text
<name>.tar
├── <name>.zpl
├── <name>.png
└── <name>.json
```

Rules:
- Archive basename and all three member basenames MUST equal JSON `metadata.name`.
- No directory entries, nested paths, extra/duplicate entries, links, PAX/GNU extensions or path traversal.
- Encoding is POSIX ustar. Validate header checksums, regular-file type, octal sizes, 512-byte data padding and two zero end blocks.
- The archive contains no catalog. `/templates.json` remains a separate ScalePrinter-owned registry and is never included in TAR.
- Repeated `metadata.name` means controlled replacement of the complete installed set, never a second catalog entry.

V1 resource limits:
- Complete archive: 262,144 bytes maximum.
- ZPL: 4,096 bytes maximum.
- PNG: 196,608 bytes maximum.
- JSON: 4,096 bytes maximum.

## 3. JSON passport and versioning

The JSON is UTF-8 and contains these required top-level properties:

- `format`: exact string `label-template`.
- `package_format_version`: integer `1`. This versions the TAR/package contract.
- `project_schema_version`: positive integer. This independently versions the editable LabelEditor project model.
- `metadata`: `name`, `display_name`, `description`.
- `size`: `width_mm`, `height_mm`, `dpi`, `width_dots`, `height_dots`.
- `fields`: definitions for FN1–FN6.
- `editor`: editor version/encoding and the complete ordered `objects` array.
- Optional `editor.sample_data` and `editor.selected_object_id` preserve sample preview values and current selection; ScalePrinter preserves them without interpretation.
- `integrity`: SHA-256 values for the three exact member byte streams.

Example shape (illustrative; real `editor.objects` contains the complete project):

```json
{
  "format": "label-template",
  "package_format_version": 1,
  "project_schema_version": 1,
  "metadata": {
    "name": "58x60_standard",
    "display_name": "58×60 Standard",
    "description": "Template description"
  },
  "size": {
    "width_mm": 58,
    "height_mm": 60,
    "dpi": 203,
    "width_dots": 464,
    "height_dots": 480
  },
  "fields": [],
  "editor": {
    "version": 1,
    "encoding": "^CI33",
    "objects": [],
    "sample_data": {},
    "selected_object_id": "fn3"
  },
  "integrity": {
    "algorithm": "sha256",
    "zpl": "<64 lowercase hex characters>",
    "png": "<64 lowercase hex characters>",
    "json": "<64 lowercase hex characters>"
  }
}
```

Version rules:
- Unsupported `package_format_version` is a fatal incompatibility; ScalePrinter must reject installation.
- `project_schema_version` is independent. ScalePrinter does not need to understand editor object schema to print the supplied ZPL. A newer project schema is therefore a warning for controller-side editing/round-trip compatibility, not by itself a reason to reject an otherwise valid package.
- LabelEditor must reject project schemas it cannot safely restore/edit; it must never silently discard unknown project data.
- The editor owns the project schema. ScalePrinter reads only the metadata, geometry and field information required for validation/catalog display and preserves the original JSON bytes unchanged.
- `metadata.name` is the immutable technical ID, 1–47 ASCII characters matching `[A-Za-z0-9_-]{1,47}`. It must match archive and member basenames.
- `display_name` and `description` are presentation metadata and may change without changing the technical ID.
- Geometry values are positive integers. Dot dimensions are authoritative for printer geometry; physical dimensions and DPI describe the physical size. Dot dimensions must agree with physical size/DPI after rounding within ±1 dot.
- The complete editor object model must retain stable IDs, object types, coordinates, dimensions, type-specific font/barcode/line properties, data bindings and owning ZPL form. PNG is never used to reconstruct this model.

## 4. SHA-256 member integrity

`integrity.algorithm` MUST equal `sha256`. The three digest fields are lowercase 64-character hexadecimal SHA-256 values.

- `zpl`: SHA-256 of the exact raw `.zpl` member bytes.
- `png`: SHA-256 of the exact raw `.png` member bytes.
- `json`: SHA-256 of the exact raw `.json` member bytes, with only the 64 characters of `integrity.json` replaced by 64 ASCII zero characters for the digest calculation. The stored JSON digest is then written into that placeholder. Verification repeats the same masking operation over the original bytes; no JSON reserialization or normalization is permitted.

This self-digest rule allows all three members to have SHA-256 values while keeping the archive at exactly three files and preserving the JSON byte stream. TAR header checksums remain independently mandatory.

ScalePrinter verifies all three digests during import and when validating stored assets for export/startup. A mismatch is fatal for that template. The controller must not repair or rewrite a member.

## 5. ZPL, fields and printer invariants

One ZPL member contains exactly the two form definitions:
- `PRODUCT_NAME.ZPL`: FN1.
- `WORKING.ZPL`: FN2–FN6 and working-form graphics.

FN1–FN6 meanings and form ownership are defined by the shared field contract. Validate the required forms, dimensions and field ownership without rewriting the ZPL.

Preserve the established HPRT HD600 behavior:
- Ethernet TCP port 9100.
- Existing three-session exchange.
- Existing transfer order: PRODUCT_NAME form, WORKING form, then print command.
- Existing FN1–FN6 meanings and print command.

No TAR work may change the known-good print transport or protocol.

## 6. PNG

PNG is a catalogue preview only and must have dimensions equal to `size.width_dots` × `size.height_dots`. Validate signature, IHDR, chunk boundaries/order, CRCs, IDAT/IEND presence and absence of trailing data. Firmware may omit IDAT decompression if resource limits justify it; this limitation must be explicit. LabelEditor generation tests must validate the actual canvas output and decompress IDAT.

## 7. Validation: fatal errors and warnings

Fatal errors reject installation and leave the currently installed template untouched. They include:
- malformed TAR structure, wrong entry count/order/type, unsafe paths, duplicate/extra/missing members, invalid header checksum, size, padding or terminators;
- archive/member/JSON names not matching `metadata.name`;
- invalid UTF-8/JSON, missing required passport fields, invalid package version or invalid required geometry/field definitions;
- SHA-256 mismatch;
- invalid PNG structure, dimensions or chunk CRC;
- missing/malformed required ZPL forms, invalid dimensions or FN ownership;
- storage, staging, verification or safe registry-commit failure.

Warnings do not reject an otherwise installable package and never authorize source-file modification. Examples:
- `project_schema_version` is newer than the controller's known project-schema level, while package version and print-critical data remain valid;
- unknown editor-owned JSON properties or object types that ScalePrinter does not need to interpret;
- firmware does not inflate PNG IDAT, although the remaining PNG checks pass.

A warning must be available to diagnostics/UI where practical. It must not be represented as successful full validation when a check was not performed.

## 8. ScalePrinter catalog and storage

- `/templates.json` is the sole ScalePrinter-owned installed-template registry. It is not part of TAR and is maintained automatically; users never edit it.
- Each registry entry identifies one template by stable `metadata.name` and references its three stored assets plus catalog metadata needed by the UI.
- The three stored member byte streams remain exactly as imported. Internal storage paths may be implementation-specific, provided the registry always resolves one coherent three-file set and TAR export restores the canonical member names.
- Install, same-ID replacement and deletion update the registry automatically.
- Only TAR V1 is supported as an installed format. No standalone-ZPL compatibility path, automatic migration or second template model is permitted after this contract is implemented.

## 9. Install, replace, delete and power-loss safety

The guarantee is more important than a particular internal journal design: after power loss, reset, watchdog restart or software reboot, ScalePrinter must expose either the previous complete committed template or the new complete committed template, never a mixed set.

Use the smallest reliable sequence supported by CT storage APIs:
- Add/replace: stage all three new members separately; verify complete bytes and digests; safely commit the registry to the new complete set; only then remove superseded assets.
- Delete: safely commit removal from the registry first; delete the now-unreferenced assets afterward.
- Protect `/templates.json` against interrupted writes using a supported safe-write/backup mechanism.
- Recovery must be idempotent, bounded-memory and reuse the existing recovery implementation where possible. Do not add an elaborate state machine or persistent event history.
- A failed write, verification or registry commit must not destroy the last committed complete template.
- A power cut after registry removal but before file deletion may leave orphaned files; this is safe and is handled by explicit cleanup.

## 10. Startup check and explicit cleanup

At every ESP32 power-on or restart, perform one bounded, non-destructive consistency check:
- Read the registry safely.
- For every registered template, verify the existence/readability of its three assets, identity/name agreement and applicable integrity/compatibility checks.
- A missing or damaged member makes only that template unavailable for normal selection/printing/export. Other complete templates remain usable.
- Do not synthesize, repair, rewrite or automatically delete missing/damaged assets.
- If the registry itself cannot be read or validated, do not overwrite it or delete assets; enter a safe diagnostic state for template management.

Provide a separate explicit user-invoked full storage cleanup:
- Retain only complete, valid TAR V1 template sets referenced by the valid registry.
- Remove incomplete/invalid registered sets, unreferenced/orphaned files, obsolete legacy files and abandoned temporary files.
- First determine the retained set and safely commit the corrected registry. Delete files only after successful registry commit.
- If the registry cannot be read or safely committed, abort cleanup without deleting template assets.
- Cleanup is not run destructively on every startup.

## 11. Export and round-trip

ScalePrinter export reads the three stored original byte streams, verifies their integrity, and emits one canonical three-member ustar archive. It does not regenerate ZPL, PNG or JSON. TAR headers may differ from the imported archive; the three member contents must remain byte-for-byte identical.

LabelEditor opens a supported package, validates it, restores the complete project from JSON, and permits editing/re-export. If it cannot safely interpret `project_schema_version`, it must not silently downgrade or discard project properties.

## 12. Required tests and acceptance

LabelEditor:
- deterministic package generation, three exact root members, names and ustar checksums;
- independent package/project versions;
- all three SHA-256 values including JSON self-digest masking;
- full project restore and unknown-property preservation;
- rejection of unsupported package/project schemas as specified;
- generated PNG canvas path, CRC and IDAT validation.

ScalePrinter:
- valid package and malformed archive/member cases;
- version, JSON, geometry, PNG, ZPL and SHA-256 validation;
- unknown JSON properties preserved byte-for-byte;
- automatic registry add/replace/delete;
- interrupted add, replace, delete and registry write at each commit boundary;
- startup completeness check and per-template isolation;
- cleanup retaining only complete registered sets, aborting safely on unreadable/failed registry;
- import/export member-byte round-trip;
- bounded memory and no changes to established printer transport.

Both targets must pass CT integration builds: Classic ESP32 and ESP32-C3. Physical HPRT HD600 print acceptance remains separate from CI/compilation.

## 13. Implementation state

This is the target contract for the coordinated implementation. Existing TAR V1 branch code predates this final contract and must be reconciled against it. Do not claim these additional requirements are implemented until code, tests and both target builds prove them.
