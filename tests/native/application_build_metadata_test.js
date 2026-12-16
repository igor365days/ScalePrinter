#!/usr/bin/env node
"use strict";
const assert=require("node:assert/strict"),fs=require("node:fs"),os=require("node:os"),path=require("node:path"),cp=require("node:child_process");
const root=path.resolve(__dirname,"../.."),tool=path.join(root,"tools/application_build_metadata.py"),dir=fs.mkdtempSync(path.join(os.tmpdir(),"sp-meta-"));
function run(args,code=0){const p=cp.spawnSync("python3",[tool,...args],{cwd:root,encoding:"utf8"});assert.equal(p.status,code,p.stderr);return p;}
try{
 const input=path.join(dir,"i.json"),header=path.join(dir,"ct_app_build_metadata.h"),manifest=path.join(dir,"m.json");
 const d={name:"ScalePrinter",version:"0.1.0-dev",commit:"0123456789abcdef0123456789abcdef01234567",branch:"feature/build-metadata",pr:"",run:"1234567890123456",type:"integration",ct_commit:"abcdef0123456789abcdef0123456789abcdef01",ct_requested_ref:"1405cfc1d135c4bfc281f1be7341e66b5e9f4db3",ct_version:"1.0.0",app_repository_url:"https://github.com/igor365days/ScalePrinter",app_requested_ref:"feature/build-metadata",ct_repository_url:"https://github.com/igor365days/CT",ci_provider:"GitHub Actions",workflow:"ScalePrinter APPLICATION integration",run_id:"1234567890123456",run_attempt:"1",repository:"igor365days/ScalePrinter",run_url:"https://github.com/igor365days/ScalePrinter/actions/runs/1234567890123456",build_time_utc:"2026-12-16T10:00:00Z",target:"classic-esp32",board:"ESP32",fqbn:"esp32:esp32:esp32:PartitionScheme=min_spiffs",partition:"min_spiffs",arduino_cli_version:"arduino-cli Version: 1.6.0",arduino_core_version:"3.3.12"};
 const save=()=>fs.writeFileSync(input,JSON.stringify(d));
 save();run(["--input",input,"--header",header,"--manifest",manifest]);
 let h=fs.readFileSync(header,"utf8"),m=JSON.parse(fs.readFileSync(manifest,"utf8"));
 for(const [k,v] of Object.entries({CT_APP_BUILD_NAME:d.name,CT_APP_BUILD_VERSION:d.version,CT_APP_BUILD_COMMIT:d.commit,CT_APP_BUILD_BRANCH:d.branch,CT_APP_BUILD_PR:"",CT_APP_BUILD_RUN:d.run,CT_APP_BUILD_TYPE:d.type})){assert.ok(h.includes("#define "+k+' "'+v+'"'));assert.equal(m.ct_app_build[k],v);}
 assert.equal(m.application.resolved_commit,d.commit);assert.equal(m.application.repository_url,d.app_repository_url);assert.equal(m.ct.resolved_commit,d.ct_commit);assert.equal(m.ct.repository_url,d.ct_repository_url);assert.equal(m.build.target,d.target);
 d.name='Scale"Printer\\Path\n\t\u0001';save();run(["--input",input,"--header",header,"--manifest",manifest]);h=fs.readFileSync(header,"utf8");
 const slash=String.fromCharCode(92);const expected="Scale"+slash+'"Printer'+slash+slash+"Path"+slash+"012"+slash+"011"+slash+"001";assert.ok(h.includes(expected));
 const defaults=path.join(dir,"ct_build_info_defaults.h"),wrapper=path.join(dir,"compile.cpp");
 fs.writeFileSync(defaults,["#pragma once",'#define CT_BUILD_COMMIT "ct-identity"','#define CT_BUILD_BRANCH "main"','#define CT_BUILD_RUN "42"','#define CT_BUILD_STAGE "integration"','#define CT_APP_BUILD_NAME ""','#define CT_APP_BUILD_VERSION ""','#define CT_APP_BUILD_COMMIT ""','#define CT_APP_BUILD_BRANCH ""','#define CT_APP_BUILD_PR ""','#define CT_APP_BUILD_RUN ""','#define CT_APP_BUILD_TYPE "standalone"'].join("\n")+"\n");
 fs.writeFileSync(wrapper,['#include "ct_build_info_defaults.h"','#include "ct_app_build_metadata.h"','static_assert(sizeof(CT_APP_BUILD_NAME) <= 65, "name bound");','static_assert(sizeof(CT_APP_BUILD_VERSION) <= 33, "version bound");','static_assert(sizeof(CT_APP_BUILD_COMMIT) <= 41, "commit bound");','static_assert(sizeof(CT_APP_BUILD_BRANCH) <= 97, "branch bound");','static_assert(sizeof(CT_APP_BUILD_PR) <= 13, "PR bound");','static_assert(sizeof(CT_APP_BUILD_RUN) <= 17, "run bound");','static_assert(sizeof(CT_APP_BUILD_TYPE) <= 25, "type bound");',"int main(){return CT_BUILD_COMMIT[0] == 'c' ? 0 : 1;}"].join("\n")+"\n");
 const compiled=cp.spawnSync("g++",["-std=c++11","-Wall","-Wextra","-Werror","-I",dir,wrapper,"-o",path.join(dir,"compile-test")],{encoding:"utf8"});assert.equal(compiled.status,0,compiled.stderr);
 d.name="ScalePrinter";d.pr="";save();run(["--input",input,"--header",header,"--manifest",manifest]);assert.ok(fs.readFileSync(header,"utf8").includes('#define CT_APP_BUILD_PR ""'));
 const baseline={...d};
 for(const [field,limit] of [["name",64],["version",32],["commit",40],["branch",96],["pr",12],["run",16],["type",24]]){Object.assign(d,baseline);d[field]="x".repeat(limit+1);save();assert.match(run(["--input",input,"--header",header,"--manifest",manifest],2).stderr,new RegExp(field));}
 Object.assign(d,baseline);d.name="я".repeat(33);save();assert.match(run(["--input",input,"--header",header,"--manifest",manifest],2).stderr,/name exceeds CT limit/);
 Object.assign(d,baseline);d.commit="short";save();assert.match(run(["--input",input,"--header",header,"--manifest",manifest],2).stderr,/full 40-character/);
 console.log("APPLICATION build metadata generator tests: PASS");
}finally{fs.rmSync(dir,{recursive:true,force:true});}
