# ScalePrinter — development handoff

Updated: 2026-12-28. This is the operational starting point for the next iteration. GitHub is authoritative; query live branch tips and CI before changing code.

## 1. Starting point

- Repository: `igor365days/ScalePrinter`.
- **Authoritative current state and starting branch: `main`.** Create every new `feature/*` or `fix/*` branch from the live `main` HEAD.
- `develop` is secondary. Its current tree matches `main`, but its additional commit history does not change the source-of-truth rule.
- Use PRs for substantial changes; do not reset or force-push canonical branches.
- CT repository: `igor365days/CT`.
- CT SHA used by the accepted v0.1.0 firmware: `8d0995d7108277168d22055625404622bf6c6536` (CT 1.1.0).
- ScalePrinter application version: `0.1.0`.
- Before work, query live `main` and `develop` HEADs, open PRs, workflow runs, and read `docs/STATUS.md`. Historical SHAs below identify completed artifacts, not current branch tips.

## 2. Accepted v0.1.0 firmware

- Source branch: `release/v0.1.0`.
- ScalePrinter SHA: `e78d0ec3a0d635e09b8b5c39ab50faeb62b34aef`.
- CT SHA: `8d0995d7108277168d22055625404622bf6c6536`.
- Release CI run #52293580142: Classic ESP32 PASS, ESP32-C3 PASS, package PASS.
- Native tests run #52293586660: PASS.
- Manifest: `build_type=release`, ScalePrinter 0.1.0, CT 1.1.0.
- Artifact #18050106175 contains both OTA images, SOURCE ZIP, `manifest.json`, and `SHA256SUMS`.
- Classic ESP32 OTA: 1,468,288 bytes; SHA-256 `6c9273788b4c03968318fa8523a4df542dc65dc1dbc2232ee484c94b98f0a374`.
- ESP32-C3 OTA: 1,574,256 bytes; SHA-256 `9f15e9f3ec01f0d982a8ea86483a7021602700c9c194b90f48903c983cae0cba`.
- SOURCE ZIP SHA-256: `2285059d588f31ec6dba4a282e06883e911769645e567363aa3a96b8207e75a8`.
- User physically verified both OTA images on both boards and confirmed operation. No physical retest remains open for v0.1.0.
- Important provenance: the accepted build came from branch `release/v0.1.0`, not from a Git tag. Do not infer public tag or GitHub Release publication from this artifact. Check live GitHub tags/releases whenever publication status matters.

## 3. Completed application work — do not reopen without a new defect

- Full APPLICATION UI localization: English/Ukrainian/Russian; CT owns locale runtime and persistence.
- Scale profile editor exposes only STABLE and REQUEST mode. APPLICATION derives parser/framing dependencies and persists the complete mode transition atomically.
- REQUEST ↔ STABLE transitions corrected and physically verified.
- Main-page «Read weight» stays enabled in REQUEST and is disabled only in STABLE. No browser debounce, lockout timeout or wait for scale response.
- Both supported targets physically verified by the user.

## 4. Architecture — mandatory boundary

Hardware → CT (COMMON) → APPLICATION. CT and COMMON are the same platform layer.

CT owns lifecycle, configuration/storage, network, HTTP/authentication, physical UART/GPIO, generic TCP, OTA, diagnostics and public APIs.

ScalePrinter owns scale profiles/protocol interpretation, product catalog/import, label templates, print commands/ZPL, HPRT application behavior and application UI/routes.

Current runtime selects one APPLICATION. Do not add a dispatcher. Do not copy CT implementation into ScalePrinter. Inspect current CT code/docs before using or changing a platform contract.

## 5. Protocol and hardware invariants

Preserve known-good scale/printer protocols and tested hardware settings. CAS PR-II REQUEST sequence:
1. Send ENQ `0x05`.
2. Wait for ACK `0x06`.
3. Only then send `0x11`.
4. Receive exactly 15 bytes: `01 02 [S/U] [7 ASCII weight chars] 6B 67 [XX] 03 04`.
5. Treat `XX` as uninterpreted.

No response, timeout or malformed frame must not synthesize zero or a new reading. Preserve bounded worker behavior. Do not change wiring/UART parameters without controlled evidence.

## 6. Development and resource rules

- Make the largest logically coherent change with regression tests.
- Minimize Flash, static RAM, Heap/largest free block, stack, buffers, CPU, polling, background work, timers, dependencies and storage writes.
- Prefer bounded buffers and existing CT APIs.
- Do not add a task, timer, library or dynamic allocation without justification.
- Keep working protocol sequences and verified hardware settings unchanged.

## 7. Validation and firmware delivery

For every relevant code change:
- Native tests on exact SHA.
- CT integration build for Classic ESP32.
- CT integration build for ESP32-C3.
- Verify manifest, complete source package and SHA256SUMS.
- Separate compile/CI evidence from runtime and physical testing.

Before handing over firmware, read `docs/BUILD_ARTIFACT_DELIVERY.md` and the firmware delivery contract in `docs/STATUS.md`. Required package: both OTA images, SOURCE ZIP, `manifest.json`, `SHA256SUMS`, and complete archive. Verify exact CT and APPLICATION SHAs, build type, sizes and checksums. Never invent or reuse unverified sandbox paths.

## 8. Documentation maintenance

Update `docs/STATUS.md`, this handoff, and affected contract/inventory documents with each completed logical change. Record actual commit, branch, tests, both target builds, physical status and remaining limitations.

Historical checkpoints must be visibly labeled as historical and must not appear as active backlog. Keep one authoritative current-state section per operational document; remove duplicated or superseded instructions rather than appending another contradictory summary.

## 9. First action in a new task

1. Query live ScalePrinter `main` HEAD and create the task branch from it.
2. Query `develop` only to understand synchronization; do not use it as the default base.
3. Query CT `main` HEAD and compare it with the integration workflow's pinned CT SHA.
4. Inspect open PRs and latest exact-SHA CI.
5. Read this file and `docs/STATUS.md`.
6. Read only task-relevant code/docs.
7. Do not restart completed localization or mode-transition work.

## 10. Release publication bookkeeping

The v0.1.0 firmware has passed CI and user physical acceptance. Its build source was branch `release/v0.1.0`, not a Git tag. Public tag/release publication must be verified against live GitHub state; firmware acceptance does not imply publication. This is release bookkeeping, not an application defect.


## Branch state and cleanup — verified 2026-12-28

- Documentation synchronization PRs #19, #20, #23, #24 and #25 were merged. The latest live compare confirms `main` is the merge base of `develop`, with 0 commits behind and no file differences. Ahead counts and branch-tip SHAs are transient; query GitHub at task start rather than copying them from this file.
- **Start all further development from `main`.** It is the authoritative current state of the application. Create feature/fix branches from the live `main` HEAD. `develop` currently has the same file tree, but is secondary and is not the default development starting point. Never reset or force-push either branch.
- No open ScalePrinter PRs were found on 2026-12-28.
- Read [BRANCH_INVENTORY.md](BRANCH_INVENTORY.md) before branch cleanup. It classifies all remaining remote branches against `main`. Cleanup is still pending; no remote branches were deleted. Do not merge diverged historical branches wholesale. Preserve release provenance and any unique source until explicitly accounted for.

