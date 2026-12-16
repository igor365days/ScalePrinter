#!/usr/bin/env node
"use strict";
const assert=require("node:assert/strict"),fs=require("node:fs"),path=require("node:path"),root=path.resolve(__dirname,"../..");
const workflow=fs.readFileSync(path.join(root,".github/workflows/application-integration.yml"),"utf8");
const helper=fs.readFileSync(path.join(root,"tools/application_build_metadata.py"),"utf8");
const pack=fs.readFileSync(path.join(root,"tools/package_application_delivery.py"),"utf8");
const app=fs.readFileSync(path.join(root,"applications/scaleprinter/scaleprinter_application.h"),"utf8");
for(const m of ["CT_APP_BUILD_NAME","CT_APP_BUILD_VERSION","CT_APP_BUILD_COMMIT","CT_APP_BUILD_BRANCH","CT_APP_BUILD_PR","CT_APP_BUILD_RUN","CT_APP_BUILD_TYPE"])assert.ok(helper.includes(m));
assert.match(app,/APPLICATION_NAME\[\]\s*=\s*"ScalePrinter"/);assert.match(app,/APPLICATION_VERSION\[\]\s*=\s*"0\.1\.0-dev"/);
assert.ok(workflow.includes("1405cfc1d135c4bfc281f1be7341e66b5e9f4db3"));
assert.ok(workflow.includes("external/ScalePrinter/tools/application_build_metadata.py"));
assert.ok(!workflow.includes("python3 tools/application_build_metadata.py"));
assert.ok(workflow.includes("REQUESTED_APP_REF")&&workflow.includes("REQUESTED_CT_REF"));
assert.ok(workflow.includes("ct_build_info_defaults.h")&&workflow.includes("CT_BUILD_COMMIT"));
assert.ok(workflow.includes("scaleprinter-build-*")&&workflow.includes("package_application_delivery.py"));
assert.ok(pack.includes("SHA256SUMS")&&pack.includes("source_archive")&&pack.includes("resolved_commit"));
console.log("APPLICATION metadata contract wiring: PASS");
