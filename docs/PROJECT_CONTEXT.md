# ScalePrinter Project Context

## Current baseline
- Repository: `igor365days/ScalePrinter`, default branch: `main`.
- Snapshot source: `igor365days/CT-Modular`, branch `feature/print-full-product-text-from-9d48cc`, source commit `1cc6022d222b39d77e9a84d1255b3139522e1034`.
- Application source: `applications/scaleprinter/`.

## Ecosystem model
1. Hardware platform: ESP32 controller.
2. CT (COMMON): one shared controller platform / controller operating-system layer. COMMON and CT are the same entity, not separate layers.
3. APPLICATION: application layer. ScalePrinter is one application alongside future ScaleServer, TesterRS, etc.

ScalePrinter owns scale parsers/profiles, product catalog/import, label templates, print command generation, ZPL, all application HTML/handlers and all application HTTP routes. CT owns lifecycle, Wi-Fi, HTTP server, authorization/session validation, physical GPIO/UART ownership, generic TCP, storage services, diagnostics and OTA. ScalePrinter registers protected routes through the static appRegisterWebRoutes() hook and CT-owned helpers; it never receives the WebServer object.

## Current application composition
Current runtime/build selects one primary APPLICATION. Multiple applications on one controller are a possible future extension subject to CT runtime support and total resource budget; they are not currently implemented.

## Verified behavior to preserve
- CAS PR-II stable stream parsing and other documented model parsers.
- Automatic print accepts a stable non-zero weight.
- Tested HPRT HD600 TCP form/print sequence.
- UTF-8 to CP1251 conversion for the tested printer configuration.
- Full product name and composition handling.
- Do not change UART pins, scale mode or parser strategy without evidence and controlled tests.

## Known issue
Live weight endpoint returns valid stable weight, but the page updates only after manual refresh. This remains open until physically/reproducibly retested and documented as fixed.

## Development
CT repository is the platform source of truth. Never copy/fork CT implementation into ScalePrinter. The CT integration workflow builds the combined firmware; each tested build must identify exact CT and ScalePrinter revisions. See `docs/STATUS.md` for current verified state.