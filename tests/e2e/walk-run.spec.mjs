import {test,expect} from '@playwright/test';
import fs from 'node:fs/promises';
const read=p=>p.locator('iframe').evaluate(el=>JSON.parse(el.contentWindow.Module.ccall('studio_state','string',[],[])));
const cmd=(p,c)=>p.locator('iframe').evaluate((el,c)=>el.contentWindow.studioInvokeCommand(el.contentWindow.Module,c),c);
async function click(p,name){const r=(await read(p)).widgets[name],b=await p.locator('iframe').boundingBox();expect(r,name).toBeTruthy();await p.mouse.click(b.x+r[0]+Math.min(r[2]/2,45),b.y+r[1]+r[3]/2);await p.waitForTimeout(180);}
test('same original character GLB selects and exports Walk and Run separately',async({page})=>{
 test.setTimeout(180000);const out='deliverables/multiclip/gait';await fs.mkdir(out,{recursive:true});
 for(const clip of ['Walk','Run']){
  await page.goto('/');await expect.poll(async()=>{try{return(await read(page)).ready}catch{return false}},{timeout:45000}).toBe(true);
  await cmd(page,{op:'shot',name:clip+' selected from same GLB',end:49});const before=await read(page);
  await click(page,'Menu File');const chooser=page.waitForEvent('filechooser');await click(page,'Menu Import...');await(await chooser).setFiles('tests/fixtures/import/walk-run-character.glb');
  await expect.poll(async()=>(await read(page)).importClips.length).toBe(2);let state=await read(page);const index=state.importClips.find(c=>c.name===clip)?.index;expect(index).toBeDefined();expect(state.joints).toEqual(before.joints);
  await click(page,'Import clip '+index);await page.screenshot({path:out+'/'+clip.toLowerCase()+'-selection.png'});await click(page,'Import selected clip');state=await read(page);expect(state.imports?.at(-1).sourceClip).toBe(clip);expect(state.imports.at(-1).sourceClipIndex).toBe(index);expect(state.joints.slice(0,before.joints.length)).toEqual(before.joints);
  let dl=page.waitForEvent('download');await click(page,'Save project');await(await dl).saveAs(out+'/'+clip.toLowerCase()+'.animation.json');
  dl=page.waitForEvent('download');await click(page,'Menu File');await click(page,'Menu Export Scene');await click(page,'Menu GLB...');await(await dl).saveAs(out+'/'+clip.toLowerCase()+'.glb');
 }
});
