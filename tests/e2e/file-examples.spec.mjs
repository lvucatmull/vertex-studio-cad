import {test,expect} from '@playwright/test';
import fs from 'node:fs/promises';
const read=page=>page.locator('iframe').evaluate(el=>JSON.parse(el.contentWindow.Module.ccall('studio_state','string',[],[])));
const command=(page,c)=>page.locator('iframe').evaluate((el,c)=>el.contentWindow.Module.ccall('studio_command','number',['string'],[JSON.stringify(c)]),c);
async function click(page,name){
  const state=await read(page),r=state.widgets[name],b=await page.locator('iframe').boundingBox();expect(r,name).toBeTruthy();
  await page.mouse.click(b.x+r[0]+Math.min(r[2]/2,45),b.y+r[1]+r[3]/2);
  await page.locator('iframe').evaluate(el=>new Promise(resolve=>el.contentWindow.requestAnimationFrame(()=>el.contentWindow.requestAnimationFrame(resolve))));
}
async function menu(page,group,item){await click(page,'Menu '+group);await click(page,'Menu '+item);}
const keyed=s=>s.joints.some(j=>j.channels.some(c=>c.keys.length));
test('File New and Examples Wave replace toolbar actions and preserve model/edit conditions',async({page})=>{
  const errors=[];page.on('pageerror',e=>errors.push(e.message));
  await page.goto('/');await expect(page).toHaveTitle(/Animation Studio/);
  await expect.poll(async()=>{try{return(await read(page)).ready}catch{return false}},{timeout:45000}).toBe(true);
  await expect(page.locator('vite-error-overlay')).toHaveCount(0);
  expect((await read(page)).widgets['New shot']).toBeUndefined();expect((await read(page)).widgets['Wave example']).toBeUndefined();
  await menu(page,'File','New shot');expect((await read(page)).model).toBe('industrial-robot-arm-rigged');expect(keyed(await read(page))).toBe(false);
  await menu(page,'Examples','Wave example');expect((await read(page)).model).toBe('portfolio-human-rigged');expect(keyed(await read(page))).toBe(true);
  await fs.mkdir('/private/tmp/file-examples-web',{recursive:true});await page.screenshot({path:'/private/tmp/file-examples-web/wave.png'});
  await menu(page,'File','New shot');expect((await read(page)).model).toBe('portfolio-human-rigged');expect(keyed(await read(page))).toBe(false);
  await page.frameLocator('iframe').locator('#project-file').setInputFiles('/Users/seongjoo/Movies/Animation Studio/Lamp Left Forward/lamp-left-forward.animation.json');
  await expect.poll(async()=>(await read(page)).model).toBe('lamp-stage-rigged');
  await menu(page,'File','New shot');expect((await read(page)).model).toBe('lamp-stage-rigged');expect(keyed(await read(page))).toBe(false);
  await menu(page,'Examples','Wave example');const before=await read(page);
  await command(page,{op:'beginEdit'});
  await menu(page,'File','New shot');expect((await read(page)).joints).toEqual(before.joints);
  await page.keyboard.press('Escape');await menu(page,'Examples','Wave example');expect((await read(page)).joints).toEqual(before.joints);expect((await read(page)).name).toEqual(before.name);
  await command(page,{op:'cancelDrag'});await page.keyboard.press('Escape');
  await click(page,'Menu Animation');expect((await read(page)).widgets['Menu Wave example']).toBeUndefined();await page.keyboard.press('Escape');
  await page.screenshot({path:'/private/tmp/file-examples-web/final.png'});expect(errors).toEqual([]);
});
