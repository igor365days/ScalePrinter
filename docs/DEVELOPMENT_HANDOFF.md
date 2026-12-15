# ScalePrinter — DEVELOPMENT HANDOFF

Updated: 2026-12-14. GitHub is authoritative; this document is a continuation aid, not a substitute for checking GitHub.

## A. Project context

ScalePrinter is an APPLICATION in the ecosystem:

`ESP32 hardware → CT (COMMON) → ScalePrinter APPLICATION`

CT owns controller lifecycle, networking/Wi-Fi, HTTP/auth, physical UART/GPIO, generic TCP, storage, OTA and system diagnostics. ScalePrinter owns scale profiles/protocol interpretation, product catalog/import, label templates, print commands/ZPL, HPRT application behavior and application UI/routes. The current composition supports one selected APPLICATION; do not build a multi-app dispatcher.

Key references:
- [ScalePrinter README](../README.md)
- [Current project STATUS](STATUS.md)
- [RS operating contract](SCALE_RS_OPERATING_MODES.md)
- [CT README](https://github.com/igor365days/CT/blob/main/README.md)
- [CT STATUS](https://github.com/igor365days/CT/blob/main/docs/STATUS.md)
- [CT release policy](https://github.com/igor365days/CT/blob/main/docs/RELEASING.md)

## B. Current GitHub state (checked 2026-12-14)

Repositories:
- ScalePrinter `main`: `168acd2f640ce86c2edde604a679861f81f68158`.
- CT `main`: `2e17a4e43e149bdbd663978d5d93ca68a837fd1b`.
- Integration CT dependency: release `v1.0.0`, exact SHA `a3d1a04750645f57495f899e94c1abcf6bb525f2`.

ScalePrinter stacked PR chain (all open, none merged):
1. [PR #4](https://github.com/igor365days/ScalePrinter/pull/4), branch `chore/align-scalepinter-with-ct-platform`, base `main`, head `d2813ea...`.
2. [PR #5](https://github.com/igor365days/ScalePrinter/pull/5), branch `fix/weight-ui-refresh`, base PR #4, head `a7830e4...`, Draft.
3. [PR #6](https://github.com/igor365days/ScalePrinter/pull/6), branch `docs/scale-rs-operating-modes`, base PR #5, head `473f982...`.
4. [PR #7](https://github.com/igor365days/ScalePrinter/pull/7), branch `fix/prii-request-zero-reading`, base PR #6, Draft.

PR #7 code/test head: `ac9a7739a11e26b2e8657fdac38cda0ec0436487`. Documentation commits on the same branch: STATUS refresh `44f2c3eb21dac279bbe332c11fbab1c0e866802a`, handoff addition `e594af77c50cbf7b22a34c7c80aa08bcbc0f061d`, CI/artifact STATUS refresh `eb603f88eeb1e03a3ac9fcf0c14428157f9c7850`, PR-head clarification `e94c5cfc7dc06db16734dd4b0a4110d0ec0dda6b`, and live-PR-state clarification `fae5382b1795c38766226315f579652ce29e4842`. These are documentation-only commits after the code/test head. Always query the live branch HEAD before continuing. ScalePrinter Issue #3 is open. CT Issues #5 (release follow-up record) and #8 (standalone APPLICATION lifecycle follow-up) are open; they are not blockers for ScalePrinter integration with CT v1.0.0.

## C. Completed work and verification

Implemented on the PR chain:
- CT v1.0.0 immutable SHA pin and APPLICATION-owned integration workflow for ESP32-C3 and Classic ESP32.
- Browser weight page no-store behavior and 5-second AbortController deadline while preserving the existing 1-second retry cycle.
- Two allowed scale modes only: `STABLE` and PR-II `REQUEST`; legacy `CONTINUOUS` enum value remains reserved but is rejected.
- Existing PR-II request sequence preserved: `0x05` → wait ACK `0x06` → `0x11` → receive/parse 15-byte response.
- A valid 15-byte response may contain a real zero reading. No packet, malformed frame or timeout must not synthesize a new reading.
- Automatic printing remains limited to stable nonzero measurements.
- Native tests now include request progression, zero/nonzero response, timeout and millis wraparound, malformed frame, and retry re-arm after TIMEOUT/ERROR.

Verification:
- Native tests on code/test head `ac9a7739...`: PASS, [run 49276726984](https://github.com/igor365days/ScalePrinter/actions/runs/49276726984).
- Integration run for that head: **PASS** on ESP32-C3 and Classic ESP32, [run 49276727016](https://github.com/igor365days/ScalePrinter/actions/runs/49276727016).
- Previous code head `2987121c...` had native PASS [49271328516](https://github.com/igor365days/ScalePrinter/actions/runs/49271328516) and integration PASS for both targets [49271328422](https://github.com/igor365days/ScalePrinter/actions/runs/49271328422).

Firmware files were extracted from exact-head artifacts of run 49276727016 for code head `ac9a7739a11e26b2e8657fdac38cda0ec0436487`. These are development/PR artifacts, not stable releases. The package contains app-only and merged 4 MiB images, bootloader and partition components for both targets, resource profiles and SHA-256 checksums. Artifact IDs: C3 `16744939368`; Classic `16745351504`; expiration 2026-12-28.

## D. Unfinished work, defects and limits

- Physical CAS PR-II REQUEST-mode validation: not yet performed/confirmed. Required cases: nonzero response, actual zero response if the scale sends it, no response/timeout, and second manual request after TIMEOUT/ERROR.
- Physical browser live-weight refresh check: pending.
- Physical HPRT HD600 test: pending.
- Full scale profiles/catalog/import/template/backup/rollback/reboot recovery checklist: pending.
- Integrated runtime heap, minimum free heap, largest free block, stack high-water and CPU: not measured.
- CI compile/native tests do not establish physical hardware behavior.
- Existing compiler warnings: deprecated volatile increments (four in CT, two in ScalePrinter); not fixed in this scope.
- ScalePrinter main STATUS was stale. Updated STATUS and this handoff are currently on the PR #7 branch, not yet on main. CT STATUS also needs a small main-SHA refresh to reflect CT main `2e17a4e...`.

Hardware/protocol facts not to change without reproducible evidence:
- CAS PR-II + ESP32-C3 SuperMini + MAX3232: MAX3232 TXD→GPIO4 (UART RX), RXD→GPIO3 (UART TX), 9600 baud, 8N1, no flow control.
- In PR-II STABLE mode, zero→stable nonzero sends; nonzero→nonzero and nonzero→zero may send nothing; subsequent zero→nonzero sends again. No packet is not zero/removal.
- HPRT HD600 uses TCP port 9100/ZPL-II and three separate sessions: PRODUCT_NAME.ZPL, close; WORKING.ZPL, close; call forms FN1–FN6, close. Preserve UTF-8→CP1251, geometry and FN mapping.

## E. Next actions

1. Recheck current PR #7 head and finish CI run 49276727016. If both integration jobs succeed, download artifacts for the exact current code head, extract firmware images, verify file sizes and SHA-256, and update STATUS/HANDOFF with artifact IDs and expiry.
2. Update PR #7 description to include retry tests and final CI results.
3. Review request UI action lifecycle and verify reissue after TIMEOUT/ERROR at application level; extend native tests only if a real gap is found.
4. Physically test PR-II REQUEST mode and browser refresh; record exact setup and observed outcomes.
5. Execute catalog/template/import/recovery tests and physical HPRT test.
6. Measure integrated runtime resources on both targets.
7. After the stacked PR chain is reviewed and merged with explicit user approval, define/publish a versioned ScalePrinter firmware release with exact CT/Application SHAs, metadata and checksums. Do not tag an unmerged stacked branch.

## F. Rules for continuation

New chat procedure:
1. Read this file first.
2. Read ScalePrinter `docs/STATUS.md` and CT `docs/STATUS.md`.
3. Query GitHub for current main/branch SHAs, PRs, Issues, CI and artifacts.
4. Compare GitHub state with this handoff; GitHub wins. Update docs if they diverge.
5. Continue from the first unfinished item above; do not repeat completed research.

Do not:
- merge any PR without explicit user approval;
- rewrite main history;
- duplicate CT mechanisms in ScalePrinter;
- change verified scale/printer command sequences, UART settings, parsers, print rules, ZPL geometry or storage formats without evidence;
- add unnecessary tasks, timers, polling, dynamic buffers or dependencies;
- conflate native tests, firmware compile, integration CI, runtime measurement and physical validation.

Before ending a substantial iteration, save code/docs/tests to GitHub, refresh STATUS and this handoff, record exact commits and CI runs, state limitations, and leave a concrete next action.


## Continuation update — manual PR-II request UI (2026-12-14)

- User identified that the main `/application` page had no visible request control although the PR-II REQUEST state machine and `scale-read` APPLICATION action already existed.
- Added a button on the current-weight card only when the selected profile mode is REQUEST. It submits the existing `scale-read` action, then reads `/application/weight-status` until COMPLETE/TIMEOUT/ERROR; terminal UI messages are explicit and the button is re-enabled for retry.
- Weight-status JSON now exposes request mode and state. State values follow `ScaleRequestState`: IDLE=0, WAIT_ACK=1, SEND_REQUEST=2, WAIT_FRAME=3, COMPLETE=4, TIMEOUT=5, ERROR=6.
- Polling is browser-side and bounded to 12 seconds for the explicit user request; no controller task/timer, protocol change, CT change, or additional dependency.
- Changed `applications/scaleprinter/ct_application_binding.h` and `tests/native/test_weight_ui_refresh.js` on PR #7 branch. UI regression assertions cover button presence, action wiring, TIMEOUT and ERROR handling.
- Latest code commit: see live PR #7 head. CI and hardware tests must be rechecked; physical CAS PR-II REQUEST test remains pending.


## Continuation update — CI and firmware after request button (2026-12-14)

- Live PR #7 head is `97c063cd2287a2a072de76f57a2fd911017b487c`, branch `fix/prii-request-zero-reading`, base PR #6 branch `docs/scale-rs-operating-modes`. PR remains open/Draft/unmerged.
- Native tests PASS: run `49285882701`.
- CT v1.0.0 + ScalePrinter integration PASS on ESP32-C3 and Classic ESP32: run `49285882695`.
- Exact-head artifacts: C3 `16749988425`, Classic ESP32 `16751251906`, expire 2026-12-28. Source pair: APPLICATION `97c063cd2287a2a072de76f57a2fd911017b487c`, CT `a3d1a04750645f57495f899e94c1abcf6bb525f2`.
- Compile-time resource profile: C3 Flash 1,355,737 B (68%), Static RAM 54,608 B (16%); Classic Flash 1,256,000 B (63%), Static RAM 64,216 B (19%). Runtime heap/largest block/stack/CPU remain unmeasured.
- Local firmware package `/mnt/data/ScalePrinter-firmware-PR7-97c063cd.zip`, SHA-256 `3ae77493e90f978b34099e906974fcc527cfe2c1114dbb264535f98162e5e99b`; includes app-only and merged 4 MiB images, bootloader, partition tables, compile logs, resource profiles and SHA256SUMS. Development build only, not a stable release.
- Current next work: inspect and improve the application-level request UI test coverage if warranted; physical PR-II REQUEST validation remains required. Then physical live-weight refresh, HPRT HD600, full application recovery checklist and runtime resource measurements.


## Continuation update — profile editor usability follow-up (2026-12-14)

The user tested PR-II REQUEST configuration and correctly identified the previous editor as non-user-friendly: it exposed an internal framing selector and allowed an invalid mode/framing combination. The previous «Операция не выполнена» message did not explain the cause.

Changes on `fix/profile-editor-auto-framing` (stacked on `fix/prii-request-zero-reading`, PR #7):
- Mode labels are now «По стабилизации веса» and «По запросу».
- Frame format is no longer a user-facing selector; it is submitted as a hidden field.
- Changing mode selects compatible framing automatically: PR-II REQUEST → PR-II 15-byte; PR-II STABLE → CRLF three lines; non-PR-II stable → CRLF line.
- REQUEST option is disabled for non-PR-II parsers; switching parser away from PR-II falls back to STABLE.
- Native UI regression assertions added. Workflow PR base filters include PR #7 branch so native and both-target integration CI can run on the follow-up PR.
- CI has not yet been observed for this new branch. Do not claim the change validated until native and integration runs pass.
- No CT code, public API, UART sequence, parser behavior, storage format, task, timer, polling or dependency changed.

Next: open/review PR #8 against PR #7 branch, verify native and ESP32-C3/Classic ESP32 integration CI, then continue with physical PR-II REQUEST tests. Do not merge without explicit approval.


## Profile editor UX follow-up — CI completed (2026-12-14)

Final source HEAD: `e9162446a78dc5468a30314138b9e50955a9f2ef`, branch `fix/profile-editor-auto-framing`, stacked PR #8 on PR #7.

CI:
- Native tests PASS: run `49291242181` (#50).
- Integrated CT v1.0.0 firmware compile PASS for ESP32-C3 and Classic ESP32: run `49291242318` (#26).
- Initial integration run #25 failed at C++ compilation due to a quote in an inline JS selector; changed selector to unquoted attribute value and reran. Final run #26 passes both targets.

Resource profiles:
- ESP32-C3 Flash 1,356,379 B (68%); Static RAM 54,608 B (16%).
- Classic ESP32 Flash 1,256,640 B (63%); Static RAM 64,216 B (19%).
- Artifacts: ESP32-C3 `16752499559`, Classic ESP32 `16753803078`, expire 2026-12-28.
- CT SHA: `a3d1a04750645f57495f899e94c1abcf6bb525f2`.

Next:
1. If needed, retrieve the matching firmware artifacts from run #26; they are development artifacts, not a stable release.
2. User should validate the profile page: PR-II REQUEST selection, automatic 15-byte framing, save and reload persistence, STABLE selection, and mode change behavior. Confirm visible format selector is absent.
3. Perform physical CAS PR-II REQUEST tests (valid nonzero, actual zero if transmitted, no response/timeout, retry after timeout/error).
4. Measure runtime heap/minimum/largest free block/stack high-water/CPU on both targets.
5. Physical HPRT HD600 testing remains outstanding.

Do not merge PR #8 or any stacked PR without explicit user approval. Firmware compilation is not hardware validation.


## Continuation update — reproducible build delivery automation (2026-12-14)

### Authoritative repository state

- ScalePrinter `main`: `6d55fd1de296824d30765ef8ad7d830d53ae48b8`; PR #9 merged.
- CT `main`: `2e17a4e43e149bdbd663978d5d93ca68a837fd1b`.
- CT integration baseline: tag `v1.0.0`, exact SHA `a3d1a04750645f57495f899e94c1abcf6bb525f2`.
- PR #4–#8 remain open/unmerged. PR #8 is `fix/profile-editor-auto-framing` at head `f1e5598faa2f457279296a4bb9bde889194eb2e0`, based on PR #7 branch `fix/prii-request-zero-reading`.
- PR #8 exact-head CI: native PASS [49291942781](https://github.com/igor365days/ScalePrinter/actions/runs/49291942781); integration PASS on both targets [49291942940](https://github.com/igor365days/ScalePrinter/actions/runs/49291942940). Generic artifacts: C3 `16753308272`, Classic ESP32 `16754070105`, expiry 2026-12-28. These are not the new standardized delivery package.
- CT v1.0.0 and ScalePrinter source versions: no ScalePrinter product-version source exists; use explicit `dev` until a real version source is introduced.

### Build delivery policy

PR #9 merged the policy at [docs/BUILD_ARTIFACT_DELIVERY.md](BUILD_ARTIFACT_DELIVERY.md). Every completed distributable integration build must provide:
1. One correctly identified OTA application image per target (ESP32-C3 and Classic ESP32).
2. One ZIP containing exact CT and ScalePrinter source revisions plus integration configuration.
3. A manifest with full source SHAs, versions, toolchain, partition, CI run, targets, filenames and firmware SHA-256 values.
4. A SHA256SUMS file including both OTA binaries, source ZIP and manifest.
5. A user-facing report that distinguishes CI compile from physical validation.

Do not mislabel Arduino merged/full-flash images as OTA application images. Current integration uses CT v1.0.0, Arduino ESP32 core 3.3.12 and `min_spiffs`.

### Current implementation branch

- Branch: `feat/reproducible-build-delivery`.
- Base: PR #8 branch `fix/profile-editor-auto-framing`, starting head `f1e5598faa2f457279296a4bb9bde889194eb2e0`.
- Work added: packaging script `scripts/package_integration_delivery.py`, updated APPLICATION integration workflow, packaging regression test, and copies/links of the build delivery policy.
- Workflow extracts only the Arduino sketch `.ino.bin` application image after verifying exactly one candidate exists. It names files `CT-v<CT_VERSION>_ScalePrinter-v<APP_VERSION>_<BOARD>_<APP_SHA8>.bin`.
- The common source ZIP is generated from `git archive` at the exact CT and APPLICATION SHAs, not from floating branches. It includes both source trees, workflow/configuration, policy, manifest and rebuild notes.
- The package workflow validates both target inputs and exact checked-out SHAs, then publishes a single Actions artifact containing the two OTA files, source ZIP, manifest, checksums and compile/resource diagnostics.
- ScalePrinter version is currently `dev` because no authoritative application version source exists. CT version is resolved from an exact tag when available; checkout fetches tags.
- Native packaging test exercises temporary Git repositories and verifies exact source content, both firmware images, manifest, archive integrity and checksums.

### Immediate continuation tasks

1. Query the new branch head and PR #8 state before changing anything.
2. Verify the workflow YAML and packaging script on the branch; run native tests including `python3 tests/native/test_package_integration_delivery.py`.
3. Open a stacked PR targeting `fix/profile-editor-auto-framing`, not main. Confirm native and integration workflows trigger for this base branch.
4. Inspect the CI output artifact. Verify both named files are the correct OTA application binaries (not merged/full-flash), source ZIP contents match the exact CT + APPLICATION SHAs, manifest is accurate, and SHA256SUMS recomputes.
5. Fix any failures and rerun both workflows. Do not claim delivery policy automation complete until the final artifact is generated and independently checked.
6. Do not merge this PR or any existing stacked PR without explicit user approval.

### Physical validation remains separate

- CAS PR-II REQUEST: test actual nonzero response, actual zero if emitted, no-response timeout and a second request after timeout/error.
- Browser live-weight refresh and profile editor save/reload: physical/browser verification pending.
- HPRT HD600: physical print test pending.
- Runtime heap/minimum heap/largest block/stack high-water/CPU on both boards: not measured.

Preserve verified UART wiring/settings, PR-II request sequence, STABLE behavior, HPRT three-session sequence, ZPL geometry and UTF-8→CP1251 conversion. Do not add CT duplicates, firmware tasks, timers, polling or dependencies as part of artifact packaging.


## Final validation — reproducible build delivery (2026-12-14)

PR [#10](https://github.com/igor365days/ScalePrinter/pull/10) remains Draft/open/unmerged and is stacked on PR #8. Branch: `feat/reproducible-build-delivery`. Validated firmware/code head: `5a64d43e31e81c41ae44401e6b228a7920783e18`. Subsequent changes to this handoff are documentation-only; query GitHub for the live branch HEAD before continuing.

CI evidence:
- Native suite plus packaging regression: **PASS**, run [49295536837](https://github.com/igor365days/ScalePrinter/actions/runs/49295536837).
- Integrated CT + ScalePrinter build and package-delivery job: **PASS** on ESP32-C3 and Classic ESP32, run [49295537216](https://github.com/igor365days/ScalePrinter/actions/runs/49295537216).
- Final delivery artifact: ID `16754144190`, Actions artifact name `ScalePrinter-delivery-CT-v1.0.0-APP-vdev-5a64d43e31e81c41ae44401e6b228a7920783e18`, expires 2026-12-28. Outer artifact SHA-256: `41ed3451ba8ba43aa3d63f569ad5e3c93eee6212eb17791b7d31ca62b1efaaa0`.
- Build run: [49295537216](https://github.com/igor365days/ScalePrinter/actions/runs/49295537216).
- CT: v1.0.0, SHA `a3d1a04750645f57495f899e94c1abcf6bb525f2`.
- ScalePrinter: `dev`, SHA `5a64d43e31e81c41ae44401e6b228a7920783e18`; no authoritative application version source exists yet.
- Toolchain: Arduino CLI 1.6.0; Espressif Arduino core 3.3.12; partition `min_spiffs`.

Deliverables verified independently:
- ESP32-C3 OTA image: `CT-v1.0.0_ScalePrinter-vdev_ESP32-C3_5a64d43e.bin`, 1,356,528 bytes, SHA-256 `93cd790b6cdbe3d28ce713bb05c192b70e00acd2e82dba92164e80417d7c59e9`.
- Classic ESP32 OTA image: `CT-v1.0.0_ScalePrinter-vdev_ESP32_5a64d43e.bin`, 1,256,784 bytes, SHA-256 `b2cafdbebb6963b9c8e20f3677542bb752c076479e6e9d35990b4f4c1136c480`.
- Source ZIP: `CT-v1.0.0_ScalePrinter-vdev_SOURCE_5a64d43e.zip`, 286,927 bytes, SHA-256 `31dc2d24c9a0dbcfdd052e4a24f2be82e119f630ff1c2b370d7c8d3c7d443cb9`.
- Outer artifact SHA-256: `41ed3451ba8ba43aa3d63f569ad5e3c93eee6212eb17791b7d31ca62b1efaaa0`.
- Recomputed SHA256SUMS successfully for both firmware images, source archive and manifest. Verified source ZIP hash, ZIP integrity, exact CT and ScalePrinter source trees, delivery policy, workflow, packager, generated `ct_build_info.h`, manifest and rebuild notes.
- The earlier run with `CT-vdev` naming was an interim artifact and must not be distributed. Use only the final run above.

The build policy is implemented on this branch but is not yet in main because PR #10 is stacked on PR #8. No PR in the #4–#10 chain has been merged except PR #9. Do not merge without explicit user approval.

Remaining: physical CAS PR-II REQUEST validation, browser live-weight refresh, HPRT HD600 and integrated runtime heap/minimum heap/largest block/stack/CPU measurements. CI does not validate physical operation.


## Delivery workflow check — 2026-12-14

Verified GitHub state:
- ScalePrinter main `6d55fd1de296824d30765ef8ad7d830d53ae48b8`; CT main `2e17a4e43e149bdbd663978d5d93ca68a837fd1b`.
- PR #9 merged; delivery policy now on main.
- PR #10 open/Draft/unmerged, branch `feat/reproducible-build-delivery`, based on PR #8 branch `fix/profile-editor-auto-framing` at `f1e5598faa2f457279296a4bb9bde889194eb2e0`; PR #10 head `909daf938d62362d506c5c7e284d718f065ad08d`.
- PR #4–#8 remain open/unmerged in the stacked history. Do not merge without explicit user approval.
- PR #10 CI exact-head: native PASS run `49296655172`; integration and delivery packaging PASS on ESP32-C3, Classic ESP32 and package job run `49296655234` (#37).

Verified output of run #37:
- Actions artifact ID `16754378082`, expires `2026-12-28`, outer SHA-256 `29fece97d9e0e091204f29437eb2d2c6ce056fe8df520281e4972b057aa409f6`.
- OTA binaries and source ZIP independently extracted, non-empty, checksum-verified and ZIP integrity-tested. Source ZIP includes exact CT/ScalePrinter Git archives, workflow, packaging script, policy, generated `ct_build_info.h`, manifest and rebuild notes.
- OTA images are application `.ino.bin`, not merged full-flash: C3 filename `CT-v1.0.0_ScalePrinter-vdev_ESP32-C3_909daf93.bin`; Classic filename `CT-v1.0.0_ScalePrinter-vdev_ESP32_909daf93.bin`.
- Manifest source pair CT `a3d1a04750645f57495f899e94c1abcf6bb525f2`, ScalePrinter `909daf938d62362d506c5c7e284d718f065ad08d`; CT v1.0.0, ScalePrinter dev.
- Toolchain Arduino CLI 1.6.0, Espressif Arduino core 3.3.12, partition `min_spiffs`.
- The package is a verified development handoff from an unmerged stacked PR branch. It is not the main/release build.

Before any merge:
1. Confirm the intended linear chain/order PR #4 → #5 → #6 → #7 → #8 → #10, with PR #9 already merged independently.
2. Recheck that each merge base will be correct at merge time; preserve the exact tested trees and do not merge a parent while its downstream diff includes duplicated ancestor changes.
3. After explicit approval, merge only in the agreed safe order, then verify final main HEAD and run fresh native/integration workflows on main. Only the resulting main CI delivery artifact may be handed out as the main build.
4. Keep physical CAS PR-II REQUEST, browser UI live refresh/profile save, HPRT HD600, and runtime memory/stack/CPU tests separate from compile/packaging CI.

Do not create an alternate build system. Future user handoffs must use the existing workflow + packaging script and comply with `docs/BUILD_ARTIFACT_DELIVERY.md`.


## Sequential PR integration — approved procedure and Run #38 baseline (2026-12-14)

User explicitly approved merging ScalePrinter PRs in this order: #4 → #5 → #6 → #7 → #8 → #10, with stop-on-first-unexpected-diff/conflict/CI-failure. Approval includes retargeting each next PR base to `main` after the previous merge. No force-push, rebase, history rewrite or conflict bypass is permitted.

Authoritative starting state:
- ScalePrinter main: `6d55fd1de296824d30765ef8ad7d830d53ae48b8`; CT main: `2e17a4e43e149bdbd663978d5d93ca68a837fd1b`.
- PR #9 is already merged and contains `docs/BUILD_ARTIFACT_DELIVERY.md`.
- Open chain: #4, #5, #6, #7, #8, #10. PR #5/#7/#8/#10 are Draft. Convert Draft PRs to Ready for review before their merge.
- PR #6 exact head is `473f98259fcc555f13a4daaaed1229856958b6b6`; no workflow run is associated with that SHA. Its exact diff is only `.github/workflows/application-integration.yml`, `.github/workflows/native-tests.yml`, and `docs/SCALE_RS_OPERATING_MODES.md` plus the corresponding STATUS addition. It changes no application firmware implementation. Before merging #6, perform targeted workflow YAML/filter validation and documentation checks; do not misrepresent inherited CI on neighboring heads as a direct PR #6 run.
- PR #7 is based on #6 and contains the request-mode implementation; #8 is based on #7; #10 is based on #8. Preserve the two workflow branch-filter commits from #6 by merging #6 before #7.
- For each PR: verify current head/base SHA; compare exact diff against current `main`; ensure only that PR's own delta remains; if necessary retarget base to `main`; re-fetch and re-check diff; require fresh CI on the resulting PR head/base state; merge using a merge commit with expected head SHA; verify main SHA and merged PR state before proceeding.
- Do not merge more than one PR in a single unchecked batch. Any unexpected file/diff, conflict, mergeability issue or failed/missing required validation is a hard stop.

Run #38 PR #10 baseline:
- Exact APPLICATION head: `514cf43f76140776c145b3c810cab19ab206883b`; CT v1.0.0 SHA: `a3d1a04750645f57495f899e94c1abcf6bb525f2`.
- Native tests PASS: [49300057838](https://github.com/igor365days/ScalePrinter/actions/runs/49300057838).
- ESP32-C3, Classic ESP32 integration and package job PASS: [49300057954](https://github.com/igor365days/ScalePrinter/actions/runs/49300057954), run #38.
- Artifact ID `16758091762`, expires 2026-12-28; outer SHA-256 `6a00b392e2dc3a20346f7bc45352f00f28ec4274d46ebf6f63bfeee690d6fc49`.
- OTA C3 SHA-256 `765d41ff5b4d3a88d482b59e0d7517de29de42e8c1b7e651b842d465e9598a66`; Classic ESP32 SHA-256 `9f440d444329bf3129f67b2d2230f98fe507e94561f5eac9d45ccd330523b83a`.
- Source ZIP SHA-256 `9ad7e5bfdaec06869cd8c0b94f1f66fe0b1cbbe16543c1ebfec5036a17346e55`; manifest SHA-256 `d96e087ce6e565c8add6d340883db4fead663648c12e4667023a4490a82fc370`.
- Outer ZIP and inner source ZIP integrity passed; all SHA256SUMS entries independently recomputed. OTA images are application `.ino.bin`, not merged/full-flash.
- This artifact is from the PR branch only. The final user delivery must be regenerated from the final merged `main` and independently verified.

Final-main acceptance gate after PR #10:
1. Fresh native tests on final main.
2. Fresh integration builds for ESP32-C3 and Classic ESP32.
3. Automatic creation of both OTA images and the combined exact-source ZIP.
4. Validate BUILD_MANIFEST.json and recompute every SHA256SUMS entry.
5. Independently inspect outer artifact, both OTA images and source ZIP for completeness, integrity, exact source SHAs and OTA image type.
6. Report every merge commit SHA, final main SHA, CI run IDs and final artifact URL/ID/checksums.
7. Keep physical CAS PR-II REQUEST, browser UI, HPRT HD600 and runtime heap/stack/CPU testing explicitly pending until physically measured.

Continuation: re-read this handoff, docs/STATUS.md and docs/BUILD_ARTIFACT_DELIVERY.md, then independently query GitHub before the next merge.


## Physical validation delivery — 2026-12-15 (PR #10 Run #49)

Current PR #10 head before this handoff-only update: `fb646d89203f6997777b29ea003cec511808b7fd`; base `main` at `b36caabf3a0cdc2445d4c2695edc2fc1e4b831c7`. PR remains open/unmerged and GitHub reports mergeable. The latest documentation commit updates STATUS; query GitHub for the live PR head before further changes.

Validation on firmware head:
- Native tests PASS: [run 49480828999](https://github.com/igor365days/ScalePrinter/actions/runs/49480828999).
- Integration + packaging PASS: [run 49480829055](https://github.com/igor365days/ScalePrinter/actions/runs/49480829055), including ESP32-C3, Classic ESP32 and packaging jobs.
- CT source: v1.0.0 SHA `a3d1a04750645f57495f899e94c1abcf6bb525f2`.
- APPLICATION source: `fb646d89203f6997777b29ea003cec511808b7fd` (development version `dev`).
- Toolchain: Arduino CLI 1.6.0, Espressif Arduino core 3.3.12, `min_spiffs`.

Published exact-head artifact:
- Actions artifact ID `16851397563`, expires 2026-12-29; outer ZIP SHA-256 `de91f3840bde113a9790b4e812bc78a1179292cedf36d9a5c0a862d70bf9a338`.
- ESP32-C3 OTA image: `CT-v1.0.0_ScalePrinter-vdev_ESP32-C3_fb646d89.bin`, 1,356,528 bytes, SHA-256 `1323370ab91147f2363d12baaaa65f2e9befc23d0247999de313897ed6fa079b`.
- Classic ESP32 OTA image: `CT-v1.0.0_ScalePrinter-vdev_ESP32_fb646d89.bin`, 1,256,784 bytes, SHA-256 `4ca196cde551f07405961252c795f46d2769c6a2abce308023cd543748a1bc78`.
- Common exact-source ZIP: `CT-v1.0.0_ScalePrinter-vdev_SOURCE_fb646d89.zip`, 291,988 bytes, SHA-256 `06b9c5fa100f68a9e35acdd6074d39476331f1613581f09eca18d52d951f4516`.
- Manifest SHA-256 `44af2b8a7e9df3271fbba87ebe846c9a0ed5b293f8991ca442f809843b895a5e`.
- Firmware files are OTA application `.ino.bin` images only; they are not full-flash images. Do not use them for initial USB flashing.
- The outer archive, nested source ZIP, manifest and all SHA256SUMS entries were independently checked locally.

### Physical test sequence

1. Install the matching OTA image on each board using the controller's supported OTA mechanism. Do not cross-flash ESP32-C3 and Classic ESP32 images.
2. After each update, open the CT/ScalePrinter web UI and confirm normal boot, Wi-Fi, APPLICATION lifecycle readiness, selected scale profile and no restart loop.
3. CAS PR-II REQUEST mode: test a real nonzero response; if the scale emits it, a real zero response; no-response timeout; then issue another request after TIMEOUT and after ERROR. Confirm the UI distinguishes valid zero from no response and permits retry.
4. Browser UI: confirm live weight refresh while readings change; save a profile, reload the page and verify the saved profile/mode/framing persist.
5. HPRT HD600: run a controlled label print and verify connection/session sequence, label geometry, text encoding and FN1–FN6 field mapping.
6. Capture runtime `/status` snapshots on both boards: free heap, minimum free heap, largest free block, APPLICATION task stack high-water and CPU load. Record idle and during active scale/print operation where available.
7. Record board identity, firmware SHA, test result, observed serial/UI behavior and any failure for each step. A successful OTA install/boot is not proof that scale or printer behavior passed.

Known hardware baseline to preserve: CAS PR-II STABLE wiring/settings ESP32-C3 SuperMini + MAX3232, MAX3232 TXD→GPIO4 (UART RX), RXD→GPIO3 (UART TX), 9600 baud 8N1. REQUEST sequence remains 0x05 → ACK 0x06 → 0x11 → 15-byte response. A missing/malformed/timeout response must not be converted into a zero reading. Physical test results must be reported separately from CI.

PR #10 is still unmerged. These are PR-branch development images, not a main/release firmware package. Do not merge PR #10 without separate explicit authorization.


## Run #53 and Classic ESP32 REQUEST-mode persistence report — 2026-12-15

### Delivery pipeline

- Firmware source SHA: `06688fc66a36924545c7bb65b9d223373ad6a731`; CT v1.0.0 SHA: `a3d1a04750645f57495f899e94c1abcf6bb525f2`.
- Native tests PASS [49485098450](https://github.com/igor365days/ScalePrinter/actions/runs/49485098450).
- Both integrated firmware targets and package job PASS [49485098412](https://github.com/igor365days/ScalePrinter/actions/runs/49485098412).
- Delivery artifact ID `16852329126`, expires 2026-12-29. Outer artifact SHA-256 `bce1f1a3046e9283d4fda09297f23a28094ecd7bf6b567014a06be773914b3b1`.
- OTA C3: `CT-v1.0.0_ScalePrinter-vdev_ESP32-C3_06688fc6.bin`, SHA-256 `a541441df363158764a23c6473fa86ae0315713236d18c5d2c762c06f3bb221d`.
- OTA Classic: `CT-v1.0.0_ScalePrinter-vdev_ESP32_06688fc6.bin`, SHA-256 `02f66e72aee7e2ba5ca97f7d665ba1e2032da4d48a3ce35ec094287b9461029e`.
- Source ZIP: `CT-v1.0.0_ScalePrinter-vdev_SOURCE_06688fc6.zip`, SHA-256 `7c7ab6ee219ef1e987a9587b934d6d0ccc7cb186e1bf75f1a007129b5200f2ac`.
- Manifest SHA-256 `06dd40d863ca8478b3cf3f825671e7e977c5dd64814ad96586d028e4ae222a77`.
- Packaging regression now verifies `sha256sum -c SHA256SUMS` from delivery root; all checksum entries and ZIP integrity passed locally.

### Physical observation requiring investigation

User reports: Classic ESP32 firmware does not retain selected scale transmission mode `REQUEST` after saving; ESP32-C3 firmware retains it. Do not mark as fixed until verified on hardware.

Code path reviewed:
1. Profile page JavaScript submits `profile-update` with 11 pipe-separated fields; REQUEST is enum value 2 and PR-II REQUEST framing is value 3.
2. `profileEditorUpdate()` parses and validates the full update.
3. `saveProfiles()` writes an A/B NVS bank and marker via CT COMMON `commonAppStorageWrite` / `commonAppStorageReadResult`.
4. On successful save, selected profile configuration is reapplied; on failure the old committed profile bank is reloaded.

Local probe against the exact source archive from firmware SHA `fb646d89203f6997777b29ea003cec511808b7fd` passed: update PR-II profile to REQUEST/framing 3, serialize, deserialize, and assert REQUEST/framing retained. This verifies the pure profile-edit and serialization path only; it does not test NVS, worker scheduling, or Classic ESP32 hardware.

Current likely fault boundary is therefore the runtime action/save path or Classic ESP32 NVS state, not a proven parser/enum/serialization defect. Do not guess or change CT storage without evidence.

Next diagnostic: establish whether Classic ESP32's save action returns success and reloads the page with mode reverted, or returns an operation failure. If it fails, capture serial output for `ScalePrinter: profile catalog save failed.` and inspect NVS write/readback results. Compare the selected profile's displayed Parser, Mode and Framing values on both boards. Preserve existing profile data before any storage reset.

PR #10 remains open and unmerged; no merge authorization has been given.
