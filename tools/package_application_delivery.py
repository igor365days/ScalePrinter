#!/usr/bin/env python3
"""Assemble and verify the complete two-target ScalePrinter development delivery."""
from __future__ import annotations

import argparse
import hashlib
import json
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
    if len(args.ct_sha) != 40 or len(args.app_sha) != 40:
        raise SystemExit("both source revisions must be full 40-character SHAs")

    targets = []
    checksums: dict[str, str] = {}
    for key, (board, fqbn) in TARGETS.items():
        folder = args.artifacts_dir / key
        images = sorted(folder.glob("*.bin"))
        if len(images) != 1 or images[0].stat().st_size == 0:
            raise SystemExit(f"{key}: expected exactly one non-empty OTA .bin, found {len(images)}")
        source_image = images[0]
        dest_image = output / source_image.name
        shutil.copy2(source_image, dest_image)
        resource_file = folder / "resource-profile.txt"
        if not resource_file.is_file():
            raise SystemExit(f"{key}: missing compile-time resource profile")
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
- Arduino CLI: 1.6.0 (workflow setup action; exact version is recorded in CI run)
- Espressif Arduino core: 3.3.12
- Partition: min_spiffs
- Targets: ESP32-C3 and Classic ESP32
- Workflow: {args.run_url}

The source trees are included under CT/ and ScalePrinter/. To reproduce, install Arduino CLI and Espressif core 3.3.12, stage CT/projects/ct_transition_v0_1 with ScalePrinter/applications/scaleprinter headers and binding, generate ct_app_build_metadata.h using ScalePrinter/tools/application_build_metadata.py, compose ct_build_info.h as in ScalePrinter/.github/workflows/application-integration.yml, and compile the two FQBNs listed above. The generated CI metadata values for this exact build are recorded in the adjacent manifest.json delivery artifact.
"""
    with zipfile.ZipFile(source_zip, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
        archive.writestr("BUILD_REPRODUCIBILITY.txt", build_readme)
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
        "toolchain": {
            "arduino_cli": "1.6.0",
            "esp32_core": "3.3.12",
            "partition": "min_spiffs",
        },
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

    # Re-read and independently recompute every published digest.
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
