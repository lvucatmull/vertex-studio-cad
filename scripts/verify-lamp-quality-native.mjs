import {spawn} from 'node:child_process';
import {readFile,writeFile,mkdir,rm,copyFile} from 'node:fs/promises';
import path from 'node:path';
import assert from 'node:assert/strict';
import crypto from 'node:crypto';
import {inspectSceneVideo} from './inspect-scene-video.mjs';
const root=path.resolve(import.meta.dirname,'..'),output=path.join(root,'deliverables/lamp-quality/native');
await mkdir(output,{recursive:true});await rm(path.join(output,'native-video-status.json'),{force:true});
const original=await readFile(path.join(root,'tests/fixtures/hop-study.animation.json'));
const started=Date.now();
const proc=spawn(path.join(root,'release/Animation Studio Native.app/Contents/MacOS/AnimationStudioNative'),['--self-test','--output',output],{env:{...process.env,STUDIO_RAY_TEST:'1',STUDIO_LAMP_TEST:'1',STUDIO_EXPORT_TEST:'1',STUDIO_TEST_DPI:'1'},stdio:['ignore','pipe','pipe']});
let stderr='',exited=false;proc.stderr.on('data',x=>stderr+=x);proc.on('exit',()=>exited=true);
try{
 let result;const deadline=Date.now()+1800000;
 while(Date.now()<deadline){try{result=JSON.parse(await readFile(path.join(output,'native-video-status.json'),'utf8'));if(result.completed||result.error)break;}catch{}if(exited)throw Error(stderr);await new Promise(r=>setTimeout(r,200));}
 assert.equal(result?.completed,true,JSON.stringify(result));assert.equal(result.frames,288);assert.equal(result.fps,24);assert.equal(result.sceneOnly,true);
 const ui=JSON.parse(await readFile(path.join(output,'lamp-native-ui-proof.json'),'utf8'));for(const [k,v] of Object.entries(ui))assert.equal(v,true,k);
 const exportUI=JSON.parse(await readFile(path.join(output,'native-export-ui-proof.json'),'utf8'));assert.equal(exportUI.fileMenuExport,true);
 const trace=JSON.parse(await readFile(path.join(output,'native-export-trace.json'),'utf8'));assert.equal(trace.length,288);
 trace.forEach((t,i)=>{assert.equal(t.renderEngine,'RayTracing');assert.deepEqual(t.size,[1920,1080]);assert(t.rayMs>0);assert.equal(t.sourceFrame,i+1);assert.equal(t.timestampNumerator,i);assert.equal(t.timestampDenominator,24);assert(t.gpuComplete);assert(t.framing.vertices>1000);assert(t.framing.marginPixels>36);assert(t.framing.minimumDepth>0);});
 const first=trace[0].framing.cameraPose,last=trace.at(-1).framing.cameraPose,mid=trace[143].framing.cameraPose;assert.notDeepEqual(first,last);assert(mid[0]>first[0]&&mid[0]<last[0]);assert(mid[6]>first[6]&&mid[6]<last[6]);
 const saved=JSON.parse(await readFile(path.join(output,'lamp-stage.animation.json'),'utf8'));assert.equal(saved.model,'lamp-stage-rigged');assert.equal(saved.cameras.length,1);assert.equal(saved.cameras[0].channels[0].keys.length,2);
 await copyFile(result.file,path.join(output,'lamp-stage.mov'));
 const decoded=await inspectSceneVideo(path.join(output,'lamp-stage.mov'),{output,width:1920,height:1080,indices:[141,165,287]});
 const proof={elapsedSeconds:(Date.now()-started)/1000,raySeconds:trace.reduce((s,t)=>s+t.rayMs/1000,0),minRayMs:Math.min(...trace.map(t=>t.rayMs)),maxRayMs:Math.max(...trace.map(t=>t.rayMs)),ui,exportUI,frames:decoded.frames,duration:decoded.duration,fps:decoded.fps,timeBase:decoded.timeBase,minimumMargin:Math.min(...trace.map(t=>t.framing.marginPixels)),firstCamera:first,middleCamera:mid,lastCamera:last,originalRobotSHA256:crypto.createHash('sha256').update(original).digest('hex'),movieSHA256:crypto.createHash('sha256').update(await readFile(result.file)).digest('hex')};
 await writeFile(path.join(output,'lamp-native-proof.json'),JSON.stringify(proof,null,2));console.log(JSON.stringify(proof,null,2));
}finally{proc.kill('SIGTERM');}
