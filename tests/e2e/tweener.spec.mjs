import {test,expect} from '@playwright/test';
import fs from 'node:fs/promises';
const dir='deliverables/tweener';
const state=p=>p.locator('iframe').evaluate(el=>JSON.parse(el.contentWindow.Module.ccall('studio_state','string',[],[])));
const cmd=(p,c)=>p.locator('iframe').evaluate((el,c)=>JSON.parse(el.contentWindow.Module.ccall('studio_command','string',['string'],[JSON.stringify(c)])),c);
async function click(p,name){const s=await state(p),r=s.widgets[name],b=await p.locator('iframe').boundingBox();expect(r,name).toBeTruthy();await p.mouse.click(b.x+r[0]+Math.min(40,r[2]/2),b.y+r[1]+r[3]/2);await p.waitForTimeout(100);}
test('Tweener Spec: fixed frame, live 25/75 skin, continuous release, cancel/undo/reopen',async({page})=>{
 await fs.mkdir(dir,{recursive:true});await page.goto('/');await expect.poll(async()=>{try{return (await state(page)).ready}catch{return false}},{timeout:30000}).toBe(true);
 await click(page, "Menu Examples"); await click(page, "Menu Wave example");await cmd(page,{op:'select',joint:6});await cmd(page,{op:'seek',frame:12});await page.waitForTimeout(150);
 const before=await state(page),r=before.widgets.Tweener,b=await page.locator('iframe').boundingBox();
 // ImGui item rect includes label; the frame itself has a fixed width of 190.
 const at=w=>({x:b.x+r[0]+8+(190-16)*w,y:b.y+r[1]+r[3]/2});
 await page.mouse.move(at(.5).x,at(.5).y);await page.mouse.down();await page.mouse.move(at(.25).x,at(.25).y,{steps:8});await page.waitForTimeout(150);
 const first=await state(page);expect(first.tweenActive).toBe(true);expect(first.frame).toBe(12);expect(first.meshProbe).not.toEqual(before.meshProbe);expect(first.undo).toBe(before.undo+1);await page.screenshot({path:dir+'/web-25.png'});
 await page.mouse.move(at(.75).x,at(.75).y,{steps:8});await page.waitForTimeout(150);const second=await state(page);expect(second.tweenActive).toBe(true);expect(second.meshProbe).not.toEqual(first.meshProbe);expect(second.world[8]).not.toEqual(first.world[8]);expect(second.frame).toBe(12);expect(second.undo).toBe(before.undo+1);await page.screenshot({path:dir+'/web-75.png'});
 await page.mouse.up();await page.waitForTimeout(150);const released=await state(page);expect(released.tweenActive).toBe(false);expect(released.meshProbe).toEqual(second.meshProbe);expect(released.world).toEqual(second.world);
 for(let j=0;j<before.joints.length;j++)for(let c=0;c<9;c++)if(j!==6||c!==5)expect(released.joints[j].channels[c]).toEqual(before.joints[j].channels[c]);
 expect(released.joints[6].channels[5].keys.filter(k=>k.frame!==12)).toEqual(before.joints[6].channels[5].keys);
 const download=page.waitForEvent('download');await click(page,'Save project');const dl=await download;await dl.saveAs(dir+'/web-tweener.animation.json');
 await click(page,'Undo');expect((await state(page)).joints).toEqual(before.joints);expect((await state(page)).meshProbe).toEqual(before.meshProbe);
 await click(page,'Redo');expect((await state(page)).meshProbe).toEqual(released.meshProbe);
 await page.mouse.move(at(.5).x,at(.5).y);await page.mouse.down();await page.mouse.move(at(.1).x,at(.1).y,{steps:6});await page.keyboard.press('Escape');await page.mouse.up();await page.waitForTimeout(120);expect((await state(page)).meshProbe).toEqual(released.meshProbe);expect((await state(page)).undo).toBe(released.undo);
 await page.frameLocator('iframe').locator('#project-file').setInputFiles(dir+'/web-tweener.animation.json');await page.waitForTimeout(250);const reopen=await state(page);expect(reopen.meshProbe).toEqual(released.meshProbe);expect(reopen.world).toEqual(released.world);
 await fs.writeFile(dir+'/web-evidence.json',JSON.stringify({before,first,second,released,reopen},null,2));
});
