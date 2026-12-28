# ScalePrinter development log — HISTORICAL ARCHIVE

> This file records the original ScalePrinter work in the legacy CT-Modular repository. It is historical provenance only, not the current repository, branch, firmware version, or open-issue tracker. Its old pending items and environment details must not be interpreted as current ScalePrinter status. For current state use `docs/STATUS.md` and `docs/DEVELOPMENT_HANDOFF.md`.


This file is the durable engineering record for the ScalePrinter work in CT-Modular.
Update it in the same change as every material implementation, diagnosis, test,
firmware release, or change of project decision. Keep verified facts separate from
hypotheses and pending physical tests.

## Project coordinates

- Repository: `igor365days/CT-Modular`
- Active development branch: `feature/classic-esp32-scaleprinter`
- Application: ScalePrinter
- Firmware composition: COMMON v0.42 CT transition + ScalePrinter v0.1.0-dev
- Build targets: ESP32 Classic and ESP32-C3
- ESP32 Arduino core: 3.3.12
- Current worktree revision at this entry: `f3bf0c468b30447b0e988fb4dde8b5928e26bf36`

## Current status — 2026-12-04

### Template catalog builder

Implemented and committed:
- Main ScalePrinter page has a separate Settings entry.
- Settings page links to product settings and template settings.
- Template settings page links to the browser-side template builder.
- Builder accepts multiple ZPL files and constructs the existing `templates.json`
  schema in the browser.
- Record fields remain compatible with `CatalogJsonReader::templates`:
  `id`, `name`, `description`, `width`, `height`, `file`, `preview`.
- Existing upload endpoint and multipart mechanism are reused.
- Existing import/catalog format was not replaced.

### Upload failure diagnosis

The user tested the builder on the physical controller at
`http://172.17.12.107:9085/templates/builder`.

Observed sequence:
1. JSON generation succeeded.
2. The ZPL asset upload progressed far enough for the next asset to be attempted.
3. Upload of `58x60_standard.png` failed with HTTP 500, upload stage 4.
4. After diagnostic propagation was corrected, the browser displayed:
   `APPLICATION: LittleFS записала меньше байтов, чем получено`.

Interpretation:
- This is a confirmed short write from `commonAppFileWrite()`; it is not merely
  a generic HTTP error.
- It does **not**, by itself, prove the exact underlying filesystem reason. Possible
  causes include insufficient free filesystem capacity or a filesystem/write error.
- The controller's partition scheme is `min_spiffs`. In ESP32 Arduino core 3.3.12,
  the standard `tools/partitions/min_spiffs.csv` defines a 128 KiB SPIFFS data
  partition (0x20000 bytes). The active firmware build uses this scheme. The actual
  free bytes on the user's controller have not yet been measured.
- Do not state that the filesystem is full until free-space data or a controlled
  write test confirms it.

Diagnostic correction:
- APPLICATION upload errors are propagated for every multipart event.
- On WRITE failure, the internal error detail is preserved across ABORT cleanup;
  earlier code lost it because ABORT reset the diagnostic value.
- Error detail 19 means the filesystem write returned fewer bytes than requested.

### Current mitigation in the builder

Commit `f3bf0c468b30447b0e988fb4dde8b5928e26bf36` changes preview handling:
- PNG/JPEG previews are decoded in the browser and converted to JPEG.
- The output image is scaled down and encoded until it is at most 32 KiB.
- The JSON preview filename is updated to the generated `.jpg` name.
- SVG is retained as SVG and limited to 32 KiB.
- ZPL and JSON schema are unchanged.
- No partition table or existing filesystem contents are reformatted or erased.

This is a mitigation, not yet a confirmed end-to-end fix. It reduces preview storage
requirements but does not guarantee that the catalog plus all ZPL/preview assets fit
in the available filesystem capacity.

## Recent commit history

| Commit | Change | Verification / status |
|---|---|---|
| `fa584be` | Add ScalePrinter settings navigation and template builder UI | Follow-up route registration exposed missing declarations; not a release baseline |
| `f7d0aec` | Register settings and template-builder routes | Initial CI failed because page functions lacked explicit declarations |
| `a1521d5` | Declare page functions before HTTP handlers | Compile and runtime workflows passed |
| `6ef90dd` | Add APPLICATION upload write error details | Followed by propagation fix |
| `9398d39` | Preserve APPLICATION error details for all multipart events | Diagnostic propagation |
| `9a143ca` | Display detailed upload errors in the browser builder | CI passed; first physical test still displayed code 0 |
| `8ac3c4a` | Preserve WRITE error detail through ABORT cleanup | CI passed; physical test then exposed short write (detail 19) |
| `f3bf0c4` | Compress browser-selected preview images to <=32 KiB JPEG | Native tests passed; firmware CI was still running when this entry was written |

