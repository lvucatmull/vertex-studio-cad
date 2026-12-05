import {test,expect} from '@playwright/test';
import fs from 'node:fs/promises';
test('exported WebM and MOV decode to distinct frames without sound playback',async({page})=>{
 await page.goto('/');
 const evidence=await page.evaluate(async()=>{
  const results=[];
  for(const file of ['integrated-shot.webm','native/native-human.mov']){
   const v=document.createElement('video');v.muted=true;v.volume=0;v.preload='auto';v.src='/deliverables/character/'+file;
   await new Promise((resolve,reject)=>{v.onloadedmetadata=resolve;v.onerror=()=>reject(Error('Decode unsupported: '+file));setTimeout(()=>reject(Error('Metadata timeout: '+file)),15000);});
   const metadataDuration=Number.isFinite(v.duration)?v.duration:null;
   const duration=metadataDuration || 2; // MediaRecorder WebM can omit duration; this shot is 48 / 24 seconds.
   const canvas=document.createElement('canvas');canvas.width=320;canvas.height=220;const ctx=canvas.getContext('2d',{willReadFrequently:true}),hashes=[];
   for(const fraction of [.1,.3,.5,.7,.9]){await new Promise((resolve,reject)=>{v.onseeked=resolve;v.onerror=reject;v.currentTime=duration*fraction;});ctx.drawImage(v,0,0,320,220);const digest=await crypto.subtle.digest('SHA-256',ctx.getImageData(0,0,320,220).data);hashes.push(Array.from(new Uint8Array(digest)).map(x=>x.toString(16).padStart(2,'0')).join(''));}
   results.push({file,width:v.videoWidth,height:v.videoHeight,duration,metadataDuration,muted:v.muted,paused:v.paused,uniqueFrames:new Set(hashes).size,hashes});v.removeAttribute('src');v.load();
  }return results;
 });
 for(const video of evidence){expect(video.width).toBeGreaterThan(0);expect(video.duration).toBeGreaterThan(1);expect(video.uniqueFrames).toBeGreaterThanOrEqual(3);expect(video.muted).toBe(true);expect(video.paused).toBe(true);}
 await fs.writeFile('deliverables/character/video-decode-evidence.json',JSON.stringify(evidence,null,2));
});
