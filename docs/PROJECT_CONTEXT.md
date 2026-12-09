# ScalePrinter Project Context

## Current repository baseline
- Repository: `igor365days/ScalePrinter`
- Default branch: `main`
- Snapshot source: `igor365days/CT-Modular`, branch `feature/print-full-product-text-from-9d48cc`, commit `1cc6022d222b39d77e9a84d1255b3139522e1034`.
- Initial import commit: `c1d9ea16af1208854d8eebd40a51fcf1d833f1d4`; tests/docs/CI are subsequent commits.

## Project boundary
ScalePrinter is an APPLICATION for the CT controller ecosystem. It owns scale-specific parsers/profiles, product catalog/import, label templates, print command generation, ZPL, printer application transport logic and its web UI.

CT/COMMON owns system lifecycle, Wi-Fi, HTTP server, authorization, physical GPIO/UART, generic TCP transport, storage services, diagnostics and OTA. Do not implement parallel COMMON services inside ScalePrinter.

## Important verified behavior to preserve
- CAS PR-II stable stream parsing and other documented model parsers remain model-specific.
- Automatic print accepts a stable non-zero weight.
- Preserve the tested HPRT HD600 three-session TCP form/print sequence.
- Preserve UTF-8 to CP1251 conversion for the tested printer configuration.
- Preserve full product name and composition handling.
- Do not change UART pins, scale mode, or parser strategy without direct evidence and a controlled test.
- The current known UI issue: live weight endpoint returns valid stable weight, but the page updates only after manual refresh. This remains open; it must not be presented as fixed.

## CT dependency
The selected APPLICATION is staged into a CT build. The CT repository is the platform source of truth. Avoid copying or forking COMMON implementation into this repository. Combined firmware integration is owned by CT's build pipeline and must use an explicit CT revision plus a ScalePrinter revision.

## Resource and validation rules
Keep buffers bounded; avoid new tasks/timers/poll loops; do not add libraries without need. Test native logic, compile ESP32-C3 and Classic ESP32, compare resource reports, then distinguish those results from physical weight/printer verification.

## Initial status
This repository is an imported source snapshot, not a history-preserving migration. CT-Modular remains the legacy combined development archive. The first imported CI workflows need to be confirmed and any path/dependency failures corrected.
