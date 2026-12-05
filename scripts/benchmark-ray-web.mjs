import {chromium} from '@playwright/test';
import fs from 'node:fs/promises';
import path from 'node:path';
import crypto from 'node:crypto';
import assert from 'node:assert/strict';
const backend=process.argv[2]||'GPU',frames=+(process.argv[3]||288);
const source=process.env.STUDIO_RAY_SOURCE||'/Users/seongjoo/Movies/Animation Studio/Lamp Camera Turn/lamp-camera-turn.animation.json';
const original=await fs.readFile(source),root=path.resolve(process.env.STUDIO_RAY_ROOT||"deliverables/gpu-ray-comparison");
const output=path.join(root,`web-${backend.toLowerCase()}-${frames}`);await fs.mkdir(output,{recursive:true});
const input=JSON.parse(original);if(frames!==288){input.end=frames;input.frame=1;for(const item of [...input.joints,...input.cameras])for(const c of item.channels)c.keys=c.keys.filter(k=>k.frame<=frames);}
const fixture=path.join(output,'input.animation.json');await fs.writeFile(fixture,frames===288?original:JSON.stringify(input));
const profile=path.join(output,'chrome-profile');
const context=await chromium.launchPersistentContext(profile,{channel:'chrome',headless:true,viewport:{width:1440,height:1000},acceptDownloads:true,args:['--enable-unsafe-webgpu','--use-angle=metal','--disable-dawn-features=disallow_unsafe_apis']});
const cdp=await context.browser().newBrowserCDPSession();const hardware=await cdp.send('SystemInfo.getInfo');await fs.writeFile(path.join(output,'chrome-system.json'),JSON.stringify(hardware,null,2));
const page=await context.newPage();const errors=[];page.on('pageerror',e=>errors.push(e.message));page.on('console',m=>{if(m.type()==='error')errors.push(m.text());});
const state=()=>page.locator('iframe').evaluate(el=>JSON.parse(el.contentWindow.Module.ccall('studio_state','string',[],[])));
async function wait(fn,ms=60000){let last;const until=Date.now()+ms;while(Date.now()<until){try{last=await fn();if(last)return last;}catch{}await new Promise(r=>setTimeout(r,200));}throw Error('Timeout: '+JSON.stringify(last));}
async function click(key){await wait(async()=>!!(await state()).widgets[key]);const r=(await state()).widgets[key],b=await page.locator('iframe').boundingBox();await page.mouse.click(b.x+r[0]+Math.min(30,r[2]/3),b.y+r[1]+r[3]/2);await page.waitForTimeout(160);}
async function menu(a,b){await click('Menu '+a);await click('Menu '+b);}
try{
 console.log("Opening editor");await page.goto(process.env.STUDIO_TEST_URL||'http://127.0.0.1:5186');await wait(async()=>(await state()).ready);
 console.log("Loading source");const chooser=page.waitForEvent('filechooser');await click('Open');await(await chooser).setFiles(fixture);await wait(async()=>(await state()).end===frames);
 console.log("Selecting backend");await menu('Rendering','Render Settings');await click('Render engine RayTracing');await click('Ray backend '+backend);await click('1080p output');
 const before=await state();assert.equal(before.rendering.rayBackend,backend);assert.equal(before.rendering.outputHeight,1080);
 await page.screenshot({path:path.join(output,'settings.png')});
 // Uncompressed selected source frames are copied after completed GPU drawing, before encoding.
 await page.exposeFunction('saveSource',async(frame,data)=>{await fs.writeFile(path.join(output,`source-${frame}.png`),Buffer.from(data,'base64'));});
 await page.locator('iframe').evaluate(el=>{el.contentWindow.studioExportFrameObserver=async(canvas,frame)=>{if([1,142,166,288].includes(frame)){
  const temp=document.createElement('canvas');temp.width=canvas.width;temp.height=canvas.height;temp.getContext('2d').drawImage(canvas,0,0);await window.saveSource(frame,temp.toDataURL('image/png').split(',')[1]);
 }};});
 const download=page.waitForEvent('download',{timeout:24*3600*1000});const started=Date.now();await menu('File','Export video...');
 const timer=setInterval(async()=>{try{const result=await page.locator('iframe').evaluate(el=>({progress:el.contentWindow.studioExportProgress,result:el.contentWindow.studioExportResult,failure:el.contentWindow.studioRayFailure}));await fs.writeFile(path.join(output,'live.json'),JSON.stringify(result));console.log(JSON.stringify(result.progress||result));}catch{}},15000);
 let video;try{video=await download;}finally{clearInterval(timer);}
 await video.saveAs(path.join(output,(process.env.STUDIO_RAY_NAME||"lamp-camera-turn")+".webm"));
 const result=await page.locator('iframe').evaluate(el=>el.contentWindow.studioExportResult);assert.equal(result.completed,true,result.error);assert.equal(result.frames,frames);
 const after=await state();assert.equal(after.frame,before.frame);assert.equal(after.end,before.end);
 const proof={backend,source,sourceSHA256:crypto.createHash('sha256').update(original).digest('hex'),browserVersion:context.browser()?.version(),userAgent:await page.evaluate(()=>navigator.userAgent),processWallSeconds:(Date.now()-started)/1000,startedAt:new Date(started).toISOString(),finishedAt:new Date().toISOString(),result,errors,restoredFrame:after.frame};
 await fs.writeFile(path.join(output,'proof.json'),JSON.stringify(proof,null,2));console.log(JSON.stringify({...proof,result:{...result,trace:`${result.trace.length} frames`}},null,2));
}catch(e){await fs.writeFile(path.join(output,'failure.json'),JSON.stringify({error:e.message,errors,state:await state().catch(()=>null),gpu:await page.locator('iframe').evaluate(el=>({system:el.contentWindow.studioRaySystem,failure:el.contentWindow.studioRayFailure,result:el.contentWindow.studioExportResult})).catch(()=>null)},null,2));throw e;}finally{await context.close();}
