import {spawn} from 'node:child_process';
import fs from 'node:fs/promises';
import path from 'node:path';
import assert from 'node:assert/strict';
import crypto from 'node:crypto';
const backend=process.argv[2]||'GPU',frames=+(process.argv[3]||288);
const source=process.env.STUDIO_RAY_SOURCE||'/Users/seongjoo/Movies/Animation Studio/Lamp Camera Turn/lamp-camera-turn.animation.json';
const original=await fs.readFile(source),output=path.resolve(process.env.STUDIO_RAY_ROOT||"deliverables/gpu-ray-comparison",`native-${backend.toLowerCase()}-${frames}`);await fs.mkdir(output,{recursive:true});
let input=JSON.parse(original);if(frames!==288){input.end=frames;input.frame=1;for(const item of [...input.joints,...input.cameras])for(const c of item.channels)c.keys=c.keys.filter(k=>k.frame<=frames);}
const fixture=path.join(output,'input.animation.json');await fs.writeFile(fixture,frames===288?original:JSON.stringify(input));
await fs.rm(path.join(output,'native-video-status.json'),{force:true});
const env={...process.env,STUDIO_EXPORT_TEST:'1',STUDIO_RAY_TEST:'1',STUDIO_TEST_DPI:'1'};delete env.STUDIO_GPU_TEST;if(backend==='GPU')env.STUDIO_GPU_TEST='1';
const started=Date.now();const proc=spawn(path.resolve('release/Animation Studio Native.app/Contents/MacOS/AnimationStudioNative'),['--self-test','--project',fixture,'--output',output],{env,stdio:['ignore','pipe','pipe']});
let log='',exited=false;proc.stderr.on('data',x=>log+=x);proc.stdout.on('data',x=>log+=x);proc.on('exit',()=>exited=true);
try{
 let result;const until=Date.now()+24*3600*1000;let progress=Date.now();
 while(Date.now()<until){
  try{result=JSON.parse(await fs.readFile(path.join(output,'native-video-status.json'),'utf8'));if(result.completed||result.error)break;}catch{}
  if(exited)throw Error('Native app exited: '+log);
  if(Date.now()-progress>15000){progress=Date.now();try{const state=JSON.parse(await fs.readFile(path.join(output,'native-live-state.json'),'utf8'));console.log(JSON.stringify({status:state.status,frame:state.frame,rayMs:state.rayMs}));}catch{}}
  await new Promise(r=>setTimeout(r,250));
 }
 assert.equal(result?.completed,true,JSON.stringify(result));assert.equal(result.frames,frames);
 const trace=JSON.parse(await fs.readFile(path.join(output,'native-export-trace.json'),'utf8'));assert.equal(trace.length,frames);for(const t of trace)assert.equal(t.rayBackend,backend);
 for(let i=0;i<100;i++){try{await fs.access(path.join(output,'native-export-ui-proof.json'));break;}catch{await new Promise(r=>setTimeout(r,100));}}
 const ui=JSON.parse(await fs.readFile(path.join(output,'native-export-ui-proof.json'),'utf8'));assert(ui.fileMenuExport||frames===2,'actual export menu proof');
 await fs.copyFile(result.file,path.join(output,(process.env.STUDIO_RAY_NAME||"lamp-camera-turn")+".mov"));
 await fs.writeFile(path.join(output,'proof.json'),JSON.stringify({backend,source,sourceSHA256:crypto.createHash('sha256').update(original).digest('hex'),processWallSeconds:(Date.now()-started)/1000,startedAt:new Date(started).toISOString(),finishedAt:new Date().toISOString(),result,ui,log},null,2));console.log(JSON.stringify(result,null,2));
}finally{proc.kill('SIGTERM');if(!exited)await new Promise(resolve=>proc.once('exit',resolve));}
