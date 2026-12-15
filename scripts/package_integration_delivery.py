#!/usr/bin/env python3
"""Package exact CT + ScalePrinter integration inputs and verified OTA outputs."""

from __future__ import annotations

import argparse
import hashlib
import io
import json
import subprocess
import tarfile
import zipfile
from pathlib import Path


TARGETS = (
    ("esp32c3", "ESP32-C3", "esp32:esp32:esp32c3:PartitionScheme=min_spiffs"),
    ("classic-esp32", "ESP32", "esp32:esp32:esp32:PartitionScheme=min_spiffs"),
)
ARDUINO_CORE = "3.3.12"
PARTITION = "min_spiffs"


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def git_output(repo: Path, *args: str) -> str:
    return subprocess.check_output(
        ["git", "-C", str(repo), *args], text=True
    ).strip()


def read_build_info(path: Path) -> dict[str, str]:
    if not path.is_file():
        raise RuntimeError(f"Missing build metadata: {path}")
    values: dict[str, str] = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        if ": " in line:
            key, value = line.split(": ", 1)
            values[key] = value
    return values


def add_git_archive(archive: zipfile.ZipFile, repo: Path, sha: str, prefix: str) -> None:
    raw = subprocess.check_output(
        ["git", "-C", str(repo), "archive", "--format=tar", sha]
    )
    with tarfile.open(fileobj=io.BytesIO(raw), mode="r:") as source:
        for member in source.getmembers():
            if member.isfile():
                stream = source.extractfile(member)
                if stream is None:
                    raise RuntimeError(f"Cannot read archived source file: {member.name}")
                archive.writestr(f"{prefix}/{member.name}", stream.read())


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--ct-dir", type=Path, required=True)
    parser.add_argument("--app-dir", type=Path, required=True)
    parser.add_argument("--input-dir", type=Path, required=True)
    parser.add_argument("--output-dir", type=Path, required=True)
    parser.add_argument("--ct-sha", required=True)
    parser.add_argument("--app-sha", required=True)
    parser.add_argument("--ct-version", required=True)
    parser.add_argument("--app-version", required=True)
    parser.add_argument("--app-branch", required=True)
    parser.add_argument("--run-id", required=True)
    parser.add_argument("--run-number", required=True)
    parser.add_argument("--repository", required=True)
    args = parser.parse_args()

    ct_dir = args.ct_dir.resolve()
    app_dir = args.app_dir.resolve()
    input_dir = args.input_dir.resolve()
    output_dir = args.output_dir.resolve()

    actual_ct_sha = git_output(ct_dir, "rev-parse", "HEAD")
    actual_app_sha = git_output(app_dir, "rev-parse", "HEAD")
    if actual_ct_sha != args.ct_sha or actual_app_sha != args.app_sha:
        raise RuntimeError("Checked-out source revisions do not match the build revisions")

    output_dir.mkdir(parents=True, exist_ok=True)
    firmware_dir = output_dir / "firmware"
    diagnostics_dir = output_dir / "diagnostics"
    firmware_dir.mkdir(exist_ok=True)
    diagnostics_dir.mkdir(exist_ok=True)

    firmware = []
    target_configs = []
    cli_versions = set()

    for target, board, fqbn in TARGETS:
        target_input = input_dir / target
        candidates = sorted((target_input / "firmware").glob("*.bin"))
        if len(candidates) != 1 or candidates[0].stat().st_size == 0:
            raise RuntimeError(
                f"{target}: expected exactly one non-empty OTA .bin, found {len(candidates)}"
            )
        source = candidates[0]
        expected_prefix = (
            f"CT-v{args.ct_version}_ScalePrinter-v{args.app_version}_{board}_"
        )
        if not source.name.startswith(expected_prefix):
            raise RuntimeError(f"{target}: unexpected OTA filename {source.name}")

        build_info = read_build_info(target_input / "diagnostics" / "build-info.txt")
        expected_info = {
            "Target": target,
            "Board": board,
            "FQBN": fqbn,
            "CT SHA": args.ct_sha,
            "APPLICATION SHA": args.app_sha,
            "CT version": args.ct_version,
            "APPLICATION version": args.app_version,
            "APPLICATION branch": args.app_branch,
            "Arduino ESP32 core": ARDUINO_CORE,
            "Partition": PARTITION,
        }
        for key, expected in expected_info.items():
            if build_info.get(key) != expected:
                raise RuntimeError(
                    f"{target}: build metadata mismatch for {key}: "
                    f"{build_info.get(key)!r} != {expected!r}"
                )
        cli_version = build_info.get("Arduino CLI")
        if not cli_version:
            raise RuntimeError(f"{target}: Arduino CLI version missing from build metadata")
        cli_versions.add(cli_version)

        destination = firmware_dir / source.name
        destination.write_bytes(source.read_bytes())
        firmware.append(
            {
                "target": target,
                "board": board,
                "fqbn": fqbn,
                "filename": source.name,
                "size_bytes": destination.stat().st_size,
                "sha256": sha256(destination),
                "image_type": "Arduino application .ino.bin (OTA image; not merged full-flash)",
            }
        )
        target_configs.append(
            {
                "target": target,
                "board": board,
                "fqbn": fqbn,
                "arduino_esp32_core": ARDUINO_CORE,
                "partition_scheme": PARTITION,
            }
        )

        for diagnostic in sorted((target_input / "diagnostics").glob("*")):
            if diagnostic.is_file():
                (diagnostics_dir / f"{target}-{diagnostic.name}").write_bytes(
                    diagnostic.read_bytes()
                )

    if len(cli_versions) != 1:
        raise RuntimeError(f"Targets used inconsistent Arduino CLI versions: {sorted(cli_versions)}")

    run_url = f"https://github.com/{args.repository}/actions/runs/{args.run_id}"
    manifest = {
        "schema_version": 1,
        "artifact_kind": "CT plus ScalePrinter integration delivery",
        "ct": {
            "repository": "https://github.com/igor365days/CT",
            "version": args.ct_version,
            "commit": args.ct_sha,
        },
        "application": {
            "repository": "https://github.com/igor365days/ScalePrinter",
            "name": "ScalePrinter",
            "version": args.app_version,
            "branch": args.app_branch,
            "commit": args.app_sha,
        },
        "build": {
            "workflow": ".github/workflows/application-integration.yml",
            "run_id": str(args.run_id),
            "run_number": str(args.run_number),
            "run_url": run_url,
            "runner_image": "ubuntu-latest",
            "arduino_cli_version": next(iter(cli_versions)),
            "arduino_esp32_core": ARDUINO_CORE,
            "partition_scheme": PARTITION,
            "targets": target_configs,
        },
        "firmware": firmware,
        "source_archive": {
            "filename": (
                f"CT-v{args.ct_version}_ScalePrinter-v{args.app_version}_"
                f"SOURCE_{args.app_sha[:8]}.zip"
            ),
            "contents": [
                "Exact CT Git source archive",
                "Exact ScalePrinter Git source archive",
                "Integration workflow and packaging script",
                "Build artifact delivery policy",
                "Generated ct_build_info.h for this exact CI run",
                "This manifest and rebuild instructions",
            ],
        },
    }

    manifest_path = output_dir / "BUILD_MANIFEST.json"
    manifest_path.write_text(
        json.dumps(manifest, indent=2, sort_keys=True) + "\n", encoding="utf-8"
    )

    generated_build_info = (
        "#pragma once\n"
        f'#define CT_BUILD_COMMIT "{args.ct_sha[:7]}"\n'
        '#define CT_BUILD_BRANCH "external"\n'
        f'#define CT_BUILD_RUN "#{args.run_number}"\n'
        '#define CT_BUILD_STAGE "application-integration"\n'
        "#define CT_ENABLE_BLE 0\n"
        f'#define APPLICATION_BUILD_COMMIT "{args.app_sha[:7]}"\n'
        f'#define APPLICATION_BUILD_BRANCH "{args.app_branch}"\n'
    )

    source_zip = output_dir / manifest["source_archive"]["filename"]
    with zipfile.ZipFile(source_zip, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
        add_git_archive(archive, ct_dir, args.ct_sha, "CT")
        add_git_archive(archive, app_dir, args.app_sha, "ScalePrinter")
        archive.writestr("integration/ct_build_info.h", generated_build_info)
        archive.writestr(
            "BUILD_MANIFEST.json",
            manifest_path.read_text(encoding="utf-8"),
        )
        archive.writestr(
            "REBUILD.txt",
            (
                "Rebuild from the exact CT and ScalePrinter commits in BUILD_MANIFEST.json. "
                f"APPLICATION branch metadata: {args.app_branch}. "
                f"Original CI run number: {args.run_number}. "
                f"Use Arduino CLI {next(iter(cli_versions))}, Espressif Arduino ESP32 "
                f"core {ARDUINO_CORE}, partition scheme {PARTITION}, and the workflow "
                "ScalePrinter/.github/workflows/application-integration.yml. "
                "The firmware files in this delivery are OTA application images, "
                "not merged full-flash packages. Run the ScalePrinter native tests "
                "before building. The generated integration/ct_build_info.h records "
                "the exact build metadata used for this run.\n"
            ),
        )

    manifest["source_archive"]["sha256"] = sha256(source_zip)
    manifest["source_archive"]["size_bytes"] = source_zip.stat().st_size
    manifest_path.write_text(
        json.dumps(manifest, indent=2, sort_keys=True) + "\n", encoding="utf-8"
    )

    checksum_files = [
        *sorted(firmware_dir.glob("*.bin")),
        source_zip,
        manifest_path,
    ]
    checksum_lines = [
        f"{sha256(path)}  {path.relative_to(output_dir).as_posix()}"
        for path in checksum_files
    ]
    (output_dir / "SHA256SUMS").write_text(
        "\n".join(checksum_lines) + "\n", encoding="utf-8"
    )

    if source_zip.stat().st_size == 0 or not all(path.stat().st_size for path in checksum_files):
        raise RuntimeError("One or more delivery files are empty")

    print(f"Created {source_zip.name}")
    print(f"Created {manifest_path.name} and SHA256SUMS")
    for path in checksum_files:
        print(f"{sha256(path)}  {path.name}")


if __name__ == "__main__":
    main()
