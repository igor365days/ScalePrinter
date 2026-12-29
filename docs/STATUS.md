# ScalePrinter — current project status

Updated: 2026-12-29. GitHub is authoritative. This document describes the current operational state; historical development notes belong in Git history or explicitly labeled historical sections.

## Current state

**ScalePrinter 0.1.0 firmware is built, packaged, and physically verified by the user on Classic ESP32 and ESP32-C3.** The completed application changes are integrated into `main`. **`main` is the authoritative current development state and the starting point for all new work.**

- Application repository: `igor365days/ScalePrinter`.
- Platform repository: `igor365days/CT`.
- Application version: `0.1.0`.
- CT version used by the accepted firmware: `1.1.0`.
- CT SHA used by the accepted firmware: `8d0995d7108277168d22055625404622bf6c6536`.
- Branch policy: `main` is authoritative and is the starting point for all new work. Create `feature/*` and `fix/*` branches from the live `main` HEAD. `develop` is secondary and currently has no file differences from `main`; it is not the default starting point.
- PR #16 delivered application localization and mode/read behavior. PR #17 prepared v0.1.0; PR #18 integrated the release preparation into `main`. These changes are merged; verify live PR state rather than relying on this note for current PR status.
- The accepted v0.1.0 firmware was built from branch `release/v0.1.0`, not from a Git tag. Firmware acceptance and public GitHub Release publication are separate facts. Before reporting tag/release publication, inspect live GitHub tags and releases.

## Accepted firmware: ScalePrinter 0.1.0 / CT 1.1.0

- ScalePrinter source SHA: `e78d0ec3a0d635e09b8b5c39ab50faeb62b34aef` (branch `release/v0.1.0`).
- CT source SHA: `8d0995d7108277168d22055625404622bf6c6536`.
- Release CI run #52293580142: Classic ESP32 PASS, ESP32-C3 PASS, complete package PASS.
- Native tests run #52293586660: PASS.
- Manifest: `build_type=release`, ScalePrinter `0.1.0`, CT `1.1.0`.
- Complete artifact #18050106175: `ScalePrinter-v0.1.0-stable-delivery.zip`; includes both OTA images, SOURCE ZIP, `manifest.json`, and `SHA256SUMS`.
- Classic ESP32 OTA: 1,468,288 bytes; SHA-256 `6c9273788b4c03968318fa8523a4df542dc65dc1dbc2232ee484c94b98f0a374`.
- ESP32-C3 OTA: 1,574,256 bytes; SHA-256 `9f15e9f3ec01f0d982a8ea86483a7021602700c9c194b90f48903c983cae0cba`.
- SOURCE ZIP SHA-256: `2285059d588f31ec6dba4a282e06883e911769645e567363aa3a96b8207e75a8`.
- User explicitly confirmed physical verification of both release images on both supported boards. Physical acceptance for this firmware is complete; no retest is pending for v0.1.0.

## Implemented application behavior

### Localization
- Complete APPLICATION UI localization: English, Ukrainian, Russian.
- English is the default/fallback.
- CT owns locale selection, persistence, runtime, API and generated resource composition.
- ScalePrinter owns only `localization/scaleprinter.json` and application-specific strings.
- Physical locale checks on both boards were confirmed by the user.
- Do not translate product data, template names, equipment model names, protocol values, enum values, route paths, API fields, error codes or stored configuration values.

### Scale profiles and operating modes
- The editor exposes only STABLE and REQUEST mode selection.
- APPLICATION derives dependent parser/framing settings automatically; the user does not select hidden protocol parameters.
- Mode and dependent settings are validated and persisted as one operation.
- REQUEST ↔ STABLE transitions were corrected, including UART reacquisition and session-state reset.
- User confirmed physical operation on Classic ESP32 and ESP32-C3.

### REQUEST read button
- In REQUEST mode the main-page «Read weight» button remains continuously enabled.
- It is disabled only in STABLE mode.
- Each click sends a one-shot request; the browser does not wait for a scale response and has no debounce/lockout timeout.
- Worker-side protocol deadlines remain bounded and diagnostic; they do not block the button.
- User confirmed physical operation on both boards.

## Label template TAR V1 transition — active implementation

The shared versioned contract is normative in docs/TEMPLATE_FORMAT.md and is aligned with igor365days/LabelEditor/docs/TEMPLATE_FORMAT.md.

