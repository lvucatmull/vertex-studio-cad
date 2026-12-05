// Decode every frame, compare RGB at the same source index, and retain PTS evidence.
import {spawn,spawnSync} from 'node:child_process';
import fs from 'node:fs/promises';
import path from 'node:path';
import assert from 'node:assert/strict';
const ffmpeg=process.env.FFMPEG||'/private/tmp/lamp-ffmpeg';
const root=path.resolve(process.env.STUDIO_RAY_ROOT||"deliverables/gpu-ray-comparison"),width=1920,height=1080,bytes=width*height*3;
function run(args){const r=spawnSync(ffmpeg,args,{maxBuffer:32*1024*1024});if(r.status!==0)throw Error(r.stderr?.toString()||r.error);return r;}
async function timing(file){
 const log=run(['-hide_banner','-i',file,'-vf','showinfo','-fps_mode','passthrough','-f','null','-']).stderr.toString();
 const config=log.match(/config in time_base:\s*(\d+)\/(\d+),\s*frame_rate:\s*(\d+)\/(\d+)/);assert(config);assert.equal(+config[3]/+config[4],24);
 const pts=[...log.matchAll(/\bn:\s*(\d+)\s+pts:\s*(-?\d+)\s+pts_time:([-\d.]+)/g)].map(m=>({index:+m[1],pts:+m[2],seconds:+m[3]}));assert.equal(pts.length,288);
 let maxError=0;for(let i=0;i<288;i++){assert.equal(pts[i].index,i);const error=Math.abs(pts[i].pts*+config[1]/+config[2]-i/24);maxError=Math.max(error,maxError);assert(error<1.1e-6);}
 await fs.writeFile(file+'.decode.log',log);return {frames:pts.length,timeBase:[+config[1],+config[2]],fps:24,maxPTSSecondsError:maxError,pts};
}
async function* decode(file){
 const p=spawn(ffmpeg,['-v','error','-i',file,'-fps_mode','passthrough','-f','rawvideo','-pix_fmt','rgb24','-'],{stdio:['ignore','pipe','pipe']});let error='';p.stderr.on('data',d=>error+=d);let chunks=[],length=0;
 for await(const chunk of p.stdout){chunks.push(chunk);length+=chunk.length;if(length>=bytes){let data=Buffer.concat(chunks,length);while(data.length>=bytes){yield data.subarray(0,bytes);data=data.subarray(bytes);}chunks=data.length?[data]:[];length=data.length;}}
 const code=await new Promise(resolve=>{if(p.exitCode!==null)resolve(p.exitCode);else p.once('exit',resolve);});assert.equal(code,0,error);assert.equal(length,0);
}
function difference(a,b){
 let sum=0,max=0,largePixels=0,changed=0,minX=width,minY=height,maxX=-1,maxY=-1;const grid=new Array(16*9).fill(0);
 for(let i=0;i<bytes;i+=3){let peak=0;for(let k=0;k<3;k++){const d=Math.abs(a[i+k]-b[i+k]);sum+=d;max=Math.max(max,d);peak=Math.max(peak,d);}if(peak)changed++;if(peak>10){largePixels++;const p=i/3,x=p%width,y=Math.floor(p/width);minX=Math.min(minX,x);maxX=Math.max(maxX,x);minY=Math.min(minY,y);maxY=Math.max(maxY,y);grid[Math.floor(y/120)*16+Math.floor(x/120)]++;}}
 return {mae:sum/bytes,max,changedPixels:changed,largePixels,largeFraction:largePixels/(width*height),largeBBox:largePixels?[minX,minY,maxX,maxY]:null,largeGrid120px:grid};
}
async function compare(platform,extension){
 const cpu=path.join(root,`${platform}-cpu-288/${process.env.STUDIO_RAY_NAME||"lamp-camera-turn"}.${extension}`),gpu=path.join(root,`${platform}-gpu-288/${process.env.STUDIO_RAY_NAME||"lamp-camera-turn"}.${extension}`);
 const traces=[];for(const backend of ['cpu','gpu']){const dir=path.join(root,`${platform}-${backend}-288`);const proof=JSON.parse(await fs.readFile(path.join(dir,'proof.json'),'utf8'));traces.push(platform==='web'?proof.result.trace:JSON.parse(await fs.readFile(path.join(dir,'native-export-trace.json'),'utf8')));}
 for(let i=0;i<288;i++){assert.equal(traces[0][i].sourceFrame,i+1);assert.equal(traces[1][i].sourceFrame,i+1);assert.deepEqual(traces[0][i].framing,traces[1][i].framing);assert.deepEqual(traces[0][i].meshProbe,traces[1][i].meshProbe);assert(traces[0][i].gpuComplete&&traces[1][i].gpuComplete);}
 const ptsCPU=await timing(cpu),ptsGPU=await timing(gpu);assert.deepEqual(ptsCPU.pts,ptsGPU.pts);
 const a=decode(cpu),b=decode(gpu),frames=[];
 for(let i=0;i<288;i++){const [x,y]=await Promise.all([a.next(),b.next()]);assert(!x.done&&!y.done);frames.push({frame:i+1,...difference(x.value,y.value)});}
 assert((await a.next()).done&&(await b.next()).done);
 const stills=[];for(const frame of [1,142,166,288]){
  const name=platform==='web'?`source-${frame}.png`:`scene-frame-${frame}.png`;
  const x=run(['-v','error','-i',path.join(root,`${platform}-cpu-288`,name),'-f','rawvideo','-pix_fmt','rgb24','-']).stdout;
  const y=run(['-v','error','-i',path.join(root,`${platform}-gpu-288`,name),'-f','rawvideo','-pix_fmt','rgb24','-']).stdout;
  stills.push({frame,...difference(x,y)});
  // Difference heat map and side-by-side stills use the actual uncompressed source.
  run(['-v','error','-i',path.join(root,`${platform}-cpu-288`,name),'-i',path.join(root,`${platform}-gpu-288`,name),'-filter_complex','[0:v]format=gbrp[a];[1:v]format=gbrp[b];[a][b]blend=all_mode=difference,lutrgb=r=val*8:g=val*8:b=val*8,format=rgb24','-frames:v','1','-y',path.join(root,`${platform}-difference-${frame}.png`)]);
  run(['-v','error','-i',path.join(root,`${platform}-cpu-288`,name),'-i',path.join(root,`${platform}-gpu-288`,name),'-filter_complex','[0:v]scale=960:540[a];[1:v]scale=960:540[b];[a][b]hstack','-frames:v','1','-y',path.join(root,`${platform}-compare-${frame}.png`)]);
 }
 const result={platform,sceneContract:{identicalEvaluatedCameraAndMesh:288,completedSubmissions:576},decoded:{cpu:ptsCPU,gpu:ptsGPU},meanMAE:frames.reduce((s,f)=>s+f.mae,0)/288,maxChannelError:Math.max(...frames.map(f=>f.max)),maxLargeFraction:Math.max(...frames.map(f=>f.largeFraction)),frames,uncompressedStills:stills};
 await fs.writeFile(path.join(root,`${platform}-comparison.json`),JSON.stringify(result,null,2));console.log(JSON.stringify({platform,meanMAE:result.meanMAE,maxChannelError:result.maxChannelError,maxLargeFraction:result.maxLargeFraction,uncompressedStills:stills.map(({largeGrid120px,...s})=>s)},null,2));
}
for(const platform of process.argv.slice(2).length?process.argv.slice(2):['web','native'])await compare(platform,platform==='web'?'webm':'mov');
