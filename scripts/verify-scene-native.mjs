import {spawn} from 'node:child_process';
import {readFile,mkdir,rm,writeFile} from 'node:fs/promises';
import path from 'node:path';import assert from 'node:assert/strict';import crypto from 'node:crypto';
import {inspectSceneVideo} from './inspect-scene-video.mjs';
const root=path.resolve(import.meta.dirname,'..'),output=process.env.STUDIO_SCENE_OUTPUT||path.join(root,'deliverables/export-fixes/native');
const project=process.env.STUDIO_SCENE_PROJECT||path.join(root,'tests/fixtures/hop-study.animation.json'),binary=path.join(root,'release/Animation Studio Native.app/Contents/MacOS/AnimationStudioNative');
await mkdir(output,{recursive:true});await rm(path.join(output,'native-video-status.json'),{force:true});
const bytes=await readFile(project),original=JSON.parse(bytes),digest=crypto.createHash('sha256').update(bytes).digest('hex');
const proc=spawn(binary,['--self-test','--project',project,'--output',output],{env:{...process.env,STUDIO_EXPORT_TEST:'1',STUDIO_EXPORT_DELAY_MS:'60',STUDIO_TEST_DPI:'1'},stdio:['ignore','pipe','pipe']});
let stderr='',exited=false;proc.stderr.on('data',d=>stderr+=d);proc.on('exit',()=>exited=true);
try{
 const started=Date.now(),deadline=started+240000;let result;
 while(Date.now()<deadline){try{result=JSON.parse(await readFile(path.join(output,'native-video-status.json'),'utf8'));if(result.completed||result.error)break;}catch{}if(exited)throw Error('Native app exited: '+stderr);await new Promise(r=>setTimeout(r,200));}
 assert.equal(result?.completed,true,JSON.stringify(result));assert.equal(result.frames,288);assert.equal(result.fps,24);assert.equal(result.sceneOnly,true);assert(Date.now()-started>17000,'slow renderer exercised');
 const ui=JSON.parse(await readFile(path.join(output,'native-export-ui-proof.json'),'utf8'));for(const key of ['fileMenuExport','rigVisible','modelingPanelVisible','renderPanelVisible'])assert.equal(ui[key],true,key);
 const trace=JSON.parse(await readFile(path.join(output,'native-export-trace.json'),'utf8'));assert.equal(trace.length,288);trace.forEach((t,i)=>{assert.equal(t.sourceFrame,i+1);assert.equal(t.timestampNumerator,i);assert.equal(t.timestampDenominator,24);assert.equal(t.gpuComplete,true);});assert.notDeepEqual(trace[125].meshProbe,trace[146].meshProbe);
 const roundtrip=JSON.parse(await readFile(path.join(output,'native-roundtrip.animation.json'),'utf8'));assert.deepEqual(roundtrip,original);assert.equal(crypto.createHash('sha256').update(await readFile(project)).digest('hex'),digest);
 const decoded=await inspectSceneVideo(result.file,{output});
 const proof={digest,result,ui,wallMs:Date.now()-started,frames:decoded.frames,ptsTimeBase:decoded.timeBase,decodedPosePixels:decoded.changedPosePixels};await writeFile(path.join(output,'native-scene-proof.json'),JSON.stringify(proof,null,2));console.log(JSON.stringify(proof,null,2));
}finally{proc.kill('SIGTERM');}
