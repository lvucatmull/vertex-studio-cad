import {spawn} from 'node:child_process';
import fs from 'node:fs/promises';
import path from 'node:path';
import assert from 'node:assert/strict';
const root=path.resolve(import.meta.dirname,'..');
for(const name of ['lamp','lamp-prop']){
 const output=path.join(root,'deliverables/glb-export/native-'+name);await fs.mkdir(output,{recursive:true});
 const proc=spawn(path.join(root,'release/Animation Studio Native.app/Contents/MacOS/AnimationStudioNative'),['--self-test','--output',output,'--project',path.join(root,'deliverables/glb-export/'+name+'.animation.json')],{env:{...process.env,STUDIO_GLB_TEST:'1',STUDIO_TEST_DPI:'1'},stdio:['ignore','pipe','pipe']});
 let stderr='';proc.stderr.on('data',d=>stderr+=d);const timer=setTimeout(()=>proc.kill('SIGTERM'),90000);
 try{const code=await new Promise(resolve=>proc.on('exit',resolve));assert.equal(code,0,stderr);const proof=JSON.parse(await fs.readFile(path.join(output,'glb-native-proof.json')));for(const[k,v]of Object.entries(proof))assert.equal(v,true,k);const bytes=await fs.readFile(path.join(output,'lamp.glb'));assert.equal(bytes.toString('ascii',0,4),'glTF');const j=JSON.parse(bytes.toString('utf8',20,20+bytes.readUInt32LE(12)));assert.equal(j.skins[0].joints.length,name==='lamp'?10:11);console.log(name,proof);}finally{clearTimeout(timer);}
}
