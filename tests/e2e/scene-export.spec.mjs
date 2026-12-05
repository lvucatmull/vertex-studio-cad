import {test,expect} from '@playwright/test';
import fs from 'node:fs/promises';
import crypto from 'node:crypto';
import {inspectSceneVideo} from '../../scripts/inspect-scene-video.mjs';
const dir='deliverables/export-fixes/web',fixture='tests/fixtures/hop-study.animation.json';
const state=p=>p.locator('iframe').evaluate(el=>JSON.parse(el.contentWindow.Module.ccall('studio_state','string',[],[])));
async function click(p,key){await expect.poll(async()=>!!(await state(p)).widgets[key]).toBe(true);const r=(await state(p)).widgets[key];await p.mouse.click(r[0]+Math.min(32,r[2]/3),r[1]+r[3]/2);await p.waitForTimeout(120);}
async function menu(p,name,item){await click(p,'Menu '+name);await click(p,'Menu '+item);}
test('slow scene-only export: every authored frame renders and encodes with panels/rig/gizmo enabled',async({page})=>{
 test.setTimeout(300000);await fs.mkdir(dir,{recursive:true});const original=await fs.readFile(fixture),digest=crypto.createHash('sha256').update(original).digest('hex'),errors=[];page.on('pageerror',e=>errors.push(e.message));
 await page.goto('/');await expect.poll(async()=>{try{return(await state(page)).ready}catch{return false}},{timeout:30000}).toBe(true);
 const chooser=page.waitForEvent('filechooser');await click(page,'Open');await(await chooser).setFiles(fixture);await expect.poll(async()=>(await state(page)).end).toBe(288);
 await menu(page,'Modeling','Modeling Toolkit');await menu(page,'Rendering','Render Settings');
 const before=await state(page);expect(before.modelingOpen).toBe(true);expect(before.tool).toBe('Rotate');expect(before.panelVisibility.every(Boolean)).toBe(true);
 await page.screenshot({path:dir+'/editor-panels-on.png'});
 await page.locator('iframe').evaluate(el=>{el.contentWindow.studioExportTestDelayMs=60;});
 const download=page.waitForEvent('download',{timeout:280000}),started=Date.now();await menu(page,'File','Export video...');await(await download).saveAs(dir+'/hop-study.webm');
 await expect.poll(async()=>page.locator('iframe').evaluate(el=>el.contentWindow.studioExportBusy)).toBe(false);
 const result=await page.locator('iframe').evaluate(el=>el.contentWindow.studioExportResult);expect(result.completed,result.error).toBe(true);expect(result.frames).toBe(288);expect(result.durationUs).toBe(12000000);expect(Date.now()-started).toBeGreaterThan(17000);
 expect(result.trace.map(t=>t.sourceFrame)).toEqual(Array.from({length:288},(_,i)=>i+1));expect(result.trace.every(t=>t.gpuComplete)).toBe(true);
 expect(result.trace.map(t=>t.timestampUs)).toEqual(Array.from({length:288},(_,i)=>Math.round(i*1e6/24)));
 expect(result.trace[125].meshProbe).not.toEqual(result.trace[146].meshProbe);
 const after=await state(page);expect(after.joints).toEqual(before.joints);expect(after.camera).toEqual(before.camera);expect(after.frame).toBe(before.frame);expect(after.modelingOpen).toBe(true);expect(after.widgets['Render Solid']).toBeTruthy();expect(errors).toEqual([]);
 expect(crypto.createHash('sha256').update(await fs.readFile(fixture)).digest('hex')).toBe(digest);
 await fs.writeFile(dir+'/export-proof.json',JSON.stringify({digest,result,wallMs:Date.now()-started},null,2));
 const decoded=await inspectSceneVideo(dir+'/hop-study.webm',{output:dir});expect(decoded.frames).toBe(288);expect(decoded.changedPosePixels).toBeGreaterThan(5000);
});
