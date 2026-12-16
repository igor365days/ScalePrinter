#!/usr/bin/env node
"use strict";
const assert=require("node:assert/strict"),fs=require("node:fs"),os=require("node:os"),path=require("node:path"),cp=require("node:child_process");
const root=path.resolve(__dirname,"../.."),tool=path.join(root,"tools/application_build_metadata.py"),dir=fs.mkdtempSync(path.join(os.tmpdir(),"sp-meta-"));
function run(args,code=0){const p=cp.spawnSync("python3",[tool,...args],{cwd:root,encoding:"utf8"});assert.equal(p.status,code,p.stderr);return p;}
try{
 const input=path.join(dir,"i.json"),header=path.join(dir,"header.h"),manifest=path.join(dir,"manifest.json");
 const d={name:"ScalePrinter",version:"0.1.0-dev",commit:"0123456789abcdef0123456789abcdef01234567",branch:"feature/build",pr:"",run:"1234567890123456",type:"integration",ct_commit:"abcdef0123456789abcdef0123456789abcdef01",ct_requested_ref:"1405cfc1d135c4bfc281f1be7341e66b5e9f4db3",ct_version:"1.0.0",app_repository_url:"https://github.com/igor365days/ScalePrinter",app_requested_ref:"feature/build",ct_repository_url:"https://github.com/igor365days/CT",ci_provider:"GitHub Actions",workflow:"integration",run_id:"123",run_attempt:"1",repository:"igor365days/ScalePrinter",run_url:"https://example.test/run",build_time_utc:"2026-12-16T10:00:00Z",target:"classic-esp32",board:"ESP32",fqbn:"esp32:esp32:esp32:PartitionScheme=min_spiffs",partition:"min_spiffs",arduino_cli_version:"arduino-cli 1.6.0",arduino_core_version:"3.3.12"};
 const save=()=>fs.writeFileSync(input,JSON.stringify(d));save();run(["--input",input,"--header",header,"--manifest",manifest]);
 let h=fs.readFileSync(header,"utf8"),m=JSON.parse(fs.readFileSync(manifest,"utf8"));
 for(const k of ["CT_APP_BUILD_NAME","CT_APP_BUILD_VERSION","CT_APP_BUILD_COMMIT","CT_APP_BUILD_BRANCH","CT_APP_BUILD_PR","CT_APP_BUILD_RUN","CT_APP_BUILD_TYPE"])assert.ok(h.includes("#undef "+k)&&h.includes("#define "+k));
 assert.equal(m.application.resolved_commit,d.commit);assert.equal(m.ct.resolved_commit,d.ct_commit);assert.equal(m.build.target,d.target);
 d.name='Scale"Printer\\Path\n\t\u0001';save();run(["--input",input,"--header",header,"--manifest",manifest]);h=fs.readFileSync(header,"utf8");assert.ok(h.includes(String.raw`Scale\\"Printer\\\\Path\\n\\t\\001`));
 for(const [k,n] of [["name",64],["version",32],["commit",40],["branch",96],["pr",12],["run",16],["type",24]]){d[k]="x".repeat(n+1);save();assert.match(run(["--input",input,"--header",header,"--manifest",manifest],2).stderr,new RegExp(k));}
 d.name="я".repeat(33);save();assert.match(run(["--input",input,"--header",header,"--manifest",manifest],2).stderr,/name exceeds/);
 console.log("APPLICATION metadata generator tests: PASS");
}finally{fs.rmSync(dir,{recursive:true,force:true});}
