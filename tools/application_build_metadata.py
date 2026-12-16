#!/usr/bin/env python3
"""Generate staged CT APPLICATION build metadata. Standard library only."""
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
DEFAULTS_HEADER = '#pragma once\n#include "ct_build_info.h"\n'


def c_string(value: str) -> str:
    """Escape C string literal metacharacters and all control characters."""
    out = ['"']
    for char in value:
        code = ord(char)
        if char == "\\":
            out.append("\\\\")
        elif char == '"':
            out.append('\\\"')
        elif char == "\n":
            out.append("\\n")
        elif char == "\r":
            out.append("\\r")
        elif char == "\t":
            out.append("\\t")
        elif code < 0x20 or code == 0x7F:
            out.append(f"\\x{code:02X}")
        else:
            out.append(char)
    out.append('"')
    return "".join(out)


def validate(payload: dict[str, Any]) -> dict[str, str]:
    values: dict[str, str] = {}
    for key, limit in LIMITS.items():
        raw = payload.get(key, "")
        value = "" if raw is None else (raw if isinstance(raw, str) else str(raw))
        if len(value) > limit:
            raise ValueError(f"{key} exceeds CT limit: {len(value)} > {limit} characters")
        if "\x00" in value:
            raise ValueError(f"{key} contains NUL, invalid in a C string")
        values[key] = value
    if values["commit"] and not re.fullmatch(r"[0-9a-fA-F]{40}", values["commit"]):
        raise ValueError("commit must be a full 40-character hexadecimal SHA")
    if values["pr"] and not re.fullmatch(r"[0-9]{1,12}", values["pr"]):
        raise ValueError("pr must be a decimal Pull Request number or empty")
    allowed = {"", "standalone", "integration", "pull_request", "release"}
    if values["type"] not in allowed and not payload.get("build_type_documentation"):
        raise ValueError("custom type requires build_type_documentation")
    return values


def write_header(path: Path, metadata: dict[str, str]) -> None:
    lines = ["#pragma once", '#include "ct_build_info.h"', ""]
    lines.extend(f"#define {MACROS[key]} {c_string(metadata[key])}" for key in MACROS)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def make_manifest(payload: dict[str, Any], metadata: dict[str, str]) -> dict[str, Any]:
    return {
        "schema_version": 1,
        "application": {
            "name": metadata["name"], "version": metadata["version"],
            "commit": metadata["commit"], "branch": metadata["branch"],
            "pr": metadata["pr"], "build_type": metadata["type"],
        },
        "ci": {
            "run_number": metadata["run"], "run_id": str(payload.get("run_id", "")),
            "run_attempt": str(payload.get("run_attempt", "")),
            "repository": str(payload.get("repository", "")),
            "run_url": str(payload.get("run_url", "")),
        },
        "ct": {
            "commit": str(payload.get("ct_commit", "")),
            "ref": str(payload.get("ct_ref", "")),
            "version": str(payload.get("ct_version", "")),
        },
        "target": {"name": str(payload.get("target", "")),
                   "fqbn": str(payload.get("fqbn", ""))},
        "build_time_utc": str(payload.get("build_time_utc", "")),
        "ct_app_build": {MACROS[key]: value for key, value in metadata.items()},
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--input", type=Path)
    parser.add_argument("--header", type=Path, required=True)
    parser.add_argument("--manifest", type=Path)
    parser.add_argument("--defaults-header", action="store_true")
    args = parser.parse_args()
    try:
        if args.defaults_header:
            args.header.parent.mkdir(parents=True, exist_ok=True)
            args.header.write_text(DEFAULTS_HEADER, encoding="utf-8")
            return 0
        if not args.input:
            parser.error("--input is required unless --defaults-header is used")
        payload = json.loads(args.input.read_text(encoding="utf-8"))
        if not isinstance(payload, dict):
            raise ValueError("input JSON must be an object")
        metadata = validate(payload)
        write_header(args.header, metadata)
        if args.manifest:
            args.manifest.parent.mkdir(parents=True, exist_ok=True)
            args.manifest.write_text(json.dumps(make_manifest(payload, metadata),
                                               ensure_ascii=False, indent=2) + "\n",
                                     encoding="utf-8")
    except (OSError, json.JSONDecodeError, ValueError) as exc:
        print(f"application metadata: {exc}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
