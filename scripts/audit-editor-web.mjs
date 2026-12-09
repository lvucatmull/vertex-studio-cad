// Capture the running C++ UI through Orca; no second browser or app instance.
import {execFileSync} from 'node:child_process';
import {mkdirSync,copyFileSync,writeFileSync} from 'node:fs';
import path from 'node:path';
const page=process.argv[2];if(!page)throw Error('Pass the existing Orca browser page ID');
const root=path.resolve(import.meta.dirname,'..'),out=path.join(root,'deliverables/design-system/web');mkdirSync(out,{recursive:true});
const cli=process.env.ORCA_CLI_COMMAND||'orca';
const call=(...args)=>execFileSync(cli,args,{encoding:'utf8',maxBuffer:8*1024*1024});
function evaluate(expression){const r=JSON.parse(call('eval','--page',page,'--expression',expression,'--json'));if(!r.ok)throw Error(JSON.stringify(r));return JSON.parse(r.result.result);}
function command(c){return evaluate(`(()=>{const s=JSON.parse(Module.ccall('studio_command','string',['string'],[${JSON.stringify(JSON.stringify(c))}]));return {error:s.error||'',preferences:s.preferences,selected:s.selected,count:s.joints.length}})()`);}
function capture(name){evaluate('new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(()=>resolve(true))))');const r=call('screenshot','--page',page);const match=r.match(/Screenshot saved to (.+) \(png\)/);if(!match)throw Error(r);copyFileSync(match[1],path.join(out,name+'.png'));console.log(name);}
const proof={};
call('viewport','--page',page,'--width','1632','--height','946','--json');
proof.reload=evaluate(`(()=>{let data=JSON.parse(localStorage.getItem('joint-audit-project'));let s=JSON.parse(Module.ccall('studio_command','string',['string'],[JSON.stringify({op:'load',data})]));return s.rigSchema.at(-1).bind[12]===2.5})()`);
command({op:'select',joint:8});
let p=evaluate(`JSON.parse(Module.ccall('studio_state','string',[],[])).preferences`);p.theme=0;p.accent=1;p.uiScale=p.fontScale=1;command({op:'preferences',data:p});
command({op:'key',joint:8,channel:0});command({op:'seek',frame:24});command({op:'value',joint:8,channel:0,value:1});command({op:'seek',frame:1});
for(let id=0;id<9;id++){
  if(id===5){command({op:'createCamera'});capture('camera-created');call('snapshot','--page',page,'--json');const r=evaluate(`Object.entries(JSON.parse(Module.ccall('studio_state','string',[],[])).widgets).find(([k])=>k.startsWith('Camera: '))[1]`);call('mouse','click','--page',page,'--x',String(Math.round(r[0]+20)),'--y',String(Math.round(r[1]+r[3]/2)),'--json');}
  command({op:'panel',id,action:'open'});
  capture('dark-'+id);
}
p=evaluate(`JSON.parse(Module.ccall('studio_state','string',[],[])).preferences`);p.theme=1;p.accent=2;command({op:'preferences',data:p});command({op:'panel',id:8,action:'open'});capture('light-settings');
p.theme=2;p.accent=3;command({op:'preferences',data:p});command({op:'panel',id:1,action:'open'});capture('system-rig');
command({op:'panel',id:1,action:'detach'});capture('detached-rig');proof.detached=evaluate(`JSON.parse(Module.ccall('studio_state','string',[],[])).preferences.panels[1].detached`);
command({op:'panel',id:1,action:'dock'});proof.docked=!evaluate(`JSON.parse(Module.ccall('studio_state','string',[],[])).preferences.panels[1].detached`);
call('viewport','--page',page,'--width','1000','--height','760','--json');p.theme=1;p.uiScale=1.2;p.fontScale=1.2;command({op:'preferences',data:p});command({op:'panel',id:8,action:'open'});capture('light-scaled-narrow');
proof.noJointLoss=command({op:'panel',id:8,action:'close'}).count===9;
writeFileSync(path.join(out,'proof.json'),JSON.stringify(proof,null,2));
