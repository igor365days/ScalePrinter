# Build artifact delivery policy

This policy applies to every ScalePrinter build and every CT + APPLICATION integration build intended for installation, testing, or handoff. It is independent of branches, pull requests, commits, and release versions.

## Required deliverables

A completed distributable integration build must provide:

1. One OTA firmware image for each supported controller target built by CI.
2. One common ZIP archive containing the exact source inputs and build configuration for the integration build.
3. A build manifest, checksums, CI run link, and concise verification report.

Do not report a build as ready for user handoff merely because compilation succeeded. The expected artifacts must also have been generated, validated, and made downloadable.

## OTA firmware naming

Produce a separate OTA image for each controller. Use this filename pattern:

`CT-v<CT_VERSION>_<APP_NAME>-v<APP_VERSION>_<BOARD>_<BUILD_ID>.bin`

Examples:

- `CT-v1.0.0_ScalePrinter-v1.2.0_ESP32-C3_a1b2c3d4.bin`
- `CT-v1.0.0_ScalePrinter-v1.2.0_ESP32_a1b2c3d4.bin`

Requirements:

- The filename must identify the CT version, APPLICATION name and version, target controller, and a short GitHub-searchable build identifier.
- Use the actual version values from the projects' version sources. Never invent or silently substitute a CI run number for a product version.
- Prefer the short APPLICATION source SHA as `BUILD_ID`; the build manifest must always record the full CT SHA and full APPLICATION SHA. If another identifier is used, it must resolve unambiguously to the exact source pair and CI run.
- Use distinct board identifiers for ESP32-C3 and Classic ESP32 (for example, `ESP32-C3` and `ESP32`).
- Confirm that the artifact is the OTA-compatible application image for the intended target and partition/build configuration. Do not label a merged USB/full-flash image as OTA firmware.
- Do not rename or relabel a binary unless its actual contents and target have been verified.
- If an APPLICATION version is not yet defined, use an explicit development designation such as `dev` plus the source identifier; do not present an invented value as a release version.

## Common source archive

Create one ZIP archive for the exact integration source set:

`CT-v<CT_VERSION>_<APP_NAME>-v<APP_VERSION>_SOURCE_<BUILD_ID>.zip`

The archive must include:

- The exact CT source tree used by the build.
- The exact selected APPLICATION source tree used by the build.
- Integration bindings, configuration, and build scripts needed to reproduce the composition.
- Toolchain, platform/core, framework, partition, and dependency version information.
- A manifest recording repository URLs, full source SHAs, product versions, target boards, build configuration, CI workflow/run URL, and artifact filenames.
- SHA-256 checksums for every delivered firmware image and for the archive itself (the archive checksum may be published alongside the archive).
- Concise instructions for reproducing the build.

The archive must be sufficient to reconstruct the same source composition without searching for matching branches or guessing which revisions were used. Include required submodules or dependency lock/pin information where applicable. Exclude disposable build caches and temporary files, but never omit inputs required for reproducibility.

One source archive may serve all target boards when the exact source and integration configuration are shared. Do not create redundant per-board source archives in that case.

## Distinguish OTA and full-flash packages

Label each downloadable firmware clearly by its purpose:

- **OTA firmware** — image intended for update of an already running device through the supported OTA mechanism.
- **Full-flash firmware** — complete image or package intended for initial flashing through USB/programmer, only when separately generated.

Never describe a full-flash image as an OTA image or imply that an OTA application binary is a complete initial-flashing package.

## Validation before publication

Before presenting download links:

- Confirm that every expected target artifact exists and is non-empty.
- Verify the target board and OTA image type for each binary.
- Verify that all artifacts were built from the exact CT + APPLICATION source pair recorded in the manifest.
- Generate SHA-256 checksums and include them in the manifest/checksum file.
- Confirm that the source archive contains the exact source revisions and required build inputs.
- Confirm that the archive manifest matches the actual CI build and firmware artifacts.
- Confirm that the uploaded artifacts are accessible to the user.

If a target build failed or an artifact is missing or unverified, report that explicitly and do not provide a fabricated or mismatched file.

## User-facing build report

Every build handoff must present:

1. OTA firmware for ESP32-C3, with a direct download link.
2. OTA firmware for Classic ESP32, with a direct download link.
3. The common source ZIP, with a direct download link.
4. The GitHub Actions run link.
5. CT and APPLICATION versions and full source SHAs.
6. SHA-256 checksums.
7. Native-test, integration-build, and other CI results.
8. Explicit remaining limitations, including physical tests not performed.

Links must lead directly to downloadable artifacts or to the GitHub Release/Actions artifact page where the files can be downloaded. State clearly if an artifact requires GitHub sign-in or is temporary/subject to Actions artifact retention.

## Completion rule

A successful compile is not, by itself, a completed user deliverable. The build handoff is complete only when the required firmware images and common source archive have been generated, checked against the exact source pair, published, and linked in the report.
