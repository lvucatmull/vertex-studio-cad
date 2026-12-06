import fs from "node:fs/promises";
import path from "node:path";
import {pathToFileURL} from "node:url";
import assert from "node:assert/strict";
const base=process.env.GLTF_VALIDATOR_ROOT||"/private/tmp/studio-glb-validator/node_modules/gltf-validator";
const {default:validator}=await import(pathToFileURL(path.join(base,"index.js")));
await fs.mkdir("docs/evidence/launch",{recursive:true});
for(const name of ["weighted-isolated.glb","human-isolated.glb","native/native-rig.glb","web/weighted.glb"]){const report=await validator.validateBytes(new Uint8Array(await fs.readFile("deliverables/launch/"+name)));await fs.writeFile("docs/evidence/launch/"+name.replaceAll("/","-")+"-validator.json",JSON.stringify(report,null,2));assert.equal(report.issues.numErrors,0,name);assert.equal(report.issues.numWarnings,0,name);console.log(name,"0 errors / 0 warnings");}
