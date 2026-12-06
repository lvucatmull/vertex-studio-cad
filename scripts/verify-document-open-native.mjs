import {execFile} from 'node:child_process';
import {promisify} from 'node:util';
import fs from 'node:fs/promises';
import path from 'node:path';
import assert from 'node:assert/strict';
import crypto from 'node:crypto';
const run=promisify(execFile),root=path.resolve(import.meta.dirname,'..');
const output=path.resolve(root,'deliverables/document-open-'+Date.now());
await fs.mkdir(output,{recursive:true});
const app=path.join(output,'Animation Studio Open Verification.app');
await run('ditto',[path.join(root,'release/Animation Studio Native.app'),app]);
await run('/usr/libexec/PlistBuddy',['-c','Set :CFBundleIdentifier studio.animation.open-verification',path.join(app,'Contents/Info.plist')]);
await run('codesign',['--force','--sign','-',app]);
const source='/Users/seongjoo/Movies/Animation Studio/Lamp Left Forward/lamp-left-forward.animation.json';
const sourceBytes=await fs.readFile(source),hash=b=>crypto.createHash('sha256').update(b).digest('hex');
const recovery='/Users/seongjoo/Library/Application Support/Animation Studio/recovery.json';
const recoveryBytes=await fs.readFile(recovery).catch(()=>null);
const existing=JSON.parse(await fs.readFile('/private/tmp/animation-native-state.json'));
await fs.writeFile(path.join(output,'original-session-state.json'),JSON.stringify(existing,null,2));
if(recoveryBytes)await fs.writeFile(path.join(output,'original-recovery-preserved.animation.json'),recoveryBytes);
const warm=path.join(output,'warm.animation.json'),invalid=path.join(output,'invalid.animation.json');
const warmData=JSON.parse(sourceBytes);warmData.name+=' / warm open';
await fs.writeFile(warm,JSON.stringify(warmData));await fs.writeFile(invalid,'{"format":"unrelated","model":"lamp-stage-rigged"}');
const wait=async(file,predicate=()=>true)=>{const deadline=Date.now()+60000;while(Date.now()<deadline){try{const d=JSON.parse(await fs.readFile(path.join(output,file)));if(predicate(d))return d;}catch{}await new Promise(r=>setTimeout(r,150));}throw Error('Timed out: '+file);};
let pid;
try{
  // Real Launch Services cold open: no --project argument.
  await run('open',['-g','-n','-a',app,source,'--args','--document-open-test','--output',output,'--recovery',path.join(output,'isolated-recovery.json'),'--look-through-render-camera']);
  const proof=await wait('document-playback-proof.json');pid=proof.pid;
  for(const key of ['playButtonAdvanced','spacePaused','lastFrameLooped','pausedAgain','fileMenuOpened','draftOpenRejected','draftPreserved'])assert.equal(proof[key],true,key);
  assert(proof.coldOpen.some(e=>e.source==='Launch Services'&&e.path===source&&e.accepted),'cold Launch Services delivery');
  assert(proof.samples.length>3);
  const probes=new Set(proof.samples.map(s=>JSON.stringify(s.meshProbe)));
  assert(probes.size>3,'mesh changes during playback');
  const captures=(await fs.readdir(output)).filter(f=>/^play-.*\.png$/.test(f));
  const captureHashes=await Promise.all(captures.map(async f=>({file:f,sha256:hash(await fs.readFile(path.join(output,f)))})));
  assert(new Set(captureHashes.map(f=>f.sha256)).size>3,'completed Metal UI frames differ');
  const frames=proof.samples.map(s=>s.frame);assert(Math.max(...frames)>185);assert(Math.min(...frames)<140);
  const beforeWarm=JSON.parse(await fs.readFile(path.join(output,'document-open-events.json')));
  // Bind this fixture only, then exercise the same default resolution as a
  // Finder double click, without changing the global JSON handler.
  const binder=path.join(output,'bind-file.swift');
  await fs.writeFile(binder,`import AppKit\nlet app=URL(fileURLWithPath:CommandLine.arguments[1])\nlet file=URL(fileURLWithPath:CommandLine.arguments[2])\nvar done=false\nNSWorkspace.shared.setDefaultApplication(at:app,toOpenFileAt:file){error in\nif let error=error{fputs("\\(error)\\n",stderr);exit(1)}\ndone=true\n}\nwhile !done {RunLoop.current.run(until:Date(timeIntervalSinceNow:0.02))}\nprint(NSWorkspace.shared.urlForApplication(toOpen:file)?.path ?? "none")\n`);
  const bound=await run('swift',[binder,app,warm]);assert.equal(bound.stdout.trim(),app);
  await run('open',['-g',warm]);
  const warmEvents=await wait('document-open-events.json',d=>d.length>beforeWarm.length&&d.at(-1).path===warm);
  assert.equal(warmEvents.at(-1).accepted,true);
  const warmState=await wait('native-live-state.json',d=>d.openedProject===warm);
  assert.equal(warmState.pid,pid);assert.equal(warmState.name,warmData.name);
  const previous=JSON.parse(await fs.readFile(warmEvents.at(-1).backup));assert.equal(previous.name,JSON.parse(sourceBytes).name);
  await run('open',['-g','-a',app,invalid]);
  const invalidEvents=await wait('document-open-events.json',d=>d.at(-1).path===invalid);assert.equal(invalidEvents.at(-1).accepted,false);
  const movie='/Users/seongjoo/Movies/Animation Studio/Lamp Left Forward/lamp-left-forward-metal-gpu-1080p24-288f.mov';
  await run('open',['-g','-a',app,movie]);
  const movieEvents=await wait('document-open-events.json',d=>d.at(-1).path===movie);assert.equal(movieEvents.at(-1).accepted,false);
  const state=await wait('native-live-state.json',d=>d.status.includes('QuickTime'));
  assert.equal(state.name,warmData.name);assert.equal(state.openedProject,warm);
  assert.equal(hash(await fs.readFile(source)),hash(sourceBytes));
  assert.equal(state.recoveryPath,path.join(output,'isolated-recovery.json'));
  // The owner may edit the original app concurrently; observe, never restore
  // its live recovery over newer work. Its starting bytes are backed up above.
  const originalRecoveryUnchanged=!recoveryBytes||hash(await fs.readFile(recovery))===hash(recoveryBytes);
  const result={output,app,pid,coldOpen:true,warmOpenSamePID:true,fileOpen:true,play:true,space:true,lastFrameLoop:true,draftOpenRejected:proof.draftOpenRejected,draftPreserved:proof.draftPreserved,meshSamples:probes.size,frames,captureHashes,invalidRejected:true,movRejected:true,sourceSHA256:hash(sourceBytes),isolatedRecoveryPath:state.recoveryPath,originalRecoveryUnchanged,events:movieEvents};
  await fs.writeFile(path.join(output,'verification.json'),JSON.stringify(result,null,2));console.log(JSON.stringify(result,null,2));
}finally{
  // Terminate only the isolated verification instance, never the owner session.
  if(!pid){try{pid=JSON.parse(await fs.readFile(path.join(output,'native-live-state.json'))).pid;}catch{}}
  if(pid&&pid!==existing.pid)try{process.kill(pid,'SIGTERM');}catch{}
}
