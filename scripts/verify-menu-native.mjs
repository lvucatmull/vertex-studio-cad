import {spawn} from 'node:child_process';
import {readFile,mkdir,rm,copyFile,writeFile} from 'node:fs/promises';
import path from 'node:path';
import assert from 'node:assert/strict';
const root=path.resolve(import.meta.dirname,'..'),output=path.join(root,'deliverables/modeling-rendering'),binary=path.join(root,'release/Animation Studio Native.app/Contents/MacOS/AnimationStudioNative');
await mkdir(output,{recursive:true});
await Promise.all(['native-menu-proof.json','native-video-status.json'].map(n=>rm(path.join(output,n),{force:true})));
const input=path.join(output,'native-input.animation.json');await copyFile(path.join(output,'rendered.animation.json'),input);
const proc=spawn(binary,['--self-test','--output',output,'--project',input],{env:{...process.env,STUDIO_MENU_TEST:'1'},stdio:['ignore','pipe','pipe']});
let stderr='',exited=false;proc.stderr.on('data',d=>stderr+=d);proc.on('exit',()=>exited=true);
try{
 const deadline=Date.now()+180000;let status;
 while(Date.now()<deadline){try{status=JSON.parse(await readFile(path.join(output,'native-video-status.json'),'utf8'));if(status.completed)break;}catch{}if(exited)throw Error('Native exited: '+stderr);await new Promise(r=>setTimeout(r,250));}
 assert.equal(status?.completed,true,'offline Metal video export');
 const proof=JSON.parse(await readFile(path.join(output,'native-menu-proof.json'),'utf8'));for(const [name,value] of Object.entries(proof))assert.equal(value,true,name);
 const original=JSON.parse(await readFile(input,'utf8')),roundtrip=JSON.parse(await readFile(path.join(output,'native-roundtrip.animation.json'),'utf8'));
 for(const key of ['rendering','lights','vertexOffsets','joints'])assert.deepEqual(roundtrip[key],original[key],key+' offline project roundtrip');
 await writeFile(path.join(output,'native-verification.json'),JSON.stringify({proof,video:status,embeddedRGBA:original.rendering.pixels.length/2},null,2));
 console.log('PASS native menus, live vertex/shadow intermediates, one-step undo, embedded texture roundtrip and Metal video');
}finally{proc.kill('SIGTERM');}
