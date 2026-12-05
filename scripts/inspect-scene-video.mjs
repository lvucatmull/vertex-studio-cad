import {spawnSync} from 'node:child_process';
import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
const ffmpeg=process.env.FFMPEG||'ffmpeg';
function run(args){const r=spawnSync(ffmpeg,args,{maxBuffer:32*1024*1024});if(r.error)throw r.error;if(r.status!==0)throw Error(r.stderr.toString());return r;}
export async function inspectSceneVideo(file,{frames=288,fps=24,width=1280,height=720,output=path.dirname(file),indices:requestedIndices}={}){
 await fs.mkdir(output,{recursive:true});
 const decode=run(['-hide_banner','-i',file,'-vf','showinfo','-fps_mode','passthrough','-f','null','-']);const log=decode.stderr.toString();
 const times=[...log.matchAll(/\bn:\s*(\d+)\s+pts:\s*(-?\d+)\s+pts_time:([-\d.]+)/g)].map(m=>({n:+m[1],pts:+m[2],seconds:+m[3]}));
 const config=log.match(/config in time_base:\s*(\d+)\/(\d+),\s*frame_rate:\s*(\d+)\/(\d+)/);assert(config,'decoded stream timing');
 const num=+config[1],den=+config[2];assert.equal(+config[3]/+config[4],fps);assert.equal(times.length,frames,'every encoded source frame decodes');
 times.forEach((t,i)=>{assert.equal(t.n,i);assert(Math.abs(t.pts*num/den-i/fps)<=1.1e-6,`source PTS ${i}`);if(i)assert(Math.abs((t.pts-times[i-1].pts)*num/den-1/fps)<=1.1e-6,`PTS interval ${i}`);});
 const duration=log.match(/Duration:\s*(\d+):(\d+):([\d.]+)/);assert(duration);const seconds=+duration[1]*3600+ +duration[2]*60+ +duration[3];assert(Math.abs(seconds-frames/fps)<=.0051,'container duration matches frame count within FFmpeg two-decimal display precision');
 const indices=requestedIndices||(frames===288?[125,146,227]:[0,Math.min(1,frames-1)]);const images=[],raw=[];
 for(const index of indices){
  const filter=`select=eq(n\\,${index})`,png=path.join(output,`decoded-${index+1}.png`);
  run(['-v','error','-i',file,'-vf',filter,'-frames:v','1',png,'-y']);images.push(png);
  const pixels=run(['-v','error','-i',file,'-vf',filter,'-frames:v','1','-pix_fmt','rgb24','-f','rawvideo','pipe:1']).stdout;assert.equal(pixels.length,width*height*3);
  let overlays=0;for(let i=0;i<pixels.length;i+=3){const r=pixels[i],g=pixels[i+1],b=pixels[i+2];if((r>200&&g>160&&b<150)||(g>220&&g-r>60)||(r>235&&g>235&&b>235))overlays++;}
  assert(overlays<15,'no golden rig, RGB gizmos, selection points or white UI glyphs in Solid scene export');
  for(let y=8;y<56;y++)for(let x=8;x<56;x++){const i=(y*width+x)*3;assert(Math.abs(pixels[i]-24)<10&&Math.abs(pixels[i+1]-30)<10&&Math.abs(pixels[i+2]-38)<10,'clear camera corner has no menu/panel/text');}
  raw.push(pixels);
 }
 let changed=0;for(let i=0;i<raw[0].length;i+=3)if(Math.max(Math.abs(raw[0][i]-raw[1][i]),Math.abs(raw[0][i+1]-raw[1][i+1]),Math.abs(raw[0][i+2]-raw[1][i+2]))>20)changed++;
 if(frames===288)assert(changed>5000,'decoded leap and landing are different rendered poses');
 const result={file,frames:times.length,fps,width,height,duration:frames/fps,displayedDuration:seconds,timeBase:[num,den],firstPTS:times[0].pts,lastPTS:times.at(-1).pts,changedPosePixels:changed,images,pts:times};
 await fs.writeFile(path.join(output,'decoded-proof.json'),JSON.stringify(result,null,2));return result;
}
