#!/usr/bin/env python3
"""Generate staged CT application build metadata and provenance manifest."""
from __future__ import annotations
import argparse
import json
import re
import sys
from pathlib import Path
from typing import Any

LIMITS={"name":64,"version":32,"commit":40,"branch":96,"pr":12,"run":16,"type":24}
MACROS={"name":"CT_APP_BUILD_NAME","version":"CT_APP_BUILD_VERSION","commit":"CT_APP_BUILD_COMMIT","branch":"CT_APP_BUILD_BRANCH","pr":"CT_APP_BUILD_PR","run":"CT_APP_BUILD_RUN","type":"CT_APP_BUILD_TYPE"}

def c_string(value: str)->str:
    out=['"']
    for ch in value:
        n=ord(ch)
        if ch=="\\": out.append("\\\\")
        elif ch=='"': out.append('\\\"')
        elif ch=="\n": out.append("\\n")
        elif ch=="\r": out.append("\\r")
        elif ch=="\t": out.append("\\t")
        elif n<32 or n==127: out.append(f"\\x{n:02X}")
        else: out.append(ch)
    return "".join(out)+'"'

def validate(d:dict[str,Any])->dict[str,str]:
    v={}
    for k,limit in LIMITS.items():
        raw=d.get(k,"")
        x="" if raw is None else str(raw)
        if len(x)>limit: raise ValueError(f"{k} exceeds CT limit: {len(x)} > {limit}")
        if "\0" in x: raise ValueError(f"{k} contains NUL")
        v[k]=x
    if v["commit"] and not re.fullmatch(r"[0-9a-fA-F]{40}",v["commit"]): raise ValueError("commit must be a full 40-character hexadecimal SHA")
    if v["pr"] and not re.fullmatch(r"[0-9]{1,12}",v["pr"]): raise ValueError("pr must be a decimal PR number")
    if v["type"] not in {"","standalone","integration","pull_request","release"} and not d.get("build_type_documentation"): raise ValueError("custom build type requires documentation")
    return v

def manifest(d:dict[str,Any],v:dict[str,str])->dict[str,Any]:
    return {
      "schema_version":1,
      "application":{"name":v["name"],"version":v["version"],"commit":v["commit"],"branch":v["branch"],"pr":v["pr"],"build_type":v["type"]},
      "ci":{"run_number":v["run"],"run_id":str(d.get("run_id","")),"run_attempt":str(d.get("run_attempt","")),"repository":str(d.get("repository","")),"run_url":str(d.get("run_url",""))},
      "ct":{"commit":str(d.get("ct_commit","")),"ref":str(d.get("ct_ref","")),"version":str(d.get("ct_version",""))},
      "target":{"name":str(d.get("target","")),"fqbn":str(d.get("fqbn",""))},
      "build_time_utc":str(d.get("build_time_utc","")),
      "ct_app_build":{MACROS[k]:x for k,x in v.items()}
    }

def main()->int:
    p=argparse.ArgumentParser()
    p.add_argument("--input",type=Path,required=True)
    p.add_argument("--header",type=Path,required=True)
    p.add_argument("--manifest",type=Path)
    a=p.parse_args()
    try:
        d=json.loads(a.input.read_text(encoding="utf-8"))
        if not isinstance(d,dict): raise ValueError("input must be a JSON object")
        v=validate(d)
        lines=["#pragma once",'#include "ct_build_info_defaults.h"']+[f"#undef {MACROS[k]}\n#define {MACROS[k]} {c_string(v[k])}" for k in MACROS]
        a.header.parent.mkdir(parents=True,exist_ok=True)
        a.header.write_text("\n".join(lines)+"\n",encoding="utf-8")
        if a.manifest:
            a.manifest.parent.mkdir(parents=True,exist_ok=True)
            a.manifest.write_text(json.dumps(manifest(d,v),ensure_ascii=False,indent=2)+"\n",encoding="utf-8")
    except (OSError,json.JSONDecodeError,ValueError) as e:
        print(f"application metadata: {e}",file=sys.stderr); return 2
    return 0
if __name__=="__main__": raise SystemExit(main())
