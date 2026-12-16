#!/usr/bin/env python3
"""Generate the CT APPLICATION metadata header and build-input manifest."""
from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path
from typing import Any

LIMITS = {"name": 64, "version": 32, "commit": 40, "branch": 96,
          "pr": 12, "run": 16, "type": 24}
MACROS = {"name": "CT_APP_BUILD_NAME", "version": "CT_APP_BUILD_VERSION",
          "commit": "CT_APP_BUILD_COMMIT", "branch": "CT_APP_BUILD_BRANCH",
          "pr": "CT_APP_BUILD_PR", "run": "CT_APP_BUILD_RUN",
          "type": "CT_APP_BUILD_TYPE"}


def c_string(value: str) -> str:
    """Escape C string literals; fixed-width octal avoids hex-escape ambiguity."""
    out = ['"']
    for char in value:
        code = ord(char)
        if char == "\\":
            out.append("\\\\")
        elif char == '"':
            out.append('\\"')
        elif code < 0x20 or code == 0x7F:
            out.append(f"\\{code:03o}")
        else:
            out.append(char)
    return "".join(out) + '"'


def text_value(data: dict[str, Any], key: str) -> str:
    raw = data.get(key, "")
    if raw is None:
        return ""
    if not isinstance(raw, (str, int)):
        raise ValueError(f"{key} must be a string or integer")
    return str(raw)


def validate(data: dict[str, Any]) -> dict[str, str]:
    values: dict[str, str] = {}
    for key, limit in LIMITS.items():
        value = text_value(data, key)
        try:
            size = len(value.encode("utf-8"))
        except UnicodeEncodeError as exc:
            raise ValueError(f"{key} is not valid UTF-8") from exc
        if size > limit:
            raise ValueError(f"{key} exceeds CT limit: {size} UTF-8 bytes > {limit}")
        if "\x00" in value:
            raise ValueError(f"{key} contains NUL, invalid in a C string")
        values[key] = value

    if not values["name"]:
        raise ValueError("name is required")
    if not values["version"]:
        raise ValueError("version is required; use an explicit dev version if needed")
    if not re.fullmatch(r"[0-9a-fA-F]{40}", values["commit"]):
        raise ValueError("commit must be a full 40-character hexadecimal SHA")
    if not re.fullmatch(r"[0-9a-fA-F]{40}", text_value(data, "ct_commit")):
        raise ValueError("ct_commit must be a full 40-character hexadecimal SHA")
    if values["pr"] and not re.fullmatch(r"[0-9]{1,12}", values["pr"]):
        raise ValueError("pr must be a decimal Pull Request number or empty")
    if values["type"] not in {"standalone", "integration", "pull_request", "release"}:
        raise ValueError("type must be integration, pull_request, or release")
    required = ("app_repository_url", "ct_repository_url", "app_requested_ref",
                "ct_requested_ref", "target", "fqbn", "arduino_cli_version",
                "arduino_core_version", "partition")
    for key in required:
        if not text_value(data, key):
            raise ValueError(f"{key} is required for provenance")
    return values


def make_manifest(data: dict[str, Any], values: dict[str, str]) -> dict[str, Any]:
    return {
        "schema_version": 1,
        "application": {
            "name": values["name"], "version": values["version"],
            "repository_url": text_value(data, "app_repository_url"),
            "requested_ref": text_value(data, "app_requested_ref"),
            "resolved_commit": values["commit"],
            "branch": values["branch"], "pull_request": values["pr"],
            "build_type": values["type"],
        },
        "ct": {
            "repository_url": text_value(data, "ct_repository_url"),
            "requested_ref": text_value(data, "ct_requested_ref"),
            "resolved_commit": text_value(data, "ct_commit"),
            "version": text_value(data, "ct_version"),
        },
        "ci": {
            "provider": text_value(data, "ci_provider"),
            "workflow": text_value(data, "workflow"),
            "run_number": values["run"],
            "run_id": text_value(data, "run_id"),
            "run_attempt": text_value(data, "run_attempt"),
            "repository": text_value(data, "repository"),
            "run_url": text_value(data, "run_url"),
        },
        "build": {
            "time_utc": text_value(data, "build_time_utc"),
            "target": text_value(data, "target"),
            "board": text_value(data, "board"),
            "fqbn": text_value(data, "fqbn"),
            "partition": text_value(data, "partition"),
            "arduino_cli_version": text_value(data, "arduino_cli_version"),
            "arduino_esp32_core_version": text_value(data, "arduino_core_version"),
        },
        "ct_app_build": {MACROS[key]: value for key, value in values.items()},
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--input", type=Path, required=True)
    parser.add_argument("--header", type=Path, required=True)
    parser.add_argument("--manifest", type=Path, required=True)
    args = parser.parse_args()
    try:
        data = json.loads(args.input.read_text(encoding="utf-8"))
        if not isinstance(data, dict):
            raise ValueError("input JSON must be an object")
        values = validate(data)
        lines = ["#pragma once"]
        for key in MACROS:
            lines.append(f"#undef {MACROS[key]}")
            lines.append(f"#define {MACROS[key]} {c_string(values[key])}")
        args.header.parent.mkdir(parents=True, exist_ok=True)
        args.header.write_text("\n".join(lines) + "\n", encoding="utf-8")
        args.manifest.parent.mkdir(parents=True, exist_ok=True)
        args.manifest.write_text(
            json.dumps(make_manifest(data, values), ensure_ascii=False, indent=2) + "\n",
            encoding="utf-8",
        )
    except (OSError, UnicodeError, json.JSONDecodeError, ValueError) as exc:
        print(f"application metadata: {exc}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
