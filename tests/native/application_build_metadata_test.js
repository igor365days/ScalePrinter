#!/usr/bin/env node
"use strict";
const assert=require("node:assert/strict");
const fs=require("node:fs"),os=require("node:os"),path=require("node:path"),cp=require("node:child_process");
const root=path.resolve(__dirname,"../.."),tool=path.join(root,"tools/application_build_metadata.py");
const dir=fs.mkdtempSync(path.join(os.tmpdir(),"scaleprinter-meta-"));
function run(args,code=0){const p=cp.spawnSync("python3",[tool,...args],{cwd:root,encoding:"utf8"});assert.equal(p.status,code,p.stderr);return p;}
try{
 const input=path.join(dir,"in.json"),header=path.join(dir,"ct_build_info.h"),manifest=path.join(dir,"manifest.json");
 const d={name:"ScalePrinter",version:"0.1.0-dev",commit:"0123456789abcdef0123456789abcdef01234567",branch:"feature/build-metadata",pr:"",run:"1234567890",type:"integration",ct_commit:"abcdef0123456789abcdef0123456789abcdef01",ct_ref:"feature/application-build-identification",ct_version:"",target:"classic-esp32",fqbn:"esp32:esp32:esp32:PartitionScheme=min_spiffs",run_id:"1234567890",run_number:"42",run_attempt:"1",repository:"igor365days/ScalePrinter",build_time_utc:"2026-12-16T10:00:00Z"};
 const save=()=>fs.writeFileSync(input,JSON.stringify(d));
 save();run(["--input",input,"--header",header,"--manifest",manifest]);
 let h=fs.readFileSync(header,"utf8"),m=JSON.parse(fs.readFileSync(manifest,"utf8"));
 for(const [k,v] of Object.entries({CT_APP_BUILD_NAME:d.name,CT_APP_BUILD_VERSION:d.version,CT_APP_BUILD_COMMIT:d.commit,CT_APP_BUILD_BRANCH:d.branch,CT_APP_BUILD_PR:"",CT_APP_BUILD_RUN:d.run,CT_APP_BUILD_TYPE:d.type})){assert.ok(h.includes('#define '+k+' "'+v+'"'));assert.equal(m.ct_app_build[k],v);}
 assert.equal(m.application.commit,d.commit);assert.equal(m.ct.commit,d.ct_commit);assert.equal(m.target.name,d.target);
 d.name='Scale"Printer\\Path\n\t\u0001';save();run(["--input",input,"--header",header,"--manifest",manifest]);h=fs.readFileSync(header,"utf8");
 assert.ok(h.includes(String.raw`Scale\"Printer\\Path\n\t\x01`));
 d.name="ScalePrinter";d.pr="";save();run(["--input",input,"--header",header,"--manifest",manifest]);
 assert.ok(fs.readFileSync(header,"utf8").includes('#define CT_APP_BUILD_PR ""'));assert.equal(JSON.parse(fs.readFileSync(manifest,"utf8")).application.pr,"");
 for(const [field,limit] of [["name",64],["version",32],["commit",40],["branch",96],["pr",12],["run",16],["type",24]]){d[field]="x".repeat(limit+1);save();assert.match(run(["--input",input,"--header",header,"--manifest",manifest],2).stderr,new RegExp(field));}
 run(["--defaults-header","--header",header]);assert.equal(fs.readFileSync(header,"utf8"),'#pragma once\n#include "ct_build_info.h"\n');
 console.log("APPLICATION build metadata generator tests: PASS");
}finally{fs.rmSync(dir,{recursive:true,force:true});}
