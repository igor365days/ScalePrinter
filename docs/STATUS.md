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


## REQUEST mode selection follow-up — 2026-12-15

- User requirement: selecting «По запросу» must configure all required protocol settings automatically; users must not need to understand or edit Parser/Framing.
- Branch: `fix/request-mode-selection` (based on current `main`).
- Profile editor now keeps REQUEST selectable and automatically selects PR-II parser + PR-II 15-byte framing when REQUEST is selected. APPLICATION profile-update logic independently normalizes these dependencies, so stale browser/parser values cannot silently downgrade REQUEST to STABLE.
- Added native regression assertions for a REQUEST update submitted with a non-PR-II parser and stable framing; expected committed profile is REQUEST + PR-II + PR-II 15-byte framing.
- Native/integration CI and physical Classic ESP32 save/reload verification are pending. This is not yet a confirmed hardware fix.


## REQUEST profile persistence round-trip test — 2026-12-15

- Added a native full repository-cycle regression to `tests/native/scaleprinter_config_test.cpp`: REQUEST update with incompatible incoming parser/framing, CT Storage interface write, inactive-bank readback/CRC verification, active-marker commit, simulated reboot, reload, and assertions for `mode=REQUEST`, `parser=PRII`, `framing=PRII_REQUEST_15_BYTE`.
- Added a failed active-marker write case; reload must retain the previously committed bank and its original profile.
- This uses an in-memory fake for the CT Storage interface. It verifies APPLICATION serialization/repository behavior, not the physical NVS driver or flash persistence.
- Test commit: `3926ba44ce8cc24fb2f26b6cbef0365f2508003d`. CI for this exact commit is not yet recorded; earlier PR #11 CI runs apply only to head `44e6dd96952756f4e8bf3d489914226ed1ac21d3`.
- Physical Classic ESP32 save/reboot/reload remains required. The CT status page already exposes APPLICATION task stack high-water; inspect it before and after the profile update. The worker stack is 4096 bytes and `saveProfiles()` has a 1376-byte scratch buffer, so stack margin must be measured rather than assumed.
- Defect remains open until exact-head CI and physical NVS persistence are confirmed.


## Confirmed platform-specific REQUEST persistence failure — 2026-12-15

- Physical/user-reported result: ESP32-C3 changes and retains the selected REQUEST mode; Classic ESP32 does not retain the selected REQUEST mode.
- This narrows the open defect to a Classic ESP32-specific execution/storage path or target-specific firmware/runtime difference. It is not evidence that the shared profile editor/repository logic is fully correct on hardware.
- The native persistence round-trip test uses a fake CT Storage backend. It cannot validate the concrete Preferences/NVS implementation, flash partition state, or Classic ESP32 runtime behavior.
- Previous CI PASS evidence is for earlier branch HEAD 44e6dd96952756f4e8bf3d489914226ed1ac21d3; exact current HEAD CI is still pending.
- Next diagnostic must identify the failing boundary on Classic ESP32: whether the update action reaches the APPLICATION worker; whether profileEditorUpdate() produces REQUEST + PRII + 15-byte framing; whether saveProfiles() is entered and returns success; which CT storage operation fails (inactive-bank write, readback, or active marker); and what loadProfiles() returns after reboot.
- Do not change protocol, NVS key names, storage format, or CT API speculatively. Add bounded stage/error diagnostics and a Classic-target regression only after the failure point is isolated.
- ESP32-C3 remains the positive hardware control; run the same diagnostic sequence on both targets and compare stage results.


## REQUEST mode UI and persistence diagnostics — 2026-12-15

- The profile editor no longer exposes internal parser selection. The selected profile's parser is retained as a hidden application value; selecting «По запросу» forces the internal PR-II implementation and its request framing.
- Profile cards no longer display parser/framing identifiers or numeric mode values. They display the user-facing mode name and serial speed.
- The UI regression test now asserts that parser/framing are not exposed and that REQUEST resolves its internal settings automatically.
- The profile repository now returns an optional failure stage. saveProfiles() emits one bounded serial diagnostic identifying serialization, inactive-bank write, readback, CRC verification, or active-marker failure.
- This diagnostic does not itself establish the Classic ESP32 failure stage. Exact-head native/integrated CI and physical Classic ESP32 save/power-cycle validation remain required.
- No CT implementation, NVS key, storage format, UART sequence, or scale protocol was changed.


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

## REQUEST mode implementation CI — 2026-12-15

