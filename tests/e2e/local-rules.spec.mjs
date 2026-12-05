import {test,expect} from '@playwright/test';
import fs from 'node:fs/promises';
const state=p=>p.locator('iframe').evaluate(el=>JSON.parse(el.contentWindow.Module.ccall('studio_state','string',[],[])));
const cmd=(p,c)=>p.locator('iframe').evaluate((el,c)=>el.contentWindow.Module.ccall('studio_command','string',['string'],[JSON.stringify(c)]),c);
async function click(p,key){const r=(await state(p)).widgets[key],b=await p.locator('iframe').boundingBox();expect(r,key).toBeTruthy();await p.mouse.click(b.x+r[0]+Math.min(25,r[2]/3),b.y+r[1]+r[3]/2);await p.waitForTimeout(180);}
test('Lamp local rule Spec UI: locks, independent min/max, clamped live drag, undo and reopen',async({page})=>{
 await fs.mkdir('deliverables/local-rules',{recursive:true});await page.goto('/');await expect.poll(async()=>{try{return(await state(page)).ready}catch{return false}},{timeout:40000}).toBe(true);
 await click(page,'Menu Create');await click(page,'Menu Lamp stage shot');await cmd(page,{op:'select',joint:2});await click(page,'Rig / Layers');await click(page,'Local channel rules');
 await click(page,'Rule lock 0');expect((await state(page)).joints[2].localRules[0].locked).toBe(true);
 await click(page,'Rule min enabled 3');expect((await state(page)).joints[2].localRules[3].minEnabled).toBe(true);expect((await state(page)).joints[2].localRules[3].maxEnabled).toBe(false);
 await click(page,'Rule max enabled 3');expect((await state(page)).joints[2].localRules[3].maxEnabled).toBe(true);
 await cmd(page,{op:'localRule',joint:2,channel:5,minEnabled:true,minimum:-25,maxEnabled:true,maximum:35});
 const base=await state(page);await cmd(page,{op:'beginDrag'});await cmd(page,{op:'drag',joint:2,axis:2,tool:'Rotate',amount:90,world:false});const live=await state(page);expect(live.evaluated[2][5]).toBeLessThanOrEqual(35);expect(live.evaluated[2][5]).toBeGreaterThanOrEqual(-25);expect(live.meshProbe).not.toEqual(base.meshProbe);await cmd(page,{op:'endDrag'});await cmd(page,{op:'undo'});expect((await state(page)).world).toEqual(base.world);await cmd(page,{op:'redo'});expect((await state(page)).world).toEqual(live.world);
 await cmd(page,{op:"poseKey"});await page.screenshot({path:'deliverables/local-rules/web.png'});await click(page,'Local channel rules');await click(page,'Rig / Layers');const download=page.waitForEvent('download');await click(page,'Save project');await(await download).saveAs('deliverables/local-rules/web.animation.json');const saved=await state(page);await page.frameLocator('iframe').locator('#project-file').setInputFiles('deliverables/local-rules/web.animation.json');await expect.poll(async()=>(await state(page)).world).toEqual(saved.world);
 await fs.writeFile('deliverables/local-rules/web-proof.json',JSON.stringify({rules:saved.joints[2].localRules,live:live.evaluated[2],world:saved.world},null,2));
});
