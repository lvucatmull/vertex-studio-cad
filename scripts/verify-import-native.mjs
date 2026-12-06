import {spawn} from 'node:child_process';
import fs from 'node:fs/promises';
import path from 'node:path';
import assert from 'node:assert/strict';
const root=path.resolve(import.meta.dirname,'..'),output=path.join(root,'deliverables/import-native-'+Date.now());
await fs.mkdir(output,{recursive:true});
await fs.cp(path.join(root,'tests/fixtures/import'),path.join(output,'source'),{recursive:true});
const proc=spawn(path.join(root,'release/Animation Studio Native.app/Contents/MacOS/AnimationStudioNative'),['--self-test','--output',output,'--project','/Users/seongjoo/Movies/Animation Studio/Lamp Left Forward/lamp-left-forward.animation.json'],{env:{...process.env,STUDIO_IMPORT_TEST:'1',STUDIO_IMPORT_FILE:path.join(output,'source/import-cube.glb'),STUDIO_TEST_DPI:'1'},stdio:['ignore','pipe','pipe']});
let stderr='';proc.stderr.on('data',d=>stderr+=d);const timer=setTimeout(()=>proc.kill('SIGTERM'),120000);
try{const code=await new Promise(resolve=>proc.on('exit',resolve));assert.equal(code,0,stderr);const proof=JSON.parse(await fs.readFile(path.join(output,'import-native-proof.json')));for(const[k,v]of Object.entries(proof))if(k!=='originalRange')assert.equal(v,true,k);assert.equal(proof.sourceRelocation,true);const state=JSON.parse(await fs.readFile(path.join(output,'native-live-state.json')));assert.equal(state.openedProject,path.join(output,'native-human.animation.json'));proof.fileOpenImported=true;await fs.writeFile(path.join(output,'import-native-verification.json'),JSON.stringify({output,proof},null,2));console.log(JSON.stringify({output,proof},null,2));}finally{clearTimeout(timer);}
