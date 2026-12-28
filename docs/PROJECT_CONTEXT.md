# ScalePrinter Project Context

> Operational baseline: ScalePrinter 0.1.0 / CT 1.1.0. The user physically verified the release firmware on Classic ESP32 and ESP32-C3. Ordinary development uses `develop`; `main` is the verified integration baseline. `docs/STATUS.md` is authoritative for current branch tips, tests, release bookkeeping and open work. Dated migration material below is historical context, not an active backlog.

## Current baseline
- Repository: `igor365days/ScalePrinter`. Ordinary development branch: `develop`; `main` is the verified integration baseline.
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

## Current accepted baseline
- Application version: ScalePrinter 0.1.0; CT 1.1.0.
- Full application UI localization (English, Ukrainian, Russian) is implemented and physically verified on Classic ESP32 and ESP32-C3.
- Scale operating-mode selection, automatic dependent protocol configuration, persistence, and REQUEST ↔ STABLE transitions are implemented and physically verified on both boards.
- In REQUEST mode the main-page read button stays enabled and sends one-shot commands without browser lockout or response wait; physically verified on both boards.
- Stable v0.1.0 release firmware was built with `build_type=release` and physically accepted by the user on both boards. Exact source revisions, CI runs and checksums are in `docs/STATUS.md`.
- Do not treat the old live-weight refresh note below as an open defect; it was superseded by the completed UI/runtime work. The current authoritative open-defect list is `docs/STATUS.md`.

## Development
CT repository is the platform source of truth. Never copy/fork CT implementation into ScalePrinter. The CT integration workflow builds the combined firmware; each tested build must identify exact CT and ScalePrinter revisions. See `docs/STATUS.md` for current verified state.