- Code under test: APPLICATION SHA `5d911cf0e606fdb9bd67bd2a228700a4881064c4`; CT SHA `a3d1a04750645f57495f899e94c1abcf6bb525f2` (CT v1.0.0).
- Native tests: PASS, run `49523063759`.
- Integrated firmware compile: PASS for Classic ESP32 and ESP32-C3, run `49523063643`.
- Compile-time resources: Classic ESP32 Flash 1,256,352 B (63%), static RAM 64,216 B (19%); ESP32-C3 Flash 1,356,123 B (68%), static RAM 54,608 B (16%). These are build reports, not runtime measurements.
- OTA application images were extracted from exact-head CI artifacts: Classic artifact `16869702365`; ESP32-C3 artifact `16871140138`. Artifacts expire 2026-12-29. SHA-256 values are recorded in the delivered manifest/checksum file.
- The current integration workflow does not create the required complete CT + ScalePrinter source archive. Therefore the firmware delivery set is partial development output, not a complete delivery package.
- Physical Classic ESP32 REQUEST persistence after power cycle remains unverified. Install the Classic image, select «По запросу», save, power-cycle, and verify that REQUEST remains selected. Record the serial `PROFILE_SAVE_FAILED stage=...` diagnostic if saving fails.

- Follow-up resource mitigation: moved the bounded profile serialization scratch buffer out of the 4 KB APPLICATION worker stack into one shared static APPLICATION buffer. Load/save are sequential in the APPLICATION lifecycle; reset cleanup retains its separate local buffer. This adds 1,376 B static RAM and reduces peak worker-stack demand. Exact-head validation completed on APPLICATION `b5d293425838972eef2966f02aa38098ff767473`: native tests PASS (run `49524160043`), integrated Classic ESP32 + ESP32-C3 builds PASS (run `49524160159`). The bounded scratch-buffer placement is included in these builds.



## Final REQUEST mode CI and complete development package — 2026-12-15

- Final tested APPLICATION SHA: `b5d293425838972eef2966f02aa38098ff767473`; CT SHA: `a3d1a04750645f57495f899e94c1abcf6bb525f2`.
- Native tests PASS: run `49524160043`. Integrated firmware compile PASS for Classic ESP32 and ESP32-C3: run `49524160159`.
- Exact CI artifacts: Classic firmware `16870731456`; ESP32-C3 firmware `16871181093`; complete CT + ScalePrinter source archive `16869703244`. Expire 2026-12-29.
- Final compile-time resources after moving the 1,376-byte scratch buffer to static storage: Classic ESP32 Flash 1,256,196 B (63%), static RAM 65,592 B (20%); ESP32-C3 Flash 1,355,979 B (68%), static RAM 55,984 B (17%).
- The source archive includes both repositories and a manifest with exact SHAs, toolchain, partition scheme and target FQBNs. The user-facing development package contains both OTA binaries, source ZIP, manifest, resource profiles and independently verified SHA-256 checksums.
- Physical Classic ESP32 REQUEST save/power-cycle/reload remains the only required user validation for the reported persistence defect. Do not close the defect until this succeeds.

## REQUEST read button on profile page — 2026-12-15

- User physically confirmed REQUEST mode persistence on both Classic ESP32 and ESP32-C3.
- New user test found that pressing «Считать вес» on `/scale-profiles` produced no visible result. Root cause: this page used the generic profile-action handler, which reloads the page immediately after the `scale-read` action is accepted instead of waiting for the scale response. The separate `/application` page has its own request polling UI; it does not fix the profile page button.
- Replaced the profile-page button's generic action binding with a dedicated handler. It now submits `scale-read`, polls `/application/weight-status` for up to 12 seconds, and displays the returned weight plus ACK/frame/timeout/error status without reloading.
- Added `tests/native/test_profile_request_button.js` and included it in native CI. Exact-head native and both-target integration CI are required before delivery.
- No UART command sequence, parser, frame format, CT API or storage format changed.


## REQUEST protocol trace on profile page — 2026-12-15

