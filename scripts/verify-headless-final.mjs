import {spawnSync} from 'node:child_process';
import {readFile,writeFile,mkdtemp} from 'node:fs/promises';
import path from 'node:path';
import {pathToFileURL} from 'node:url';
import assert from 'node:assert/strict';
import crypto from 'node:crypto';
const root=path.resolve(import.meta.dirname,'..'),output=path.join(root,'deliverables/headless/final');
const bin=path.join(root,'release/headless/studio-headless'),encoder=process.env.FFMPEG||path.join(root,'release/headless/ffmpeg');
const base=['--root',output,'--assets',path.join(root,'public/assets/meshes'),'--encoder',encoder];
const source='lamp-original.animation.json',movie='lamp-288-1080p.mov';
const stills=await mkdtemp(path.join(output,'verify-')),prefix=path.basename(stills);
function execute(binary,args,raw=false){const p=spawnSync(binary,args,{maxBuffer:64*1024*1024,encoding:raw?undefined:'utf8'});assert.equal(p.status,0,p.stderr?.toString());return p;}
function cli(name,args={}){const p=execute(bin,[...base,'--shot',source,'cli',name,JSON.stringify(args)]);const j=JSON.parse(p.stdout);assert.equal(j.ok,true);return j.result;}
const proof={info:cli('info'),source,movie,width:1920,height:1080,frames:288,fps:24,samples:4,shadowSamples:4,renderer:'Core CPU raytrace'};
assert.equal(proof.info.lastRigActionKey,240);assert.equal(proof.info.lastRigKey,288);assert.equal(proof.info.lastCameraActionKey,288);
const hold=cli('rig',{frame:240});for(let frame=241;frame<=288;frame++)assert.deepEqual(cli('rig',{frame}),hold);proof.allRigFrames240Through288Hold=true;
const video=execute(encoder,['-hide_banner','-i',path.join(output,movie),'-vf','showinfo','-fps_mode','passthrough','-f','null','-']);
await writeFile(path.join(output,'decode-all-frames.log'),video.stderr.split('\n').map(line=>line.trimEnd()).join('\n'));
proof.pts=[...video.stderr.matchAll(/\bn:\s*(\d+)\s+pts:\s*(-?\d+)\s+pts_time:([-\d.]+)/g)].map(m=>({index:+m[1],pts:+m[2],seconds:+m[3]}));
assert.equal(proof.pts.length,288);assert(video.stderr.includes('1920x1080'));const timing=video.stderr.match(/config in time_base:\s*(\d+)\/(\d+),\s*frame_rate:\s*(\d+)\/(\d+)/);assert(timing);proof.timeBase=[+timing[1],+timing[2]];assert.equal(+timing[3]/+timing[4],24);
proof.pts.forEach((p,i)=>{assert.equal(p.index,i);assert(Math.abs(p.pts*proof.timeBase[0]/proof.timeBase[1]-i/24)<1e-6);});
assert(/Duration: 00:00:12\.00/.test(video.stderr));proof.duration=12;proof.finalSourceFrame=288;
for(const frame of [166,240,288])cli('render_png',{path:`${prefix}/source-${frame}-1080p.png`,frame,width:1920,height:1080,samples:4,shadow_samples:4});
execute(encoder,['-v','error','-i',path.join(output,movie),'-vf','select=eq(n\\,287)','-frames:v','1',path.join(stills,'decoded-288-1080p.png')]);
const raw=file=>execute(encoder,['-v','error','-i',path.join(stills,file),'-frames:v','1','-pix_fmt','rgb24','-f','rawvideo','pipe:1'],true).stdout;
const a=raw('source-288-1080p.png'),b=raw('decoded-288-1080p.png');assert.equal(a.length,1920*1080*3);assert.equal(a.length,b.length);let sum=0;for(let i=0;i<a.length;i++)sum+=Math.abs(a[i]-b[i]);proof.finalFrameMAE=sum/a.length;assert(proof.finalFrameMAE<4);
const sdk=process.env.MCP_SDK_DIR||'/private/tmp/studio-headless-mcp-sdk/node_modules/@modelcontextprotocol/sdk';
const {Client}=await import(pathToFileURL(path.join(sdk,'dist/esm/client/index.js')));const {StdioClientTransport}=await import(pathToFileURL(path.join(sdk,'dist/esm/client/stdio.js')));
const client=new Client({name:'studio-final-1080p-proof',version:'1'},{capabilities:{}});try{await client.connect(new StdioClientTransport({command:bin,args:[...base,'mcp']}));for(const[name,arguments_]of [['open',{path:source}],['render_png',{path:`${prefix}/mcp-288-1080p.png`,frame:288,width:1920,height:1080,samples:4,shadow_samples:4}]]){const result=await client.callTool({name,arguments:arguments_},undefined,{timeout:1800000});assert(!result.isError,JSON.stringify(result));}}finally{await client.close();}
assert.deepEqual(await readFile(path.join(stills,'source-288-1080p.png')),await readFile(path.join(stills,'mcp-288-1080p.png')));proof.cliMcpFinalPNGIdentical=true;
const sha=b=>crypto.createHash('sha256').update(b).digest('hex');proof.originalSHA256=sha(await readFile(path.join(output,source)));assert.equal(proof.originalSHA256,sha(await readFile(path.join(root,'tests/fixtures/lamp-headless.animation.json'))));proof.movieSHA256=sha(await readFile(path.join(output,movie)));
const command=[bin,...base,'--shot',source,'cli','render_mov',JSON.stringify({path:movie,first:1,last:288,width:1920,height:1080,samples:4,shadow_samples:4})];
proof.actualRenderArguments=command;await writeFile(path.join(output,'render-command.txt'),command.map(x=>"'"+x.replaceAll("'","'\\''")+"'").join(' ')+'\n');
await writeFile(path.join(output,'final-proof.json'),JSON.stringify(proof,null,2));console.log(JSON.stringify({...proof,pts:`${proof.pts.length} source PTS verified`,actualRenderArguments:undefined},null,2));