- Agreed contract: one ustar archive with exactly <name>.zpl, <name>.png, <name>.json at archive root. templates.json remains a separate ScalePrinter-owned catalog at the existing /templates.json path.
- JSON passport separates metadata, the exact FN1–FN6 field descriptions, and editor.objects; it carries physical dimensions, DPI and dot dimensions. The editor layout is the recovery/editing source; PNG is preview-only.
- One ZPL member contains PRODUCT_NAME.ZPL (FN1) and WORKING.ZPL (FN2–FN6 plus graphics). The existing HPRT HD600 transport, TCP 9100, three-session exchange, form transfer order and print command remain unchanged.
- New TAR installs validate archive structure, names, checksums, sizes, padding, JSON/UTF-8, PNG structure/CRCs/dimensions and ZPL form/field ownership. TAR and assets are streamed with bounded buffers. Firmware validates PNG container/CRCs but does not inflate IDAT; LabelEditor CI verifies the actual canvas PNG by CRC and zlib decompression.
- Installation stages three assets, records a recovery journal, atomically upserts the existing catalog by stable metadata.name, and cleans old assets only after commit and only when unreferenced. Interrupted installs are reconciled at startup.
- Existing legacy catalog entries and their ZPL assets remain usable. No automatic migration is performed. The legacy standalone-ZPL builder is marked as compatibility-only.
- Installed TAR V1 templates can be exported from the catalog UI and reopened in LabelEditor. Legacy records without a passport are not offered as TAR exports.
- TemplateRecord remains the single catalog model; it gained an optional manifest asset field. Existing /templates.json path and old record compatibility are retained.

**Active source branches / review state (2026-12-29):**
- ScalePrinter PR #28, branch feature/tar-v1-contract, based on main SHA 83eb2032fd63274cd1ca3a8b15fc820482ea9a68; implementation source SHA 21e296e6b4ee427d814ed4fa2822f31d32fc7c9a.
- LabelEditor PR #1, branch feature/tar-v1-contract, based on LabelEditor main SHA e9022774b6dacd7e5fdd6d7fa787be1a82d15c55; implementation SHA 6d6b3fa52f2dd95f013bdaa8f78e92a0f4750858.
- CT was not changed; live CT main remains 8d0995d7108277168d22055625404622bf6c6536.

**Automated validation:**
- ScalePrinter native suite: PASS on exact SHA 21e296e6b4ee427d814ed4fa2822f31d32fc7c9a, run #52463250051. Includes TAR parser negatives, JSON passport validation, catalog upsert, streamed TAR export, install/export round-trip, replacement and catalog-commit rollback, and interrupted-install recovery.
- LabelEditor tests: PASS on exact SHA 6d6b3fa52f2dd95f013bdaa8f78e92a0f4750858, run #52463877864. Includes TAR generation/restore, passport checks, ZPL form semantics, and a real Chromium canvas PNG test with CRC validation and IDAT decompression.
- CT + APPLICATION integration build PASS on exact application source SHA 21e296e6b4ee427d814ed4fa2822f31d32fc7c9a, run #52463250058: Classic ESP32 PASS, ESP32-C3 PASS, verified two-target package step PASS. Later branch commits are documentation-only. The latest PR-head documentation rerun is separate.
- No TAR V1 printer hardware acceptance has been performed yet. A successful build does not verify label output; test the exported/installed template on the HPRT HD600 before treating the new template format as physically accepted.
- No user-facing firmware delivery package or release was issued for this feature branch; CI validation artifacts are not a release.

## Architecture boundary

Hardware → CT (COMMON) → APPLICATION.

- CT/COMMON owns generic lifecycle, configuration/storage, networking, HTTP/authentication, physical UART/GPIO, generic TCP, OTA, system diagnostics and public application APIs.
- ScalePrinter owns scale profiles and protocol interpretation, product catalog/import, label templates, print commands/ZPL, HPRT application behavior and application UI/routes.
- Current runtime selects one APPLICATION. Do not add a multi-application dispatcher.
- Do not duplicate CT facilities in ScalePrinter. Prefer existing CT APIs and bounded buffers. Avoid extra tasks, timers, polling, dependencies, dynamic allocation and storage writes without measured justification.

## Hardware/protocol invariants

Preserve known-good scale protocols, printer exchanges, UART settings and wiring. For CAS PR-II REQUEST preserve the documented exchange: send ENQ 0x05, wait for ACK 0x06, then send 0x11, receive the exact 15-byte frame, and treat the trailing XX field as uninterpreted. No response, timeout or malformed frame must not synthesize zero or a new reading. Do not change these behaviors without reproducible evidence and controlled validation.

## Required validation for future changes

1. Native tests on the exact application SHA.
2. CT + APPLICATION integration build for Classic ESP32.
3. CT + APPLICATION integration build for ESP32-C3.
4. Verify complete delivery package, manifest, source archive and SHA256SUMS.
5. Distinguish compilation/CI from runtime and physical acceptance.
6. Update this file, `docs/DEVELOPMENT_HANDOFF.md`, and any affected contract/inventory document in the same logical change.