- Implemented a bounded 384-byte APPLICATION-owned ring log, enabled only by the CAS PR-II REQUEST path. It records actual commonUartWrite() return counts for 0x05 and 0x11, every byte returned by commonUartRead(), recognized ACK 0x06, state transitions, frame validation result/weight, UART read/write failures, and phase-specific timeout.
- /application/weight-status publishes the trace through the existing endpoint. The /scale-profiles page displays it in a fixed-height scrollable field and retains the latest bounded history; no additional endpoint, controller task, timer, polling loop, or dependency was added.
- The STABLE receive path and CT implementation/API were not changed. UART access remains through CT logical UART functions.
- Native UI assertions cover log presence, TX/RX/ACK capture wiring, and rendering. Exact-head native and Classic ESP32 + ESP32-C3 integration CI are pending; physical REQUEST exchange remains to be verified.
- Memory cost: 384 B fixed APPLICATION trace storage plus 384 B in the worker-to-HTTP snapshot. No heap allocation. The snapshot is populated directly to avoid adding a 384-byte local object to the 4 KB APPLICATION worker stack.

## REQUEST read button follow-up — CI status (2026-12-15)

- APPLICATION branch head: `e0f64d37c81f4e9c2fadcbae1b667c7fffd1fa98`.
- Native tests including the new profile-page REQUEST button regression: PASS, run `49528665620`.
- Integrated Classic ESP32 + ESP32-C3 build: run `49528665670` is still in progress at the Espressif Arduino core installation step. No compile result is available yet.
- Physical validation of the corrected `/scale-profiles` button is pending. The previous user-confirmed REQUEST persistence on both boards remains valid.

## REQUEST mode: physical failure confirmed on both targets — 2026-12-15

- User tested the main `/application` page on Classic ESP32 and ESP32-C3: pressing «Считать вес» enters wait state, no weight is received, then the UI returns to its idle message. Stable-weight mode continues to work on both targets.
- This is distinct from the now-confirmed REQUEST profile persistence issue and distinct from the `/scale-profiles` button binding. The main-page button already has a dedicated `scale-read` action and polls the request-state endpoint.
- Repository protocol notes explicitly state that the physical CAS PR-II REQUEST command/response exchange has not yet been validated on hardware. Existing native tests simulate ACK `0x06` and a synthetic 15-byte response; integration CI only compiles firmware. Do not treat those as physical protocol proof.
- Added phase-specific timeout diagnostics: distinguish no ACK after the initial request from ACK received but no response frame after the follow-up command. The UI retains the terminal result instead of overwriting it with the generic idle text, and shows RX byte count and last received byte.
- Added native coverage for both timeout phases. Native CI PASS on exact application commit `b95b2830daf6875f95a289cdc62dbe2c4e2e6fae`; integrated Classic ESP32 + ESP32-C3 build is running (`49531987417`).
- The next physical observation on this diagnostic build will identify whether the scale does not acknowledge the request or acknowledges but sends a frame that is not being accepted. Also verify that the physical scale itself is configured for request transmission; the application setting alone does not switch the scale's own operating mode.
- No UART pins, baud rate, parity, stop bits, command bytes, parser, frame format, or CT API were changed in this diagnostic iteration.

## REQUEST diagnostics build — CI and package (2026-12-15)

- Diagnostic code SHA: `b95b2830daf6875f95a289cdc62dbe2c4e2e6fae`; CT SHA: `a3d1a04750645f57495f899e94c1abcf6bb525f2`.
- Native tests including both REQUEST timeout-phase assertions and UI diagnostics: PASS, run `49531987408`.
- Integrated firmware compile: PASS for Classic ESP32 and ESP32-C3, run `49531987417`.
- Compile-time resource profiles: Classic ESP32 Flash 1,259,920 B (64%), static RAM 65,600 B (20%); ESP32-C3 Flash 1,359,773 B (69%), static RAM 56,000 B (17%).
- Diagnostic package: `ScalePrinter-REQUEST-DIAGNOSTIC-49531987417.zip`; includes both OTA application binaries, exact CT + ScalePrinter source archive, manifest, README and SHA256SUMS. SHA-256 of complete bundle: `3ddb95fe4f1da13b28f03af9abcdc7a575ee2d7f7bc28856713622b5926fd4ee`.
- The physical REQUEST exchange is not yet fixed or verified. The package retains failure phase and RX diagnostics so the next hardware run identifies whether the initial ACK is missing or the response frame is missing after ACK. Physical scale mode must also be set to request; application profile selection does not reconfigure the scale itself.

## CAS PR-II REQUEST protocol conformance review — 2026-12-15

Scope explicitly limited to REQUEST. The stable-weight mode is a known-good path and must not be changed; continuous transmission is out of scope.

