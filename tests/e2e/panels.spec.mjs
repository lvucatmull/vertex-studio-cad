import {test,expect} from '@playwright/test';
import fs from 'node:fs/promises';
const dir='deliverables/panels';
const state=p=>p.locator('iframe').evaluate(el=>JSON.parse(el.contentWindow.Module.ccall('studio_state','string',[],[])));
const cmd=(p,c)=>p.locator('iframe').evaluate((el,c)=>JSON.parse(el.contentWindow.Module.ccall('studio_command','string',['string'],[JSON.stringify(c)])),c);
async function click(p,name){const s=await state(p),r=s.widgets[name],b=await p.locator('iframe').boundingBox();expect(r,name).toBeTruthy();await p.mouse.click(b.x+r[0]+Math.min(35,r[2]/2),b.y+r[1]+r[3]/2);await p.waitForTimeout(120);}
test('Panel Spec: world axis, relative move/rotate snap, selected-channel keys and undo',async({page})=>{
 await fs.mkdir(dir,{recursive:true});await page.goto('/');await expect.poll(async()=>{try{return (await state(page)).ready}catch{return false}},{timeout:30000}).toBe(true);
 await click(page, "Menu Examples"); await click(page, "Menu Wave example");await cmd(page,{op:'select',joint:6});await cmd(page,{op:'seek',frame:12});await page.waitForTimeout(150);
 await click(page,'Select Translate X');await page.keyboard.down('Control');await click(page,'Select Rotate Z');await page.keyboard.up('Control');
 expect((await state(page)).selectedChannels).toEqual([true,false,false,false,false,true,false,false,false]);
 await cmd(page,{op:'poseValue',joint:6,channel:0,value:.42});await cmd(page,{op:'poseValue',joint:6,channel:1,value:.23});
 const keyBefore=await state(page);await click(page,'Key selected channels');const keyed=await state(page);
 expect(keyed.joints[6].channels[0].keys.some(k=>k.frame===12&&Math.abs(k.value-.42)<.0001)).toBe(true);
 expect(keyed.joints[6].channels[1]).toEqual(keyBefore.joints[6].channels[1]);expect(keyed.undo).toBe(keyBefore.undo+1);
 await click(page,'Undo');expect((await state(page)).joints).toEqual(keyBefore.joints);
 await cmd(page,{op:'seek',frame:24});await page.keyboard.press('w');await click(page,'Axis orientation');await click(page,'World');await click(page,'Move snap');
 const before=await state(page);expect(before.axisSpace).toBe(1);expect(before.moveSnap).toBe(true);
 const b=await page.locator('iframe').boundingBox(),base=before.screen[6],tip=before.screenAxes[6][0];
 const start=base.map((v,i)=>v+(tip[i]-v)*.8),delta=tip.map((v,i)=>(v-base[i])*.37);
 await page.mouse.move(b.x+start[0],b.y+start[1]);await page.mouse.down();await page.mouse.move(b.x+start[0]+delta[0],b.y+start[1]+delta[1],{steps:8});await page.waitForTimeout(150);
 const move=await state(page);expect(move.dragging).toBe(true);expect(move.dragAxis).toBe(0);expect(move.meshProbe).not.toEqual(before.meshProbe);
 const dx=move.world[6][12]-before.world[6][12];expect(Math.abs(dx/.1-Math.round(dx/.1))).toBeLessThan(.001);expect(Math.abs(move.world[6][13]-before.world[6][13])).toBeLessThan(.0001);
 await page.screenshot({path:dir+'/web-world-move.png'});await page.mouse.up();await click(page,'Undo');expect((await state(page)).meshProbe).toEqual(before.meshProbe);
 await page.keyboard.press('e');await click(page,'Rotate snap');const rb=await state(page);
 let index=0,best=-1;for(let i=0;i<128;i++){const p=rb.screenRings[0][i];const clearance=Math.min(...rb.screenRings.slice(1).flatMap(r=>r.map(q=>Math.hypot(p[0]-q[0],p[1]-q[1]))));if(clearance>best){best=clearance;index=i;}}
 const a=rb.screenRings[0][index],z=rb.screenRings[0][(index+12)%128];
 await page.mouse.move(b.x+a[0],b.y+a[1]);await page.mouse.down();await page.mouse.move(b.x+z[0],b.y+z[1],{steps:12});await page.waitForTimeout(150);const rotated=await state(page);expect(rotated.dragAxis).toBe(0);expect(rotated.meshProbe).not.toEqual(rb.meshProbe);
 // A 33.75-degree pointer arc snaps to a 30-degree world-X rotation.
 const col=v=>v.slice(8,11),u=col(rb.world[6]),v=col(rotated.world[6]);
 expect(Math.abs(v[0]-u[0])).toBeLessThan(.001);expect(Math.abs(v[1]-(Math.cos(Math.PI/6)*u[1]-Math.sin(Math.PI/6)*u[2]))).toBeLessThan(.001);
 await page.screenshot({path:dir+'/web-world-rotate.png'});await page.keyboard.press('Escape');await page.mouse.up();expect((await state(page)).meshProbe).toEqual(rb.meshProbe);
 await click(page,'Axis orientation');await click(page,'Local');expect((await state(page)).axisSpace).toBe(0);
 await fs.writeFile(dir+'/web-proof.json',JSON.stringify({keyBefore,keyed,before,move,rb,rotated},null,2));
});
