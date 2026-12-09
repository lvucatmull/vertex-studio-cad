import {spawn,execFileSync} from 'node:child_process';
import fs from 'node:fs/promises';
import path from 'node:path';
const root=process.cwd(),dir=path.join(root,'deliverables/workspace');
const binary=path.join(root,'release/Animation Studio Native.app/Contents/MacOS/AnimationStudioNative');
const running=execFileSync('ps',['-axo','pid=,comm='],{encoding:'utf8'}).split('\n').filter(line=>line.trim().endsWith('/AnimationStudioNative'));
if(running.length)throw new Error('An Animation Studio app is already running. Save its work and close it before this isolated integration run.');
await fs.mkdir(dir,{recursive:true});
for(const mode of ['TEST','RESTORE']){
  const child=spawn(binary,['--recovery',path.join(dir,'test-recovery.json')],{env:{...process.env,[`STUDIO_WORKSPACE_${mode}`]:dir},stdio:['ignore','pipe','pipe']});
  let output='';child.stdout.on('data',chunk=>output+=chunk);child.stderr.on('data',chunk=>output+=chunk);
  const timer=setTimeout(()=>child.kill('SIGTERM'),45000);
  const code=await new Promise(resolve=>child.on('exit',resolve));clearTimeout(timer);
  await fs.writeFile(path.join(dir,`native-${mode.toLowerCase()}.log`),output);
  if(code!==0)throw new Error(`Native ${mode} failed (${code}): ${output}`);
}
for(const file of ['native-proof.json','native-restore-proof.json']){
  const proof=JSON.parse(await fs.readFile(path.join(dir,file),'utf8'));
  const failed=Object.entries(proof).filter(([,value])=>value===false);
  if(failed.length)throw new Error(`${file}: ${failed.map(([key])=>key).join(', ')}`);
}
console.log('PASS native workspace: real menus and ImGui clicks, independent OS windows, shared edits, close/reopen, persisted appearance/layout after process restart and defaults');