## Release publication bookkeeping

The accepted v0.1.0 firmware was built from branch `release/v0.1.0`, not from a Git tag. This does not invalidate the tested firmware or block application development. The public tag/release state is deliberately not inferred from the firmware artifact. If publication is requested, inspect live GitHub tags/releases and use only a verified operation; then update this section with the confirmed tag, release URL and exact target commit.

## Historical records

Older dated checkpoints in supporting documents describe the state at the time they were written. They are retained as historical evidence, not as current backlog. Current open defects and required actions must be stated only in the sections above.


## Branch synchronization and cleanup

Verified against GitHub on 2026-12-28:
- The post-documentation synchronization was merged through PRs #19 and #20. A fresh live compare after those merges confirms `main` is the merge base of `develop`, with 0 commits behind and no file differences. The ahead count is intentionally not treated as a durable project fact; always query live refs.
- **`main` is the authoritative current development state and the starting point for all further development.** Create new feature/fix branches from `main`, or work directly on `main` only when the task explicitly calls for it. `develop` currently mirrors the same file tree, but is not the source-of-truth branch and must not be treated as the default starting point. Do not reset or force-push either branch.
- Earlier fixed ahead counts, old branch-tip SHAs, and the isolated `21f570a...` note are historical only. Use the live GitHub compare, not copied counts, to establish the current relationship.

Live GitHub check on 2026-12-29: main HEAD is 83eb2032fd63274cd1ca3a8b15fc820482ea9a68. feature/tar-v1-contract is based directly on this main and is under PR #28; do not merge it until both target builds and review are complete. develop is 35 commits ahead, 0 behind, and remains content-synchronized with main; it is not the authoritative starting branch. The branch inventory records the active TAR V1 branch and PR. Branch cleanup is not complete: no remote branch deletions have been performed.


## Agreed follow-up plan — TAR V1 only and storage integrity (not yet implemented)

The user has agreed to simplify the final template system to one installed format: TAR V1 only. The active PR #28 still retains legacy standalone-ZPL compatibility; removal is a follow-up task, not completed behavior.

Planned behavior:
- /templates.json remains the only ScalePrinter-owned template registry. It is maintained automatically during install, same-ID replacement and removal; no manual user action is required.
- At every ESP32 power-on/restart, check each registered template as a complete three-file set: matching .zpl, .png and .json, with matching technical identity and applicable integrity/compatibility checks. An incomplete/damaged set is not offered for use; healthy templates remain available.
- Add an explicit full-storage cleanup operation. It retains only complete valid TAR V1 sets represented in the registry and removes orphaned/temporary/obsolete files. Startup checks are non-destructive; if the registry is unreadable or cannot be safely updated, cleanup must not delete assets.
- Keep power-loss handling simple: stage and verify all new files, safely commit the registry, then remove obsolete files. For deletion, commit registry removal before deleting assets. Protect registry writes against interruption. Reuse the existing recovery transaction and CT APIs rather than adding a complex state machine.
- Preserve all three original member byte streams. ScalePrinter validates only; it never repairs or regenerates ZPL, PNG or JSON.
- Next contract revision: separate package-format and project-schema versions, classify fatal errors versus warnings, and define SHA-256 integrity verification for package members. Unknown JSON properties remain byte-for-byte preserved.

This is a roadmap, not implemented functionality. Implementation must include native tests for power loss/restart during add, replacement, deletion, registry update and cleanup, plus both CT target builds. Physical printer acceptance remains separate.


## Shared TAR V1 contract — final coordinated specification

On 2026-12-29 the shared contract was finalized in both repositories on their active feature branches. The final contract now defines independent `package_format_version` and `project_schema_version`, SHA-256 for all three members (including the JSON self-digest masking rule), fatal errors versus warnings, TAR V1-only installed-template policy, automatic `/templates.json` maintenance, startup completeness checks, explicit non-destructive-unless-committed full cleanup, and bounded power-loss recovery. ScalePrinter contract commit: `bf07ab97045d846239e7655d021d4164d7bda8ca`; matching LabelEditor contract commit: `00416bc63e2240b55fc529bd075494a8145a296a`.

**Important implementation boundary:** current PR #28 code predates this final contract and still retains standalone-ZPL compatibility. The current LabelEditor code in PR #1 also predates the final JSON version/hash requirements. Neither implementation is yet compliant with the final contract. The next coordinated implementation must update both sides against these exact contract documents before merging or accepting the format. No firmware or physical printer acceptance is implied.
