import {test,expect} from '@playwright/test';
import fs from 'node:fs/promises';
import {inspectSceneVideo} from '../../scripts/inspect-scene-video.mjs';
const dir='deliverables/lamp-quality/web';
const state=p=>p.locator('iframe').evaluate(el=>JSON.parse(el.contentWindow.Module.ccall('studio_state','string',[],[])));
async function click(p,key){await expect.poll(async()=>!!(await state(p)).widgets[key]).toBe(true);const r=(await state(p)).widgets[key],b=await p.locator('iframe').boundingBox();await p.mouse.click(b.x+r[0]+Math.min(30,r[2]/3),b.y+r[1]+r[3]/2);await p.waitForTimeout(140);}
async function menu(p,a,b){await click(p,'Menu '+a);await click(p,'Menu '+b);}
test('shared CPU RayTracing: actual UI selection, 1080p WebM, roundtrip and preview restore',async({page})=>{
 test.setTimeout(240000);await fs.mkdir(dir,{recursive:true});const shot=JSON.parse(await fs.readFile('deliverables/lamp/native/lamp-stage.animation.json','utf8'));shot.end=2;shot.frame=1;
 for(const joint of [...shot.joints,...shot.cameras])for(const c of joint.channels)c.keys=c.keys.filter(k=>k.frame<=2);
 const fixture=dir+'/two-frame.animation.json';await fs.writeFile(fixture,JSON.stringify(shot));const errors=[];page.on('pageerror',e=>errors.push(e.message));
 await page.goto('/');await expect.poll(async()=>{try{return(await state(page)).ready}catch{return false}},{timeout:40000}).toBe(true);
 const chooser=page.waitForEvent('filechooser');await click(page,'Open');await(await chooser).setFiles(fixture);await expect.poll(async()=>(await state(page)).end).toBe(2);
 await menu(page,'Rendering','Render Settings');await click(page,'Render engine RayTracing');await click(page,'1080p output');
 expect((await state(page)).rendering.engine).toBe('RayTracing');expect((await state(page)).rendering.outputHeight).toBe(1080);await page.screenshot({path:dir+'/ray-settings.png'});
 const saved=page.waitForEvent('download');await menu(page,'File','Save project');await(await saved).saveAs(dir+'/ray-roundtrip.animation.json');const json=JSON.parse(await fs.readFile(dir+'/ray-roundtrip.animation.json','utf8'));expect(json.rendering.engine).toBe('RayTracing');expect(json.rendering.outputHeight).toBe(1080);
 const started=Date.now(),download=page.waitForEvent('download',{timeout:180000});await menu(page,'File','Export video...');await(await download).saveAs(dir+'/raytrace-1080.webm');
 const result=await page.locator('iframe').evaluate(el=>el.contentWindow.studioExportResult);expect(result.completed,result.error).toBe(true);expect(result.width).toBe(1920);expect(result.height).toBe(1080);expect(result.frames).toBe(2);expect((await state(page)).rayMs).toBeGreaterThan(0);
 const decoded=await inspectSceneVideo(dir+'/raytrace-1080.webm',{frames:2,width:1920,height:1080,output:dir,indices:[0,1]});expect(decoded.frames).toBe(2);
 await click(page,'Render engine Preview');await click(page,'720p output');expect((await state(page)).rendering.engine).toBe('Preview');expect((await state(page)).rendering.outputHeight).toBe(720);expect(errors).toEqual([]);
 await fs.writeFile(dir+'/proof.json',JSON.stringify({elapsedSeconds:(Date.now()-started)/1000,result,rayMs:(await state(page)).rayMs,errors},null,2));
});
