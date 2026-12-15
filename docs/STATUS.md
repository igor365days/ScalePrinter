## Authoritative GitHub update — 2026-12-15 (Run #53)

- PR #10 remains open/unmerged, base `main`, firmware source head `06688fc66a36924545c7bb65b9d223373ad6a731`; GitHub reports mergeable.
- Native tests PASS: [run 49485098450](https://github.com/igor365days/ScalePrinter/actions/runs/49485098450).
- Integration and delivery packaging PASS for ESP32-C3 and Classic ESP32: [run 49485098412](https://github.com/igor365days/ScalePrinter/actions/runs/49485098412).
- Packaging fix: SHA256SUMS now stores root-relative paths (for example `firmware/name.bin`) so `sha256sum -c SHA256SUMS` works from the delivery root. Regression test now executes that exact verification.
- Exact-head delivery artifact ID `16852329126`, name `ScalePrinter-delivery-CT-v1.0.0-APP-vdev-06688fc66a36924545c7bb65b9d223373ad6a731`, expires 2026-12-29. Outer ZIP size 1,862,255 bytes; GitHub artifact digest SHA-256 `bce1f1a3046e9283d4fda09297f23a28094ecd7bf6b567014a06be773914b3b1`.
- ESP32-C3 OTA: `CT-v1.0.0_ScalePrinter-vdev_ESP32-C3_06688fc6.bin`, 1,356,528 bytes, SHA-256 `a541441df363158764a23c6473fa86ae0315713236d18c5d2c762c06f3bb221d`.
- Classic ESP32 OTA: `CT-v1.0.0_ScalePrinter-vdev_ESP32_06688fc6.bin`, 1,256,784 bytes, SHA-256 `02f66e72aee7e2ba5ca97f7d665ba1e2032da4d48a3ce35ec094287b9461029e`.
- Exact-source ZIP: `CT-v1.0.0_ScalePrinter-vdev_SOURCE_06688fc6.zip`, 294,196 bytes, SHA-256 `7c7ab6ee219ef1e987a9587b934d6d0ccc7cb186e1bf75f1a007129b5200f2ac`.
- Manifest SHA-256 `06dd40d863ca8478b3cf3f825671e7e977c5dd64814ad96586d028e4ae222a77`. All four SHA256SUMS entries and ZIP integrity independently verified locally.
- User physical observation: the Classic ESP32 firmware does not retain the selected REQUEST mode after saving, while ESP32-C3 does. Root cause is not yet established. The mode edit, validation and serialized storage round-trip pass a local native probe; investigate the board-specific runtime save/action path before declaring fixed.

Updated: 2026-12-15.

---

## Authoritative GitHub update — 2026-12-15 (PR #10 conflict resolution and Run #49)

This block supersedes older repository, PR-chain, branch and delivery-state statements below where they differ. GitHub is authoritative.

- ScalePrinter `main`: `b36caabf3a0cdc2445d4c2695edc2fc1e4b831c7` (unchanged during PR #10 conflict resolution).
- CT `main`: `2e17a4e43e149bdbd663978d5d93ca68a837fd1b`; integration consumes immutable CT v1.0.0 at `a3d1a04750645f57495f899e94c1abcf6bb525f2`.
- PRs #4–#9 are merged. PR #10 remains open and unmerged, base `main`, branch `feat/reproducible-build-delivery`, head `fb646d89203f6997777b29ea003cec511808b7fd`; GitHub reports `mergeable=true`.
- PR #10 conflict resolution used a two-parent merge commit with parents prior PR head `f0d2d749185776d98376bf6e2cc9b529f066ab44` and main `b36caabf3a0cdc2445d4c2695edc2fc1e4b831c7`. No force-push or main-ref movement.
- PR #10 diff against main contains six files: the two CI workflows, this STATUS, DEVELOPMENT_HANDOFF, `scripts/package_integration_delivery.py`, and `tests/native/test_package_integration_delivery.py`.
- Native tests PASS on exact head: [run 49480828999](https://github.com/igor365days/ScalePrinter/actions/runs/49480828999).
- CT + APPLICATION integration and delivery packaging PASS on exact head: [run 49480829055](https://github.com/igor365days/ScalePrinter/actions/runs/49480829055). ESP32-C3, Classic ESP32 and package job all succeeded.
- Complete delivery artifact ID `16851397563`, name `ScalePrinter-delivery-CT-v1.0.0-APP-vdev-fb646d89203f6997777b29ea003cec511808b7fd`, expires 2026-12-29. Outer ZIP size 1,860,032 bytes; SHA-256 `de91f3840bde113a9790b4e812bc78a1179292cedf36d9a5c0a862d70bf9a338`.
- Exact source pair: CT v1.0.0 `a3d1a04750645f57495f899e94c1abcf6bb525f2`; ScalePrinter dev `fb646d89203f6997777b29ea003cec511808b7fd`. Toolchain Arduino CLI 1.6.0, Espressif Arduino core 3.3.12, partition `min_spiffs`.
- OTA ESP32-C3: `CT-v1.0.0_ScalePrinter-vdev_ESP32-C3_fb646d89.bin`, 1,356,528 bytes, SHA-256 `1323370ab91147f2363d12baaaa65f2e9befc23d0247999de313897ed6fa079b`.
- OTA Classic ESP32: `CT-v1.0.0_ScalePrinter-vdev_ESP32_fb646d89.bin`, 1,256,784 bytes, SHA-256 `4ca196cde551f07405961252c795f46d2769c6a2abce308023cd543748a1bc78`.
- Common source ZIP: `CT-v1.0.0_ScalePrinter-vdev_SOURCE_fb646d89.zip`, 291,988 bytes, SHA-256 `06b9c5fa100f68a9e35acdd6074d39476331f1613581f09eca18d52d951f4516`.
- Manifest SHA-256 `44af2b8a7e9df3271fbba87ebe846c9a0ed5b293f8991ca442f809843b895a5e`. The outer artifact checksum, both firmware checksums, source ZIP checksum and manifest checksum were recomputed locally; outer and nested ZIP integrity passed. The source ZIP contains 115 entries.
- Both firmware files are Arduino application `.ino.bin` OTA images, not merged/full-flash packages. This is a development build from an open PR branch, not a main/release build.
- Compile-time resource profiles: ESP32-C3 Flash 1,356,379 B (68%), Static RAM 54,608 B (16%); Classic ESP32 Flash 1,256,640 B (63%), Static RAM 64,216 B (19%). These are compiler reports, not runtime measurements.
- Physical CAS PR-II REQUEST, browser live-weight refresh/profile save-reload, HPRT HD600 print, and runtime heap/minimum heap/largest block/APP stack high-water/CPU tests remain unverified.

Updated: 2026-12-15.

---

# ScalePrinter — current status


## Authoritative GitHub update — 2026-12-14 (Run #38)

This block supersedes older repository, PR-chain and delivery-state statements in this file where they differ.

- ScalePrinter `main`: `6d55fd1de296824d30765ef8ad7d830d53ae48b8` (PR #9 delivery policy is merged).
- CT `main`: `2e17a4e43e149bdbd663978d5d93ca68a837fd1b`; integration uses immutable CT v1.0.0 `a3d1a04750645f57495f899e94c1abcf6bb525f2`.
- PR #4–#8 and #10 are open and unmerged. Intended sequence: #4 → #5 → #6 → #7 → #8 → #10. PR #5, #7, #8 and #10 are Draft until explicitly marked Ready for review.
- PR #10 branch `feat/reproducible-build-delivery`, exact head `514cf43f76140776c145b3c810cab19ab206883b`; base remains PR #8 branch `fix/profile-editor-auto-framing` until the approved sequential retargeting procedure begins.
- Run #38 native tests PASS: [49300057838](https://github.com/igor365days/ScalePrinter/actions/runs/49300057838), exact head `514cf43f76140776c145b3c810cab19ab206883b`.
- Run #38 integration and packaging PASS: [49300057954](https://github.com/igor365days/ScalePrinter/actions/runs/49300057954). Jobs `ScalePrinter on esp32c3`, `ScalePrinter on classic-esp32`, and `Package reproducible firmware handoff` all completed successfully.
- Complete delivery artifact ID `16758091762`, name `ScalePrinter-delivery-CT-v1.0.0-APP-vdev-514cf43f76140776c145b3c810cab19ab206883b`, expires 2026-12-28. Outer ZIP SHA-256: `6a00b392e2dc3a20346f7bc45352f00f28ec4274d46ebf6f63bfeee690d6fc49`.
- Independent local verification: outer ZIP integrity PASS; nested source ZIP integrity PASS (115 entries: 53 CT, 59 ScalePrinter, plus delivery metadata); manifest and SHA256SUMS entries recomputed successfully; OTA files are Arduino `.ino.bin` application images, not merged/full-flash images.
- Exact sources in Run #38 manifest: CT `a3d1a04750645f57495f899e94c1abcf6bb525f2`; ScalePrinter `514cf43f76140776c145b3c810cab19ab206883b`. Toolchain Arduino CLI 1.6.0, Espressif Arduino core 3.3.12, partition `min_spiffs`.
- OTA ESP32-C3: `CT-v1.0.0_ScalePrinter-vdev_ESP32-C3_514cf43f.bin`, 1,356,528 bytes, SHA-256 `765d41ff5b4d3a88d482b59e0d7517de29de42e8c1b7e651b842d465e9598a66`.
- OTA Classic ESP32: `CT-v1.0.0_ScalePrinter-vdev_ESP32_514cf43f.bin`, 1,256,784 bytes, SHA-256 `9f440d444329bf3129f67b2d2230f98fe507e94561f5eac9d45ccd330523b83a`.
- Source ZIP: `CT-v1.0.0_ScalePrinter-vdev_SOURCE_514cf43f.zip`, 289,880 bytes, SHA-256 `9ad7e5bfdaec06869cd8c0b94f1f66fe0b1cbbe16543c1ebfec5036a17346e55`.
- Manifest SHA-256: `d96e087ce6e565c8add6d340883db4fead663648c12e4667023a4490a82fc370`.
- This is a verified PR-branch development delivery, not a main/release build. Do not distribute it as the final main build.
- PR #6 has no workflow run on its exact head because the existing PR base filters did not include its base branch at the time. Its diff is limited to two workflow branch-filter edits and the RS operating-mode contract/STATUS documentation; it changes no firmware source. Targeted validation must cover workflow YAML/filter correctness and documentation consistency. Downstream PR #7/#8/#10 exact-head CI provides integration coverage after their changes.
- Physical CAS PR-II REQUEST, browser refresh/profile save, HPRT HD600 and integrated runtime heap/largest-block/stack/CPU remain separate and unverified by CI.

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


## Reproducible build delivery — CI verified (2026-12-14)

- Implementation branch `feat/reproducible-build-delivery`, PR [#10](https://github.com/igor365days/ScalePrinter/pull/10), based on PR #8 branch `fix/profile-editor-auto-framing`. PR #10 remains Draft/open/unmerged.
- Validated head: `5a64d43e31e81c41ae44401e6b228a7920783e18`.
- Native tests including the packaging regression: **PASS**, [run 49295536837](https://github.com/igor365days/ScalePrinter/actions/runs/49295536837).
- Integrated build and package job: **PASS** for ESP32-C3 and Classic ESP32, [run 49295537216](https://github.com/igor365days/ScalePrinter/actions/runs/49295537216).
- Final Actions delivery artifact ID `16754144190`, name `ScalePrinter-delivery-CT-v1.0.0-APP-vdev-5a64d43e31e81c41ae44401e6b228a7920783e18`, expires 2026-12-28. Outer artifact SHA-256: `41ed3451ba8ba43aa3d63f569ad5e3c93eee6212eb17791b7d31ca62b1efaaa0`.
- Exact source pair: CT v1.0.0 `a3d1a04750645f57495f899e94c1abcf6bb525f2`; ScalePrinter `5a64d43e31e81c41ae44401e6b228a7920783e18`, version `dev` (no application version source exists).
- OTA ESP32-C3: `CT-v1.0.0_ScalePrinter-vdev_ESP32-C3_5a64d43e.bin`, 1,356,528 bytes, SHA-256 `93cd790b6cdbe3d28ce713bb05c192b70e00acd2e82dba92164e80417d7c59e9`.
- OTA Classic ESP32: `CT-v1.0.0_ScalePrinter-vdev_ESP32_5a64d43e.bin`, 1,256,784 bytes, SHA-256 `b2cafdbebb6963b9c8e20f3677542bb752c076479e6e9d35990b4f4c1136c480`.
- Common source archive: `CT-v1.0.0_ScalePrinter-vdev_SOURCE_5a64d43e.zip`, 286,927 bytes, SHA-256 `31dc2d24c9a0dbcfdd052e4a24f2be82e119f630ff1c2b370d7c8d3c7d443cb9`.
- Independent verification completed: SHA256SUMS recomputed for both OTA images, source ZIP and manifest; source archive hash and ZIP integrity checked; exact CT/ScalePrinter source trees, policy, workflow, packaging script, generated `ct_build_info.h`, manifest and rebuild instructions confirmed present.
- An earlier interim run labeled CT as `dev`; do not use its artifact. The final run above correctly records CT v1.0.0.
- CI confirms compilation and packaging only. Physical CAS PR-II REQUEST, browser refresh, HPRT HD600 and runtime heap/stack/CPU validation remain outstanding.


## Delivery workflow authoritative state — 2026-12-14

- ScalePrinter main: `6d55fd1de296824d30765ef8ad7d830d53ae48b8`; CT main: `2e17a4e43e149bdbd663978d5d93ca68a837fd1b`.
- PR #9 is merged; it introduced `docs/BUILD_ARTIFACT_DELIVERY.md` into main.
- PR #10 remains open/Draft, based on PR #8 branch `fix/profile-editor-auto-framing` at `f1e5598faa2f457279296a4bb9bde889194eb2e0`; head `909daf938d62362d506c5c7e284d718f065ad08d`. It contains the reproducible delivery workflow and packager, plus prior stacked application changes via PR #8.
- CI for PR #10 exact head: native tests PASS [49296655172](https://github.com/igor365days/ScalePrinter/actions/runs/49296655172); integration + package job PASS on ESP32-C3 and Classic ESP32 [49296655234](https://github.com/igor365days/ScalePrinter/actions/runs/49296655234), run #37.
- Complete artifact ID `16754378082`, expires 2026-12-28; outer archive SHA-256 `29fece97d9e0e091204f29437eb2d2c6ce056fe8df520281e4972b057aa409f6`.
- Independent verification was performed from downloaded artifact: ZIP integrity PASS; both OTA images and nested source ZIP are non-empty; nested source ZIP integrity PASS; source trees and generated `ct_build_info.h` correspond to manifest source SHAs; firmware/source/manifest SHA256SUMS recompute successfully.
- OTA filenames: `CT-v1.0.0_ScalePrinter-vdev_ESP32-C3_909daf93.bin` and `CT-v1.0.0_ScalePrinter-vdev_ESP32_909daf93.bin`. They are Arduino `.ino.bin` application images, not merged full-flash images.
- CT source: v1.0.0, `a3d1a04750645f57495f899e94c1abcf6bb525f2`. ScalePrinter source: dev, `909daf938d62362d506c5c7e284d718f065ad08d` (no authoritative APP version source).
- Toolchain: Arduino CLI 1.6.0, Espressif Arduino core 3.3.12, `min_spiffs`, FQBNs in manifest.
- Compile-time Flash/RAM for this delivery must be taken from artifact diagnostics; runtime heap/stack/CPU is not measured by this build.
- This completed delivery is from a PR branch, not main. Do not call it a main/release build or deliver it as a main update. Do not merge any PR without explicit user approval.
