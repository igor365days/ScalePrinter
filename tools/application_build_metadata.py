#!/usr/bin/env python3
"""Generate the CT APPLICATION metadata header and provenance manifest."""
from __future__ import annotations
import argparse, json, re, sys
from pathlib import Path
from typing import Any

LIMITS={"name":64,"version":32,"commit":40,"branch":96,"pr":12,"run":16,"type":24}
MACROS={"name":"CT_APP_BUILD_NAME","version":"CT_APP_BUILD_VERSION","commit":"CT_APP_BUILD_COMMIT","branch":"CT_APP_BUILD_BRANCH","pr":"CT_APP_BUILD_PR","run":"CT_APP_BUILD_RUN","type":"CT_APP_BUILD_TYPE"}

def c_string(value:str)->str:
    slash=chr(92); out=['"']
    for ch in value:
        n=ord(ch)
        if ch==slash: out.append(slash*2)
        elif ch=='"': out.append(slash+'"')
        elif n<32 or n==127: out.append(slash+f"{n:03o}")
        else: out.append(ch)
    return "".join(out)+'"'

def validate(d:dict[str,Any])->dict[str,str]:
    values={}
    for key,limit in LIMITS.items():
        raw=d.get(key,"")
        if raw is not None and not isinstance(raw,(str,int)): raise ValueError(f"{key} must be text")
        value="" if raw is None else str(raw)
        size=len(value.encode("utf-8"))
        if size>limit: raise ValueError(f"{key} exceeds CT limit: {size} UTF-8 bytes > {limit}")
        if "\0" in value: raise ValueError(f"{key} contains NUL")
        values[key]=value
    if not values["name"] or not values["version"]: raise ValueError("APPLICATION name and version are required")
    if not re.fullmatch(r"[0-9a-fA-F]{40}",values["commit"]): raise ValueError("commit must be a full 40-character hexadecimal SHA")
    if not re.fullmatch(r"[0-9a-fA-F]{40}",str(d.get("ct_commit",""))): raise ValueError("ct_commit must be a full 40-character hexadecimal SHA")
    if values["pr"] and not re.fullmatch(r"[0-9]{1,12}",values["pr"]): raise ValueError("pr must be a decimal PR number")
    if values["type"] not in {"integration","pull_request","release"}: raise ValueError("invalid build type")
    for key in ("app_repository_url","ct_repository_url","app_requested_ref","ct_requested_ref","target","board","fqbn","partition","arduino_cli_version","arduino_core_version"):
        if not d.get(key): raise ValueError(f"{key} is required")
    return values

def make_manifest(d:dict[str,Any],v:dict[str,str])->dict[str,Any]:
    return {
      "schema_version":1,
      "application":{"name":v["name"],"version":v["version"],"repository_url":d["app_repository_url"],"requested_ref":d["app_requested_ref"],"resolved_commit":v["commit"],"branch":v["branch"],"pull_request":v["pr"],"build_type":v["type"]},
      "ct":{"repository_url":d["ct_repository_url"],"requested_ref":d["ct_requested_ref"],"resolved_commit":d["ct_commit"],"version":d.get("ct_version","")},
      "ci":{"provider":d.get("ci_provider",""),"workflow":d.get("workflow",""),"run_number":v["run"],"run_id":d.get("run_id",""),"run_attempt":d.get("run_attempt",""),"repository":d.get("repository",""),"run_url":d.get("run_url","")},
      "build":{"time_utc":d.get("build_time_utc",""),"target":d["target"],"board":d["board"],"fqbn":d["fqbn"],"partition":d["partition"],"arduino_cli_version":d["arduino_cli_version"],"arduino_esp32_core_version":d["arduino_core_version"]},
      "ct_app_build":{MACROS[k]:value for k,value in v.items()}
    }

def main()->int:
    p=argparse.ArgumentParser()
    p.add_argument("--input",type=Path,required=True);p.add_argument("--header",type=Path,required=True);p.add_argument("--manifest",type=Path,required=True)
    a=p.parse_args()
    try:
        d=json.loads(a.input.read_text(encoding="utf-8"))
        if not isinstance(d,dict): raise ValueError("input must be a JSON object")
        v=validate(d)
        lines=["#pragma once"]
        for k in MACROS:
            lines.extend((f"#undef {MACROS[k]}",f"#define {MACROS[k]} {c_string(v[k])}"))
        a.header.parent.mkdir(parents=True,exist_ok=True);a.header.write_text("\n".join(lines)+"\n",encoding="utf-8")
        a.manifest.parent.mkdir(parents=True,exist_ok=True);a.manifest.write_text(json.dumps(make_manifest(d,v),ensure_ascii=False,indent=2)+"\n",encoding="utf-8")
    except (OSError,UnicodeError,json.JSONDecodeError,ValueError) as e:
        print(f"application metadata: {e}",file=sys.stderr);return 2
    return 0
if __name__=="__main__": raise SystemExit(main())
