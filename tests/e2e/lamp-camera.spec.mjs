import {test,expect} from '@playwright/test';
import fs from 'node:fs/promises';
import {inspectSceneVideo} from '../../scripts/inspect-scene-video.mjs';
const dir=process.env.STUDIO_LAMP_WEB_OUTPUT||'deliverables/lamp/web';
const state=p=>p.locator('iframe').evaluate(el=>JSON.parse(el.contentWindow.Module.ccall('studio_state','string',[],[])));
async function click(p,key){await expect.poll(async()=>!!(await state(p)).widgets[key]).toBe(true);const r=(await state(p)).widgets[key],b=await p.locator('iframe').boundingBox();await p.mouse.click(b.x+r[0]+Math.min(30,r[2]/3),b.y+r[1]+r[3]/2);await p.waitForTimeout(160);}
async function menu(p,name,item){await click(p,'Menu '+name);await click(p,'Menu '+item);}
async function number(p,key,value){const s=await state(p),r=s.widgets[key],b=await p.locator("iframe").boundingBox();await p.mouse.click(b.x+r[0]+15,b.y+r[1]+r[3]/2);await p.keyboard.press("Control+A");await p.keyboard.type(String(value));await p.keyboard.press("Enter");await p.waitForTimeout(180);}
async function frame(p,value){await number(p,"Current frame",value);}
async function ready(page){await page.goto('/');await expect.poll(async()=>{try{return(await state(page)).ready}catch{return false}},{timeout:40000}).toBe(true);}
test('lamp blocking and named camera UI: create, live lens, keys, view separation, gate, save/open',async({page})=>{
 test.setTimeout(180000);await fs.mkdir(dir,{recursive:true});await ready(page);
 await menu(page,'Create','Lamp stage shot');let s=await state(page);expect(s.model).toBe('lamp-stage-rigged');expect(s.renderCamera).toBe(0);expect(s.cameras[0].channels[0].keys.length).toBe(2);
 expect(s.playbackRange).toEqual([1,288]);
 await click(page,'Camera: Lamp master');expect((await state(page)).selectedCamera).toBe(0);
 const firstPose=s.evaluatedCamera;await frame(page,144);const midPose=(await state(page)).evaluatedCamera;await frame(page,288);const lastPose=(await state(page)).evaluatedCamera;expect(midPose[0]).toBeGreaterThan(firstPose[0]);expect(midPose[6]).toBeLessThan(lastPose[6]);await frame(page,1);s=await state(page);
 expect(s.viewportProjection.matrix).toEqual(s.framing.matrix);
 const original=s.cameras,box=await page.locator('iframe').boundingBox(),r=s.widgets['Focal length mm'];
 await page.mouse.move(box.x+r[0]+25,box.y+r[1]+r[3]/2);await page.mouse.down();await page.mouse.move(box.x+r[0]+45,box.y+r[1]+r[3]/2,{steps:5});let a=await state(page);await page.mouse.move(box.x+r[0]+70,box.y+r[1]+r[3]/2,{steps:5});let b=await state(page);await page.mouse.up();
 expect(a.evaluatedCamera).not.toEqual(s.evaluatedCamera);expect(b.evaluatedCamera).not.toEqual(a.evaluatedCamera);expect((await state(page)).undo).toBe(s.undo+1);
 await menu(page,'Edit','Undo');expect((await state(page)).cameras).toEqual(original);
 await menu(page,'Panels','Perspective editor');s=await state(page);expect(s.viewCamera).toBe(-1);expect(s.renderCamera).toBe(0);
 await menu(page,'Panels','Look Through Selected');expect((await state(page)).viewCamera).toBe(0);
 await page.screenshot({path:dir+'/camera-gate.png'});
 // The timing controls build ordinary editable joint curves through the application handler.
 await number(page,'Leap apex',132);await click(page,'Rebuild editable blocking');expect((await state(page)).joints.find(j=>j.name==='LampRoot_JNT').channels[1].keys[6].frame).toBe(132);await menu(page,'Edit','Undo');expect((await state(page)).joints.find(j=>j.name==='LampRoot_JNT').channels[1].keys[6].frame).toBe(142);expect((await state(page)).joints.some(j=>j.name==='Shade_JNT'&&j.channels[5].keys.length>5)).toBe(true);
 s=await state(page);const rr=s.widgets["Camera Rotate Y"];await page.mouse.move(box.x+rr[0]+25,box.y+rr[1]+rr[3]/2);await page.mouse.down();await page.mouse.move(box.x+rr[0]+55,box.y+rr[1]+rr[3]/2,{steps:5});await page.mouse.up();expect((await state(page)).evaluatedCamera[4]).not.toBe(0);await menu(page,'Edit','Undo');
 await menu(page,'Create','Cameras');await click(page,'Menu Camera');s=await state(page);expect(s.cameras.length).toBe(2);expect(s.renderCamera).toBe(0);expect(s.selectedCamera).toBe(1);
 await click(page,'Set camera key');expect((await state(page)).cameras[1].channels.every(c=>c.keys.length===1)).toBe(true);
 const download=page.waitForEvent('download');await menu(page,'File','Save project');await(await download).saveAs(dir+'/ui-roundtrip.animation.json');
 const before=await state(page);const chooser=page.waitForEvent('filechooser');await click(page,'Open');await(await chooser).setFiles(dir+'/ui-roundtrip.animation.json');await expect.poll(async()=>(await state(page)).cameras).toEqual(before.cameras);
 await fs.writeFile(dir+'/ui-proof.json',JSON.stringify({retimedApex:132,undoRestoredApex:142,liveFirst:a.evaluatedCamera,liveSecond:b.evaluatedCamera,cameras:before.cameras,renderCamera:before.renderCamera},null,2));
});
test('animated lamp camera scene-only WebM has 288 safe framed source frames',async({page})=>{
 test.setTimeout(600000);await fs.mkdir(dir,{recursive:true});await ready(page);
 const chooser=page.waitForEvent('filechooser');await click(page,'Open');await(await chooser).setFiles('deliverables/lamp/native/lamp-stage.animation.json');await expect.poll(async()=>(await state(page)).model).toBe('lamp-stage-rigged');
 const before=await state(page);
 page.on('console',m=>{if(m.text().startsWith('Lamp export'))console.log(m.text());});
 await page.locator('iframe').evaluate(el=>{const w=el.contentWindow;let last=0;w.lampProgressTimer=w.setInterval(()=>{const p=w.studioExportProgress;if(p&&p.frame>=last+24){console.log('Lamp export',p.frame,'/',p.total);last=p.frame;}},1000);});
 const download=page.waitForEvent('download',{timeout:580000});await menu(page,'File','Export video...');await(await download).saveAs(dir+'/lamp-stage.webm');
 const result=await page.locator('iframe').evaluate(el=>el.contentWindow.studioExportResult);expect(result.completed,result.error).toBe(true);expect(result.frames).toBe(288);expect(result.trace.map(t=>t.sourceFrame)).toEqual(Array.from({length:288},(_,i)=>i+1));const after=await state(page);expect(after.cameras).toEqual(before.cameras);expect(after.renderCamera).toBe(before.renderCamera);expect(after.frame).toBe(before.frame);expect(result.trace.every(t=>t.framing.marginPixels>36&&t.framing.minimumDepth>0)).toBe(true);
 const first=result.trace[0].framing.cameraPose,last=result.trace.at(-1).framing.cameraPose,middle=result.trace[143].framing.cameraPose;expect(first).not.toEqual(last);expect(middle[0]).toBeGreaterThan(first[0]);expect(middle[6]).toBeLessThan(last[6]);
 await fs.writeFile(dir+'/export-proof.json',JSON.stringify(result,null,2));
 const decoded=await inspectSceneVideo(dir+'/lamp-stage.webm',{output:dir,indices:[141,165,287]});expect(decoded.frames).toBe(288);
});
