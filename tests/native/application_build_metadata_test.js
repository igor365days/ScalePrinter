#!/usr/bin/env node
"use strict";
const assert=require("node:assert/strict"),fs=require("node:fs"),os=require("node:os"),path=require("node:path"),cp=require("node:child_process");
const root=path.resolve(__dirname,"../.."),tool=path.join(root,"tools/application_build_metadata.py"),dir=fs.mkdtempSync(path.join(os.tmpdir(),"sp-meta-"));
function run(args,code=0){const p=cp.spawnSync("python3",[tool,...args],{cwd:root,encoding:"utf8"});assert.equal(p.status,code,p.stderr);return p;}
try{
 const input=path.join(dir,"i.json"),header=path.join(dir,"ct_build_info.h"),manifest=path.join(dir,"m.json");
 const defaults='#pragma once\n#define CT_BUILD_COMMIT "local"\n#define CT_BUILD_BRANCH "local"\n#define CT_BUILD_RUN "manual"\n#define CT_BUILD_STAGE "standalone CT"\n#define CT_APP_BUILD_NAME ""\n#define CT_APP_BUILD_VERSION ""\n#define CT_APP_BUILD_COMMIT ""\n#define CT_APP_BUILD_BRANCH ""\n#define CT_APP_BUILD_PR ""\n#define CT_APP_BUILD_RUN ""\n#define CT_APP_BUILD_TYPE "standalone"\n';
 fs.writeFileSync(path.join(dir,"ct_build_info_defaults.h"),defaults);
 const d={name:"ScalePrinter",version:"0.1.0-dev",commit:"0123456789abcdef0123456789abcdef01234567",branch:"feature/build-metadata",pr:"",run:"1234567890123456",type:"integration",ct_commit:"abcdef0123456789abcdef0123456789abcdef01",ct_ref:"feature/application-build-identification",ct_version:"",target:"classic-esp32",fqbn:"esp32:esp32:esp32:PartitionScheme=min_spiffs",run_id:"1234567890123456",run_number:"42",run_attempt:"1",repository:"igor365days/ScalePrinter",build_time_utc:"2026-12-16T10:00:00Z"};
 const save=()=>fs.writeFileSync(input,JSON.stringify(d));
 save();run(["--input",input,"--header",header,"--manifest",manifest]);
 let h=fs.readFileSync(header,"utf8"),m=JSON.parse(fs.readFileSync(manifest,"utf8"));
 for(const [k,v] of Object.entries({CT_APP_BUILD_NAME:d.name,CT_APP_BUILD_VERSION:d.version,CT_APP_BUILD_COMMIT:d.commit,CT_APP_BUILD_BRANCH:d.branch,CT_APP_BUILD_PR:"",CT_APP_BUILD_RUN:d.run,CT_APP_BUILD_TYPE:d.type})){
  assert.ok(h.includes('#define '+k+' "'+v+'"'),k);assert.equal(m.ct_app_build[k],v);
 }
 assert.equal(m.application.commit,d.commit);assert.equal(m.ct.commit,d.ct_commit);assert.equal(m.target.name,d.target);
 assert.ok(h.includes('#define CT_BUILD_COMMIT "abcdef0"'));assert.ok(h.includes('#define CT_BUILD_BRANCH "external"'));
 assert.ok(h.includes('#define CT_BUILD_RUN "#42"'));assert.ok(h.includes('#define CT_BUILD_STAGE "application-integration"'));
 assert.equal(m.ct.identity_macros.CT_BUILD_COMMIT,"abcdef0");
 d.name='Scale"Printer\\Path\n\t\u0001';d.pr="18";d.branch='feat/"quotes"\\';d.type="pull_request";save();
 run(["--input",input,"--header",header,"--manifest",manifest]);h=fs.readFileSync(header,"utf8");
 assert.ok(h.includes('Scale\\\"Printer\\\\Path\\n\\t\\001'));
 assert.ok(h.includes('feat/\\\"quotes\\\"\\\\'));
 d.name="ScalePrinter";d.pr="";d.branch="feature/build-metadata";d.type="integration";save();
 run(["--input",input,"--header",header,"--manifest",manifest]);assert.ok(fs.readFileSync(header,"utf8").includes('#define CT_APP_BUILD_PR ""'));
 for(const [field,limit] of [["name",64],["version",32],["commit",40],["branch",96],["pr",12],["run",16],["type",24]]){
   const invalid={...d,name:"ScalePrinter",version:"0.1.0-dev",commit:"0123456789abcdef0123456789abcdef01234567",branch:"feature/build-metadata",pr:"",run:"1234567890",type:"integration",[field]:"x".repeat(limit+1)};
   fs.writeFileSync(input,JSON.stringify(invalid));
   assert.match(run(["--input",input,"--header",header,"--manifest",manifest],2).stderr,new RegExp(field));
 }
 d.name="ScalePrinter";d.version="0.1.0-dev";d.commit="0123456789abcdef0123456789abcdef01234567";d.branch="feature/build-metadata";d.pr="";d.run="1234567890";d.type="integration";save();
 run(["--input",input,"--header",header,"--manifest",manifest]);
 const source=path.join(dir,"generated.cpp"),binary=path.join(dir,"generated");
 fs.writeFileSync(source,'#include "ct_build_info.h"\nstatic_assert(sizeof(CT_APP_BUILD_NAME)>1,"app name");\nstatic_assert(sizeof(CT_APP_BUILD_PR)==1,"empty PR");\nstatic_assert(sizeof(CT_BUILD_COMMIT)==8,"CT SHA prefix");\nstatic_assert(sizeof(CT_BUILD_BRANCH)==9,"CT branch");\nint main(){return 0;}\n');
 const c=cp.spawnSync("c++",["-std=c++11","-Wall","-Wextra","-Werror","-I",dir,source,"-o",binary],{encoding:"utf8"});
 assert.equal(c.status,0,c.stderr);assert.equal(cp.spawnSync(binary,[],{encoding:"utf8"}).status,0);
 console.log("APPLICATION build metadata generator tests: PASS");
}finally{fs.rmSync(dir,{recursive:true,force:true});}
