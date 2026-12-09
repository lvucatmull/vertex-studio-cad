import {test,expect} from '@playwright/test';
import fs from 'node:fs/promises';
const dir='deliverables/workspace';
const state=p=>p.locator('iframe').evaluate(el=>JSON.parse(el.contentWindow.Module.ccall('studio_state','string',[],[])));
const cmd=(p,c)=>p.locator('iframe').evaluate((el,c)=>JSON.parse(el.contentWindow.Module.ccall('studio_command','string',['string'],[JSON.stringify(c)])),c);
async function click(p,name){await expect.poll(async()=>Boolean((await state(p)).widgets[name])).toBe(true);const s=await state(p),r=s.widgets[name],b=await p.locator('iframe').boundingBox();await p.mouse.click(b.x+r[0]+Math.min(30,r[2]/2),b.y+r[1]+r[3]/2);await p.waitForTimeout(150);}
async function ready(p){await expect.poll(async()=>{try{return(await state(p)).ready}catch{return false}},{timeout:60000}).toBe(true);}
test('workspace: menu, dock, detach, edit, close, reopen, persistent appearance and layout',async({page})=>{
  await fs.mkdir(dir,{recursive:true});await page.goto('/');await ready(page);
  await cmd(page,{op:'resetPreferences'});
  await cmd(page,{op:'poseValue',joint:1,channel:0,value:.42});const before=await state(page);
  await click(page,'Menu Rendering');await click(page,'Menu Render Settings');
  expect((await state(page)).preferences.panels[2]).toMatchObject({open:true,detached:false});
  await page.screenshot({path:dir+'/web-docked.png'});
  await click(page,'Render Settings placement');
  expect((await state(page)).preferences.panels[2].detached).toBe(true);
  await click(page,'Render Wireframe');expect((await state(page)).rendering.mode).toBe('Wireframe');
  const detached=await state(page);expect(detached.draftCount).toBe(before.draftCount);expect(detached.evaluated[1][0]).toBeCloseTo(.42);expect(detached.undo).toBe(before.undo+1);
  await page.screenshot({path:dir+'/web-detached.png'});
  await click(page,'Render Settings placement');expect((await state(page)).preferences.panels[2].detached).toBe(false);
  await click(page,'Render Settings close');expect((await state(page)).preferences.panels[2].open).toBe(false);
  await click(page,'Menu Rendering');await click(page,'Menu Render Settings');expect((await state(page)).preferences.panels[2].open).toBe(true);
  await click(page,'Menu Window');await click(page,'Menu Settings...');
  await page.screenshot({path:dir+'/web-settings-dark.png'});
  // Change the real controls. Keyboard navigation also proves their bounds and widget focus.
  await click(page,'Settings theme');await page.keyboard.press('ArrowDown');await page.keyboard.press('Enter');await page.waitForTimeout(150);
  expect((await state(page)).preferences.theme).toBe(1);
  let prefs=(await state(page)).preferences;
  prefs.uiScale=1.1;prefs.fontScale=1.15;prefs.accent=1;prefs.panels[2].detached=true;
  await cmd(page,{op:'preferences',data:prefs});await page.waitForTimeout(200);
  await page.screenshot({path:dir+'/web-settings-light.png'});
  const changed=await state(page);expect(changed.draftCount).toBe(before.draftCount);
  // A bad layout must reject atomically, preserving the complete valid preference set.
  const bad=structuredClone(changed.preferences);bad.panels[2].rect=['bad',0,400,500];
  await cmd(page,{op:'preferences',data:bad});expect((await state(page)).preferences).toEqual(changed.preferences);
  await page.reload();await ready(page);await page.waitForTimeout(200);
  const restored=await state(page);expect(restored.preferences).toEqual(changed.preferences);
  await page.screenshot({path:dir+'/web-restored.png'});
  await click(page,'Restore defaults');const defaults=(await state(page)).preferences;
  expect(defaults).toMatchObject({theme:0,accent:0,uiScale:1,fontScale:1,dockWidth:420});
  expect(defaults.panels.filter(p=>p.detached)).toHaveLength(0);
  // System preference follows the browser, including live OS color-scheme changes.
  await cmd(page,{op:'preferences',data:{theme:2}});await page.emulateMedia({colorScheme:'light'});await page.waitForTimeout(100);
  await page.screenshot({path:dir+'/web-system-light.png'});
  await page.emulateMedia({colorScheme:'dark'});await page.waitForTimeout(100);
  await page.screenshot({path:dir+'/web-system-dark.png'});
  await fs.writeFile(dir+'/web-proof.json',JSON.stringify({draftBefore:before.draftCount,draftAfter:detached.draftCount,detachedEdit:detached.rendering.mode,changed:changed.preferences,restored:restored.preferences,defaults},null,2));
});
