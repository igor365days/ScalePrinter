#!/usr/bin/env python3
"""Assemble and verify the complete two-target ScalePrinter development delivery."""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import shutil
import zipfile
from datetime import datetime, timezone
from pathlib import Path

TARGETS = {
    "esp32c3": ("ESP32-C3", "esp32:esp32:esp32c3:PartitionScheme=min_spiffs"),
    "classic-esp32": ("ESP32", "esp32:esp32:esp32:PartitionScheme=min_spiffs"),
}
EXCLUDED_DIRS = {".git", "__pycache__", ".pio", "node_modules", "build", ".venv"}


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def add_tree(archive: zipfile.ZipFile, source: Path, prefix: str) -> None:
    for path in sorted(source.rglob("*")):
        if any(part in EXCLUDED_DIRS for part in path.parts):
            continue
        if path.is_file():
            archive.write(path, (Path(prefix) / path.relative_to(source)).as_posix())


def main() -> int:
    parser = argparse.ArgumentParser()
    for name in ("artifacts-dir", "ct-source", "app-source", "output-dir"):
        parser.add_argument("--" + name, type=Path, required=True)
    for name in ("ct-sha", "app-sha", "ct-ref", "app-ref", "app-branch",
                 "app-version", "ct-version", "pr-number", "build-type",
                 "run-id", "run-number", "run-attempt", "repository",
                 "run-url", "workflow"):
        parser.add_argument("--" + name, required=True)
    args = parser.parse_args()
    output = args.output_dir
    output.mkdir(parents=True, exist_ok=True)
    if not re.fullmatch(r"[0-9a-fA-F]{40}", args.ct_sha) or not re.fullmatch(r"[0-9a-fA-F]{40}", args.app_sha):
        raise SystemExit("both source revisions must be full 40-character hexadecimal SHAs")

    targets = []
    checksums: dict[str, str] = {}
    metadata_macros = None
    toolchain = None
    common_provenance = None
    for key, (board, fqbn) in TARGETS.items():
        folder = args.artifacts_dir / key
        images = sorted(folder.glob("*.bin"))
        if len(images) != 1 or images[0].stat().st_size == 0:
            raise SystemExit(f"{key}: expected exactly one non-empty OTA .bin, found {len(images)}")
        source_image = images[0]
        dest_image = output / source_image.name
        if dest_image.exists():
            raise SystemExit(f"{key}: duplicate firmware filename across target artifacts: {source_image.name}")
        shutil.copy2(source_image, dest_image)
        resource_file = folder / "resource-profile.txt"
        metadata_file = folder / "application-build-manifest.json"
        if not resource_file.is_file() or not metadata_file.is_file():
            raise SystemExit(f"{key}: missing resource profile or target build manifest")
        target_manifest = json.loads(metadata_file.read_text(encoding="utf-8"))
        expected_sections = {
            "application": {
                "name": "ScalePrinter",
                "version": args.app_version,
                "requested_ref": args.app_ref,
                "resolved_commit": args.app_sha,
                "branch": args.app_branch,
                "pull_request": args.pr_number,
                "build_type": args.build_type,
            },
            "ct": {
                "version": args.ct_version,
                "requested_ref": args.ct_ref,
                "resolved_commit": args.ct_sha,
            },
            "ci": {
                "run_id": args.run_id,
                "run_number": args.run_number,
                "run_attempt": args.run_attempt,
                "repository": args.repository,
                "run_url": args.run_url,
                "workflow": args.workflow,
            },
        }
        for section, expected in expected_sections.items():
            actual = target_manifest.get(section, {})
            for field, value in expected.items():
                if actual.get(field) != value:
                    raise SystemExit(f"{key}: {section}.{field} provenance mismatch")
        if target_manifest["build"]["target"] != key or target_manifest["build"]["fqbn"] != fqbn:
            raise SystemExit(f"{key}: target/FQBN mismatch")
        expected_macros = {
            "CT_APP_BUILD_NAME": "ScalePrinter",
            "CT_APP_BUILD_VERSION": args.app_version,
            "CT_APP_BUILD_COMMIT": args.app_sha,
            "CT_APP_BUILD_BRANCH": args.app_branch,
            "CT_APP_BUILD_PR": args.pr_number,
            "CT_APP_BUILD_RUN": args.run_number,
            "CT_APP_BUILD_TYPE": args.build_type,
        }
        if target_manifest.get("ct_app_build") != expected_macros:
            raise SystemExit(f"{key}: CT_APP_BUILD_* metadata mismatch")
        current_toolchain = {
            "arduino_cli": target_manifest["build"]["arduino_cli_version"],
            "esp32_core": target_manifest["build"]["arduino_esp32_core_version"],
            "partition": target_manifest["build"]["partition"],
        }
        current_provenance = {
            "application": target_manifest["application"],
            "ct": target_manifest["ct"],
            "ci": target_manifest["ci"],
            "ct_app_build": target_manifest["ct_app_build"],
            "toolchain": current_toolchain,
        }
        if common_provenance is None:
            common_provenance = current_provenance
            metadata_macros = target_manifest["ct_app_build"]
            toolchain = current_toolchain
        elif current_provenance != common_provenance:
            raise SystemExit("target builds do not share identical source, CI, metadata and toolchain provenance")
        targets.append({
            "target": key,
            "board": board,
            "fqbn": fqbn,
            "partition": "min_spiffs",
            "build_result": "success",
            "firmware": {
                "filename": dest_image.name,
                "size_bytes": dest_image.stat().st_size,
                "sha256": sha256(dest_image),
                "image_type": "Arduino sketch .ino.bin (OTA application image)",
            },
            "compile_time_resource_profile": resource_file.read_text(encoding="utf-8").strip().splitlines(),
        })
        checksums[dest_image.name] = sha256(dest_image)

    source_zip_name = f"CT-v{args.ct_version}_ScalePrinter-v{args.app_version}_SOURCE_{args.app_sha[:8]}.zip"
    source_zip = output / source_zip_name
    build_readme = f"""Reproducible ScalePrinter integration source

CT repository: https://github.com/igor365days/CT
CT requested ref: {args.ct_ref}
CT resolved SHA: {args.ct_sha}
ScalePrinter repository: https://github.com/igor365days/ScalePrinter
APPLICATION requested ref: {args.app_ref}
APPLICATION resolved SHA: {args.app_sha}

Build profile:
- Arduino CLI: {toolchain["arduino_cli"]}
- Espressif Arduino core: {toolchain["esp32_core"]}
- Partition: {toolchain["partition"]}
- Targets: ESP32-C3 and Classic ESP32
- Workflow: {args.run_url}

The exact source trees are included under CT/ and ScalePrinter/. The adjacent manifest records the source pair, CI run, target FQBNs, artifact hashes and build metadata. Rebuild by installing the recorded toolchain, staging CT/projects/ct_transition_v0_1 with ScalePrinter/applications/scaleprinter headers and binding, generating ct_app_build_metadata.h with ScalePrinter/tools/application_build_metadata.py, composing ct_build_info.h as in ScalePrinter/.github/workflows/application-integration.yml, and compiling the two recorded FQBNs.
"""
    with zipfile.ZipFile(source_zip, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
        archive.writestr("BUILD_REPRODUCIBILITY.txt", build_readme)
        archive.writestr("build-inputs.json", json.dumps({
            "ct_app_build": metadata_macros,
            "ct_sha": args.ct_sha,
            "application_sha": args.app_sha,
        }, ensure_ascii=False, indent=2) + "\n")
        add_tree(archive, args.ct_source, "CT")
        add_tree(archive, args.app_source, "ScalePrinter")
    checksums[source_zip.name] = sha256(source_zip)

    manifest = {
        "schema_version": 1,
        "build_type": args.build_type,
        "created_at_utc": datetime.now(timezone.utc).isoformat(),
        "application": {
            "name": "ScalePrinter",
            "version": args.app_version,
            "repository_url": "https://github.com/igor365days/ScalePrinter",
            "requested_ref": args.app_ref,
            "resolved_commit": args.app_sha,
            "branch": args.app_branch,
            "pull_request": args.pr_number,
        },
        "ct": {
            "version": args.ct_version,
            "repository_url": "https://github.com/igor365days/CT",
            "requested_ref": args.ct_ref,
            "resolved_commit": args.ct_sha,
        },
        "ci": {
            "provider": "GitHub Actions",
            "repository": args.repository,
            "workflow": args.workflow,
            "run_id": args.run_id,
            "run_number": args.run_number,
            "run_attempt": args.run_attempt,
            "run_url": args.run_url,
        },
        "toolchain": toolchain,
        "ct_app_build": metadata_macros,
        "targets": targets,
        "source_archive": {
            "filename": source_zip.name,
            "size_bytes": source_zip.stat().st_size,
            "sha256": sha256(source_zip),
        },
    }
    manifest_path = output / "manifest.json"
    manifest_path.write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    checksums[manifest_path.name] = sha256(manifest_path)
    (output / "SHA256SUMS").write_text(
        "".join(f"{digest}  {name}\n" for name, digest in sorted(checksums.items())),
        encoding="utf-8",
    )

    for name, digest in checksums.items():
        if sha256(output / name) != digest:
            raise SystemExit(f"checksum verification failed: {name}")
    with zipfile.ZipFile(source_zip) as archive:
        bad = archive.testzip()
        if bad:
            raise SystemExit(f"source archive integrity failed at {bad}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
