#!/usr/bin/env python3
"""Generate a safe CT build-info header and a per-target APPLICATION manifest."""
from __future__ import annotations
import argparse, json, re, sys
from pathlib import Path
from typing import Any

LIMITS = {"name":64,"version":32,"commit":40,"branch":96,"pr":12,"run":16,"type":24}
MACROS = {"name":"CT_APP_BUILD_NAME","version":"CT_APP_BUILD_VERSION","commit":"CT_APP_BUILD_COMMIT","branch":"CT_APP_BUILD_BRANCH","pr":"CT_APP_BUILD_PR","run":"CT_APP_BUILD_RUN","type":"CT_APP_BUILD_TYPE"}

def c_string(value: str) -> str:
    out = ['"']
    for char in value:
        code = ord(char)
        if char == "\\": out.append("\\\\")
        elif char == '"': out.append('\\\"')
        elif char == "\n": out.append("\\n")
        elif char == "\r": out.append("\\r")
        elif char == "\t": out.append("\\t")
        elif code < 0x20 or code == 0x7f: out.append(f"\\x{code:02X}")
        else: out.append(char)
    return "".join(out) + '"'

def validate(data: dict[str, Any]) -> dict[str,str]:
    result={}
    for key,limit in LIMITS.items():
        raw=data.get(key,"")
        value="" if raw is None else str(raw)
        if len(value)>limit: raise ValueError(f"{key} exceeds CT limit: {len(value)} > {limit}")
        if "\x00" in value: raise ValueError(f"{key} contains NUL")
        result[key]=value
    if result["commit"] and not re.fullmatch(r"[0-9a-fA-F]{40}",result["commit"]):
        raise ValueError("commit must be a full 40-character hexadecimal SHA")
    if result["pr"] and not re.fullmatch(r"[0-9]{1,12}",result["pr"]):
        raise ValueError("pr must be a decimal PR number")
    allowed={"","standalone","integration","pull_request","release"}
    if result["type"] not in allowed and not data.get("build_type_documentation"):
        raise ValueError("custom build type requires build_type_documentation")
    return result

def manifest(data: dict[str,Any], values: dict[str,str]) -> dict[str,Any]:
    return {
      "schema_version":1,
      "application":{"name":values["name"],"version":values["version"],"commit":values["commit"],"branch":values["branch"],"pr":values["pr"],"build_type":values["type"]},
      "ci":{"run_number":values["run"],"run_id":str(data.get("run_id","")),"run_attempt":str(data.get("run_attempt","")),"repository":str(data.get("repository","")),"run_url":str(data.get("run_url",""))},
      "ct":{"commit":str(data.get("ct_commit","")),"ref":str(data.get("ct_ref","")),"version":str(data.get("ct_version",""))},
      "target":{"name":str(data.get("target","")),"fqbn":str(data.get("fqbn",""))},
      "build_time_utc":str(data.get("build_time_utc","")),
      "ct_app_build":{MACROS[k]:v for k,v in values.items()}
    }

def main() -> int:
    p=argparse.ArgumentParser()
    p.add_argument("--input",type=Path,required=True)
    p.add_argument("--header",type=Path,required=True)
    p.add_argument("--manifest",type=Path)
    a=p.parse_args()
    try:
        data=json.loads(a.input.read_text(encoding="utf-8"))
        if not isinstance(data,dict): raise ValueError("input must be a JSON object")
        values=validate(data)
        lines=["#pragma once",'#include "ct_build_info_defaults.h"']
        lines += [f"#define {MACROS[k]} {c_string(values[k])}" for k in MACROS]
        a.header.parent.mkdir(parents=True,exist_ok=True)
        a.header.write_text("\n".join(lines)+"\n",encoding="utf-8")
        if a.manifest:
            a.manifest.parent.mkdir(parents=True,exist_ok=True)
            a.manifest.write_text(json.dumps(manifest(data,values),ensure_ascii=False,indent=2)+"\n",encoding="utf-8")
    except (OSError,json.JSONDecodeError,ValueError) as exc:
        print(f"application metadata: {exc}",file=sys.stderr)
        return 2
    return 0
if __name__=="__main__": raise SystemExit(main())
