#!/usr/bin/env python3
"""Generate staged CT build identity, APPLICATION build metadata and manifest."""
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
    slash = chr(92)
    out = ['"']
    for char in value:
        code = ord(char)
        if char == slash:
            out.append(slash * 2)
        elif char == '"':
            out.append(slash + '"')
        elif char == "\n":
            out.append(slash + "n")
        elif char == "\r":
            out.append(slash + "r")
        elif char == "\t":
            out.append(slash + "t")
        elif code < 0x20 or code == 0x7F:
            # Fixed-width octal avoids C's unbounded \\xHH... consumption.
            out.append(slash + f"{code:03o}")
        else:
            out.append(char)
    return "".join(out) + '"'


def validate(data: dict[str, Any]) -> dict[str, str]:
    values: dict[str, str] = {}
    for key, limit in LIMITS.items():
        raw = data.get(key, "")
        value = "" if raw is None else str(raw)
        if len(value) > limit:
            raise ValueError(f"{key} exceeds CT limit: {len(value)} > {limit} characters")
        if "\x00" in value:
            raise ValueError(f"{key} contains NUL")
        values[key] = value
    if values["commit"] and not re.fullmatch(r"[0-9a-fA-F]{40}", values["commit"]):
        raise ValueError("commit must be a full 40-character hexadecimal SHA")
    if values["pr"] and not re.fullmatch(r"[0-9]{1,12}", values["pr"]):
        raise ValueError("pr must be a decimal PR number")
    allowed = {"", "standalone", "integration", "pull_request", "release"}
    if values["type"] not in allowed and not data.get("build_type_documentation"):
        raise ValueError("custom build type requires documentation")
    return values


def make_manifest(data: dict[str, Any], values: dict[str, str]) -> dict[str, Any]:
    ct_sha = str(data.get("ct_commit", ""))
    ct_run = "#" + str(data.get("run_number", ""))
    return {
        "schema_version": 1,
        "application": {
            "name": values["name"], "version": values["version"],
            "commit": values["commit"], "branch": values["branch"],
            "pr": values["pr"], "build_type": values["type"],
        },
        "ci": {
            "run_number": values["run"], "run_id": str(data.get("run_id", "")),
            "run_attempt": str(data.get("run_attempt", "")),
            "repository": str(data.get("repository", "")),
            "run_url": str(data.get("run_url", "")),
        },
        "ct": {
            "commit": ct_sha, "ref": str(data.get("ct_ref", "")),
            "version": str(data.get("ct_version", "")),
            "identity_macros": {
                "CT_BUILD_COMMIT": ct_sha[:7],
                "CT_BUILD_BRANCH": "external",
                "CT_BUILD_RUN": ct_run,
                "CT_BUILD_STAGE": "application-integration",
            },
        },
        "target": {
            "name": str(data.get("target", "")),
            "fqbn": str(data.get("fqbn", "")),
        },
        "build_time_utc": str(data.get("build_time_utc", "")),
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
            raise ValueError("input must be a JSON object")
        values = validate(data)
        ct_sha = str(data.get("ct_commit", ""))
        ct_run = "#" + str(data.get("run_number", ""))
        # Keep CT's identity in CT_BUILD_* (as in the existing integration
        # pipeline); only APPLICATION identity uses CT_APP_BUILD_*.
        lines = [
            "#pragma once",
            '#include "ct_build_info_defaults.h"',
            "#undef CT_BUILD_COMMIT",
            f"#define CT_BUILD_COMMIT {c_string(ct_sha[:7])}",
            "#undef CT_BUILD_BRANCH",
            f"#define CT_BUILD_BRANCH {c_string('external')}",
            "#undef CT_BUILD_RUN",
            f"#define CT_BUILD_RUN {c_string(ct_run)}",
            "#undef CT_BUILD_STAGE",
            f"#define CT_BUILD_STAGE {c_string('application-integration')}",
            "#undef CT_ENABLE_BLE",
            "#define CT_ENABLE_BLE 0",
        ]
        for key, macro in MACROS.items():
            lines.extend([f"#undef {macro}", f"#define {macro} {c_string(values[key])}"])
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
