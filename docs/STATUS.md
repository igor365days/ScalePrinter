# ScalePrinter — current status

Updated: 2026-12-14. GitHub is authoritative.

## Product boundary

ScalePrinter is the APPLICATION in `Hardware → CT (COMMON) → APPLICATION`.

- CT owns lifecycle, Wi-Fi/networking, HTTP/authentication, physical UART/GPIO, generic TCP, storage, OTA and system diagnostics through public APIs.
- ScalePrinter owns scale profiles/protocol interpretation, product catalog/import, label templates, print commands/ZPL, HPRT application behavior and application UI/routes.
- Current composition supports one selected APPLICATION. Do not add a multi-app dispatcher.
- Preserve bounded work/buffers and avoid extra tasks, timers, polling, dependencies or dynamic allocation without evidence.

Architecture: [ScalePrinter README](../README.md); CT contract: [CT README](https://github.com/igor365days/CT/blob/main/README.md).

## Repository state

- ScalePrinter `main`: `168acd2f640ce86c2edde604a679861f81f68158` (PR #2 merged; PR #4–#7 are not merged).
- Current development branch: `fix/prii-request-zero-reading`.
- PR #7 branch: `fix/prii-request-zero-reading`; query GitHub for its live HEAD because documentation-only commits may advance it independently of the tested firmware source.
- Latest code/test HEAD used for native tests, integration CI and firmware artifacts: `ac9a7739a11e26b2e8657fdac38cda0ec0436487`.
- CT `main`: `2e17a4e43e149bdbd663978d5d93ca68a837fd1b`.
- CT release consumed by integration: `v1.0.0`, exact commit `a3d1a04750645f57495f899e94c1abcf6bb525f2`.
- ScalePrinter Issue #3 remains open: [repository/build lifecycle alignment](https://github.com/igor365days/ScalePrinter/issues/3).

## Open PR chain — do not merge without explicit approval

| PR | Branch → base | State | Purpose |
|---|---|---|---|
| [#4](https://github.com/igor365days/ScalePrinter/pull/4) | `chore/align-scalepinter-with-ct-platform` → `main` | Open | CT v1.0.0 pin, integration workflow, project status |
| [#5](https://github.com/igor365days/ScalePrinter/pull/5) | `fix/weight-ui-refresh` → PR #4 branch | Open, Draft | no-store page and bounded browser weight fetch/retry |
| [#6](https://github.com/igor365days/ScalePrinter/pull/6) | `docs/scale-rs-operating-modes` → PR #5 branch | Open | RS operating contract and CI branch filters |
| [#7](https://github.com/igor365days/ScalePrinter/pull/7) | `fix/prii-request-zero-reading` → PR #6 branch | Open, Draft | PR-II request-mode zero handling and two-mode validation |

PRs #5–#7 are stacked. Keep their base relationships intact. PR #4–#6 report mergeable. For PR #7, the full GitHub pull-request object currently reports `mergeable=true`; the normalized summary endpoint has intermittently returned a stale `false`. No PR has been merged.

## Implemented and verified

- Application-owned CT integration workflow pins CT v1.0.0 by full SHA and records exact source revisions.
- PR #5 adds `Cache-Control: no-store` and a 5-second browser request deadline; the existing 1-second retry cadence remains.
- Only two application scale modes are supported: `STABLE` and PR-II `REQUEST`. Legacy enum `CONTINUOUS` remains reserved for serialization compatibility but is rejected.
- PR-II request sequence remains: send `0x05`, wait ACK `0x06`, send `0x11`, receive and parse the 15-byte frame.
- A valid 15-byte request response may represent a real zero reading. No response, malformed frame or timeout does not create a new reading.
- Automatic printing remains limited to stable nonzero readings.
- Native regression tests cover request sequence, zero/nonzero response, timeout including uint32 millis wraparound, malformed frame, and retry after timeout/error.
- No CT runtime changes in PR #6/#7.

Detailed RS contract and physically observed CAS PR-II STABLE behavior: [SCALE_RS_OPERATING_MODES.md](SCALE_RS_OPERATING_MODES.md).

## Verification evidence

- Native tests on current head `ac9a7739a11e26b2e8657fdac38cda0ec0436487`: **PASS**, [run 49276726984](https://github.com/igor365days/ScalePrinter/actions/runs/49276726984).
- Integration run on the same head: **PASS** for ESP32-C3 and Classic ESP32, [run 49276727016](https://github.com/igor365days/ScalePrinter/actions/runs/49276727016).
- Previous PR #7 integration on head `2987121c09a92da0010bae38a52fafe1f6669ee3`: **PASS** for ESP32-C3 and Classic ESP32, [run 49271328422](https://github.com/igor365days/ScalePrinter/actions/runs/49271328422).
- Previous PR #7 native tests: **PASS**, [run 49271328516](https://github.com/igor365days/ScalePrinter/actions/runs/49271328516).

Exact-head artifacts for code head `ac9a7739a11e26b2e8657fdac38cda0ec0436487` were downloaded and extracted from successful run 49276727016. Artifact IDs: ESP32-C3 `16744939368`; Classic ESP32 `16745351504`; both expire 2026-12-28. The extracted development package includes app-only images, merged 4 MiB images, bootloader/partition components, resource profiles and SHA-256 checksums. It is not a stable release.

Build profile: Espressif Arduino core 3.3.12, `min_spiffs`.
Previous-head compile-time resource profile:
- ESP32-C3: Flash 1,353,713 B (68% of 1,966,080 B); Static RAM 54,608 B (16% of 327,680 B).
- Classic ESP32: Flash 1,254,004 B (63%); Static RAM 64,208 B (19%).
These are compiler reports, not runtime heap/stack/CPU measurements. Six existing deprecated volatile-increment warnings remain (four CT, two ScalePrinter).

## Hardware facts and limits

CAS PR-II hardware profile previously tested in STABLE mode:
- ESP32-C3 SuperMini + MAX3232.
- MAX3232 TXD → GPIO4 (UART RX); MAX3232 RXD → GPIO3 (UART TX).
- 9600 baud, 8N1, no flow control.
- PR-II STABLE observations: zero→stable nonzero sends a reading; nonzero→nonzero and nonzero→zero may send nothing; a later zero→nonzero sends again.
- No packet must never be interpreted as zero/removal. Keep last actual reading.

Physical REQUEST-mode PR-II tests are not yet confirmed. HPRT HD600 physical test is also pending. CI compilation does not prove hardware operation. Runtime heap, largest free block, APPLICATION stack high-water and CPU measurements for integrated firmware are not available.

Preserve the existing HPRT three-session sequence, ZPL geometry, UTF-8→CP1251 behavior and FN1–FN6 field mapping unless reproducible evidence requires a change.

## Next work

1. Finish integration run 49276727016; if successful, download exact-head artifacts and replace the previous-head firmware package.
2. Review PR #7 retry behavior in application loop/UI and keep native tests covering terminal-state re-arm.
3. Complete physical CAS PR-II REQUEST tests: nonzero response, actual zero response if sent by scale, no-response timeout, and second request after TIMEOUT/ERROR.
4. Verify PR #5 browser refresh on hardware.
5. Run the scale/profile/catalog/template/import/recovery checklist; then physical HPRT HD600 test.
6. Measure integrated runtime heap/minimum/largest block/stack/CPU on each target.
7. Prepare a reproducible ScalePrinter release pipeline/metadata/checksum policy only after the PR chain is reviewed and incorporated. Do not create a release tag from a stacked unmerged branch.

## Continuation rules

Read `docs/DEVELOPMENT_HANDOFF.md`, then this file and CT `docs/STATUS.md`. Recheck GitHub HEADs, PRs, Issues and CI before coding. Read only the files relevant to the next task. Preserve the CT/API boundary, known scale/printer protocol facts and resource constraints. Do not merge PRs without explicit user approval. Separate native tests, compile, integration build, runtime measurements and physical tests in every report.


## Дополнение от 2026-12-14 — ручной запрос веса PR-II

- В главной странице APPLICATION добавлена кнопка «Считать вес», отображаемая только при выбранном профиле в режиме REQUEST.
- Кнопка использует существующее действие APPLICATION `scale-read`; протокольная последовательность PR-II не менялась: `0x05` → ACK `0x06` → `0x11` → 15-байтовый ответ.
- UI ожидает терминальное состояние запроса и отображает полученное показание, тайм-аут или ошибку. Повторный запрос доступен после завершения/ошибки. Для ожидания предусмотрен предел 12 секунд, поскольку ACK и кадр имеют отдельные тайм-ауты.
- В `/application/weight-status` добавлены поля режима запроса и состояния автомата; новые задачи и firmware polling не добавлены. Существующий периодический refresh страницы сохранён.
- Добавлены проверки наличия кнопки, отправки действия и отображения TIMEOUT/ERROR в `test_weight_ui_refresh.js`.
- Изменение в PR #7 branch; native tests и интеграционная сборка должны быть подтверждены после этого commit. Физическая проверка CAS PR-II REQUEST остаётся обязательной.


## CI и firmware после добавления кнопки REQUEST (2026-12-14)

- Текущий PR #7 head: `97c063cd2287a2a072de76f57a2fd911017b487c`; PR открыт, Draft, не объединён; base — `docs/scale-rs-operating-modes` (PR #6).
- Native tests на этом head: PASS, run `49285882701`.
- APPLICATION + CT v1.0.0 integration: PASS на ESP32-C3 и Classic ESP32, run `49285882695`.
- Firmware artifacts exact head: ESP32-C3 `16749988425`, Classic ESP32 `16751251906`; срок хранения до 2026-12-28.
- Compile-time resources: ESP32-C3 Flash `1,355,737 B` (68%), Static RAM `54,608 B` (16%); Classic ESP32 Flash `1,256,000 B` (63%), Static RAM `64,216 B` (19%). Runtime heap/stack/CPU не измерялись.
- Проверенные CI firmware artifacts собраны из APPLICATION `97c063cd2287a2a072de76f57a2fd911017b487c` и CT `v1.0.0` SHA `a3d1a04750645f57495f899e94c1abcf6bb525f2`.
- Собран локальный development bundle `ScalePrinter-firmware-PR7-97c063cd.zip`; SHA-256 `3ae77493e90f978b34099e906974fcc527cfe2c1114dbb264535f98162e5e99b`. Состав: app-only и merged 4 MiB images, bootloader, partition table, compile log, resource profile и SHA256SUMS для обеих плат. Не является stable release.
- Физические тесты REQUEST, браузерного обновления и HPRT HD600 остаются незавершёнными; CI compile их не заменяет.


## Profile editor usability follow-up — 2026-12-14

- User testing exposed that the profile editor required manual knowledge of the internal PR-II framing enum. The UI allowed invalid combinations such as REQUEST + CRLF three lines and then returned only a generic failure.
- Follow-up branch: `fix/profile-editor-auto-framing`, stacked on PR #7 branch `fix/prii-request-zero-reading`; PR #8 is intended to target that branch.
- Replaced technical mode labels with «По стабилизации веса» and «По запросу».
- Removed the visible frame-format selector. The existing framing value is now a hidden form field; changing mode/parser updates it automatically.
- REQUEST is disabled for non-PR-II parsers. PR-II REQUEST selects PR-II 15-byte framing; PR-II STABLE selects three-line framing; other parsers select CRLF line framing.
- Native UI regression assertions cover labels, hidden framing, parser compatibility and automatic framing selection.
- Native and integrated CI are pending for the new branch. No CT runtime/API or scale protocol changes; no new task, timer, polling or dependency.
- Physical REQUEST-mode CAS PR-II verification remains pending.


### Profile editor UX follow-up CI result — 2026-12-14

- Final branch HEAD validated: `e9162446a78dc5468a30314138b9e50955a9f2ef`.
- Native tests PASS, run `49291242181` (#50).
- CT v1.0.0 integration compile PASS for ESP32-C3 and Classic ESP32, run `49291242318` (#26).
- ESP32-C3: Flash 1,356,379 B (68% of 1,966,080); Static RAM 54,608 B (16% of 327,680).
- Classic ESP32: Flash 1,256,640 B (63%); Static RAM 64,216 B (19%).
- Firmware artifacts: ESP32-C3 `16752499559`, Classic ESP32 `16753803078`; expire 2026-12-28. Both correspond to CT `a3d1a04750645f57495f899e94c1abcf6bb525f2` and APPLICATION `e9162446a78dc5468a30314138b9e50955a9f2ef`.
- First integration run #25 failed because the inline JavaScript selector used unescaped double quotes in a C++ string. Corrected in the final head; run #26 passes.
- Compile success does not establish live UI behavior or physical scale communication. Runtime heap/largest block/stack/CPU and physical CAS PR-II REQUEST testing remain pending.


## Firmware delivery contract

Every user-facing firmware delivery must contain the complete, mutually consistent package:

1. OTA application firmware `.bin` for Classic ESP32.
2. OTA application firmware `.bin` for ESP32-C3.
3. `_SOURCE_<BUILD_ID>.zip` containing the complete CT + ScalePrinter APPLICATION source used for those exact builds.

Canonical filenames:

```text
CT-v<CT_VERSION>_ScalePrinter-v<APP_VERSION>_<BOARD>_<BUILD_ID>.bin
CT-v<CT_VERSION>_ScalePrinter-v<APP_VERSION>_SOURCE_<BUILD_ID>.zip
```

The delivery must also include a manifest recording CT and APPLICATION versions and exact Git SHAs, target board/build configuration, toolchain version, CI run URL, reproducible build instructions, and SHA-256 checksums for every delivered file.

Rules:
- Each `.bin` is the OTA application image for its target, not a merged/full-flash image.
- Supply one correctly identified firmware image per supported target.
- The source ZIP must match the exact CT and APPLICATION revisions used to build both firmware images.
- Verify SHA-256 checksums independently before delivery.
- Never present expired, stale, unverified, or source-mismatched artifacts as the current firmware package.
- GitHub links or loose source files do not replace the three-file delivery package.
- If any required artifact or verification is unavailable, state that explicitly and do not label the package complete.
- Development/PR artifacts must be clearly distinguished from a versioned stable release.

The detailed operational handoff and packaging checklist are in [DEVELOPMENT_HANDOFF.md](DEVELOPMENT_HANDOFF.md#firmware-delivery-contract).


## Selected scale editor consolidation — 2026-12-16

- Consolidated the selected-scale summary and profile editor into one «Выбранные весы» form at the top of `/scale-profiles`.
- Manufacturer, model and transmission mode are each shown once in that section and edited in place.
- Removed the separate «Изменить выбранный профиль» form.
- Parser and UART/framing values remain hidden in the update payload so saving visible fields does not reset profile configuration; no CT or storage contract changes.
- Native UI regression assertions added. Final CI PASS at APPLICATION SHA `3670fce6ae7177c1a52be9a76656e860d14659eb`: native tests run `49760263319`; integrated CT + APPLICATION compile for ESP32-C3 and Classic ESP32 run `49760263743`.


- Removed the «Проверка связи с весами» / serial-interface diagnostics block from the main ScalePrinter page. Live weight display and REQUEST read action remain intact. Native regression assertions added. Final CI PASS at APPLICATION SHA `3670fce6ae7177c1a52be9a76656e860d14659eb`: native tests run `49760263319`; integrated CT + APPLICATION compile for ESP32-C3 and Classic ESP32 run `49760263743`.
