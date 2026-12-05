import {spawnSync} from 'node:child_process';
import {readFile,writeFile,mkdir,copyFile,symlink} from 'node:fs/promises';
import path from 'node:path';
import {pathToFileURL} from 'node:url';
import assert from 'node:assert/strict';
import crypto from 'node:crypto';
const root=path.resolve(import.meta.dirname,'..');
const output=process.env.HEADLESS_OUTPUT||path.join(root,'deliverables/headless',new Date().toISOString().replaceAll(':','-'));
const ffmpeg=process.env.FFMPEG||'/private/tmp/lamp-ffmpeg';
const sdk=process.env.MCP_SDK_DIR||'/private/tmp/studio-headless-mcp-sdk/node_modules/@modelcontextprotocol/sdk';
const {Client}=await import(pathToFileURL(path.join(sdk,'dist/esm/client/index.js')));
const {StdioClientTransport}=await import(pathToFileURL(path.join(sdk,'dist/esm/client/stdio.js')));
await mkdir(output,{recursive:true});
const source=path.join(root,'tests/fixtures/lamp-headless.animation.json');
const original=await readFile(source);await writeFile(path.join(output,'original.animation.json'),original);
const binary=path.join(root,'release/headless/studio-headless');
const args=['--root',output,'--assets',path.join(root,'public/assets/meshes'),'--encoder',ffmpeg];
function cli(tool,arguments_={},shot='original.animation.json',ok=true){const r=spawnSync(binary,[...args,'--shot',shot,'cli',tool,JSON.stringify(arguments_)],{encoding:'utf8',maxBuffer:8*1024*1024});assert.equal(r.status,ok?0:1,r.stderr||r.stdout);let j=JSON.parse(r.stdout);assert.equal(j.ok,ok);return ok?j.result:j;}
function runBatch(requests){let r=spawnSync(binary,[...args,'batch'],{input:requests.map(x=>JSON.stringify({tool:x[0],arguments:x[1]||{}})).join('\n')+'\n',encoding:'utf8',maxBuffer:8*1024*1024});assert.equal(r.status,0,r.stdout+r.stderr);return r.stdout.trim().split('\n').map(x=>JSON.parse(x).result);}
const proof={output,binary,originalSHA256:crypto.createHash('sha256').update(original).digest('hex')};
proof.info=cli('info');assert.equal(proof.info.lastFrame,288);assert.equal(proof.info.fps,24);
assert.deepEqual(cli('rig',{frame:240}),cli('rig',{frame:288}));proof.rigHold240Through288=true;
const edits=[['open',{path:'original.animation.json'}],['set_key',{target:'rig',index:0,channel:0,frame:12,value:.125,mode:'smooth'}],['set_key',{target:'rig',index:0,channel:0,frame:12,value:.25,mode:'linear'}],['set_key',{target:'camera',index:0,channel:6,frame:12,value:36}],['save',{path:'cli-edited.animation.json'}],['open',{path:'cli-edited.animation.json'}],['tracks']];
const batch=runBatch(edits);assert.equal(batch.at(-1).joints[0].channels[0].keys.find(k=>k.frame===12).value,.25);
cli('save',{path:'original.animation.json'},undefined,false);cli('open',{path:'../outside.json'},undefined,false);cli('render_png',{path:'bad.png',frame:289},undefined,false);cli('set_key',{target:'rig',index:9999,channel:0,frame:1,value:0},undefined,false);cli('info',{unknown:1},undefined,false);
await symlink('/private/tmp',path.join(output,'escape'));cli('save',{path:'escape/escaped.json'},undefined,false);
const image={frame:166,width:320,height:180,samples:4,shadow_samples:4};cli('render_png',{...image,path:'cli-166.png'});
const transport=new StdioClientTransport({command:binary,args:[...args,'mcp'],stderr:'pipe'});let diagnostics='';transport.stderr?.on('data',b=>diagnostics+=b);
const client=new Client({name:'studio-headless-e2e',version:'1.0.0'},{capabilities:{}});
const transcript=[];
async function tool(name,arguments_={},ok=true){console.log('MCP',name,JSON.stringify(arguments_));const r=await client.callTool({name,arguments:arguments_},undefined,{timeout:1800000});transcript.push({name,arguments:arguments_,result:r});assert.equal(!!r.isError,!ok,JSON.stringify(r));return ok?JSON.parse(r.content[0].text):r;}
try{
 await client.connect(transport);proof.server=client.getServerVersion();const list=await client.listTools();assert.equal(list.tools.length,9);proof.tools=list.tools;
 await tool('open',{path:'original.animation.json'});assert.deepEqual(await tool('info'),proof.info);assert((await tool('rig')).length>4);assert((await tool('cameras')).length===1);await tool('tracks');
 await tool('render_png',{...image,path:'mcp-166.png'});assert.deepEqual(await readFile(path.join(output,'cli-166.png')),await readFile(path.join(output,'mcp-166.png')));proof.identicalPNG=true;
 for(const [name,a]of edits.slice(1,-1).map(([name,a])=>[name,{...a,...(a.path?{path:a.path.replace('cli-','mcp-')}:{})}]))await tool(name,a);
 const tracks=await tool('tracks');assert.equal(tracks.joints[0].channels[0].keys.find(k=>k.frame===12).value,.25);
 await tool('save',{path:'original.animation.json'},false);await tool('open',{path:'../outside.json'},false);await tool('set_key',{target:'camera',index:0,channel:8,frame:1,value:0},false);await tool('render_mov',{path:'bad.mov',first:2,last:1},false);
 await tool('open',{path:'original.animation.json'});
 const interval={first:1,last:288,width:320,height:180,samples:4,shadow_samples:4};
 proof.cliMovie=cli('render_mov',{...interval,path:'cli-288.mov'});proof.mcpMovie=await tool('render_mov',{...interval,path:'mcp-288.mov'});
 for(const frame of [227,288])cli('render_png',{...image,frame,path:`source-${frame}.png`});
}catch(e){console.error('MCP diagnostics:',diagnostics);await writeFile(path.join(output,'mcp-transcript.json'),JSON.stringify(transcript,null,2));throw e;}finally{await client.close();}
function decode(file){const r=spawnSync(ffmpeg,['-hide_banner','-i',path.join(output,file),'-vf','showinfo','-fps_mode','passthrough','-f','null','-'],{encoding:'utf8',maxBuffer:8*1024*1024});assert.equal(r.status,0,r.stderr);const frames=[...r.stderr.matchAll(/\bn:\s*(\d+)\s+pts:\s*(-?\d+)\s+pts_time:([-\d.]+)/g)].map(m=>({index:+m[1],pts:+m[2],seconds:+m[3]}));assert.equal(frames.length,288);frames.forEach((f,i)=>{assert.equal(f.index,i);assert(Math.abs(f.seconds-i/24)<.0001)});return frames;}
proof.cliDecoded=decode('cli-288.mov');proof.mcpDecoded=decode('mcp-288.mov');
function pixels(file,index){const r=spawnSync(ffmpeg,['-v','error','-i',path.join(output,file),...(index===undefined?[]:['-vf',`select=eq(n\\,${index})`]),'-frames:v','1','-pix_fmt','rgb24','-f','rawvideo','pipe:1'],{maxBuffer:8*1024*1024});assert.equal(r.status,0,r.stderr.toString());return r.stdout;}
const final=pixels('source-288.png');const decoded=pixels('cli-288.mov',287);assert.equal(final.length,320*180*3);assert.equal(final.length,decoded.length);let mae=0;for(let i=0;i<final.length;i++)mae+=Math.abs(final[i]-decoded[i]);proof.finalFrameMAE=mae/final.length;assert(proof.finalFrameMAE<7);
assert.deepEqual(pixels('cli-288.mov',287),pixels('mcp-288.mov',287));proof.sameDecodedFinal=true;
proof.lastRigActionKey=proof.info.lastRigActionKey;proof.lastCameraActionKey=proof.info.lastCameraActionKey;proof.tailFrames=288-proof.info.lastRigActionKey;
assert.deepEqual(await readFile(source),original);assert.deepEqual(await readFile(path.join(output,'original.animation.json')),original);proof.originalPreserved=true;
await writeFile(path.join(output,'mcp-transcript.json'),JSON.stringify(transcript,null,2));await writeFile(path.join(output,'proof.json'),JSON.stringify(proof,null,2));await writeFile(path.join(output,'encoder-stderr.txt'),diagnostics);
console.log(JSON.stringify({output,frames:288,identicalPNG:proof.identicalPNG,finalFrameMAE:proof.finalFrameMAE,info:proof.info},null,2));
