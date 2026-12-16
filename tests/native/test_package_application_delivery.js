#!/usr/bin/env node
"use strict";
const assert=require("node:assert/strict"),fs=require("node:fs"),os=require("node:os"),path=require("node:path"),cp=require("node:child_process"),crypto=require("node:crypto");
const root=path.resolve(__dirname,"../.."),script=path.join(root,"tools/package_application_delivery.py"),tmp=fs.mkdtempSync(path.join(os.tmpdir(),"scaleprinter-package-"));
const ct=path.join(tmp,"CT"),app=path.join(tmp,"APP"),art=path.join(tmp,"artifacts"),out=path.join(tmp,"out");
try{
 for(const d of [ct,app,path.join(art,"esp32c3"),path.join(art,"classic-esp32")])fs.mkdirSync(d,{recursive:true});
 fs.writeFileSync(path.join(ct,"ct.ino"),"ct");fs.writeFileSync(path.join(app,"app.h"),"app");
 for(const [target,fqbn] of [["esp32c3","esp32:esp32:esp32c3:PartitionScheme=min_spiffs"],["classic-esp32","esp32:esp32:esp32:PartitionScheme=min_spiffs"]]){
  const folder=path.join(art,target);fs.writeFileSync(path.join(folder,"firmware.bin"),Buffer.from(target));fs.writeFileSync(path.join(folder,"resource-profile.txt"),"Sketch uses 100 bytes\nGlobal variables use 20 bytes\n");
  fs.writeFileSync(path.join(folder,"application-build-manifest.json"),JSON.stringify({
   application:{name:"ScalePrinter",version:"0.1.0-dev",requested_ref:"b".repeat(40),resolved_commit:"b".repeat(40),branch:"feature/test",pull_request:"12",build_type:"pull_request"},
   ct:{version:"1.0.0",requested_ref:"1405cfc1d135c4bfc281f1be7341e66b5e9f4db3",resolved_commit:"a".repeat(40)},
   ci:{run_id:"123",run_number:"4",run_attempt:"1",repository:"igor365days/ScalePrinter",run_url:"https://example.test/run/123",workflow:"integration"},
   build:{target,fqbn,partition:"min_spiffs",arduino_cli_version:"arduino-cli 1.6.0",arduino_esp32_core_version:"3.3.12"},
   ct_app_build:{CT_APP_BUILD_NAME:"ScalePrinter",CT_APP_BUILD_VERSION:"0.1.0-dev",CT_APP_BUILD_COMMIT:"b".repeat(40),CT_APP_BUILD_BRANCH:"feature/test",CT_APP_BUILD_PR:"12",CT_APP_BUILD_RUN:"4",CT_APP_BUILD_TYPE:"pull_request"}
  }));
 }
 const args=["python3",script,"--artifacts-dir",art,"--ct-source",ct,"--app-source",app,"--output-dir",out,"--ct-sha","a".repeat(40),"--app-sha","b".repeat(40),"--ct-ref","1405cfc1d135c4bfc281f1be7341e66b5e9f4db3","--app-ref","b".repeat(40),"--app-branch","feature/test","--app-version","0.1.0-dev","--ct-version","1.0.0","--pr-number","12","--build-type","pull_request","--run-id","123","--run-number","4","--run-attempt","1","--repository","igor365days/ScalePrinter","--run-url","https://example.test/run/123","--workflow","integration"];
 const run=cp.spawnSync(args[0],args.slice(1),{encoding:"utf8"});assert.equal(run.status,0,run.stderr);
 const manifest=JSON.parse(fs.readFileSync(path.join(out,"manifest.json"),"utf8"));assert.equal(manifest.targets.length,2);assert.equal(manifest.application.resolved_commit,"b".repeat(40));assert.equal(manifest.ct.resolved_commit,"a".repeat(40));assert.equal(manifest.ct_app_build.CT_APP_BUILD_NAME,"ScalePrinter");
 for(const target of manifest.targets){const file=path.join(out,target.firmware.filename);assert.equal(crypto.createHash("sha256").update(fs.readFileSync(file)).digest("hex"),target.firmware.sha256);}
 const sums=fs.readFileSync(path.join(out,"SHA256SUMS"),"utf8");assert.ok(sums.includes("manifest.json"));assert.ok(fs.existsSync(path.join(out,manifest.source_archive.filename)));
 console.log("APPLICATION complete delivery packaging tests: PASS");
}finally{fs.rmSync(tmp,{recursive:true,force:true});}
