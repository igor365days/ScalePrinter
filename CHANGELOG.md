# ScalePrinter Changelog

## 0.1.0 — Stable

First stable release of ScalePrinter as a CT APPLICATION.

### Included
- Complete application UI localization: English, Ukrainian and Russian.
- Scale profile mode selection with automatic dependent protocol configuration and persistence.
- Reliable REQUEST ↔ STABLE runtime transitions.
- REQUEST mode read button remains available for each one-shot command and is disabled only in STABLE mode.
- Product catalog, imports, label templates, ZPL generation and printer workflows.
- Integrated CT firmware targets: Classic ESP32 and ESP32-C3.

### Verification
- Native application regression tests.
- CT + ScalePrinter integration builds for Classic ESP32 and ESP32-C3.
- Physical verification on both supported boards, including all three UI locales and scale mode switching.

Release source revisions and firmware checksums are recorded in the release manifest and SHA256SUMS distributed with the firmware package.
