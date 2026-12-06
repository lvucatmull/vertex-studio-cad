import {spawn} from 'node:child_process';
import fs from 'node:fs/promises';
import path from 'node:path';
import assert from 'node:assert/strict';
const root=path.resolve(import.meta.dirname,'..'),output=path.join(root,'deliverables/editor-ui-native-'+Date.now());
await fs.mkdir(output,{recursive:true});
const proc=spawn(path.join(root,'release/Animation Studio Native.app/Contents/MacOS/AnimationStudioNative'),['--self-test','--output',output,'--project','/Users/seongjoo/Movies/Animation Studio/Lamp Left Forward/lamp-left-forward.animation.json'],{env:{...process.env,STUDIO_EDITOR_UI_TEST:'1',STUDIO_TEST_DPI:'1'},stdio:['ignore','pipe','pipe']});
let stderr='';proc.stderr.on('data',d=>stderr+=d);const timer=setTimeout(()=>proc.kill('SIGTERM'),90000);
try{const code=await new Promise(resolve=>proc.on('exit',resolve));assert.equal(code,0,stderr);const proof=JSON.parse(await fs.readFile(path.join(output,'editor-ui-proof.json')));for(const[k,v]of Object.entries(proof))assert.equal(v,true,k);console.log(JSON.stringify({output,proof},null,2));}finally{clearTimeout(timer);}
