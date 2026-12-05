import test from 'node:test';
import assert from 'node:assert/strict';
import {spawnSync} from 'node:child_process';
import {mkdtempSync,copyFileSync,readFileSync,writeFileSync,symlinkSync,readdirSync,rmSync} from 'node:fs';
import os from 'node:os';
import path from 'node:path';
const root=path.resolve(import.meta.dirname,'..'),dir=mkdtempSync(path.join(os.tmpdir(),'studio-headless-test-'));
const bin=path.join(root,'release/headless/studio-headless');
const args=['--root',dir,'--assets',path.join(root,'public/assets/meshes'),'--encoder',process.env.FFMPEG||path.join(root,'release/headless/ffmpeg')];
copyFileSync(path.join(root,'tests/fixtures/lamp-headless.animation.json'),path.join(dir,'shot.json'));
const rpc=(id,method,params={})=>({jsonrpc:'2.0',id,method,params});
const init=rpc(1,'initialize',{protocolVersion:'2025-06-18',capabilities:{},clientInfo:{name:'test',version:'1'}});
const ready={jsonrpc:'2.0',method:'notifications/initialized'};
function run(messages,mode='mcp',options=[]){const p=spawnSync(bin,[...args,...options,mode],{input:messages.map(m=>typeof m==='string'?m:JSON.stringify(m)).join('\n')+'\n',encoding:'utf8',maxBuffer:8*1024*1024});assert.equal(p.signal,null);return {status:p.status,responses:p.stdout.trim().split('\n').filter(Boolean).map(JSON.parse)};}
test.after(()=>rmSync(dir,{recursive:true,force:true}));
test('MCP lifecycle, negotiation, notifications and protocol errors',()=>{
 const {responses:r,status}=run(['{bad',rpc(0,'tools/list'),init,ready,rpc(2,'tools/list'),rpc(3,'missing'),rpc(4,'tools/call',{name:'missing'}),{jsonrpc:'2.0',id:5,method:4},rpc(6,'ping')]);
 assert.equal(status,0);assert.equal(r[0].error.code,-32700);assert.equal(r[1].error.code,-32002);assert.equal(r[2].result.protocolVersion,'2025-06-18');assert.equal(r[3].result.tools.length,9);assert.equal(r[4].error.code,-32601);assert.equal(r[5].error.code,-32602);assert.equal(r[6].error.code,-32600);assert.deepEqual(r[7].result,{});
 assert.equal(run(['x'.repeat(1024*1024+1)]).responses[0].error.code,-32700);
});
test('Failed open/key edit preserve live document; errors stay in MCP tool results',()=>{
 writeFileSync(path.join(dir,'invalid.json'),'{}');
 const call=(id,name,arguments_={})=>rpc(id,'tools/call',{name,arguments:arguments_});
 const {responses:r}=run([init,ready,call(2,'open',{path:'shot.json'}),call(3,'info'),call(4,'open',{path:'invalid.json'}),call(5,'set_key',{target:'rig',index:9999,channel:0,frame:2,value:0}),call(6,'info'),call(7,'set_key',{target:'camera',index:0,channel:8,frame:2,value:0}),call(8,'info'),call(9,'save',{path:'shot.json'})]);
 assert.equal(r[3].result.isError,true);assert.equal(r[4].result.isError,true);assert.equal(r[6].result.isError,true);assert.equal(r[8].result.isError,true);assert.deepEqual(r[2].result,r[5].result);assert.deepEqual(r[2].result,r[7].result);
});
test('Trust boundary, symlinks, atomic no-clobber saves and shell characters',()=>{
 symlinkSync(os.tmpdir(),path.join(dir,'outside'));
 const original=readFileSync(path.join(dir,'shot.json'));
 const {responses:r,status}=run([
  {tool:'open',arguments:{path:'shot.json'}},
  {tool:'save',arguments:{path:'../escaped.json'}},
  {tool:'save',arguments:{path:'outside/escaped.json'}},
  {tool:'save',arguments:{path:'shot.json'}},
  {tool:'save',arguments:{path:'literal-$(touch injection).json'}},
  {tool:'open',arguments:{path:'literal-$(touch injection).json'}},
 ],'batch');
 assert.equal(status,1);assert.equal(r[1].ok,false);assert.equal(r[2].ok,false);assert.equal(r[3].ok,false);assert.equal(r[4].ok,true);assert.equal(r[5].ok,true);assert.deepEqual(readFileSync(path.join(dir,'shot.json')),original);assert(!readdirSync(dir).some(f=>f.startsWith('.studio-')));
});
test('Failed encoder leaves no final or temporary output',()=>{
 const p=spawnSync(bin,[...args.slice(0,-1),'/usr/bin/false','--shot','shot.json','cli','render_png',JSON.stringify({path:'failed.png',frame:1,width:16,height:16,samples:1,shadow_samples:1})],{encoding:'utf8'});
 assert.equal(p.status,1);assert.equal(JSON.parse(p.stdout).ok,false);assert(!readdirSync(dir).some(f=>f==='failed.png'||f.startsWith('.studio-')));
});
