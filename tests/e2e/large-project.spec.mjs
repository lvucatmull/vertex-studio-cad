import {test,expect} from '@playwright/test';
import fs from 'node:fs/promises';
const source='tests/fixtures/hop-study.animation.json',dir='deliverables/export-fixes';
const state=p=>p.locator('iframe').evaluate(el=>JSON.parse(el.contentWindow.Module.ccall('studio_state','string',[],[])));
async function click(p,key){await expect.poll(async()=>!!(await state(p)).widgets[key]).toBe(true);const r=(await state(p)).widgets[key];await p.mouse.click(r[0]+Math.min(32,r[2]/3),r[1]+r[3]/2);await p.waitForTimeout(100);}
async function input(p,key,value){const r=(await state(p)).widgets[key];await p.mouse.dblclick(r[0]+30,r[1]+r[3]/2);await p.keyboard.press('Control+A');await p.keyboard.type(String(value));await p.keyboard.press('Enter');await p.waitForTimeout(100);}
test('UI Open: 1440-key authored shot keeps rendering, scrubs, edits, saves and reopens',async({page})=>{
 await fs.mkdir(dir,{recursive:true});const errors=[];page.on('pageerror',e=>errors.push(e.message));
 await page.goto('/');await expect.poll(async()=>{try{return(await state(page)).ready}catch{return false}},{timeout:30000}).toBe(true);
 const saved=JSON.parse(await fs.readFile(source,'utf8'));
 async function open(file){const choose=page.waitForEvent('filechooser');await click(page,'Open');await(await choose).setFiles(file);await expect.poll(async()=>(await state(page)).name).toBe(saved.name);await expect.poll(async()=>!!(await state(page)).widgets['Full shot']).toBe(true);}
 await open(source);expect((await state(page)).joints).toEqual(saved.joints);await click(page,'Full shot');
 await input(page,'Current frame',126);expect((await state(page)).evaluated[0][1]).toBeCloseTo(.85,4);const apex=await state(page);await page.screenshot({path:dir+'/reopen-apex.png'});
 await input(page,'Current frame',147);expect((await state(page)).meshProbe).not.toEqual(apex.meshProbe);
 await input(page,'Translate Z',.12);await click(page,'Record pose key');
 const download=page.waitForEvent('download');await click(page,'Save project');await(await download).saveAs(dir+'/edited-hop.animation.json');
 const edited=JSON.parse(await fs.readFile(dir+'/edited-hop.animation.json','utf8'));expect(edited.joints[0].channels[2].keys.find(k=>k.frame===147).value).toBeCloseTo(.12,4);
 await open(dir+'/edited-hop.animation.json');expect((await state(page)).joints).toEqual(edited.joints);
 await input(page,'Current frame',1);await click(page,'Play');await page.waitForTimeout(500);expect((await state(page)).frame).toBeGreaterThan(1);await click(page,'Play');expect(errors).toEqual([]);
 await page.screenshot({path:dir+'/reopen-after-edit.png'});expect(JSON.parse(await fs.readFile(source,'utf8'))).toEqual(saved);
});
