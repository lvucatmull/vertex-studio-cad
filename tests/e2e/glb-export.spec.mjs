import {test,expect} from '@playwright/test';
import fs from 'node:fs/promises';
const state=p=>p.locator('iframe').evaluate(el=>JSON.parse(el.contentWindow.Module.ccall('studio_state','string',[],[])));
async function click(p,key){await expect.poll(async()=>!!(await state(p)).widgets[key]).toBe(true);const r=(await state(p)).widgets[key];await p.mouse.click(r[0]+Math.min(32,r[2]/3),r[1]+r[3]/2);await p.waitForTimeout(150);}
async function exportMenu(p){await click(p,'Menu File');await click(p,'Menu Export Scene');await click(p,'Menu GLB...');}
test('File > Export Scene > GLB downloads a self-contained animated scene and preserves shot on download failure',async({page})=>{
 await page.goto('/');await expect.poll(async()=>{try{return(await state(page)).ready}catch{return false}},{timeout:45000}).toBe(true);
 const chooser=page.waitForEvent('filechooser');await click(page,'Open');await(await chooser).setFiles('/Users/seongjoo/Movies/Animation Studio/Lamp Left Forward/lamp-left-forward.animation.json');await expect.poll(async()=>(await state(page)).end).toBe(288);
 const before=await state(page);let download=page.waitForEvent('download');await exportMenu(page);await fs.mkdir('deliverables/glb-export/web',{recursive:true});await(await download).saveAs('deliverables/glb-export/web/lamp.glb');
 const bytes=await fs.readFile('deliverables/glb-export/web/lamp.glb');expect(bytes.toString('ascii',0,4)).toBe('glTF');const j=JSON.parse(bytes.toString('utf8',20,20+bytes.readUInt32LE(12)));expect(j.skins[0].joints.length).toBe(before.joints.length);expect(j.scenes[0].extras.fps).toBe(24);expect(j.scenes[0].extras.durationSeconds).toBe(12);expect(j.buffers.every(b=>!b.uri)).toBe(true);
 await page.screenshot({path:'deliverables/glb-export/web/exported.png'});
 download=page.waitForEvent('download');await exportMenu(page);await(await download).cancel();expect((await state(page)).joints).toEqual(before.joints);
 const propChooser=page.waitForEvent('filechooser');await click(page,'Menu File');await click(page,'Menu Import...');await(await propChooser).setFiles('tests/fixtures/import/import-cube.glb');await expect.poll(async()=>(await state(page)).joints.length).toBe(before.joints.length+1);
 download=page.waitForEvent('download');await exportMenu(page);await(await download).saveAs('deliverables/glb-export/web/lamp-prop.glb');const propBefore=await state(page);
 await page.locator('iframe').evaluate(el=>{el.contentWindow.studioDownload=()=>{throw Error('simulated download failure')};});await exportMenu(page);const after=await state(page);expect(after.joints).toEqual(propBefore.joints);expect(after.frame).toBe(propBefore.frame);expect(after.cameras).toEqual(propBefore.cameras);expect(await page.locator('iframe').evaluate(el=>el.contentWindow.studioGlbResult.completed)).toBe(false);
 await fs.writeFile('deliverables/glb-export/web/proof.json',JSON.stringify({header:j.asset,timing:j.scenes[0].extras,unchanged:true,downloadFailure:true},null,2));
});