Full commit SHAs and workflow URLs are available in the Git history and Actions.
The short SHAs above are identifiers, not substitutes for the Git commit objects.

## CI state for current revision

Revision: `f3bf0c468b30447b0e988fb4dde8b5928e26bf36`

- Native tests: SUCCESS in workflow run [47317746010](https://github.com/igor365days/CT-Modular/actions/runs/47317746010).
- ESP32 Classic + ESP32-C3 compile: workflow [47317746105](https://github.com/igor365days/CT-Modular/actions/runs/47317746105): SUCCESS (confirmed from GitHub Actions screenshot supplied by user).
- Both CI workflows are now SUCCESS. The firmware artifact must still be retrieved and its contents/SHA-256 checked before distribution.

Last fully verified firmware revision before the preview mitigation:
- `8ac3c4a1c915bb27cc0d3bbf0f14627e70f4a84d`
- Compile workflow [47311493106](https://github.com/igor365days/CT-Modular/actions/runs/47311493106): SUCCESS.
- Runtime/native workflow [47311493034](https://github.com/igor365days/CT-Modular/actions/runs/47311493034): SUCCESS.
- A firmware archive was generated from that workflow artifact and delivered to the user.

## Firmware artifact — preview optimization revision

- Revision: `f3bf0c468b30447b0e988fb4dde8b5928e26bf36`
- Compile workflow: [47317746105](https://github.com/igor365days/CT-Modular/actions/runs/47317746105) — SUCCESS.
- Native/runtime workflow: [47317746010](https://github.com/igor365days/CT-Modular/actions/runs/47317746010) — SUCCESS.
- GitHub artifact ID: `15832515606`, name `ct-scaleprinter-firmware`.
- Original artifact ZIP SHA-256 (matches GitHub artifact digest): `f3b569ca6d9a93b709beb8da04d9b1c7b8d9851a661befd9e206e7ef229ffe8f`.
- Retrieved and integrity-checked all 12 expected build outputs: Classic and C3 application BIN, merged 4 MB image, bootloader, partition table, ELF and MAP.
- Packaged for delivery as `ScalePrinter_firmware_f3bf0c4_2026-12-04.zip`; archive test passed and per-file SHA-256 values are included in README.
- Physical controller upload retest remains pending. CI success does not prove the preview upload issue is resolved on hardware.

## Physical verification update — 2026-12-04

User confirmed on the installed firmware revision `f3bf0c4`:
- Template catalog JSON is generated, saved and written to the controller successfully.
- Manual printing with a manually entered weight works.
- The next planned physical test is automatic weight acquisition from the connected scale and printing based on that reading.

This confirms the builder upload path and manual print path on hardware. It does not yet confirm serial scale communication, stable-weight detection, zero-weight handling, or automatic print triggering.

### Next physical test: scale-driven printing

1. Keep the current working firmware and saved catalog; do not flash the FULL_4MB image.
2. Confirm the scale is connected to the intended RS-232/TTL interface and the configured serial settings match the scale.
3. With the scale empty, observe that no label is printed at zero.
4. Place a known test load; wait for the scale's stable indication.
5. Confirm the controller receives the correct weight and prints exactly one label.
6. Remove the load and confirm the return to zero does not print another label.
7. Repeat with a second weight to check repeatability and duplicate suppression.

Record the scale model, interface wiring, serial parameters, displayed scale weight, controller-received weight, and print result when available. Do not infer a successful scale integration from the already confirmed manual-weight print.

## Product catalog UI and text preservation — 2026-12-04

User reported two defects in the product catalog page:
1. Product cards showed only the name and composition, with incomplete metadata.
2. Product name/composition appeared truncated; import must preserve source text, leaving any physical label clipping to the selected ZPL template.

Changes committed:
- `f37eb61`: ProductRecord now allocates 512-byte UTF-8 buffers each for `name` and `composition` (up to 511 bytes plus terminator). Parser uses these capacities, so it does not silently shorten either field. Values exceeding the explicit bound are rejected rather than silently truncated.
- `2a903cc`: COMMON catalog response mailbox increased from 720 to 1200 bytes to fit the expanded fixed-size ProductRecord (1152 bytes).
- `f5bb930`: Product cards now show ID, product code, price per kg (including explicit “not set” state), full name and full composition. Composition uses wrapping/preformatted layout rather than clipping.
- `928fb63`: Native parser tests added for 400-byte name and composition preservation and rejection beyond the 511-byte limit.

Product data schema currently supported by ProductRecord is:
- `id`
- `name`
- `composition`
- `pricePerKg`
- `productCode`

There is no per-product `weight` field in the current schema. Weight is a live scale reading displayed/used by the print workflow, not a stored product attribute. Do not invent a product weight or add a new JSON field until the intended source data/legacy behavior is verified.

Resource impact to verify:
- ProductRecord grows from 640 to 1152 bytes.
- Selected product storage grows by 512 bytes.
- COMMON catalog response mailbox grows by 480 bytes.
- Product parser's temporary record grows by 512 bytes on the worker stack; monitor stack margin in the build/runtime resource profile. If stack margin is inadequate, move the parser's single-record workspace into bounded static storage (the parser is already documented as non-reentrant).
- No new tasks, timers, heap allocations, or background polling added.

CI for commit `928fb6373b1045992197e66f80b7b23fee9a809f`:
- Compile workflow [47330736116](https://github.com/igor365days/CT-Modular/actions/runs/47330736116): IN PROGRESS at log update.
- Native/runtime workflow [47330736141](https://github.com/igor365days/CT-Modular/actions/runs/47330736141): IN PROGRESS at log update.

## Next required work

1. Obtain the current-revision firmware artifact and verify its contents and SHA-256 before delivery.
2. User installs the new firmware and retries the same template set.
4. Record the exact upload result, including whether the PNG is now converted to JPEG
   and whether the upload completes.
5. If short write persists, add an on-demand filesystem diagnostic (total/used/free
   bytes and file operation result) without a background task or persistent history.
6. Verify whether the existing catalog/assets occupy space before proposing any
   filesystem format. Never erase or reformat user files as a diagnostic step.
7. Only if storage capacity is confirmed insufficient, evaluate a larger partition
   layout against application size, OTA requirements, and both target boards. A
   partition change requires a documented migration/backup plan and explicit user
   awareness that existing filesystem contents may not survive repartitioning.

## Resource and reliability rules

- Keep preview processing in the browser; do not allocate large temporary image
  buffers on the ESP32.
- Keep uploads streamed through the existing bounded COMMON -> APPLICATION contract.
- Do not add polling tasks, timers, or unbounded diagnostic logs.
- Preserve existing catalog JSON compatibility and legacy template selection/printing.
- Do not claim runtime heap, free LittleFS capacity, or stack measurements unless
  actually measured on the controller.
- Record material changes and their CI/physical-test results here.


## Product catalog page failure — stack investigation — 2026-12-04

Physical test on the installed controller confirms that scale-driven printing works
and the full composition is present on the printed label. The browser product page,
however, displays `Ошибка чтения каталога: Failed to fetch`.

The page obtains each product through the binary `/application/catalog-item`
endpoint. The product parser previously instantiated a 1152-byte `ProductRecord`
on the APPLICATION worker stack for each item. The controller's live diagnostics
showed an APPLICATION stack high-water reserve of 200 words (800 bytes) before
catalog retrieval. This makes the temporary record a credible stack-exhaustion risk
when the product endpoint invokes the parser; the failure mechanism is not yet
confirmed by a physical retest.

Correction committed:
- Reuse one static `ProductRecord` workspace in BSS. This is safe under the existing
  single-worker, serialized, explicitly non-reentrant catalog parser contract.
- Zero the workspace before parsing each record to preserve the former value-init
  behavior.
- This moves 1152 bytes from transient worker-stack use to fixed BSS; it does not
  reduce total static RAM plus reserved stack. It should improve stack margin while
  consuming 1152 bytes more static RAM.
- No additional task, heap allocation, polling, or library is introduced.

Pending verification: native parser tests, ESP32 Classic/C3 builds, and physical
product-page retrieval. Do not claim the browser failure is fixed until the physical
page is retested.
