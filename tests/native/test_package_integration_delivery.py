#!/usr/bin/env python3
"""Regression test for reproducible CT + ScalePrinter delivery packaging."""

import hashlib
import json
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path


SCRIPT = Path(__file__).resolve().parents[2] / "scripts" / "package_integration_delivery.py"


def run(*args, cwd=None):
    return subprocess.check_output(args, cwd=cwd, text=True).strip()


def init_repo(path: Path, filename: str, content: str) -> str:
    path.mkdir(parents=True)
    run("git", "init", "-b", "main", cwd=path)
    run("git", "config", "user.name", "ScalePrinter tests", cwd=path)
    run("git", "config", "user.email", "tests@example.invalid", cwd=path)
    (path / filename).write_text(content, encoding="utf-8")
    run("git", "add", filename, cwd=path)
    run("git", "commit", "-m", "fixture", cwd=path)
    return run("git", "rev-parse", "HEAD", cwd=path)


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="scaleprinter-delivery-test-") as temporary:
        root = Path(temporary)
        ct = root / "CT"
        app = root / "ScalePrinter"
        inputs = root / "delivery"
        output = inputs / "final"

        ct_sha = init_repo(ct, "README.md", "exact CT fixture\n")
        run("git", "tag", "v1.0.0", cwd=ct)
        app_sha = init_repo(app, "README.md", "exact APPLICATION fixture\n")

        for target, board in (("esp32c3", "ESP32-C3"), ("classic-esp32", "ESP32")):
            firmware_dir = inputs / target / "firmware"
            diagnostics_dir = inputs / target / "diagnostics"
            firmware_dir.mkdir(parents=True)
            diagnostics_dir.mkdir(parents=True)
            filename = (
                f"CT-v1.0.0_ScalePrinter-vdev_{board}_{app_sha[:8]}.bin"
            )
            (firmware_dir / filename).write_bytes((target + "-ota-image").encode())
            (diagnostics_dir / "compile.log").write_text("compile ok\n", encoding="utf-8")
            (diagnostics_dir / "resource-profile.txt").write_text(
                "Flash and RAM profile\n", encoding="utf-8"
            )

        subprocess.check_call(
            [
                sys.executable,
                str(SCRIPT),
                "--ct-dir", str(ct),
                "--app-dir", str(app),
                "--input-dir", str(inputs),
                "--output-dir", str(output),
                "--ct-sha", ct_sha,
                "--app-sha", app_sha,
                "--ct-version", "1.0.0",
                "--app-version", "dev",
                "--run-id", "12345",
                "--repository", "igor365days/ScalePrinter",
            ]
        )

        manifest_path = output / "BUILD_MANIFEST.json"
        manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
        assert manifest["ct"]["commit"] == ct_sha
        assert manifest["application"]["commit"] == app_sha
        assert len(manifest["firmware"]) == 2
        assert manifest["build"]["run_url"].endswith("/12345")

        source_zip = output / manifest["source_archive"]["filename"]
        assert source_zip.is_file() and source_zip.stat().st_size > 0
        assert manifest["source_archive"]["sha256"] == sha256(source_zip)

        with zipfile.ZipFile(source_zip) as archive:
            names = set(archive.namelist())
            assert "CT/README.md" in names
            assert "ScalePrinter/README.md" in names
            assert "BUILD_MANIFEST.json" in names
            assert "REBUILD.txt" in names
            assert archive.testzip() is None

        checksum_entries = {}
        for line in (output / "SHA256SUMS").read_text(encoding="utf-8").splitlines():
            digest, filename = line.split("  ", 1)
            checksum_entries[filename] = digest
        for filename in (
            source_zip.name,
            "BUILD_MANIFEST.json",
            *[item["filename"] for item in manifest["firmware"]],
        ):
            assert checksum_entries[filename] == sha256(output / filename)

        assert len(list((output / "firmware").glob("*.bin"))) == 2
        assert len(list((output / "diagnostics").glob("*"))) == 4

    print("PASS: reproducible integration delivery packaging")


if __name__ == "__main__":
    main()