Source review against the user's experimentally confirmed exchange:
- Controller sends one byte `0x05`; state machine waits for the exact `0x06` ACK.
- Only after ACK, APPLICATION sends one byte `0x11`; the request state machine then accepts a fixed 15-byte response.
- Frame validation checks `01 02`, status `S/U`, seven-byte ASCII weight, `kg`, one uninterpreted byte at offset 12, and `03 04`. The unknown byte is deliberately not assigned meaning.
- REQUEST UART access uses CT's logical UART API; no direct Arduino Serial access or changes to CT were made.
- Retry after COMPLETE/TIMEOUT/ERROR is supported; a new transaction drains stale RX bytes before sending the next `0x05`.
- The exact command bytes are now named protocol constants and asserted in native tests.

Conformance defect found and corrected:
- The 15-byte frame parser rejected a leading minus sign and values below zero, despite the documented REQUEST capture containing `-0.001` with status `S`.
- Parser now accepts a single leading minus in the seven-character field, retains decimal point/comma handling and padding validation, and bounds the value symmetrically to ±9999.999 kg.
- Added parser-level and full REQUEST state-machine regression tests for `-0.001`; malformed sign placement remains rejected.

CI:
- Native suite passed on intermediate source HEAD `a971a915d8adb4591e2d1244fb962a6a457e9885` (run `49534282595`).
- Integrated Classic ESP32 + ESP32-C3 build for that intermediate HEAD was still running at the time of this note; final command-constant commits require their own exact-HEAD CI confirmation.
- This is source-level protocol conformance, not physical confirmation of the scale's response. No stable-mode implementation or continuous mode was changed.


## REQUEST protocol trace — validated development build (2026-12-15)

- Firmware source revisions: ScalePrinter APPLICATION `e4c54bbb2e90063d51c7405be3fa87aa21269b22`; CT `a3d1a04750645f57495f899e94c1abcf6bb525f2` (v1.0.0).
- Native tests PASS: run `49538003382`.
- Integrated firmware compile PASS for Classic ESP32 and ESP32-C3: run `49538003435`.
- Exact-head CI artifacts: Classic ESP32 `16878767074`; ESP32-C3 `16879211285`; complete CT + ScalePrinter source archive `16878046894`. Artifacts expire 2026-12-29.
- Compile-time resources: Classic ESP32 Flash 1,261,868 B (64%), static RAM 66,376 B (20%); ESP32-C3 Flash 1,361,741 B (69%), static RAM 56,776 B (17%).
- Development package: `ScalePrinter-REQUEST-TRACE-e4c54bbb.zip`; SHA-256 `887fc49276ac87e478c7330d1d1c515f9010531cd91c299bd013512ffb8ae6f4`. Contains both OTA application images, exact source archive, manifest, resource profiles and SHA256SUMS.
- The build is from open PR #11 and is not a stable release. Physical CAS PR-II REQUEST exchange remains pending; CI proves native tests and compilation only.


## Profile mode runtime reacquisition — 2026-12-15

- User confirmed that both STABLE and REQUEST work on Classic ESP32, but a profile mode change appeared to require controller reboot.
- Rechecked the full CT web-action path: HTTP only submits a bounded mailbox command; appHandleWebAction() is invoked by the persistent APPLICATION worker. UART stop/release, profile save, config application and reacquisition therefore execute in the intended worker context. No CT change is required.
- Found a recovery gap in the profile action: UART reacquisition was conditional on the pre-edit uartReady snapshot. If UART was already unavailable/stale before the profile save, a successful supported profile save could leave the APPLICATION without a UART until reboot.
- Changed profile handling to always call startUart() after a supported saved configuration, whether or not UART was ready before the edit. Acquire failure is reported as FAULTED / ERROR_UART_ACQUIRE and the action returns failure; success reports RUNNING.
- Files: applications/scaleprinter/ct_application_binding.h; regression assertion in tests/native/test_profile_request_button.js.
- Exact code/test HEAD: d9a0c6420db71db224e65cf9d8a0fd88423bc227.
- Native tests PASS: run 49545123789.
- Integrated CT v1.0.0 firmware compile PASS for Classic ESP32 and ESP32-C3: run 49545123230.
- This targeted recovery improvement does not yet prove the user's observed mode-switch case is fixed on hardware. Physical test required: switch STABLE → REQUEST, verify REQUEST exchange without reboot; then REQUEST → STABLE, verify stable weight updates without reboot.
- No CT source/API, UART pins/settings, scale protocol sequence, NVS format, task, timer or dependency changed. PR #11 remains open and unmerged.
